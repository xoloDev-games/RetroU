#include "n64_netplay.hpp"

#include "n64_states.h"
#include "netplay_socket_lib.hpp"

#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace retrou {
namespace n64_netplay {

namespace {
constexpr int kDelayFrames = 3;
constexpr size_t kCaptureMax = 12u * 1024u * 1024u;
constexpr int kChunkSize = 4000;
constexpr int kChunksPerTick = 16;
constexpr uint32_t kHashEvery = 120u;

void packSlot(retrou::netplay_room::SlotInput &slot, uint32_t value)
{
    slot = retrou::netplay_room::SlotInput{};
    slot.buttons = static_cast<uint16_t>(value & 0xFFFFu);
    slot.axes[0] = static_cast<int16_t>((value >> 16) & 0xFFFFu);
}

uint32_t unpackSlot(const retrou::netplay_room::SlotInput &slot)
{
    return (static_cast<uint32_t>(static_cast<uint16_t>(slot.axes[0])) << 16) | slot.buttons;
}

std::string normalizeName(const std::string &name)
{
    std::string out;
    for (char c : name) {
        if (c >= 32 && c < 127 && out.size() < 23) out.push_back(c);
    }
    return out.empty() ? std::string("Invitado") : out;
}
} // namespace

void Session::configure(const Options &options)
{
    opt_ = options;
    logPath_ = options.logPath;
    configured_ = options.enabled;
}

void Session::clearState()
{
    host_ = opt_.host;
    ended_ = false;
    returnToLibrary_ = false;
    kicked_ = false;
    stopEngine_ = false;
    closeRequested_ = false;
    leaveRequested_ = false;
    pendingKick_ = -1;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        endMessage_.clear();
        inviteText_.clear();
        statusLine_.clear();
        peerLabels_.clear();
    }
    maxPlayers_ = std::max(2, std::min(4, opt_.maxPlayers));
    delay_ = kDelayFrames;
    for (int i = 0; i < 6; ++i) {
        owners_[i] = retrou::netplay_room::kNoOwner;
        peerKnown_[i] = false;
        peerPorts_[i] = 0;
        peerNames_[i].clear();
    }
    spectatorPeer_ = -1;
    localSlots_.clear();
    frame_ = 0;
    guestWelcome_ = false;
    guestReady_ = false;
    guestStateRequested_ = false;
    guestStateFrame_ = 0;
    pendingState_.clear();
    hostLocal_.clear();
    guestInputs_.clear();
    guestSeen_.clear();
    guestJoinFrame_.clear();
    localHashes_.clear();
    remoteHashes_.clear();
    syncing_ = false;
    syncPeer_ = 0;
    syncQueue_.clear();
    capturePending_ = false;
    syncData_.clear();
    syncOffset_ = 0;
    syncStartSent_ = false;
    syncEndSent_ = false;
    syncStartTick_ = 0;
    menuPaused_ = false;
    localPausedSent_ = false;
    remotePausedPeers_.clear();
    hostPausedByGuest_ = false;
    guestPausedByHost_ = false;
    lastSentPorts_ = -1;
}

bool Session::start(int localPorts)
{
    if (!configured_) return false;
    stop();
    clearState();
    localPorts_ = std::max(1, std::min(4, localPorts));
    captureBuffer_.assign(kCaptureMax, 0);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        statusLine_ = host_ ? "Iniciando sala..." : "Conectando...";
    }
    retrou::netplay_multi_session::Config cfg;
    cfg.maxPlayers = maxPlayers_;
    cfg.username = normalizeName(opt_.username);
    cfg.localSlotsMask = static_cast<uint8_t>((1u << std::min(localPorts_, maxPlayers_)) - 1u);
    std::memcpy(cfg.fingerprint, opt_.fingerprint, sizeof(cfg.fingerprint));
    std::memcpy(cfg.auth, opt_.auth, sizeof(cfg.auth));
#ifdef __WUT__
    if (!socketAcquired_) {
        retrou::netplay_socket_lib::acquire();
        socketAcquired_ = true;
    }
#endif
    bool ok = false;
    if (host_) ok = session_.startHost(opt_.port, cfg);
    else ok = session_.startGuest(opt_.hostIp, opt_.port, cfg);
    if (!ok) {
        setEnded(host_ ? "No se pudo abrir el puerto de la sala"
                       : "No se pudo conectar con el host");
        refreshStatus();
        return false;
    }
    networkStarted_ = true;
    if (host_) {
        const int hostSlots = std::min(localPorts_, maxPlayers_);
        for (int i = 0; i < hostSlots; ++i) {
            owners_[i] = 0;
            localSlots_.push_back(i);
        }
        session_.setOwnership(owners_);
    }
    active_ = true;
    refreshStatus();
    logLine(std::string("n64_netplay_start role=") + (host_ ? "host" : "guest") +
            " port=" + std::to_string(opt_.port) + " total=" + std::to_string(maxPlayers_) +
            " local_ports=" + std::to_string(localPorts_) +
            " user=" + normalizeName(opt_.username) +
            " password=" + (opt_.hasPassword ? "1" : "0"));
    return true;
}

void Session::stop()
{
    if (networkStarted_) {
        if (host_) {
            bool any = false;
            for (uint8_t p = 1; p <= 5; ++p) {
                if (peerKnown_[p] && session_.peerConnected(p)) {
                    if (session_.sendReject(p, "Sala cerrada")) any = true;
                }
            }
            if (any) {
                for (int n = 0; n < 12; ++n) {
                    session_.update();
                    SDL_Delay(2);
                }
            }
        }
        session_.stop();
        networkStarted_ = false;
    }
    active_ = false;
#ifdef __WUT__
    if (socketAcquired_) {
        socketAcquired_ = false;
        retrou::netplay_socket_lib::release();
    }
#endif
    // Conserva endMessage_/kicked_/returnToLibrary_ para que el frontend los
    // consulte despues de join(); se limpian al iniciar una sesion nueva.
    refreshStatus();
}

void Session::logLine(const std::string &line)
{
    if (logPath_.empty()) return;
    if (FILE *f = std::fopen(logPath_.c_str(), "a")) {
        std::fprintf(f, "GX2 boot n64: netplay %s\n", line.c_str());
        std::fclose(f);
    }
}

void Session::setEnded(const std::string &message, bool kicked, bool stopEngine)
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        endMessage_ = message;
    }
    kicked_ = kicked;
    returnToLibrary_ = true;
    stopEngine_ = stopEngine;
    ended_ = true;
    if (networkStarted_) {
        if (host_) {
            for (uint8_t p = 1; p <= 5; ++p) {
                if (peerKnown_[p] && session_.peerConnected(p))
                    session_.sendReject(p, message.c_str());
            }
            for (int n = 0; n < 12; ++n) {
                session_.update();
                SDL_Delay(2);
            }
        }
        session_.stop();
        networkStarted_ = false;
    }
    logLine("n64_netplay_end reason=" + message +
            std::string(" kicked=") + (kicked ? "1" : "0"));
    refreshStatus();
}

std::string Session::endMessage() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return endMessage_;
}

std::string Session::inviteText() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return inviteText_;
}

std::string Session::statusLine() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return statusLine_;
}

std::vector<std::pair<int, std::string>> Session::peerList() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return peerLabels_;
}

void Session::requestKick(int peer)
{
    if (!host_) return;
    pendingKick_ = peer;
}

void Session::requestCloseRoom()
{
    closeRequested_ = true;
}

void Session::requestLeaveRoom()
{
    if (host_) closeRequested_ = true;
    else leaveRequested_ = true;
}

void Session::requestStop()
{
    stopEngine_ = true;
}

void Session::setNetworkInfo(const std::string &localIp, const std::string &publicIp, int externalPort)
{
    bool changed = false;
    if (!localIp.empty() && opt_.localIp != localIp) {
        opt_.localIp = localIp;
        changed = true;
    }
    if (opt_.publicIp != publicIp) {
        opt_.publicIp = publicIp;
        changed = true;
    }
    if (externalPort > 0 && opt_.externalPort != externalPort) {
        opt_.externalPort = externalPort;
        changed = true;
    }
    if (changed) refreshStatus();
}

void Session::menuPaused(bool paused)
{
    if (!active_.load()) return;
    if (menuPaused_ == paused) return;
    menuPaused_ = paused;
    localPausedSent_ = paused;
    if (networkStarted_) session_.sendPause(paused);
    logLine(std::string("n64_netplay_pause local=") + (paused ? "1" : "0"));
}

int Session::ownedCount(uint8_t peer) const
{
    int count = 0;
    for (int i = 0; i < maxPlayers_; ++i)
        if (owners_[i] == peer) ++count;
    return count;
}

bool Session::localSlotList(std::vector<int> &out) const
{
    out.clear();
    for (int i = 0; i < maxPlayers_; ++i) {
        if (owners_[i] == 0 && host_) out.push_back(i);
        if (!host_ && owners_[i] == session_.localPeerId()) out.push_back(i);
    }
    return !out.empty();
}

bool Session::rebalance(int newPeer, uint8_t *newMaskOut)
{
    int req[6] = {0, 0, 0, 0, 0, 0};
    req[0] = std::max(1, std::min(localPorts_, maxPlayers_));
    for (int p = 1; p <= 5; ++p) {
        if (peerKnown_[p]) {
            req[p] = peerPorts_[p] > 0 ? peerPorts_[p] : std::max(1, maxPlayers_ - req[0]);
            req[p] = std::min(req[p], maxPlayers_);
        }
    }
    uint8_t owners[6];
    for (int i = 0; i < 6; ++i) owners[i] = owners_[i];
    int totalReq = 0;
    for (int p = 0; p <= 5; ++p) {
        if (p > 0 && !peerKnown_[p]) continue;
        totalReq += req[p];
    }
    if (totalReq > maxPlayers_) {
        int excess = totalReq - maxPlayers_;
        for (int p = 5; p >= 0 && excess > 0; --p) {
            if (p > 0 && !peerKnown_[p]) continue;
            const int cut = std::min(req[p], excess);
            req[p] -= cut;
            excess -= cut;
        }
    }
    for (int i = 0; i < 6; ++i) {
        const uint8_t owner = owners[i];
        if (i >= maxPlayers_ || (owner > 0 && !peerKnown_[owner])) owners[i] = retrou::netplay_room::kNoOwner;
        if (i >= maxPlayers_) owners[i] = retrou::netplay_room::kNoOwner;
    }
    for (int p = 0; p <= 5; ++p) {
        if (p > 0 && !peerKnown_[p]) continue;
        int have = 0;
        for (int i = 0; i < maxPlayers_; ++i) if (owners[i] == p) ++have;
        for (int i = maxPlayers_ - 1; i >= 0 && have > req[p]; --i) {
            if (owners[i] == p) {
                owners[i] = retrou::netplay_room::kNoOwner;
                --have;
            }
        }
    }
    for (int p = 0; p <= 5; ++p) {
        if (p > 0 && !peerKnown_[p]) continue;
        int have = 0;
        for (int i = 0; i < maxPlayers_; ++i) if (owners[i] == p) ++have;
        for (int i = 0; i < maxPlayers_ && have < req[p]; ++i) {
            if (owners[i] == retrou::netplay_room::kNoOwner) {
                owners[i] = static_cast<uint8_t>(p);
                ++have;
            }
        }
    }
    int spectators = 0;
    int spectatorPeer = -1;
    for (int p = 1; p <= 5; ++p) {
        if (!peerKnown_[p]) continue;
        int have = 0;
        for (int i = 0; i < maxPlayers_; ++i) if (owners[i] == p) ++have;
        if (have == 0) {
            ++spectators;
            spectatorPeer = p;
        }
    }
    if (spectators > 1 && newPeer > 0 && ownedCount(static_cast<uint8_t>(newPeer)) == 0)
        return false;
    for (int i = 0; i < 6; ++i) owners_[i] = owners[i];
    spectatorPeer_ = spectatorPeer;
    session_.setOwnership(owners_);
    if (host_) localSlotList(localSlots_);
    if (newMaskOut) {
        *newMaskOut = 0;
        if (newPeer > 0) {
            for (int i = 0; i < maxPlayers_; ++i)
                if (owners_[i] == newPeer) *newMaskOut |= static_cast<uint8_t>(1u << i);
        }
    }
    return true;
}

void Session::refreshStatus()
{
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::pair<int, std::string>> labels;
    int players = 0;
    std::string lines;
    if (host_) {
        for (int p = 1; p <= 5; ++p) {
            if (!peerKnown_[p]) continue;
            const int slots = ownedCount(static_cast<uint8_t>(p));
            if (slots > 0) ++players;
            std::string label = peerNames_[p].empty() ? std::string("Invitado") : peerNames_[p];
            label += slots > 0 ? " (" + std::to_string(slots) + ")" : " (espectador)";
            labels.emplace_back(p, label);
        }
        lines = "Sala RetroU64 online\n";
        lines += "IP local: " + (opt_.localIp.empty() ? std::string("No disponible") : opt_.localIp) + "\n";
        if (!opt_.publicIp.empty() && opt_.externalPort > 0)
            lines += "IP publica: " + opt_.publicIp + ":" + std::to_string(opt_.externalPort) + "\n";
        else
            lines += "IP publica: no disponible (abre TCP " + std::to_string(opt_.port) + " en el router)\n";
        lines += "Puerto: " + std::to_string(opt_.port) + "\n";
        lines += "Contrasena: " + (opt_.hasPassword ? opt_.password : std::string("(sin contrasena)")) + "\n";
        lines += "Jugadores: " + std::to_string(players) + "/" + std::to_string(maxPlayers_);
        for (const auto &peer : labels) lines += "\n- " + peer.second;
        statusLine_ = "Anfitrion - " + std::to_string(players + 1) + "/" + std::to_string(maxPlayers_) + " jugadores";
    } else {
        statusLine_ = ended_ ? endMessage_ : (guestReady_ ? "En partida" : (guestWelcome_ ? "Sincronizando..." : "Conectando..."));
        lines = "Sala del host\n";
        lines += "Host: " + opt_.hostIp + ":" + std::to_string(opt_.port) + "\n";
        lines += "Usuario: " + normalizeName(opt_.username) + "\n";
        lines += "Estado: " + statusLine_;
    }
    if (!endMessage_.empty()) statusLine_ = endMessage_;
    inviteText_ = lines;
    peerLabels_ = std::move(labels);
}

ViResult Session::onVi(uint32_t ports[4], const uint32_t localPorts[4], uint32_t vi)
{
    (void)vi;
    for (int i = 0; i < 4; ++i) ports[i] = 0;
    if (!active_ && !ended_.load()) return ViResult::Play;
    if (ended_.load()) return ViResult::Stop;
    if (host_) return hostOnVi(ports, localPorts);
    return guestOnVi(ports, localPorts);
}

void Session::afterStateRestored()
{
    if (host_ || !active_.load()) return;
    guestReady_ = true;
    frame_ = guestStateFrame_;
    pendingState_.clear();
    localSlotList(localSlots_);
    if (networkStarted_) session_.sendReady();
    logLine("n64_netplay_guest_ready frame=" + std::to_string(frame_) +
            " slotmask=" + std::to_string(static_cast<int>(session_.slotMask())));
    refreshStatus();
}

bool Session::takePendingState(std::vector<uint8_t> &out)
{
    if (pendingState_.empty()) return false;
    out.swap(pendingState_);
    return true;
}

void Session::noteRemap()
{
    std::set<uint8_t> active;
    for (const auto &entry : guestJoinFrame_) active.insert(entry.first);
    hostLocal_.clear();
    guestInputs_.clear();
    guestSeen_.clear();
    guestJoinFrame_.clear();
    for (uint8_t peer : active) {
        if (peer > 0 && peer <= 5 && peerKnown_[peer] && ownedCount(peer) > 0)
            guestJoinFrame_[peer] = frame_;
    }
}

void Session::removePeer(uint8_t peer, const char *reason)
{
    if (peer == 0 || peer > 5) return;
    const bool wasKnown = peerKnown_[peer];
    peerKnown_[peer] = false;
    peerPorts_[peer] = 0;
    peerNames_[peer].clear();
    guestJoinFrame_.erase(peer);
    if (syncing_ && syncPeer_ == peer) {
        syncing_ = false;
        syncData_.clear();
        syncOffset_ = 0;
    }
    for (auto it = syncQueue_.begin(); it != syncQueue_.end();) {
        if (*it == peer) it = syncQueue_.erase(it);
        else ++it;
    }
    if (wasKnown) {
        uint8_t dummy = 0;
        rebalance(-1, &dummy);
        noteRemap();
        if (networkStarted_) session_.broadcastRemap(owners_);
        logLine(std::string("n64_netplay_peer_removed peer=") + std::to_string(peer) +
                " reason=" + (reason ? reason : "desconocido"));
    }
    refreshStatus();
}

void Session::processGuestMessages()
{
    uint8_t remap[6];
    while (session_.popRemap(remap)) {
        session_.setOwnership(remap);
        for (int i = 0; i < 6; ++i) owners_[i] = remap[i];
        localSlotList(localSlots_);
        logLine("n64_netplay_remap_applied");
    }
    std::string reject;
    if (session_.popReject(&reject)) {
        const bool wasKick = reject.find("Expulsado") != std::string::npos;
        setEnded(reject.empty() ? std::string("El host cerro la sala") : reject, wasKick, true);
        return;
    }
    uint8_t peer = 0;
    bool paused = false;
    while (session_.popPause(&peer, &paused)) {
        (void)peer;
        guestPausedByHost_ = paused;
        logLine(std::string("n64_netplay_pause remote=") + (paused ? "1" : "0"));
    }
}

void Session::processHostMessages()
{
    uint8_t peer = 0;
    retrou::netplay_room::Hello hello;
    while (session_.popHello(&peer, &hello)) {
        if (hello.protocol != 1) {
            session_.sendReject(peer, "Handshake incompatible");
            continue;
        }
        if (std::memcmp(hello.fingerprint, opt_.fingerprint, 16) != 0) {
            session_.sendReject(peer, "ROM no identica");
            continue;
        }
        if (opt_.hasPassword && std::memcmp(hello.auth, opt_.auth, 32) != 0) {
            session_.sendReject(peer, "Contrasena incorrecta");
            continue;
        }
        peerKnown_[peer] = true;
        const std::string name = hello.username[0] ? std::string(hello.username) : std::string("Invitado");
        peerNames_[peer] = name;
        peerPorts_[peer] = std::max(1, maxPlayers_ - std::min(localPorts_, maxPlayers_));
        uint8_t slotMask = 0;
        const uint8_t before[6] = {owners_[0], owners_[1], owners_[2], owners_[3], owners_[4], owners_[5]};
        if (!rebalance(peer, &slotMask)) {
            peerKnown_[peer] = false;
            peerPorts_[peer] = 0;
            peerNames_[peer].clear();
            session_.sendReject(peer, "Sala llena");
            continue;
        }
        retrou::netplay_room::Welcome welcome;
        welcome.peerId = peer;
        welcome.slotMask = slotMask;
        welcome.players = static_cast<uint8_t>(maxPlayers_);
        welcome.frame = frame_;
        session_.sendWelcome(peer, welcome);
        bool changed = false;
        for (int i = 0; i < 6; ++i) if (before[i] != owners_[i]) changed = true;
        if (changed && networkStarted_) {
            session_.broadcastRemap(owners_);
            noteRemap();
        }
        logLine("n64_netplay_welcome peer=" + std::to_string(peer) +
                " name=" + name + " slotmask=" + std::to_string(static_cast<int>(slotMask)));
        syncPeer_ = peer;
        syncQueue_.push_back(peer);
        capturePending_ = true;
        refreshStatus();
    }
    uint8_t pp = 0, ports = 0;
    while (session_.popPeerPorts(&pp, &ports)) {
        if (pp > 0 && pp <= 5 && peerKnown_[pp]) {
            const int next = std::max(1, std::min(4, static_cast<int>(ports)));
            if (peerPorts_[pp] != next) {
                peerPorts_[pp] = next;
                uint8_t dummy = 0;
                if (rebalance(-1, &dummy) && networkStarted_) {
                    session_.broadcastRemap(owners_);
                    noteRemap();
                }
                refreshStatus();
            }
        }
    }
    uint8_t pausePeer = 0;
    bool paused = false;
    while (session_.popPause(&pausePeer, &paused)) {
        if (pausePeer == 0 || !peerKnown_[pausePeer]) continue;
        if (paused) remotePausedPeers_.insert(pausePeer);
        else remotePausedPeers_.erase(pausePeer);
        logLine(std::string("n64_netplay_pause peer=") + std::to_string(pausePeer) +
                " paused=" + (paused ? "1" : "0"));
    }
    retrou::netplay_room::InputMessage gi;
    while (session_.popPeerInput(&gi)) {
        auto &arr = guestInputs_[gi.frame];
        if (arr.size() != 6) arr.fill(0);
        for (int i = 0; i < 6; ++i) {
            if (owners_[i] == gi.peerId && (gi.slotMask & (1u << i)))
                arr[i] = unpackSlot(gi.slots[i]);
        }
        guestSeen_[gi.frame] |= static_cast<uint8_t>(1u << gi.peerId);
    }
    uint8_t hashPeer = 0;
    uint32_t hashFrame = 0, hashValue = 0;
    while (session_.popHash(&hashPeer, &hashFrame, &hashValue)) {
        auto it = localHashes_.find(hashFrame);
        if (it != localHashes_.end()) {
            if (it->second != hashValue) {
                logLine("n64_netplay_desync peer=" + std::to_string(hashPeer) +
                        " frame=" + std::to_string(hashFrame) +
                        " local=" + std::to_string(it->second) +
                        " remote=" + std::to_string(hashValue));
            }
            localHashes_.erase(it);
        } else {
            auto rt = remoteHashes_.find(hashFrame);
            if (rt != remoteHashes_.end() && rt->second != hashValue) {
                logLine("n64_netplay_desync peer=" + std::to_string(hashPeer) +
                        " frame=" + std::to_string(hashFrame) +
                        " remote_a=" + std::to_string(rt->second) +
                        " remote_b=" + std::to_string(hashValue));
            }
            remoteHashes_[hashFrame] = hashValue;
        }
    }
}

bool Session::handleHostPauseWait()
{
    const uint32_t start = SDL_GetTicks();
    while (active_.load() && !ended_.load() && !remotePausedPeers_.empty()) {
        if (closeRequested_.load() || leaveRequested_.load() || stopEngine_.load()) return false;
        session_.update();
        uint8_t pausePeer = 0;
        bool paused = false;
        while (session_.popPause(&pausePeer, &paused)) {
            if (paused) remotePausedPeers_.insert(pausePeer);
            else remotePausedPeers_.erase(pausePeer);
        }
        for (auto it = remotePausedPeers_.begin(); it != remotePausedPeers_.end();) {
            if (!peerKnown_[*it] || !session_.peerConnected(*it) || !networkStarted_) it = remotePausedPeers_.erase(it);
            else ++it;
        }
        const int kick = pendingKick_.exchange(-1);
        if (kick > 0 && kick <= 5 && peerKnown_[kick]) {
            session_.sendReject(static_cast<uint8_t>(kick), "Expulsado por el host");
            removePeer(static_cast<uint8_t>(kick), "kick");
        }
        if (SDL_GetTicks() - start > 60000u) {
            remotePausedPeers_.clear();
            break;
        }
        SDL_Delay(1);
    }
    logLine("n64_netplay_pause released");
    return !ended_.load();
}

bool Session::hostSyncWait(uint8_t peer)
{
    if (!syncStartSent_) {
        if (!session_.sendStateStart(peer, syncFrame_, static_cast<uint32_t>(syncData_.size()))) {
            removePeer(peer, "sync_send_start_failed");
            return true;
        }
        syncStartSent_ = true;
        syncStartTick_ = SDL_GetTicks();
    }
    logLine("n64_netplay_sync_begin peer=" + std::to_string(peer) +
            " frame=" + std::to_string(syncFrame_) +
            " size=" + std::to_string(syncData_.size()));
    while (active_.load() && !ended_.load()) {
        if (closeRequested_.load() || leaveRequested_.load() || stopEngine_.load()) return false;
        session_.update();
        if (!session_.peerConnected(peer)) {
            removePeer(peer, "disconnected_during_sync");
            return true;
        }
        if (!syncEndSent_) {
            for (int n = 0; n < kChunksPerTick && syncOffset_ < syncData_.size(); ++n) {
                const size_t chunk = std::min<size_t>(kChunkSize, syncData_.size() - syncOffset_);
                if (!session_.sendStateChunk(peer, static_cast<uint32_t>(syncOffset_),
                                             syncData_.data() + syncOffset_, chunk))
                    break;
                syncOffset_ += chunk;
            }
            if (syncOffset_ >= syncData_.size()) {
                session_.sendStateEnd(peer);
                syncEndSent_ = true;
            }
        }
        uint8_t readyPeer = 0;
        while (session_.popReady(&readyPeer)) {
            if (readyPeer == peer) {
                guestJoinFrame_[peer] = syncFrame_;
                syncing_ = false;
                syncData_.clear();
                syncOffset_ = 0;
                logLine("n64_netplay_sync_done peer=" + std::to_string(peer) +
                        " frame=" + std::to_string(syncFrame_));
                refreshStatus();
                return true;
            }
        }
        if (SDL_GetTicks() - syncStartTick_ > 60000u) {
            session_.sendReject(peer, "Timeout sincronizacion");
            removePeer(peer, "sync_timeout");
            return true;
        }
        SDL_Delay(1);
    }
    return false;
}

ViResult Session::hostOnVi(uint32_t ports[4], const uint32_t localPorts[4])
{
    session_.update();
    if (closeRequested_.load() || leaveRequested_.load() || stopEngine_.load()) {
        for (uint8_t p = 1; p <= 5; ++p)
            if (peerKnown_[p]) session_.sendReject(p, "Sala cerrada");
        setEnded(host_ ? "Sala cerrada" : "Has abandonado la sala", false, true);
        return ViResult::Stop;
    }
    processHostMessages();
    const int kick = pendingKick_.exchange(-1);
    if (kick > 0 && kick <= 5 && peerKnown_[kick]) {
        session_.sendReject(static_cast<uint8_t>(kick), "Expulsado por el host");
        removePeer(static_cast<uint8_t>(kick), "kick");
    }
    if (!remotePausedPeers_.empty()) {
        if (!handleHostPauseWait()) return ViResult::Stop;
    }
    if (guestJoinFrame_.empty()) localSlotList(localSlots_);
    else {
        // Local slots always belong to peer 0 on host.
        localSlotList(localSlots_);
    }

    while (capturePending_ || !syncQueue_.empty()) {
        while (!syncQueue_.empty() &&
               (!peerKnown_[syncQueue_.front()] || !session_.peerConnected(syncQueue_.front())))
            syncQueue_.pop_front();
        if (syncQueue_.empty()) {
            capturePending_ = false;
            break;
        }
        syncPeer_ = syncQueue_.front();
        unsigned size = 0;
        const int rc = n64_states_capture_memory(captureBuffer_.data(),
                                                 static_cast<unsigned>(captureBuffer_.size()), &size);
        if (rc != 0 || size == 0) break;
        syncData_.assign(captureBuffer_.data(), captureBuffer_.data() + size);
        syncFrame_ = frame_;
        syncing_ = true;
        syncOffset_ = 0;
        syncStartSent_ = false;
        syncEndSent_ = false;
        syncStartTick_ = SDL_GetTicks();
        capturePending_ = false;
        if (!hostSyncWait(syncPeer_)) return ViResult::Stop;
        if (!syncQueue_.empty() && syncQueue_.front() == syncPeer_)
            syncQueue_.pop_front();
        capturePending_ = !syncQueue_.empty();
    }

    // Captura local para frame_ + delay.
    std::array<uint32_t, 6> future{};
    for (size_t i = 0; i < localSlots_.size() && i < 4; ++i)
        future[localSlots_[i]] = localPorts[i];
    hostLocal_[frame_ + static_cast<uint32_t>(delay_)] = future;

    // Estado en el limite de este VI.
    if (frame_ % kHashEvery == 0u) {
        const uint32_t hash = n64_states_hash();
        auto rt = remoteHashes_.find(frame_);
        if (rt != remoteHashes_.end()) {
            if (rt->second != hash) {
                logLine("n64_netplay_desync frame=" + std::to_string(frame_) +
                        " local=" + std::to_string(hash) +
                        " remote=" + std::to_string(rt->second));
            }
            remoteHashes_.erase(rt);
        } else {
            localHashes_[frame_] = hash;
        }
    }

    uint8_t needed = 0;
    bool anyPeer = false;
    for (int p = 1; p <= 5; ++p) {
        if (!peerKnown_[p]) continue;
        anyPeer = true;
        auto jt = guestJoinFrame_.find(static_cast<uint8_t>(p));
        if (jt != guestJoinFrame_.end() && ownedCount(static_cast<uint8_t>(p)) > 0 &&
            frame_ >= jt->second + static_cast<uint32_t>(delay_))
            needed |= static_cast<uint8_t>(1u << p);
    }
    if ((guestSeen_[frame_] & needed) != needed) {
        const uint32_t deadline = SDL_GetTicks() + 10000u;
        while ((guestSeen_[frame_] & needed) != needed) {
            if (closeRequested_.load() || leaveRequested_.load() || stopEngine_.load()) {
                for (uint8_t p = 1; p <= 5; ++p)
                    if (peerKnown_[p]) session_.sendReject(p, "Sala cerrada");
                setEnded("Sala cerrada", false, true);
                return ViResult::Stop;
            }
            session_.update();
            processHostMessages();
            const int pendingK = pendingKick_.exchange(-1);
            if (pendingK > 0 && pendingK <= 5 && peerKnown_[pendingK]) {
                session_.sendReject(static_cast<uint8_t>(pendingK), "Expulsado por el host");
                removePeer(static_cast<uint8_t>(pendingK), "kick");
            }
            if (!remotePausedPeers_.empty()) {
                if (!handleHostPauseWait()) return ViResult::Stop;
            }
            for (uint8_t p = 1; p <= 5; ++p) {
                if ((needed & (1u << p)) && (!peerKnown_[p] || !session_.peerConnected(p))) {
                    removePeer(p, "disconnected_waiting_input");
                    needed &= static_cast<uint8_t>(~needed);
                    needed |= 0;
                }
            }
            needed = 0;
            anyPeer = false;
            for (int p = 1; p <= 5; ++p) {
                if (!peerKnown_[p]) continue;
                anyPeer = true;
                auto jt = guestJoinFrame_.find(static_cast<uint8_t>(p));
                if (jt != guestJoinFrame_.end() && ownedCount(static_cast<uint8_t>(p)) > 0 &&
                    frame_ >= jt->second + static_cast<uint32_t>(delay_))
                    needed |= static_cast<uint8_t>(1u << p);
            }
            if ((guestSeen_[frame_] & needed) == needed) break;
            if (SDL_GetTicks() >= deadline) {
                for (uint8_t p = 1; p <= 5; ++p)
                    if (needed & (1u << p)) removePeer(p, "input_timeout");
                needed = 0;
                break;
            }
            SDL_Delay(1);
        }
    }

    uint32_t slots[6] = {0, 0, 0, 0, 0, 0};
    auto hit = hostLocal_.find(frame_);
    if (hit != hostLocal_.end()) {
        for (int i = 0; i < 6; ++i) slots[i] |= hit->second[i];
    }
    auto git = guestInputs_.find(frame_);
    if (git != guestInputs_.end()) {
        for (int i = 0; i < 6; ++i) {
            if (owners_[i] != retrou::netplay_room::kNoOwner && owners_[i] != 0 && peerKnown_[owners_[i]])
                slots[i] |= git->second[i];
        }
    }
    (void)anyPeer;
    if (!guestJoinFrame_.empty()) {
        retrou::netplay_room::FrameInputs fi;
        fi.frame = frame_;
        for (int i = 0; i < 6; ++i) packSlot(fi.slots[i], slots[i]);
        session_.broadcastFrame(fi);
    }
    for (int i = 0; i < 4; ++i) ports[i] = slots[i];
    frame_++;
    if (frame_ >= 16u) {
        const uint32_t old = frame_ - 16u;
        hostLocal_.erase(old);
        guestInputs_.erase(old);
        guestSeen_.erase(old);
    }
    if (frame_ >= 480u) {
        const uint32_t old = frame_ - 480u;
        localHashes_.erase(old);
        remoteHashes_.erase(old);
    }
    return ViResult::Play;
}

ViResult Session::guestOnVi(uint32_t ports[4], const uint32_t localPorts[4])
{
    if (leaveRequested_.load() || stopEngine_.load()) {
        setEnded("Has abandonado la sala", false, true);
        return ViResult::Stop;
    }
    if (!guestWelcome_) {
        const uint32_t start = SDL_GetTicks();
        for (;;) {
            session_.update();
            processGuestMessages();
            if (ended_.load()) return ViResult::Stop;
            if (session_.localPeerId() != 0) {
                guestWelcome_ = true;
                for (int i = 0; i < 6; ++i)
                    owners_[i] = session_.ownership().owner[i];
                localSlotList(localSlots_);
                session_.sendPeerPorts(static_cast<uint8_t>(localPorts_));
                lastSentPorts_ = localPorts_;
                logLine("n64_netplay_welcome peer=" + std::to_string(session_.localPeerId()) +
                        " slotmask=" + std::to_string(static_cast<int>(session_.slotMask())));
                refreshStatus();
                break;
            }
            if (!session_.running() && SDL_GetTicks() - start > 600u) {
                setEnded("Sala no encontrada o host no disponible");
                return ViResult::Stop;
            }
            if (SDL_GetTicks() - start > 15000u) {
                setEnded("Sala no encontrada o host no disponible");
                return ViResult::Stop;
            }
            SDL_Delay(1);
        }
    }
    if (lastSentPorts_ != localPorts_) {
        lastSentPorts_ = localPorts_;
        session_.sendPeerPorts(static_cast<uint8_t>(localPorts_));
    }

    if (!guestReady_) {
        const uint32_t start = SDL_GetTicks();
        for (;;) {
            session_.update();
            processGuestMessages();
            if (ended_.load()) return ViResult::Stop;
            if (guestPausedByHost_) {
                while (guestPausedByHost_ && !ended_.load()) {
                    session_.update();
                    processGuestMessages();
                    if (leaveRequested_.load() || stopEngine_.load()) {
                        setEnded("Has abandonado la sala", false, true);
                        return ViResult::Stop;
                    }
                    if (!session_.peerConnected(0)) {
                        setEnded("Se perdio la conexion con el host");
                        return ViResult::Stop;
                    }
                    SDL_Delay(1);
                }
                if (ended_.load()) return ViResult::Stop;
            }
            uint32_t stateFrame = 0;
            std::vector<uint8_t> stateData;
            if (session_.popReceivedState(&stateFrame, &stateData)) {
                pendingState_ = std::move(stateData);
                guestStateFrame_ = stateFrame;
                guestStateRequested_ = true;
                logLine("n64_netplay_sync_begin frame=" + std::to_string(stateFrame) +
                        " size=" + std::to_string(pendingState_.size()));
                return ViResult::LoadState;
            }
            if (leaveRequested_.load() || stopEngine_.load()) {
                setEnded("Has abandonado la sala", false, true);
                return ViResult::Stop;
            }
            if (!session_.peerConnected(0) && SDL_GetTicks() - start > 1000u) {
                setEnded("Se perdio la conexion con el host");
                return ViResult::Stop;
            }
            if (SDL_GetTicks() - start > 45000u) {
                setEnded("Timeout de sincronizacion");
                return ViResult::Stop;
            }
            SDL_Delay(1);
        }
    }

    if (menuPaused_ && !localPausedSent_) {
        localPausedSent_ = true;
        session_.sendPause(true);
    }
    if (guestPausedByHost_) {
        while (guestPausedByHost_ && !ended_.load()) {
            session_.update();
            processGuestMessages();
            if (leaveRequested_.load() || stopEngine_.load()) {
                setEnded("Has abandonado la sala", false, true);
                return ViResult::Stop;
            }
            if (!session_.peerConnected(0)) {
                setEnded("Se perdio la conexion con el host");
                return ViResult::Stop;
            }
            SDL_Delay(1);
        }
        if (ended_.load()) return ViResult::Stop;
    }

    if (frame_ % kHashEvery == 0u && networkStarted_) {
        session_.sendHash(frame_, n64_states_hash());
    }

    retrou::netplay_room::FrameInputs fi;
    bool haveFrame = false;
    const uint32_t deadline = SDL_GetTicks() + 15000u;
    while (!haveFrame) {
        session_.update();
        processGuestMessages();
        if (ended_.load()) return ViResult::Stop;
        if (leaveRequested_.load() || stopEngine_.load()) {
            setEnded("Has abandonado la sala", false, true);
            return ViResult::Stop;
        }
        if (guestPausedByHost_) {
            while (guestPausedByHost_ && !ended_.load()) {
                session_.update();
                processGuestMessages();
                if (!session_.peerConnected(0)) {
                    setEnded("Se perdio la conexion con el host");
                    return ViResult::Stop;
                }
                SDL_Delay(1);
            }
            if (ended_.load()) return ViResult::Stop;
        }
        while (session_.popFrame(&fi)) {
            if (fi.frame == frame_) {
                haveFrame = true;
                break;
            }
            if (fi.frame < frame_) continue;
            // No deberia ocurrir: el host envia frames consecutivos.
            logLine("n64_netplay_frame_gap expected=" + std::to_string(frame_) +
                    " got=" + std::to_string(fi.frame));
            frame_ = fi.frame;
            haveFrame = true;
            break;
        }
        if (haveFrame) break;
        if (!session_.peerConnected(0)) {
            setEnded("Se perdio la conexion con el host");
            return ViResult::Stop;
        }
        if (SDL_GetTicks() >= deadline) {
            setEnded("Timeout esperando frame del host");
            return ViResult::Stop;
        }
        SDL_Delay(1);
    }

    for (int i = 0; i < 4; ++i) ports[i] = unpackSlot(fi.slots[i]);
    retrou::netplay_room::InputMessage in;
    in.peerId = session_.localPeerId();
    in.frame = frame_ + static_cast<uint32_t>(delay_);
    in.slotMask = session_.slotMask();
    for (size_t i = 0; i < localSlots_.size() && i < 4; ++i)
        packSlot(in.slots[localSlots_[i]], localPorts[i]);
    if (networkStarted_) session_.sendLocalInput(in);
    frame_++;
    return ViResult::Play;
}

void Session::pollPaused()
{
    if (!networkStarted_) {
        if (stopEngine_.load() || leaveRequested_.load() || closeRequested_.load()) {
            if (host_) {
                for (uint8_t p = 1; p <= 5; ++p)
                    if (peerKnown_[p]) session_.sendReject(p, "Sala cerrada");
            }
            setEnded(host_ ? "Sala cerrada" : "Has abandonado la sala", false, true);
        }
        return;
    }
    session_.update();
    if (host_) {
        processHostMessages();
        const int kick = pendingKick_.exchange(-1);
        if (kick > 0 && kick <= 5 && peerKnown_[kick]) {
            session_.sendReject(static_cast<uint8_t>(kick), "Expulsado por el host");
            removePeer(static_cast<uint8_t>(kick), "kick");
        }
        if (capturePending_ && syncPeer_ > 0 && peerKnown_[syncPeer_]) {
            // La captura se hara al reanudar el VI; aqui solo anunciamos.
        }
        if (closeRequested_.load() || leaveRequested_.load() || stopEngine_.load()) {
            for (uint8_t p = 1; p <= 5; ++p)
                if (peerKnown_[p]) session_.sendReject(p, "Sala cerrada");
            setEnded("Sala cerrada", false, true);
            return;
        }
        for (int p = 1; p <= 5; ++p) {
            if (peerKnown_[p] && !session_.peerConnected(static_cast<uint8_t>(p))) {
                removePeer(static_cast<uint8_t>(p), "disconnected_in_menu");
            }
        }
    } else {
        processGuestMessages();
        if (leaveRequested_.load() || closeRequested_.load() || stopEngine_.load()) {
            setEnded("Has abandonado la sala", false, true);
            return;
        }
        if (guestWelcome_ && ended_.load()) return;
    }
    refreshStatus();
}

} // namespace n64_netplay
} // namespace retrou
