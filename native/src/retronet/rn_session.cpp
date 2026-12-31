#include "rn_session.hpp"

#include <algorithm>
#include <cstring>

#include "rn_stun.hpp"

namespace retrou {
namespace retronet {
namespace {

constexpr uint64_t kPunchWindowMs = 15000;
constexpr uint64_t kUpgradeWindowMs = 8000;
constexpr uint64_t kRelayGraceMs = 2500;
constexpr uint64_t kKeepaliveMs = 2000;
constexpr uint64_t kRelayBindMs = 10000;
constexpr uint64_t kPeerHeartbeatMs = 15000;
/* Sin paquetes del otro extremo (keepalive cada ~2 s) durante 10 s se
 * considera desconexion abrupta y se libera el peer. */
constexpr uint64_t kPeerTimeoutMs = 10000;
/* Si el camino directo deja de recibir paquetes, pasar a relay WebSocket
 * (mayor que el hueco entre keepalives para no caer por una perdida aislada). */
constexpr uint64_t kDirectFallbackMs = 4000;

void emitLog(void (*logFn)(const char *), const std::string &message) {
    if (logFn && !message.empty()) logFn(message.c_str());
}

std::vector<Candidate> dedupeCandidates(const std::vector<Candidate> &input) {
    std::vector<Candidate> out;
    for (const Candidate &candidate : input) {
        if (candidate.host.empty() || candidate.port == 0) continue;
        bool duplicate = false;
        for (const Candidate &existing : out) {
            if (existing.host == candidate.host && existing.port == candidate.port) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) out.push_back(candidate);
    }
    return out;
}

std::string peerFallbackName(uint32_t peerId) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "peer-%x", unsigned(peerId));
    return std::string(buffer);
}

bool isRoomGone(const ApiResult &result) {
    return result.status == 404 || result.errorCode == "room_not_found" ||
           result.errorCode == "peer_not_found";
}

std::string describeError(const ApiResult &result) {
    if (!result.errorMessage.empty()) return result.errorMessage;
    return result.errorCode.empty() ? std::string("error") : result.errorCode;
}

} /* namespace */

/* ===================== HostSession ===================== */

HostSession::HostSession() = default;

HostSession::~HostSession() {
    close();
}

bool HostSession::start(const HostOptions &options, HttpTransport *http, WebSocketFactory wsFactory,
                        std::string *error) {
    close();
    lastError_.clear();
    http_ = http;
    auto fail = [&](const std::string &message) {
        lastError_ = message;
        if (error) *error = message;
        stopLobbyThread();
        socket_.close();
        ws_.reset();
        relayIsWs_ = false;
        peers_.clear();
        inbox_.clear();
        room_ = CreateRoomResponse{};
        active_ = false;
        return false;
    };

    if (options.rendezvousUrl.empty()) return fail("rendezvousUrl vacio");
    if (options.relayMode != "auto" && options.relayMode != "never") return fail("relayMode invalido");
    options_ = options;
    wsFactory_ = std::move(wsFactory);
    client_.reset(new RendezvousClient(options.rendezvousUrl, http));

    ApiResult result = client_->getConfig(cfg_);
    if (!result.ok) return fail("config: " + describeError(result));

    std::string stunHost = options_.stunHost.empty() ? cfg_.stunHost : options_.stunHost;
    uint16_t stunPort = options_.stunPort ? options_.stunPort : cfg_.stunPort;
    uint32_t stunIp = 0;
    const bool haveStun = resolveIpv4(stunHost, stunIp);

    if (!socket_.open(0)) return fail("no se pudo abrir socket UDP");
    localPort_ = socket_.localPort();
    hasPublicEndpoint_ = false;

    std::vector<Candidate> candidates;
    if (haveStun) {
        StunMapped mapped;
        if (stunQuery(socket_, stunIp, stunPort, 1200, 1, mapped)) {
            publicEndpoint_ = mapped;
            hasPublicEndpoint_ = true;
            candidates.push_back(Candidate{"stun", ipv4ToString(mapped.ip), mapped.port});
        }
        if (options_.lan) {
            const uint32_t localIp = localIpv4For(stunIp, stunPort);
            if (localIp != 0) candidates.push_back(Candidate{"lan", ipv4ToString(localIp), localPort_});
        }
    }
    candidates = dedupeCandidates(candidates);

    hostId_ = randomId32();
    randomBytes(sessionId_, sizeof(sessionId_));

    CreateRoomRequest request;
    request.name = options_.name.empty() ? ("Sala de " + options_.hostName) : options_.name;
    request.game = options_.game;
    request.system = options_.system;
    request.hostName = options_.hostName;
    request.fingerprint = options_.fingerprint;
    request.maxPlayers = options_.maxPlayers;
    request.password = options_.password;
    request.tags = options_.tags;
    request.candidates = candidates;
    request.relay = options_.relayMode != "never" && cfg_.relay.present;
    request.code = options_.code;
    request.listed = options_.listed;
    request.ttlSeconds = options_.roomTtlSeconds;
    request.hostId = hostId_;
    uint8_t sessionBytes[kSessionIdSize];
    randomBytes(sessionBytes, sizeof(sessionBytes));
    request.sessionId = sessionIdToHex(sessionBytes);

    result = client_->createRoom(request, room_);
    if (!result.ok) return fail("create_room: " + describeError(result));
    hostId_ = room_.hostId ? room_.hostId : hostId_;
    if (!sessionIdFromHex(room_.sessionId, sessionId_)) {
        randomBytes(sessionId_, sizeof(sessionId_));
    }

    relay_ = room_.relay;
    relayIsWs_ = options_.relayMode != "never" && isWebSocketRelay(relay_) && static_cast<bool>(wsFactory_);

    startedMs_ = nowMs();
    lastTickMs_ = startedMs_;
    lastKeepaliveMs_ = startedMs_;
    tickCount_ = 0;
    lastSeq_ = 0;
    pollIntervalMs_ = options_.pollIntervalMs > 0
                          ? std::max(250, options_.pollIntervalMs)
                          : std::max(250, cfg_.pollIntervalMs);
    nextPollMs_ = startedMs_;
    const double ttlSeconds = room_.ttlSeconds > 0 ? room_.ttlSeconds : double(cfg_.roomTtlSeconds);
    heartbeatEveryMs_ = std::max<uint64_t>(1000, uint64_t(ttlSeconds * 1000.0 / 3.0));
    nextHeartbeatMs_ = startedMs_ + heartbeatEveryMs_;
    wsBackoffMs_ = 500;
    lastWsBindMs_ = startedMs_;
    ws_.reset();
    active_ = true;

    emitLog(options_.log, std::string("host relay_ws=") + (relayIsWs_ ? "1" : "0") +
                                 " url=" + relay_.url);
    if (relayIsWs_) {
        std::unique_ptr<WebSocketTransport> transport = wsFactory_();
        if (transport) {
            transport->setHandlers(
                [this](const uint8_t *data, size_t len) { processPacket(data, len, true, 0, 0); },
                [this]() { handleWsOpen(); },
                [this]() { handleWsClose(); });
            ws_ = std::move(transport);
            if (!ws_->connect(relay_.url, relay_.token)) {
                emitLog(options_.log, "host ws_connect_failed error=" + ws_->lastError());
                wsBackoffMs_ = 1000;
                nextWsReconnectMs_ = nowMs() + uint64_t(wsBackoffMs_);
                ws_.reset();
            }
        }
    }
    sendRelayBind();
    if (options_.asyncLobby) startLobbyThread();
    return true;
}

void HostSession::startLobbyThread() {
    stopLobbyThread();
    if (!http_) return;
    lobbyRoomId_ = room_.roomId;
    lobbyHostToken_ = room_.hostToken;
    lobbySeq_ = 0;
    lobbyPollEveryMs_ = uint64_t(pollIntervalMs_ > 0 ? pollIntervalMs_ : 5000);
    lobbyHeartbeatEveryMs_ = heartbeatEveryMs_ > 0 ? heartbeatEveryMs_ : 15000;
    lobbyClient_.reset(new RendezvousClient(options_.rendezvousUrl, http_));
    lobbyRoomGone_.store(false);
    {
        std::lock_guard<retronet::SpinLock> lock(lobbyMutex_);
        lobbyPollQueue_.clear();
        lobbyLeaveQueue_.clear();
        lobbyError_.clear();
    }
    lobbyLeftPeers_.clear();
    lobbyStop_.store(false);
    lobbyThread_ = std::thread([this]() { lobbyLoop(); });
}

void HostSession::stopLobbyThread() {
    lobbyStop_.store(true);
    if (lobbyThread_.joinable() && lobbyThread_.get_id() != std::this_thread::get_id()) {
        lobbyThread_.join();
    }
    lobbyClient_.reset();
    std::lock_guard<retronet::SpinLock> lock(lobbyMutex_);
    lobbyPollQueue_.clear();
    lobbyLeaveQueue_.clear();
}

void HostSession::lobbyLoop() {
    /* Poll de peers, heartbeat de sala y leaveRoom se hacen aqui, fuera del
     * bucle de red, para que una peticion HTTPS lenta no detenga keepalives,
     * relay WS ni reenvios fiables durante la partida. */
    uint64_t nextPoll = nowMs() + lobbyPollEveryMs_;
    uint64_t nextHeartbeat = nowMs() + lobbyHeartbeatEveryMs_;
    while (!lobbyStop_.load()) {
        for (int i = 0; i < 10 && !lobbyStop_.load(); ++i) sleepMs(50);
        if (lobbyStop_.load()) break;
        if (!lobbyClient_) break;

        /* leaveRoom pendientes (peers limpiados por timeout). */
        for (;;) {
            uint32_t staleId = 0;
            {
                std::lock_guard<retronet::SpinLock> lock(lobbyMutex_);
                if (lobbyLeaveQueue_.empty()) break;
                staleId = lobbyLeaveQueue_.front();
                lobbyLeaveQueue_.pop_front();
            }
            if (staleId == 0) continue;
            const int64_t leaveAt = int64_t(nowMs());
            lobbyLeftPeers_.push_back({staleId, leaveAt});
            const ApiResult leave = lobbyClient_->leaveRoom(lobbyRoomId_, staleId);
            if (!leave.ok && isRoomGone(leave)) {
                lobbyRoomGone_.store(true);
            }
        }
        if (lobbyStop_.load()) break;

        const uint64_t now = nowMs();
        if (now >= nextPoll) {
            nextPoll = now + lobbyPollEveryMs_;
            PollPeersResponse response;
            const ApiResult result =
                lobbyClient_->hostPollPeers(lobbyRoomId_, lobbyHostToken_, lobbySeq_, 0, response);
            if (!result.ok) {
                if (isRoomGone(result)) {
                    lobbyRoomGone_.store(true);
                    break;
                }
                std::lock_guard<retronet::SpinLock> lock(lobbyMutex_);
                lobbyError_ = "poll: " + describeError(result);
            } else {
                if (response.seq > lobbySeq_) lobbySeq_ = response.seq;
                /* Descartar filas de peers ya limpiados hace poco (la respuesta
                 * pudo leerse antes de que el lobby procesara su leaveRoom). */
                const int64_t nowLeft = int64_t(nowMs());
                for (auto it = lobbyLeftPeers_.begin(); it != lobbyLeftPeers_.end();) {
                    if (nowLeft - it->second > 30000) it = lobbyLeftPeers_.erase(it);
                    else ++it;
                }
                std::vector<HostPeer> filtered;
                for (HostPeer &info : response.peers) {
                    bool left = false;
                    for (const auto &entry : lobbyLeftPeers_) {
                        if (entry.first == info.peerId) { left = true; break; }
                    }
                    if (!left) filtered.push_back(std::move(info));
                }
                response.peers = std::move(filtered);
                std::lock_guard<retronet::SpinLock> lock(lobbyMutex_);
                lobbyPollQueue_.push_back(std::move(response));
            }
        }
        if (lobbyStop_.load()) break;
        const uint64_t afterPoll = nowMs();
        if (afterPoll >= nextHeartbeat) {
            nextHeartbeat = afterPoll + lobbyHeartbeatEveryMs_;
            int64_t expiresAt = 0;
            double ttlSeconds = 0;
            const ApiResult result =
                lobbyClient_->heartbeatRoom(lobbyRoomId_, lobbyHostToken_, &expiresAt, &ttlSeconds);
            if (!result.ok) {
                if (isRoomGone(result)) {
                    lobbyRoomGone_.store(true);
                    break;
                }
                std::lock_guard<retronet::SpinLock> lock(lobbyMutex_);
                lobbyError_ = "heartbeat: " + describeError(result);
            }
        }
    }
}

void HostSession::drainLobbyResults() {
    for (;;) {
        PollPeersResponse response;
        {
            std::lock_guard<retronet::SpinLock> lock(lobbyMutex_);
            if (lobbyPollQueue_.empty()) break;
            response = std::move(lobbyPollQueue_.front());
            lobbyPollQueue_.pop_front();
        }
        if (response.seq > lastSeq_) lastSeq_ = response.seq;
        for (const HostPeer &info : response.peers) mergePeerInfo(info);
    }
    std::lock_guard<retronet::SpinLock> lock(lobbyMutex_);
    if (!lobbyError_.empty()) {
        lastError_ = lobbyError_;
        lobbyError_.clear();
    }
}

std::vector<uint8_t> HostSession::makePacket(uint8_t type, uint32_t targetId, const uint8_t *payload,
                                             size_t payloadLen) const {
    Packet packet;
    packet.type = type;
    std::memcpy(packet.sessionId, sessionId_, kSessionIdSize);
    packet.senderId = hostId_;
    packet.targetId = targetId;
    if (payload && payloadLen) packet.payload.assign(payload, payload + payloadLen);
    std::vector<uint8_t> out;
    encodePacket(packet, out);
    return out;
}

HostSession::Peer *HostSession::ensurePeer(uint32_t peerId, bool viaRelay) {
    auto it = peers_.find(peerId);
    if (it != peers_.end()) return it->second.get();
    std::unique_ptr<Peer> peer(new Peer(options_.reliable));
    peer->peerId = peerId;
    peer->name = peerFallbackName(peerId);
    /* El invitado pide relay por defecto; si el directo falla (p. ej. hairpin
     * NAT con dos instancias en el mismo PC) debe poder caer al relay. */
    (void)viaRelay;
    peer->relayAllowed = relayIsWs_;
    peer->provisional = true;
    peer->createdAtMs = peer->lastSeenMs = nowMs();
    peer->reliable.setSendCallback([this, peerId](const uint8_t *data, size_t len) {
        auto found = peers_.find(peerId);
        if (found == peers_.end()) return;
        std::vector<uint8_t> packet = makePacket(uint8_t(PacketType::Data), peerId, data, len);
        sendToPeerPath(*found->second, packet);
    });
    Peer *raw = peer.get();
    peers_.emplace(peerId, std::move(peer));
    return raw;
}

void HostSession::setPeerPath(Peer &peer, const std::string &kind, uint32_t ip, uint16_t port) {
    if (peer.directFailed && kind == "direct") return;
    if (peer.pathKind == "direct" && kind == "relay") return;
    if (peer.pathKind == "direct" && kind == "direct") {
        peer.directIp = ip;
        peer.directPort = port;
        peer.lastSeenMs = nowMs();
        peer.lastDirectSeenMs = peer.lastSeenMs;
        return;
    }
    if (peer.pathKind == kind &&
        (kind == "relay" || (peer.directIp == ip && peer.directPort == port))) {
        return;
    }
    const bool first = peer.pathKind.empty();
    const bool wasRelay = peer.pathKind == "relay";
    peer.pathKind = kind;
    peer.directIp = (kind == "direct") ? ip : 0;
    peer.directPort = (kind == "direct") ? port : 0;
    peer.lastSeenMs = nowMs();
    if (kind == "direct") peer.lastDirectSeenMs = peer.lastSeenMs;
    if (first) peer.connectedAtMs = peer.lastSeenMs;
    if (first || wasRelay) peer.unreachableLogged = false;
}

void HostSession::mergePeerInfo(const HostPeer &info) {
    if (info.peerId == 0 || info.peerId == hostId_) return;
    Peer *peer = ensurePeer(info.peerId, false);
    peer->provisional = false;
    peer->name = info.name;
    peer->fingerprint = info.fingerprint;
    peer->spectator = info.spectator;
    peer->candidates = dedupeCandidates(info.candidates);
    peer->relayAllowed = info.relay && relayIsWs_;
    if (peer->pathKind.empty()) {
        sendDirectPunches(*peer);
        if (peer->relayAllowed && peer->candidates.empty()) sendRelayPunch(*peer);
    }
}

void HostSession::sendDirectPunches(const Peer &peer) {
    if (peer.candidates.empty()) return;
    const std::vector<uint8_t> packet = makePacket(uint8_t(PacketType::Punch), peer.peerId);
    if (packet.empty()) return;
    for (const Candidate &candidate : peer.candidates) {
        uint32_t ip = 0;
        if (!resolveIpv4(candidate.host, ip)) continue;
        socket_.sendTo(ip, candidate.port, packet.data(), packet.size());
    }
}

void HostSession::sendRelayPunch(const Peer &peer) {
    if (!relayIsWs_ || !peer.relayAllowed) return;
    const std::vector<uint8_t> packet = makePacket(uint8_t(PacketType::Punch), peer.peerId);
    if (!packet.empty()) sendViaRelay(packet);
}

void HostSession::sendRelayBind() {
    if (!relayIsWs_) return;
    const std::vector<uint8_t> packet = makePacket(uint8_t(PacketType::Bind), 0);
    if (!packet.empty()) sendViaRelay(packet);
}

bool HostSession::sendViaRelay(const std::vector<uint8_t> &packet) {
    if (!relayIsWs_ || !ws_ || !ws_->isOpen()) return false;
    return ws_->send(packet.data(), packet.size());
}

bool HostSession::sendToPeerPath(const Peer &peer, const std::vector<uint8_t> &packet) {
    if (peer.pathKind == "direct") {
        return socket_.sendTo(peer.directIp, peer.directPort, packet.data(), packet.size());
    }
    if (peer.pathKind == "relay") return sendViaRelay(packet);
    return false;
}

void HostSession::handleWsOpen() {
    emitLog(options_.log, "host ws_open");
    wsBackoffMs_ = 500;
    sendRelayBind();
    for (auto &entry : peers_) {
        Peer &peer = *entry.second;
        if (peer.pathKind.empty()) sendDirectPunches(peer);
        if (peer.relayAllowed) sendRelayPunch(peer);
    }
}

void HostSession::handleWsClose() {
    emitLog(options_.log, "host ws_close error=" + ws_->lastError());
    const uint64_t now = nowMs();
    nextWsReconnectMs_ = now + uint64_t(wsBackoffMs_);
    wsBackoffMs_ = std::min(5000, wsBackoffMs_ * 2);
    for (auto &entry : peers_) {
        Peer &peer = *entry.second;
        if (peer.pathKind.empty() || peer.pathKind == "relay") sendDirectPunches(peer);
    }
}

void HostSession::processPacket(const uint8_t *data, size_t len, bool viaRelay, uint32_t fromIp,
                                uint16_t fromPort) {
    if (!active_) return;
    Packet packet;
    if (!decodePacket(data, len, packet)) return;
    if (std::memcmp(packet.sessionId, sessionId_, kSessionIdSize) != 0) return;
    if (packet.senderId == 0 || packet.senderId == hostId_) return;
    const uint64_t now = nowMs();
    if (!viaRelay) {
        auto directIt = peers_.find(packet.senderId);
        if (directIt != peers_.end()) directIt->second->lastDirectSeenMs = now;
    } else {
        /* El peer ya usa el relay: pasar tambien a relay inmediatamente para
         * que las respuestas no se queden atrapadas en un directo roto. */
        auto relayIt = peers_.find(packet.senderId);
        if (relayIt != peers_.end() && relayIt->second->pathKind == "direct") {
            Peer &peer = *relayIt->second;
            peer.directFailed = true;
            peer.pathKind = "relay";
            peer.directIp = 0;
            peer.directPort = 0;
            emitLog(options_.log, "host relay_switch_on_rx peer=" +
                                      std::to_string(peer.peerId));
        }
    }

    switch (PacketType(packet.type)) {
    case PacketType::Bind:
        break;
    case PacketType::Punch: {
        Peer *peer = ensurePeer(packet.senderId, viaRelay);
        peer->lastSeenMs = now;
        if (peer->pathKind.empty()) {
            setPeerPath(*peer, viaRelay ? "relay" : "direct", fromIp, fromPort);
        } else if (!viaRelay && peer->pathKind == "relay" && !peer->directFailed) {
            setPeerPath(*peer, "direct", fromIp, fromPort);
        }
        const std::vector<uint8_t> ack = makePacket(uint8_t(PacketType::PunchAck), packet.senderId);
        if (viaRelay) sendViaRelay(ack);
        else if (!ack.empty()) socket_.sendTo(fromIp, fromPort, ack.data(), ack.size());
        break;
    }
    case PacketType::PunchAck: {
        Peer *peer = ensurePeer(packet.senderId, viaRelay);
        peer->lastSeenMs = now;
        if (!viaRelay) setPeerPath(*peer, "direct", fromIp, fromPort);
        else if (peer->pathKind.empty()) setPeerPath(*peer, "relay", 0, 0);
        break;
    }
    case PacketType::Keepalive: {
        auto it = peers_.find(packet.senderId);
        if (it != peers_.end()) {
            Peer &peer = *it->second;
            peer.lastSeenMs = now;
            if (peer.pathKind.empty()) {
                setPeerPath(peer, viaRelay ? "relay" : "direct", fromIp, fromPort);
            }
        }
        break;
    }
    case PacketType::Data: {
        if (packet.targetId != 0 && packet.targetId != hostId_) break;
        Peer *peer = ensurePeer(packet.senderId, viaRelay);
        peer->lastSeenMs = now;
        if (peer->pathKind.empty()) {
            setPeerPath(*peer, viaRelay ? "relay" : "direct", fromIp, fromPort);
        } else if (!viaRelay && peer->pathKind == "relay" && !peer->directFailed) {
            setPeerPath(*peer, "direct", fromIp, fromPort);
        }
        if (!packet.payload.empty()) peer->reliable.onDatagram(packet.payload.data(), packet.payload.size());
        std::vector<uint8_t> message;
        while (peer->reliable.pollMessage(message)) inbox_.emplace_back(peer->peerId, std::move(message));
        break;
    }
    case PacketType::Bye: {
        auto it = peers_.find(packet.senderId);
        if (it != peers_.end()) peers_.erase(it);
        break;
    }
    default:
        break;
    }
}

void HostSession::tick(uint64_t now) {
    for (auto &entry : peers_) {
        Peer &peer = *entry.second;
        const uint64_t age = now >= peer.createdAtMs ? now - peer.createdAtMs : 0;
        if (peer.pathKind.empty()) {
            if (age < kPunchWindowMs) {
                sendDirectPunches(peer);
                if (relayIsWs_ && peer.relayAllowed && (peer.candidates.empty() || age >= kRelayGraceMs)) {
                    sendRelayPunch(peer);
                }
            } else if (!peer.unreachableLogged) {
                peer.unreachableLogged = true;
            }
        } else if (peer.pathKind == "direct" && !peer.directFailed &&
                   peer.lastDirectSeenMs != 0 &&
                   now > peer.lastDirectSeenMs &&
                   now - peer.lastDirectSeenMs > kDirectFallbackMs &&
                   relayIsWs_ && peer.relayAllowed) {
            /* El directo dejo de entregar paquetes: caer a relay sin esperar
             * al timeout de desconexion. */
            peer.directFailed = true;
            peer.pathKind = "relay";
            peer.directIp = 0;
            peer.directPort = 0;
            peer.lastSeenMs = now;
            emitLog(options_.log, "host direct_fallback peer=" + std::to_string(peer.peerId) +
                                      " ws_open=" + ((ws_ && ws_->isOpen()) ? "1" : "0"));
            sendRelayPunch(peer);
            sendRelayBind();
        } else if (peer.pathKind == "relay" && !peer.directFailed &&
                   age < kUpgradeWindowMs) {
            sendDirectPunches(peer);
        }
    }
    if (now > lastKeepaliveMs_ && now - lastKeepaliveMs_ >= kKeepaliveMs) {
        lastKeepaliveMs_ = now;
        for (auto &entry : peers_) {
            Peer &peer = *entry.second;
            if (peer.pathKind.empty()) continue;
            const std::vector<uint8_t> packet = makePacket(uint8_t(PacketType::Keepalive), peer.peerId);
            if (!packet.empty()) sendToPeerPath(peer, packet);
        }
    }
    if (tickCount_ % 10 == 0) sendRelayBind();
}

void HostSession::pollPeers(uint64_t /*now*/) {
    PollPeersResponse response;
    const ApiResult result = client_->hostPollPeers(room_.roomId, room_.hostToken, lastSeq_, 0, response);
    if (!result.ok) {
        lastError_ = "poll: " + describeError(result);
        if (result.status == 404 || result.errorCode == "room_not_found") {
            lastError_ = "room_expired";
            close();
        }
        return;
    }
    lastError_.clear();
    if (response.seq > lastSeq_) lastSeq_ = response.seq;
    for (const HostPeer &info : response.peers) mergePeerInfo(info);
}

void HostSession::heartbeatRoom(uint64_t /*now*/) {
    const ApiResult result = client_->heartbeatRoom(room_.roomId, room_.hostToken);
    if (!result.ok) {
        lastError_ = "heartbeat: " + describeError(result);
        if (result.status == 404 || result.errorCode == "room_not_found") {
            lastError_ = "room_expired";
            close();
        }
    }
}

void HostSession::serviceWs() {
    if (!relayIsWs_ || !wsFactory_) return;
    const uint64_t now = nowMs();
    if (ws_) {
        ws_->update();
        if (ws_->isClosed() && nextWsReconnectMs_ == 0) {
            nextWsReconnectMs_ = now + uint64_t(wsBackoffMs_);
        }
    }
    if ((!ws_ || ws_->isClosed()) && now >= nextWsReconnectMs_) {
        ws_.reset();
        std::unique_ptr<WebSocketTransport> transport = wsFactory_();
        if (!transport) {
            nextWsReconnectMs_ = now + 1000;
            return;
        }
        transport->setHandlers(
            [this](const uint8_t *data, size_t len) { processPacket(data, len, true, 0, 0); },
            [this]() { handleWsOpen(); },
            [this]() { handleWsClose(); });
        ws_ = std::move(transport);
        nextWsReconnectMs_ = 0;
        if (!ws_->connect(relay_.url, relay_.token)) {
            emitLog(options_.log, "host ws_connect_failed error=" + ws_->lastError());
            wsBackoffMs_ = std::min(5000, wsBackoffMs_ * 2);
            nextWsReconnectMs_ = nowMs() + uint64_t(wsBackoffMs_);
            ws_.reset();
        } else {
            wsBackoffMs_ = 500;
        }
    }
}

void HostSession::update() {
    if (!active_) return;
    serviceWs();
    if (!active_) return;

    uint8_t buffer[1500];
    for (int i = 0; i < 64; ++i) {
        uint32_t fromIp = 0;
        uint16_t fromPort = 0;
        const int got = socket_.recvFrom(buffer, sizeof(buffer), &fromIp, &fromPort);
        if (got <= 0) break;
        processPacket(buffer, size_t(got), false, fromIp, fromPort);
        if (!active_) return;
    }

    /* serviceWs()/recvFrom() actualizan lastSeenMs/lastDirectSeenMs con
     * nowMs() mas reciente que el 'now' capturado al entrar en update(); usar
     * un now fresco evita underflow uint64 y timeouts/fallbacks instantaneos. */
    const uint64_t liveNow = nowMs();

    /* Con un peer ya conectado no hace falta sondear el lobby para descubrir
     * invitados (los punches directos/relay siguen llegando por UDP/WS); se
     * evita el bloqueo HTTPS periodico en el hilo de red durante la partida. */
    bool anyPeerConnected = false;
    for (auto &entry : peers_) {
        if (!entry.second->pathKind.empty()) {
            anyPeerConnected = true;
            break;
        }
    }
    (void)anyPeerConnected;
    if (options_.asyncLobby) {
        if (lobbyRoomGone_.exchange(false)) {
            lastError_ = "room_expired";
            close();
            return;
        }
        drainLobbyResults();
    } else {
        if (!anyPeerConnected && liveNow >= nextPollMs_) {
            nextPollMs_ = liveNow + uint64_t(pollIntervalMs_);
            pollPeers(liveNow);
            if (!active_) return;
        }
        if (liveNow >= nextHeartbeatMs_) {
            nextHeartbeatMs_ = liveNow + heartbeatEveryMs_;
            heartbeatRoom(liveNow);
            if (!active_) return;
        }
    }

    for (auto it = peers_.begin(); it != peers_.end();) {
        Peer &peer = *it->second;
        if (!peer.pathKind.empty() && peer.lastSeenMs != 0 &&
            liveNow > peer.lastSeenMs && liveNow - peer.lastSeenMs > kPeerTimeoutMs) {
            /* Desconexion abrupta (sin BYE): liberar peer y su fila en el lobby
             * para que otro invitado pueda entrar en la misma sala. */
            const uint32_t staleId = peer.peerId;
            lastError_ = "peer_timeout";
            emitLog(options_.log, "host peer_timeout peer=" + std::to_string(staleId));
            it = peers_.erase(it);
            if (options_.asyncLobby) {
                std::lock_guard<retronet::SpinLock> lock(lobbyMutex_);
                lobbyLeaveQueue_.push_back(staleId);
            } else {
                client_->leaveRoom(room_.roomId, staleId);
            }
            continue;
        }
        if (!peer.pathKind.empty()) peer.reliable.update(liveNow);
        std::vector<uint8_t> message;
        while (peer.reliable.pollMessage(message)) inbox_.emplace_back(peer.peerId, std::move(message));
        ++it;
    }

    if (liveNow >= lastTickMs_ + 1000) {
        lastTickMs_ = liveNow;
        tickCount_ += 1;
        tick(liveNow);
    }
}

bool HostSession::sendToPeer(uint32_t peerId, const uint8_t *data, size_t len) {
    if (!active_) return false;
    auto it = peers_.find(peerId);
    if (it == peers_.end()) return false;
    return it->second->reliable.sendMessage(data, len);
}

void HostSession::broadcast(const uint8_t *data, size_t len) {
    if (!active_) return;
    for (auto &entry : peers_) {
        if (!entry.second->pathKind.empty()) entry.second->reliable.sendMessage(data, len);
    }
}

bool HostSession::pollMessage(uint32_t *fromPeerId, std::vector<uint8_t> &out) {
    if (inbox_.empty()) return false;
    if (fromPeerId) *fromPeerId = inbox_.front().first;
    out = std::move(inbox_.front().second);
    inbox_.pop_front();
    return true;
}

std::vector<HostPeerInfo> HostSession::peers() const {
    std::vector<HostPeerInfo> list;
    for (const auto &entry : peers_) {
        HostPeerInfo info;
        info.peerId = entry.second->peerId;
        info.name = entry.second->name;
        info.path = entry.second->pathKind.empty() ? "none" : entry.second->pathKind;
        list.push_back(std::move(info));
    }
    return list;
}

std::string HostSession::peerPath(uint32_t peerId) const {
    auto it = peers_.find(peerId);
    if (it == peers_.end() || it->second->pathKind.empty()) return "none";
    return it->second->pathKind;
}

bool HostSession::publicEndpoint(StunMapped *out) const {
    if (!hasPublicEndpoint_) return false;
    if (out) *out = publicEndpoint_;
    return true;
}

void HostSession::close() {
    stopLobbyThread();
    if (!active_ && room_.roomId.empty() && !socket_.isOpen() && !ws_ && peers_.empty()) {
        active_ = false;
        return;
    }
    active_ = false;
    const bool hadRoom = !room_.roomId.empty();
    if (hadRoom) {
        for (auto &entry : peers_) {
            Peer &peer = *entry.second;
            if (peer.pathKind.empty()) continue;
            const std::vector<uint8_t> bye = makePacket(uint8_t(PacketType::Bye), peer.peerId);
            if (!bye.empty()) sendToPeerPath(peer, bye);
        }
        if (ws_) ws_->update();
    }
    if (ws_) {
        ws_->close();
        ws_.reset();
    }
    if (hadRoom) {
        client_->deleteRoom(room_.roomId, room_.hostToken);
        room_.roomId.clear();
    }
    peers_.clear();
    inbox_.clear();
    socket_.close();
    relayIsWs_ = false;
    relay_ = RelayInfo{};
    localPort_ = 0;
    hasPublicEndpoint_ = false;
}

/* ===================== GuestSession ===================== */

GuestSession::GuestSession() = default;

GuestSession::~GuestSession() {
    close();
}

std::vector<uint8_t> GuestSession::makePacket(uint8_t type, const uint8_t *payload,
                                              size_t payloadLen) const {
    Packet packet;
    packet.type = type;
    std::memcpy(packet.sessionId, sessionId_, kSessionIdSize);
    packet.senderId = peerId_;
    packet.targetId = hostId_;
    if (payload && payloadLen) packet.payload.assign(payload, payload + payloadLen);
    std::vector<uint8_t> out;
    encodePacket(packet, out);
    return out;
}

void GuestSession::setPath(const std::string &kind, uint32_t ip, uint16_t port) {
    if (directFailed_ && kind == "direct") return;
    if (path_.kind == "direct" && kind == "relay") return;
    if (path_.kind == "direct" && kind == "direct") {
        if (path_.directIp != ip || path_.directPort != port) {
            path_.directIp = ip;
            path_.directPort = port;
            directIp_ = ip;
            directPort_ = port;
            connectedAtMs_ = nowMs();
        }
        return;
    }
    if (path_.kind == kind &&
        (kind == "relay" || (path_.directIp == ip && path_.directPort == port))) {
        return;
    }
    const bool first = path_.kind.empty();
    path_.kind = kind;
    path_.directIp = directIp_ = (kind == "direct") ? ip : 0;
    path_.directPort = directPort_ = (kind == "direct") ? port : 0;
    if (first) connectedAtMs_ = nowMs();
}

void GuestSession::sendDirectPunch() {
    if (!directEnabled_ || hostCandidates_.empty()) return;
    const std::vector<uint8_t> packet = makePacket(uint8_t(PacketType::Punch));
    if (packet.empty()) return;
    for (const Candidate &candidate : hostCandidates_) {
        uint32_t ip = 0;
        if (!resolveIpv4(candidate.host, ip)) continue;
        socket_.sendTo(ip, candidate.port, packet.data(), packet.size());
    }
}

void GuestSession::sendRelayPunch() {
    if (!relayIsWs_) return;
    const std::vector<uint8_t> packet = makePacket(uint8_t(PacketType::Punch));
    if (!packet.empty()) sendViaRelay(packet);
}

void GuestSession::sendRelayBind() {
    if (!relayIsWs_) return;
    const std::vector<uint8_t> packet = makePacket(uint8_t(PacketType::Bind));
    if (!packet.empty()) sendViaRelay(packet);
}

bool GuestSession::sendViaRelay(const std::vector<uint8_t> &packet) {
    if (!relayIsWs_ || !ws_ || !ws_->isOpen()) return false;
    return ws_->send(packet.data(), packet.size());
}

bool GuestSession::sendViaPath(const std::vector<uint8_t> &packet) {
    if (path_.kind == "direct") {
        return socket_.sendTo(directIp_, directPort_, packet.data(), packet.size());
    }
    if (path_.kind == "relay") return sendViaRelay(packet);
    return false;
}

void GuestSession::handleWsOpen() {
    emitLog(options_.log, "guest ws_open");
    wsBackoffMs_ = 500;
    sendRelayBind();
    const uint64_t now = nowMs();
    if (path_.kind.empty()) {
        if (relayIsWs_ && (!directEnabled_ || hostCandidates_.empty() ||
                           now - startedMs_ >= kRelayGraceMs)) {
            sendRelayPunch();
        }
    } else if (path_.kind == "relay") {
        sendRelayPunch();
    }
}

void GuestSession::handleWsClose() {
    emitLog(options_.log, "guest ws_close error=" + ws_->lastError());
    const uint64_t now = nowMs();
    nextWsReconnectMs_ = now + uint64_t(wsBackoffMs_);
    wsBackoffMs_ = std::min(5000, wsBackoffMs_ * 2);
    if (directEnabled_) sendDirectPunch();
}

void GuestSession::processPacket(const uint8_t *data, size_t len, bool viaRelay, uint32_t fromIp,
                                 uint16_t fromPort) {
    if (!active_) return;
    Packet packet;
    if (!decodePacket(data, len, packet)) return;
    if (std::memcmp(packet.sessionId, sessionId_, kSessionIdSize) != 0) return;
    if (packet.senderId != hostId_) return;
    lastHostSeenMs_ = nowMs();
    if (!viaRelay) lastDirectHostSeenMs_ = lastHostSeenMs_;
    if (viaRelay && path_.kind == "direct") {
        directFailed_ = true;
        path_.kind = "relay";
        path_.directIp = path_.directPort = 0;
        directIp_ = 0;
        directPort_ = 0;
        emitLog(options_.log, "guest relay_switch_on_rx");
    }

    switch (PacketType(packet.type)) {
    case PacketType::Bind:
        break;
    case PacketType::Punch: {
        const std::vector<uint8_t> ack = makePacket(uint8_t(PacketType::PunchAck));
        if (viaRelay) sendViaRelay(ack);
        else if (!ack.empty()) socket_.sendTo(fromIp, fromPort, ack.data(), ack.size());
        if (path_.kind.empty()) {
            setPath(viaRelay ? "relay" : "direct", fromIp, fromPort);
        } else if (!viaRelay && path_.kind == "relay" && !directFailed_) {
            setPath("direct", fromIp, fromPort);
        }
        break;
    }
    case PacketType::PunchAck: {
        if (!viaRelay) setPath("direct", fromIp, fromPort);
        else if (path_.kind.empty()) setPath("relay", 0, 0);
        break;
    }
    case PacketType::Keepalive: {
        if (path_.kind.empty()) setPath(viaRelay ? "relay" : "direct", fromIp, fromPort);
        break;
    }
    case PacketType::Data: {
        if (packet.targetId != 0 && packet.targetId != peerId_) break;
        if (path_.kind.empty()) {
            setPath(viaRelay ? "relay" : "direct", fromIp, fromPort);
        } else if (!viaRelay && path_.kind == "relay" && !directFailed_) {
            setPath("direct", fromIp, fromPort);
        }
        if (reliable_ && !packet.payload.empty()) {
            reliable_->onDatagram(packet.payload.data(), packet.payload.size());
            drainReliable();
        }
        break;
    }
    case PacketType::Bye: {
        lastError_ = "host_closed";
        active_ = false;
        break;
    }
    default:
        break;
    }
}

void GuestSession::drainReliable() {
    if (!reliable_) return;
    std::vector<uint8_t> message;
    while (reliable_->pollMessage(message)) inbox_.push_back(std::move(message));
}

void GuestSession::serviceWs(uint64_t now) {
    if (!relayIsWs_ || !wsFactory_) return;
    // guest ws service
    if (ws_) {
        ws_->update();
        if (ws_->isClosed() && nextWsReconnectMs_ == 0) {
            nextWsReconnectMs_ = now + uint64_t(wsBackoffMs_);
        }
    }
    if ((!ws_ || ws_->isClosed()) && now >= nextWsReconnectMs_) {
        ws_.reset();
        std::unique_ptr<WebSocketTransport> transport = wsFactory_();
        if (!transport) {
            nextWsReconnectMs_ = now + 1000;
            return;
        }
        transport->setHandlers(
            [this](const uint8_t *data, size_t len) { processPacket(data, len, true, 0, 0); },
            [this]() { handleWsOpen(); },
            [this]() { handleWsClose(); });
        ws_ = std::move(transport);
        nextWsReconnectMs_ = 0;
        if (!ws_->connect(relay_.url, relay_.token)) {
            emitLog(options_.log, "guest ws_connect_failed error=" + ws_->lastError());
            wsBackoffMs_ = std::min(5000, wsBackoffMs_ * 2);
            nextWsReconnectMs_ = nowMs() + uint64_t(wsBackoffMs_);
            ws_.reset();
        } else {
            wsBackoffMs_ = 500;
        }
    }
}

void GuestSession::step(uint64_t now, bool connecting) {
    if (!active_) return;
    serviceWs(now);
    if (!active_) return;

    uint8_t buffer[1500];
    for (int i = 0; i < 64; ++i) {
        uint32_t fromIp = 0;
        uint16_t fromPort = 0;
        const int got = socket_.recvFrom(buffer, sizeof(buffer), &fromIp, &fromPort);
        if (got <= 0) break;
        processPacket(buffer, size_t(got), false, fromIp, fromPort);
        if (!active_) return;
    }

    /* Paquetes recibidos arriba actualizan los sellos con nowMs() mas nuevo
     * que 'now'; recalcular evita underflow y timeouts/fallbacks inmediatos. */
    now = nowMs();

    if (now >= lastTickMs_ + 1000) {
        lastTickMs_ = now;
        if (path_.kind.empty()) {
            if (now > startedMs_ && now - startedMs_ < uint64_t(options_.connectTimeoutMs)) {
                if (directEnabled_ && !hostCandidates_.empty()) sendDirectPunch();
                if (relayIsWs_ && (!directEnabled_ || hostCandidates_.empty() ||
                                   (now > startedMs_ && now - startedMs_ >= kRelayGraceMs))) {
                    sendRelayPunch();
                }
            }
        } else if (path_.kind == "relay" && directEnabled_ && !directFailed_ &&
                   now > connectedAtMs_ && now - connectedAtMs_ < kUpgradeWindowMs) {
            sendDirectPunch();
        }
        if (!path_.kind.empty() && now > lastKeepaliveMs_ &&
            now - lastKeepaliveMs_ >= kKeepaliveMs) {
            lastKeepaliveMs_ = now;
            const std::vector<uint8_t> packet = makePacket(uint8_t(PacketType::Keepalive));
            if (!packet.empty()) sendViaPath(packet);
        }
        if (relayIsWs_ && now > lastRelayBindMs_ && now - lastRelayBindMs_ >= kRelayBindMs) {
            lastRelayBindMs_ = now;
            sendRelayBind();
        }
    }

    if (reliable_ && !path_.kind.empty()) {
        reliable_->update(now);
        drainReliable();
    }

    if (path_.kind == "direct" && !directFailed_ && relayIsWs_ &&
        lastDirectHostSeenMs_ != 0 &&
        now > lastDirectHostSeenMs_ &&
        now - lastDirectHostSeenMs_ > kDirectFallbackMs) {
        /* El directo dejo de recibir paquetes del host: caer a relay WS. */
        directFailed_ = true;
        path_.kind = "relay";
        path_.directIp = path_.directPort = 0;
        directIp_ = 0;
        directPort_ = 0;
        emitLog(options_.log, std::string("guest direct_fallback ws_open=") +
                                  ((ws_ && ws_->isOpen()) ? "1" : "0"));
        sendRelayBind();
        sendRelayPunch();
    }
    const uint64_t peerHeartbeatMs = options_.peerHeartbeatMs > 0
        ? uint64_t(options_.peerHeartbeatMs) : kPeerHeartbeatMs;
    if (!path_.kind.empty() && lastHostSeenMs_ != 0 &&
        now > lastHostSeenMs_ && now - lastHostSeenMs_ > kPeerTimeoutMs) {
        emitLog(options_.log, std::string("guest host_timeout path=") + path_.kind +
                                  " relay_ws=" + (relayIsWs_ ? "1" : "0") +
                                  " ws_open=" + ((ws_ && ws_->isOpen()) ? "1" : "0"));
        lastError_ = "host_timeout";
        close();
        return;
    }
    if (options_.asyncLobby) {
        if (peerRoomGone_.exchange(false)) {
            lastError_ = "room_closed";
            close();
            return;
        }
        std::lock_guard<retronet::SpinLock> lock(peerHeartbeatMutex_);
        if (!peerHeartbeatError_.empty()) {
            lastError_ = peerHeartbeatError_;
            peerHeartbeatError_.clear();
        }
    } else if (!connecting && peerRegistered_ && now - lastPeerHeartbeatMs_ >= peerHeartbeatMs) {
        lastPeerHeartbeatMs_ = now;
        const ApiResult result = client_->heartbeatPeer(join_.roomId, peerId_);
        if (!result.ok) {
            if (isRoomGone(result)) {
                lastError_ = "room_closed";
                close();
            } else {
                lastError_ = "peer_heartbeat: " + describeError(result);
            }
        }
    }
}

void GuestSession::startPeerHeartbeatThread() {
    stopPeerHeartbeatThread();
    if (!http_ || !peerRegistered_ || peerId_ == 0) return;
    peerHeartbeatEveryMs_ = uint64_t(options_.peerHeartbeatMs > 0
                                         ? options_.peerHeartbeatMs : kPeerHeartbeatMs);
    peerHeartbeatRoomId_ = join_.roomId;
    peerHeartbeatPeerId_ = peerId_;
    peerHeartbeatClient_.reset(new RendezvousClient(options_.rendezvousUrl, http_));
    peerRoomGone_.store(false);
    {
        std::lock_guard<retronet::SpinLock> lock(peerHeartbeatMutex_);
        peerHeartbeatError_.clear();
    }
    peerHeartbeatStop_.store(false);
    peerHeartbeatThread_ = std::thread([this]() { peerHeartbeatLoop(); });
}

void GuestSession::stopPeerHeartbeatThread() {
    peerHeartbeatStop_.store(true);
    if (peerHeartbeatThread_.joinable() &&
        peerHeartbeatThread_.get_id() != std::this_thread::get_id()) {
        peerHeartbeatThread_.join();
    }
    peerHeartbeatClient_.reset();
}

void GuestSession::peerHeartbeatLoop() {
    uint64_t next = nowMs() + peerHeartbeatEveryMs_;
    while (!peerHeartbeatStop_.load()) {
        for (int i = 0; i < 10 && !peerHeartbeatStop_.load(); ++i) sleepMs(50);
        if (peerHeartbeatStop_.load()) break;
        if (!peerHeartbeatClient_) break;
        const uint64_t now = nowMs();
        if (now < next) continue;
        next = now + peerHeartbeatEveryMs_;
        int64_t expiresAt = 0;
        const ApiResult result =
            peerHeartbeatClient_->heartbeatPeer(peerHeartbeatRoomId_, peerHeartbeatPeerId_, &expiresAt);
        if (!result.ok) {
            if (isRoomGone(result)) {
                peerRoomGone_.store(true);
                break;
            }
            std::lock_guard<retronet::SpinLock> lock(peerHeartbeatMutex_);
            peerHeartbeatError_ = "peer_heartbeat: " + describeError(result);
        }
    }
}

bool GuestSession::connect(const GuestOptions &options, HttpTransport *http, WebSocketFactory wsFactory,
                           std::string *error) {
    close();
    lastError_.clear();
    auto fail = [&](const std::string &message) {
        lastError_ = message;
        if (error) *error = message;
        close();
        return false;
    };

    if (options.rendezvousUrl.empty() || options.roomId.empty()) return fail("rendezvousUrl/roomId vacios");
    if (options.relayMode != "auto" && options.relayMode != "never") return fail("relayMode invalido");
    options_ = options;
    http_ = http;
    wsFactory_ = std::move(wsFactory);
    client_.reset(new RendezvousClient(options_.rendezvousUrl, http));
    inbox_.clear();
    reliable_.reset();
    path_ = GuestPath{};
    directIp_ = directPort_ = 0;
    connectedAtMs_ = 0;
    wsBackoffMs_ = 500;
    nextWsReconnectMs_ = 0;
    peerRegistered_ = false;
    lastHostSeenMs_ = 0;
    lastDirectHostSeenMs_ = 0;
    directFailed_ = false;

    ApiResult result = client_->getConfig(cfg_);
    if (!result.ok) {
        lastError_ = "config: " + describeError(result);
        if (error) *error = lastError_;
        return false;
    }
    if (options_.forceRelay && !isWebSocketRelayUrl(cfg_.relay)) {
        lastError_ = "forceRelay solicitado pero el lobby no ofrece relay WebSocket";
        if (error) *error = lastError_;
        return false;
    }

    const bool directEnabled = !options_.forceRelay;
    directEnabled_ = directEnabled;

    std::string stunHost = options_.stunHost.empty() ? cfg_.stunHost : options_.stunHost;
    uint16_t stunPort = options_.stunPort ? options_.stunPort : cfg_.stunPort;
    uint32_t stunIp = 0;
    const bool haveStun = resolveIpv4(stunHost, stunIp);

    if (!socket_.open(0)) {
        lastError_ = "no se pudo abrir socket UDP";
        if (error) *error = lastError_;
        return false;
    }
    localUdpPort_ = socket_.localPort();

    std::vector<Candidate> candidates;
    if (directEnabled) {
        if (haveStun) {
            StunMapped mapped;
            if (stunQuery(socket_, stunIp, stunPort, 1200, 1, mapped)) {
                candidates.push_back(Candidate{"stun", ipv4ToString(mapped.ip), mapped.port});
            }
            if (options_.lan) {
                const uint32_t localIp = localIpv4For(stunIp, stunPort);
                if (localIp != 0) candidates.push_back(Candidate{"lan", ipv4ToString(localIp), localUdpPort_});
            }
        }
    }
    candidates = dedupeCandidates(candidates);

    JoinRoomRequest request;
    request.peerId = options_.peerId ? options_.peerId : randomId32();
    request.name = options_.name;
    request.fingerprint = options_.fingerprint;
    request.password = options_.password;
    request.relay = options_.relayMode != "never" && cfg_.relay.present;
    request.spectator = options_.spectator;
    request.candidates = candidates;

    result = client_->joinRoom(options_.roomId, request, join_);
    if (!result.ok) {
        lastError_ = "join_room: " + describeError(result);
        if (error) *error = lastError_;
        socket_.close();
        return false;
    }
    peerRegistered_ = true;
    peerId_ = join_.peerId;
    hostId_ = join_.hostId;
    if (!sessionIdFromHex(join_.sessionId, sessionId_)) {
        lastError_ = "sessionId invalido en respuesta de union";
        if (error) *error = lastError_;
        close();
        return false;
    }
    hostCandidates_ = dedupeCandidates(join_.hostCandidates);
    relay_ = join_.relay;
    relayIsWs_ = options_.relayMode != "never" && isWebSocketRelay(relay_) && static_cast<bool>(wsFactory_);
    if (options_.forceRelay && !relayIsWs_) {
        lastError_ = "forceRelay solicitado pero la sala no ofrece relay WebSocket";
        if (error) *error = lastError_;
        close();
        return false;
    }

    reliable_.reset(new ReliableEndpoint(options_.reliable));
    reliable_->setSendCallback([this](const uint8_t *data, size_t len) {
        if (path_.kind.empty()) return;
        const std::vector<uint8_t> packet = makePacket(uint8_t(PacketType::Data), data, len);
        if (!packet.empty()) sendViaPath(packet);
    });

    startedMs_ = nowMs();
    lastTickMs_ = startedMs_;
    lastKeepaliveMs_ = startedMs_;
    lastRelayBindMs_ = startedMs_;
    lastPeerHeartbeatMs_ = startedMs_;
    nextWsReconnectMs_ = startedMs_ + 500;
    active_ = true;

    emitLog(options_.log, std::string("guest relay_ws=") + (relayIsWs_ ? "1" : "0") +
                              " url=" + relay_.url);
    if (relayIsWs_) {
        std::unique_ptr<WebSocketTransport> transport = wsFactory_();
        if (transport) {
            transport->setHandlers(
                [this](const uint8_t *data, size_t len) { processPacket(data, len, true, 0, 0); },
                [this]() { handleWsOpen(); },
                [this]() { handleWsClose(); });
            ws_ = std::move(transport);
            if (!ws_->connect(relay_.url, relay_.token)) {
                emitLog(options_.log, "guest ws_connect_failed error=" + ws_->lastError());
                wsBackoffMs_ = 1000;
                nextWsReconnectMs_ = nowMs() + uint64_t(wsBackoffMs_);
                ws_.reset();
            }
        }
    }

    sendRelayBind();
    if (directEnabled_ && !hostCandidates_.empty()) sendDirectPunch();
    else if (relayIsWs_) sendRelayPunch();

    const uint64_t deadline = startedMs_ + uint64_t(std::max(100, options_.connectTimeoutMs));
    while (active_ && path_.kind.empty() && nowMs() < deadline) {
        step(nowMs(), true);
        if (active_ && path_.kind.empty()) sleepMs(5);
    }
    if (!active_ || path_.kind.empty()) {
        lastError_ = active_ ? "PUNCH_TIMEOUT" : (lastError_.empty() ? "PUNCH_TIMEOUT" : lastError_);
        if (error) *error = lastError_;
        close();
        return false;
    }

    connectedAtMs_ = nowMs();
    lastKeepaliveMs_ = connectedAtMs_;
    lastPeerHeartbeatMs_ = connectedAtMs_;
    lastTickMs_ = connectedAtMs_;
    if (options_.asyncLobby) startPeerHeartbeatThread();
    return true;
}

void GuestSession::update() {
    if (!active_) return;
    step(nowMs(), false);
}

bool GuestSession::send(const uint8_t *data, size_t len) {
    if (!active_ || !reliable_) return false;
    return reliable_->sendMessage(data, len);
}

bool GuestSession::pollMessage(std::vector<uint8_t> &out) {
    if (inbox_.empty()) return false;
    out = std::move(inbox_.front());
    inbox_.pop_front();
    return true;
}

void GuestSession::close() {
    stopPeerHeartbeatThread();
    if (!active_ && !peerRegistered_ && !socket_.isOpen() && !ws_ && !reliable_) {
        active_ = false;
        return;
    }
    const bool wasActive = active_;
    active_ = false;
    if (wasActive && !path_.kind.empty()) {
        const std::vector<uint8_t> bye = makePacket(uint8_t(PacketType::Bye));
        if (!bye.empty()) sendViaPath(bye);
        if (ws_ && ws_->isOpen()) ws_->update();
    }
    if (peerRegistered_) {
        peerRegistered_ = false;
        if (client_ && !join_.roomId.empty()) client_->leaveRoom(join_.roomId, peerId_);
    }
    if (ws_) {
        ws_->close();
        ws_.reset();
    }
    socket_.close();
    reliable_.reset();
    inbox_.clear();
    path_ = GuestPath{};
    directIp_ = directPort_ = 0;
    relayIsWs_ = false;
    relay_ = RelayInfo{};
    localUdpPort_ = 0;
    lastHostSeenMs_ = 0;
    lastDirectHostSeenMs_ = 0;
    directFailed_ = false;
}

} /* namespace retronet */
} /* namespace retrou */
