#include "netplay_retronet.hpp"

#include <algorithm>
#include <atomic>
#include <deque>
#include <map>
#include <mutex>
#include <thread>

#include "retronet/rn_net.hpp"
#include "retronet/rn_session.hpp"
#include "retronet/rn_spinlock.hpp"

#ifdef RETRONET_ENABLE_CURL
#include "retronet/rn_curl.hpp"
#endif

namespace retrou {
namespace netplay_retronet {

using namespace retrou::retronet;

namespace {

constexpr int kReliableWindow = 32;
constexpr size_t kReliableMaxMessage = 256 * 1024;

void sleepInterruptible(const std::atomic<bool> &stop, int totalMs) {
    const int step = 5;
    for (int waited = 0; waited < totalMs && !stop.load(); waited += step) {
        retronet::sleepMs(step);
    }
}

} /* namespace */

struct Bridge::Impl {
    Config config_;
    std::unique_ptr<HttpTransport> ownedHttp_;
    HttpTransport *http_ = nullptr;
    bool injectedDeps_ = false;
    WebSocketFactory wsFactory_;

    std::thread thread_;
    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};

    mutable retronet::SpinLock mutex_;
    std::deque<std::vector<uint8_t>> inQueue_;
    std::deque<std::vector<uint8_t>> outQueue_;
    std::string roomCode_;
    std::string pathKind_ = "none";
    std::string error_;
    std::string status_;

    void setError(const std::string &error) {
        std::lock_guard<retronet::SpinLock> lock(mutex_);
        error_ = error;
    }

    void setStatus(const std::string &status) {
        std::lock_guard<retronet::SpinLock> lock(mutex_);
        status_ = status;
    }

    void logLine(const std::string &message) const {
        if (config_.log && !message.empty()) config_.log(message.c_str());
    }

    bool start(const Config &config, const Deps *deps) {
        config_ = config;
        if (config_.lobbyUrl.empty()) return false;
        if (!config_.host && config_.roomCode.empty()) return false;
        if (config_.reliableMtu < 200) config_.reliableMtu = 200;
        if (config_.reliableMtu > static_cast<int>(retronet::kMaxPayloadSize)) {
            config_.reliableMtu = static_cast<int>(retronet::kMaxPayloadSize);
        }
        if (config_.connectTimeoutMs < 500) config_.connectTimeoutMs = 500;

        ownedHttp_.reset();
        http_ = nullptr;
        wsFactory_ = WebSocketFactory();
        injectedDeps_ = deps && deps->http;
        if (deps && deps->http) {
            http_ = deps->http;
            wsFactory_ = deps->wsFactory;
        } else {
#ifdef RETRONET_ENABLE_CURL
            ownedHttp_.reset(new retronet::CurlHttpTransport());
            http_ = ownedHttp_.get();
            wsFactory_ = []() { return retronet::createCurlWebSocketTransport(); };
#else
            return false;
#endif
        }

        logLine("bridge=20261230-timeout10s-ttl45");
#ifdef RETRONET_ENABLE_CURL
        retronet::setCurlWsLogger(config.log);
#endif
        stopRequested_ = false;
        running_ = true;
        connected_ = false;
        {
            std::lock_guard<retronet::SpinLock> lock(mutex_);
            inQueue_.clear();
            outQueue_.clear();
            roomCode_.clear();
            pathKind_ = "none";
            error_.clear();
            status_ = config_.host ? "Iniciando sala RetroNet..." : "Conectando a la sala...";
        }
        thread_ = std::thread([this]() {
            if (config_.host) hostLoop();
            else guestLoop();
            running_ = false;
            connected_ = false;
        });
        return true;
    }

    void stop() {
        stopRequested_ = true;
        if (thread_.joinable()) thread_.join();
        running_ = false;
        connected_ = false;
    }

    void hostLoop() {
        retronet::HostOptions opts;
        opts.rendezvousUrl = config_.lobbyUrl;
        opts.hostName = config_.username.empty() ? std::string("host") : config_.username;
        opts.name = config_.hostName.empty() ? ("Sala de " + opts.hostName) : config_.hostName;
        opts.game = config_.game;
        opts.system = config_.system;
        opts.fingerprint = config_.fingerprint;
        opts.password = config_.listed ? std::string() : config_.password;
        opts.listed = config_.listed;
        opts.code = config_.roomCode;
        opts.maxPlayers = config_.maxPlayers < 2 ? 2
                          : (config_.maxPlayers > 16 ? 16 : config_.maxPlayers);
        /* TTL corto (45 s, heartbeat cada ~15 s) para que una sala cuyo host
         * muere abruptamente desaparezca del listado en menos de un minuto
         * en lugar de quedar visible varios minutos. */
        opts.roomTtlSeconds = 45;
        /* El poll HTTP del host bloquea el hilo de red; los punches directos y
         * el relay WS no dependen de el, asi que se espacia para no introducir
         * tirones periodicos en la partida. */
        opts.pollIntervalMs = config_.pollIntervalMs > 0 ? config_.pollIntervalMs : 5000;
        opts.reliable.mtu = static_cast<size_t>(config_.reliableMtu);
        opts.reliable.window = kReliableWindow;
        opts.reliable.rtoMs = 200;
        opts.reliable.maxRtoMs = 1000;
        opts.reliable.maxMessageSize = kReliableMaxMessage;
        opts.relayMode = "auto";
        opts.lan = true;
        opts.log = config_.log;
        /* En produccion (curl real) el poll/heartbeat del lobby corre en un hilo
         * aparte para no bloquear el bucle de red durante la partida. */
        opts.asyncLobby = !injectedDeps_;

        logLine("host_start system=" + config_.system + " listed=" +
                (config_.listed ? "1" : "0") + " hash=" + config_.fingerprint +
                " lobby=" + config_.lobbyUrl);
        while (!stopRequested_.load()) {
            retronet::HostSession session;
            std::string error;
            if (!session.start(opts, http_, wsFactory_, &error)) {
                logLine("host_start_failed error=" + (error.empty() ? std::string("create_room") : error));
                setError(error.empty() ? std::string("No se pudo crear la sala en el lobby") : error);
                setStatus("Reintentando conexion con el lobby...");
                sleepInterruptible(stopRequested_, 1500);
                continue;
            }
            logLine("host_room_created code=" + session.room().roomId +
                    " hostId=" + std::to_string(session.room().hostId) +
                    " relay=" + (session.relay().present ? session.relay().url : std::string("none")) +
                    " token=" + (session.relay().token.empty() ? std::string("-") : std::string("set")) +
                    " ttl=" + std::to_string(int(session.room().ttlSeconds)));
            {
                std::lock_guard<retronet::SpinLock> lock(mutex_);
                roomCode_ = session.room().roomId;
                pathKind_ = "none";
                error_.clear();
                status_ = "Sala creada; esperando invitado";
            }

            uint32_t lastPeerId = 0;
            std::string lastPath = "none";
            while (!stopRequested_.load()) {
                session.update();

                uint32_t peerId = 0;
                std::string path;
                for (const retronet::HostPeerInfo &peer : session.peers()) {
                    if (peer.path != "none") {
                        peerId = peer.peerId;
                        path = peer.path;
                        break;
                    }
                }
                if (peerId != lastPeerId) {
                    if (peerId != 0) {
                        logLine("host_peer_connected peer=" + std::to_string(peerId) +
                                " path=" + path);
                    } else if (lastPeerId != 0) {
                        logLine("host_peer_lost peer=" + std::to_string(lastPeerId) +
                                " error=" + session.lastError());
                    }
                    lastPeerId = peerId;
                    lastPath = "none";
                    std::lock_guard<retronet::SpinLock> lock(mutex_);
                    outQueue_.clear();
                }
                if (peerId != 0 && path != lastPath) {
                    lastPath = path;
                    logLine("host_path peer=" + std::to_string(peerId) + " path=" + path);
                }

                if (peerId != 0) {
                    for (;;) {
                        std::vector<uint8_t> message;
                        {
                            std::lock_guard<retronet::SpinLock> lock(mutex_);
                            if (outQueue_.empty()) break;
                            message = std::move(outQueue_.front());
                            outQueue_.pop_front();
                        }
                        if (!session.sendToPeer(peerId, message.data(), message.size())) {
                            std::lock_guard<retronet::SpinLock> lock(mutex_);
                            outQueue_.push_front(std::move(message));
                            break;
                        }
                    }
                }

                uint32_t fromPeer = 0;
                std::vector<uint8_t> incoming;
                bool hasIncoming = false;
                while (session.pollMessage(&fromPeer, incoming)) {
                    std::lock_guard<retronet::SpinLock> lock(mutex_);
                    inQueue_.push_back(std::move(incoming));
                    hasIncoming = true;
                }
                (void)hasIncoming;

                const bool sessionRunning = session.running();
                {
                    std::lock_guard<retronet::SpinLock> lock(mutex_);
                    connected_ = peerId != 0 && sessionRunning;
                    pathKind_ = connected_.load() ? path : std::string("none");
                    if (sessionRunning) {
                        status_ = connected_.load() ? "Invitado conectado" : "Esperando invitado";
                    } else {
                        status_ = "Sala cerrada";
                        const std::string lastError = session.lastError();
                        error_ = lastError.empty() ? std::string("La sala se cerro") : lastError;
                    }
                }
                if (!sessionRunning) break;
                retronet::sleepMs(5);
            }

            logLine("host_session_ended error=" + session.lastError() +
                    " stop=" + (stopRequested_.load() ? "1" : "0"));
            session.close();
            {
                std::lock_guard<retronet::SpinLock> lock(mutex_);
                connected_ = false;
                pathKind_ = "none";
                roomCode_.clear();
            }
            if (stopRequested_.load()) break;
            sleepInterruptible(stopRequested_, 1000);
        }
    }

    void guestLoop() {
        retronet::GuestOptions opts;
        opts.rendezvousUrl = config_.lobbyUrl;
        opts.roomId = config_.roomCode;
        opts.name = config_.username.empty() ? std::string("invitado") : config_.username;
        opts.password = config_.password;
        opts.forceRelay = config_.forceRelay;
        opts.connectTimeoutMs = config_.connectTimeoutMs;
        /* El peer TTL del lobby es 60 s; 40 s mantiene la fila viva sin
         * bloquear el hilo de red cada 15 s. */
        opts.peerHeartbeatMs = 40000;
        opts.reliable.mtu = static_cast<size_t>(config_.reliableMtu);
        opts.reliable.window = kReliableWindow;
        opts.reliable.rtoMs = 200;
        opts.reliable.maxRtoMs = 1000;
        opts.reliable.maxMessageSize = kReliableMaxMessage;
        opts.relayMode = "auto";
        opts.lan = true;
        opts.log = config_.log;
        /* En produccion (curl real) el poll/heartbeat del lobby corre en un hilo
         * aparte para no bloquear el bucle de red durante la partida. */
        opts.asyncLobby = !injectedDeps_;

        retronet::GuestSession session;
        std::string error;
        if (stopRequested_.load()) return;
        logLine("guest_connect room=" + config_.roomCode +
                " force_relay=" + (config_.forceRelay ? "1" : "0") +
                " lobby=" + config_.lobbyUrl);
        if (!session.connect(opts, http_, wsFactory_, &error)) {
            logLine("guest_connect_failed error=" +
                    (error.empty() ? std::string("connect") : error));
            if (!stopRequested_.load()) {
                setError(error.empty() ? std::string("No se pudo conectar a la sala") : error);
                setStatus("Sin conexion");
            }
            return;
        }
        logLine("guest_connected path=" + session.path().kind +
                " host=" + session.joinInfo().hostName +
                " peerId=" + std::to_string(session.joinInfo().peerId) +
                " hostId=" + std::to_string(session.joinInfo().hostId));
        {
            std::lock_guard<retronet::SpinLock> lock(mutex_);
            connected_ = true;
            error_.clear();
            pathKind_ = session.path().kind;
            status_ = "Conectado";
        }

        std::string lastPath = session.path().kind;
        while (!stopRequested_.load()) {
            session.update();
            if (!session.running()) break;
            if (session.path().kind != lastPath) {
                lastPath = session.path().kind;
                logLine("guest_path path=" + lastPath);
            }

            for (;;) {
                std::vector<uint8_t> message;
                {
                    std::lock_guard<retronet::SpinLock> lock(mutex_);
                    if (outQueue_.empty() || session.path().kind.empty()) break;
                    message = std::move(outQueue_.front());
                    outQueue_.pop_front();
                }
                if (!session.send(message.data(), message.size())) {
                    std::lock_guard<retronet::SpinLock> lock(mutex_);
                    outQueue_.push_front(std::move(message));
                    break;
                }
            }

            std::vector<uint8_t> incoming;
            while (session.pollMessage(incoming)) {
                std::lock_guard<retronet::SpinLock> lock(mutex_);
                inQueue_.push_back(std::move(incoming));
            }

            {
                std::lock_guard<retronet::SpinLock> lock(mutex_);
                const bool live = session.running() && !session.path().kind.empty();
                connected_ = live;
                pathKind_ = live ? session.path().kind : std::string("none");
                if (!live) {
                    status_ = "Desconectado";
                    const std::string lastError = session.lastError();
                    if (!lastError.empty()) error_ = lastError;
                }
            }
            retronet::sleepMs(5);
        }

        if (!stopRequested_.load()) {
            const std::string lastError = session.lastError();
            logLine("guest_session_ended error=" +
                    (lastError.empty() ? std::string("sin_detalle") : lastError));
            std::lock_guard<retronet::SpinLock> lock(mutex_);
            connected_ = false;
            pathKind_ = "none";
            status_ = "Desconectado";
            if (!lastError.empty()) error_ = lastError;
            else if (error_.empty()) error_ = "Se perdio la conexion con el anfitrion";
        } else {
            logLine("guest_stopped");
        }
        session.close();
    }

    bool send(const uint8_t *data, size_t len) {
        if (!data || len == 0 || !connected_.load()) return false;
        std::lock_guard<retronet::SpinLock> lock(mutex_);
        outQueue_.emplace_back(data, data + len);
        return true;
    }

    bool hasIncoming() const {
        std::lock_guard<retronet::SpinLock> lock(mutex_);
        return !inQueue_.empty();
    }

    bool recv(std::vector<uint8_t> &out) {
        std::lock_guard<retronet::SpinLock> lock(mutex_);
        if (inQueue_.empty()) return false;
        out = std::move(inQueue_.front());
        inQueue_.pop_front();
        return true;
    }

    std::string getString(const std::string &which) const {
        std::lock_guard<retronet::SpinLock> lock(mutex_);
        if (which == "room") return roomCode_;
        if (which == "path") return pathKind_;
        if (which == "error") return error_;
        return status_;
    }
};

Bridge::Bridge() = default;

Bridge::~Bridge() {
    stop();
}

bool probeRoom(const std::string &lobbyUrl, const std::string &roomCode,
               std::string *error, retronet::RoomSummary *summary, const Deps *deps) {
    if (lobbyUrl.empty() || roomCode.empty()) {
        if (error) *error = "Falta el lobby o el codigo de sala";
        return false;
    }
    std::unique_ptr<HttpTransport> owned;
    HttpTransport *http = nullptr;
    if (deps && deps->http) {
        http = deps->http;
    } else {
#ifdef RETRONET_ENABLE_CURL
        owned.reset(new retronet::CurlHttpTransport());
        http = owned.get();
#else
        if (error) *error = "HTTP no disponible en este build";
        return false;
#endif
    }
    std::string code = roomCode;
    for (char &c : code) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    retronet::RendezvousClient client(lobbyUrl, http);
    retronet::RoomSummary info;
    const retronet::ApiResult result = client.getRoom(code, info);
    if (!result.ok) {
        if (error) {
            if (result.status == 404 || result.errorCode == "room_not_found") {
                *error = "Sala no encontrada en RetroNet";
            } else if (!result.errorMessage.empty()) {
                *error = result.errorMessage;
            } else if (!result.errorCode.empty()) {
                *error = result.errorCode;
            } else {
                *error = "No se pudo consultar el lobby RetroNet";
            }
        }
        return false;
    }
    if (summary) *summary = info;
    return true;
}

namespace {

std::string lowerAscii(std::string value) {
    for (char &c : value) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return value;
}

} /* namespace */

bool listRooms(const std::string &lobbyUrl, const std::string &system,
               const std::string &fingerprint,
               std::vector<retronet::RoomSummary> *out, std::string *error,
               const Deps *deps) {
    if (out) out->clear();
    if (lobbyUrl.empty() || system.empty()) {
        if (error) *error = "Falta el lobby o el sistema";
        return false;
    }
    std::unique_ptr<HttpTransport> owned;
    HttpTransport *http = nullptr;
    if (deps && deps->http) {
        http = deps->http;
    } else {
#ifdef RETRONET_ENABLE_CURL
        owned.reset(new retronet::CurlHttpTransport());
        http = owned.get();
#else
        if (error) *error = "HTTP no disponible en este build";
        return false;
#endif
    }
    const std::string wantedSystem = lowerAscii(system);
    retronet::RendezvousClient client(lobbyUrl, http);
    retronet::RoomFilter filter;
    filter.system = wantedSystem;
    filter.fingerprint = fingerprint;
    filter.limit = 50;
    std::vector<retronet::RoomSummary> rooms;
    const retronet::ApiResult result = client.listRooms(filter, rooms, nullptr);
    if (!result.ok) {
        if (error) {
            if (!result.errorMessage.empty()) *error = result.errorMessage;
            else if (!result.errorCode.empty()) *error = result.errorCode;
            else *error = "No se pudo consultar el lobby RetroNet";
        }
        return false;
    }
    if (out) {
        for (retronet::RoomSummary &room : rooms) {
            if (!room.listed) continue;
            if (lowerAscii(room.system) != wantedSystem) continue;
            if (!fingerprint.empty() && room.fingerprint != fingerprint) continue;
            if (room.passwordRequired) continue;
            if (room.maxPlayers > 0 && room.players >= room.maxPlayers) continue;
            out->push_back(std::move(room));
        }
    }
    return true;
}

bool Bridge::start(const Config &config, const Deps *deps) {
    if (impl_) impl_->stop();
    impl_.reset(new Impl());
    if (!impl_->start(config, deps)) {
        impl_.reset();
        return false;
    }
    return true;
}

void Bridge::stop() {
    if (impl_) {
        impl_->stop();
        impl_.reset();
    }
}

bool Bridge::running() const {
    return impl_ && impl_->running_.load();
}

bool Bridge::connected() const {
    return impl_ && impl_->connected_.load();
}

bool Bridge::send(const uint8_t *data, size_t len) {
    return impl_ && impl_->send(data, len);
}

bool Bridge::hasIncoming() const {
    return impl_ && impl_->hasIncoming();
}

bool Bridge::recv(std::vector<uint8_t> &out) {
    return impl_ && impl_->recv(out);
}

std::string Bridge::roomCode() const {
    return impl_ ? impl_->getString("room") : std::string();
}

std::string Bridge::pathKind() const {
    return impl_ ? impl_->getString("path") : std::string("none");
}

std::string Bridge::lastError() const {
    return impl_ ? impl_->getString("error") : std::string();
}

std::string Bridge::status() const {
    return impl_ ? impl_->getString("status") : std::string();
}

/* ===================== MultiBridge (FBNeo multi-peer) ===================== */

struct MultiBridge::Impl {
    struct OutMsg {
        uint8_t logical = 0; /* 0 = host (solo guest), 0xFF = broadcast, 1..5 guest */
        std::vector<uint8_t> payload;
    };
    struct InMsg {
        uint8_t logical = 0;
        std::vector<uint8_t> payload;
    };

    Config config_;
    std::unique_ptr<HttpTransport> ownedHttp_;
    HttpTransport *http_ = nullptr;
    bool injectedDeps_ = false;
    WebSocketFactory wsFactory_;

    std::thread thread_;
    std::thread monitorThread_;
    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> monitorStop_{false};
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};
    std::atomic<int> connectedGuests_{0};
    /* uint32 para evitar libatomic (el PPC de Wii U no tiene atomicos de 64 bits). */
    std::atomic<uint32_t> loopBeatMs_{0};
    std::atomic<int> loopStage_{0};
    std::atomic<uint32_t> loopIteration_{0};
    /* Traza del ultimo metodo llamado desde el hilo de juego. */
    mutable std::atomic<int> mainStage_{0};
    mutable std::atomic<uint32_t> mainBeatMs_{0};

    /* Spinlock (no std::mutex): en Cemu el mutex de sistema puede perder el
     * despertar con dos hilos de la app crujiendo la cola cada frame. Las
     * secciones criticas son solo contenedores en memoria. */
    mutable retronet::SpinLock mutex_;
    std::deque<OutMsg> outQueue_;
    std::deque<InMsg> inQueue_;
    std::deque<uint8_t> disconnectedQueue_;
    std::map<uint32_t, uint8_t> remoteToLogical_;
    bool logicalValid_[6] = {};
    uint32_t logicalRemote_[6] = {};
    std::string roomCode_;
    std::string pathKind_ = "none";
    std::string error_;
    std::string status_;

    void logLine(const std::string &message) const {
        if (config_.log && !message.empty()) config_.log(message.c_str());
    }

    void setErrorStatus(const std::string &error, const std::string &status) {
        std::lock_guard<retronet::SpinLock> lock(mutex_);
        error_ = error;
        status_ = status;
    }

    void clearLogicalMap() {
        remoteToLogical_.clear();
        for (int i = 0; i < 6; ++i) {
            logicalValid_[i] = false;
            logicalRemote_[i] = 0;
        }
    }

    bool start(const Config &config, const Deps *deps) {
        config_ = config;
        if (config_.lobbyUrl.empty()) return false;
        if (!config_.host && config_.roomCode.empty()) return false;
        if (config_.maxPlayers < 2) config_.maxPlayers = 2;
        if (config_.maxPlayers > 6) config_.maxPlayers = 6;
        if (config_.reliableMtu < 200) config_.reliableMtu = 200;
        if (config_.reliableMtu > static_cast<int>(retronet::kMaxPayloadSize)) {
            config_.reliableMtu = static_cast<int>(retronet::kMaxPayloadSize);
        }
        if (config_.connectTimeoutMs < 500) config_.connectTimeoutMs = 500;

        ownedHttp_.reset();
        http_ = nullptr;
        wsFactory_ = WebSocketFactory();
        injectedDeps_ = deps && deps->http;
        if (deps && deps->http) {
            http_ = deps->http;
            wsFactory_ = deps->wsFactory;
        } else {
#ifdef RETRONET_ENABLE_CURL
            ownedHttp_.reset(new retronet::CurlHttpTransport());
            http_ = ownedHttp_.get();
            wsFactory_ = []() { return retronet::createCurlWebSocketTransport(); };
#else
            return false;
#endif
        }

        logLine("multi_bridge=20261230-fbneo-spinlog");
#ifdef RETRONET_ENABLE_CURL
        retronet::setCurlWsLogger(config.log);
#endif
        stopRequested_ = false;
        monitorStop_ = false;
        loopBeatMs_ = 0;
        loopStage_ = 0;
        loopIteration_ = 0;
        mainStage_ = 0;
        mainBeatMs_ = 0;
        running_ = true;
        connected_ = false;
        connectedGuests_ = 0;
        {
            std::lock_guard<retronet::SpinLock> lock(mutex_);
            outQueue_.clear();
            inQueue_.clear();
            disconnectedQueue_.clear();
            clearLogicalMap();
            roomCode_.clear();
            pathKind_ = "none";
            error_.clear();
            status_ = config_.host ? "Iniciando sala RetroNet..." : "Conectando a la sala...";
        }
        thread_ = std::thread([this]() {
            if (config_.host) hostLoop();
            else guestLoop();
            running_ = false;
            connected_ = false;
            connectedGuests_ = 0;
        });
        monitorThread_ = std::thread([this]() { monitorLoop(); });
        return true;
    }

    void stop() {
        stopRequested_ = true;
        monitorStop_ = true;
        if (thread_.joinable()) thread_.join();
        if (monitorThread_.joinable()) monitorThread_.join();
        running_ = false;
        connected_ = false;
        connectedGuests_ = 0;
    }

    /* Vigila que el bucle de red siga iterando. Si se queda clavado (p. ej.
     * dentro de una llamada bloqueante) deja en el log la etapa exacta. */
    void monitorLoop() {
        uint32_t lastIter = 0;
        uint32_t lastLog = 0;
        bool haveIter = false;
        bool haveLog = false;
        while (!monitorStop_.load() && !stopRequested_.load() && running_.load()) {
            for (int i = 0; i < 10 && !monitorStop_.load() && !stopRequested_.load() &&
                            running_.load(); ++i) {
                retronet::sleepMs(100);
            }
            if (monitorStop_.load() || stopRequested_.load() || !running_.load()) break;
            const uint32_t iter = loopIteration_.load();
            const uint32_t beat = loopBeatMs_.load();
            if (beat == 0) continue;
            const uint32_t now = static_cast<uint32_t>(nowMs());
            const bool progressed = !haveIter || iter != lastIter;
            haveIter = true;
            lastIter = iter;
            if (progressed) continue;
            const uint32_t age = now - beat;
            if (age > 2500 && (!haveLog || now - lastLog > 3000)) {
                haveLog = true;
                lastLog = now;
                const int mainStage = mainStage_.load();
                const uint32_t mainBeat = mainBeatMs_.load();
                const uint32_t mainAge = mainBeat == 0 ? 0u : (now - mainBeat);
                logLine(std::string("multi_loop_stalled role=") + (config_.host ? "host" : "guest") +
                        " stage=" + std::to_string(loopStage_.load()) +
                        " age_ms=" + std::to_string(age) +
                        " iter=" + std::to_string(iter) +
                        " main_stage=" + std::to_string(mainStage) +
                        " main_age_ms=" + std::to_string(mainAge));
            }
        }
    }

    void fillHostOptions(retronet::HostOptions &opts) {
        opts.rendezvousUrl = config_.lobbyUrl;
        opts.hostName = config_.username.empty() ? std::string("host") : config_.username;
        opts.name = config_.hostName.empty() ? ("Sala de " + opts.hostName) : config_.hostName;
        opts.game = config_.game;
        opts.system = config_.system;
        opts.fingerprint = config_.fingerprint;
        opts.password = config_.listed ? std::string() : config_.password;
        opts.listed = config_.listed;
        opts.code = config_.roomCode;
        opts.maxPlayers = config_.maxPlayers;
        opts.roomTtlSeconds = 45;
        opts.pollIntervalMs = config_.pollIntervalMs > 0 ? config_.pollIntervalMs : 5000;
        opts.reliable.mtu = static_cast<size_t>(config_.reliableMtu);
        opts.reliable.window = kReliableWindow;
        opts.reliable.rtoMs = 200;
        opts.reliable.maxRtoMs = 1000;
        opts.reliable.maxMessageSize = kReliableMaxMessage;
        opts.relayMode = "auto";
        opts.lan = true;
        opts.log = config_.log;
        /* En produccion (curl real) el poll/heartbeat del lobby corre en un hilo
         * aparte para no bloquear el bucle de red durante la partida. */
        opts.asyncLobby = !injectedDeps_;
    }

    void hostLoop() {
        retronet::HostOptions opts;
        fillHostOptions(opts);
        logLine("multi_host_start system=" + config_.system +
                " listed=" + (config_.listed ? "1" : "0") +
                " max=" + std::to_string(config_.maxPlayers));
        while (!stopRequested_.load()) {
            retronet::HostSession session;
            std::string error;
            if (!session.start(opts, http_, wsFactory_, &error)) {
                logLine("multi_host_start_failed error=" +
                        (error.empty() ? std::string("create_room") : error));
                setErrorStatus(error.empty() ? std::string("No se pudo crear la sala en el lobby") : error,
                               "Reintentando conexion con el lobby...");
                sleepInterruptible(stopRequested_, 1500);
                continue;
            }
            logLine("multi_host_room code=" + session.room().roomId +
                    " hostId=" + std::to_string(session.room().hostId) +
                    " max=" + std::to_string(config_.maxPlayers));
            {
                std::lock_guard<retronet::SpinLock> lock(mutex_);
                roomCode_ = session.room().roomId;
                pathKind_ = "none";
                error_.clear();
                status_ = "Sala creada; esperando invitados";
                clearLogicalMap();
                outQueue_.clear();
            }
            uint8_t lastPathByLogical[6] = {};
            while (!stopRequested_.load()) {
                loopBeatMs_.store(static_cast<uint32_t>(nowMs()));
                ++loopIteration_;
                loopStage_ = 1;
                session.update();

                loopStage_ = 21; /* session.peers() */
                std::vector<retronet::HostPeerInfo> peers = session.peers();
                std::vector<std::string> pendingLogs;
                std::deque<OutMsg> batch;
                bool batchValid[6] = {};
                uint32_t batchRemote[6] = {};
                loopStage_ = 22; /* esperando mutex_ */
                {
                    std::lock_guard<retronet::SpinLock> lock(mutex_);
                    loopStage_ = 3;
                    for (int logical = 1; logical <= 5; ++logical) {
                        if (!logicalValid_[logical]) continue;
                        bool alive = false;
                        for (const auto &peer : peers) {
                            if (peer.peerId == logicalRemote_[logical] && peer.path != "none") {
                                alive = true;
                                break;
                            }
                        }
                        if (!alive) {
                            pendingLogs.push_back("multi_host_peer_lost logical=" +
                                                  std::to_string(logical) +
                                                  " remote=" + std::to_string(logicalRemote_[logical]));
                            remoteToLogical_.erase(logicalRemote_[logical]);
                            logicalValid_[logical] = false;
                            logicalRemote_[logical] = 0;
                            lastPathByLogical[logical] = 0;
                            /* Avisar a FBNeo y descartar mensajes pendientes del peer
                             * para que no se entreguen a un guest futuro que reutilice
                             * el mismo id logico. */
                            for (auto it = outQueue_.begin(); it != outQueue_.end();) {
                                if (it->logical == logical) it = outQueue_.erase(it);
                                else ++it;
                            }
                            disconnectedQueue_.push_back(static_cast<uint8_t>(logical));
                        }
                    }
                    for (const auto &peer : peers) {
                        if (peer.path == "none") continue;
                        if (remoteToLogical_.count(peer.peerId)) continue;
                        uint8_t freeId = 0;
                        for (int logical = 1; logical <= 5; ++logical) {
                            if (!logicalValid_[logical]) {
                                freeId = static_cast<uint8_t>(logical);
                                break;
                            }
                        }
                        if (freeId == 0) continue;
                        logicalValid_[freeId] = true;
                        logicalRemote_[freeId] = peer.peerId;
                        remoteToLogical_[peer.peerId] = freeId;
                        pendingLogs.push_back("multi_host_peer_connected logical=" +
                                              std::to_string(freeId) +
                                              " remote=" + std::to_string(peer.peerId) +
                                              " path=" + peer.path);
                    }
                    /* Registrar cambios direct<->relay por logical. */
                    for (int logical = 1; logical <= 5; ++logical) {
                        if (!logicalValid_[logical]) continue;
                        std::string current = "none";
                        for (const auto &peer : peers) {
                            if (peer.peerId == logicalRemote_[logical] && peer.path != "none") {
                                current = peer.path;
                                break;
                            }
                        }
                        const uint8_t tag = current == "direct" ? 1
                                            : (current == "relay" ? 2 : 3);
                        if (tag != lastPathByLogical[logical]) {
                            lastPathByLogical[logical] = tag;
                            pendingLogs.push_back("multi_host_path logical=" +
                                                  std::to_string(logical) + " path=" + current);
                        }
                    }
                    /* Sacar la cola de envio bajo lock; se envia fuera para que
                     * el lock solo proteja contenedores en memoria. */
                    batch.swap(outQueue_);
                    for (int l = 1; l <= 5; ++l) {
                        batchValid[l] = logicalValid_[l];
                        batchRemote[l] = logicalRemote_[l];
                    }
                    int count = 0;
                    std::string path = "none";
                    for (int logical = 1; logical <= 5; ++logical) {
                        if (!logicalValid_[logical]) continue;
                        ++count;
                        if (path == "none") {
                            for (const auto &peer : peers) {
                                if (peer.peerId == logicalRemote_[logical]) path = peer.path;
                            }
                        }
                    }
                    connectedGuests_ = count;
                    connected_ = session.running() && count > 0;
                    pathKind_ = connected_.load() ? path : std::string("none");
                    if (session.running()) {
                        status_ = count > 0
                            ? ("Invitados conectados: " + std::to_string(count))
                            : std::string("Sala creada; esperando invitados");
                    } else {
                        status_ = "Sala cerrada";
                        const std::string lastError = session.lastError();
                        error_ = lastError.empty() ? std::string("La sala se cerro") : lastError;
                    }
                    loopStage_ = 4;
                }
                /* Enviar el lote fuera del lock; si la capa fiable esta llena,
                 * devolver el resto al frente de outQueue_ para reintentar. */
                loopStage_ = 41;
                size_t sentCount = 0;
                for (; sentCount < batch.size(); ++sentCount) {
                    OutMsg &msg = batch[sentCount];
                    if (msg.logical == 0xFF) {
                        session.broadcast(msg.payload.data(), msg.payload.size());
                        continue;
                    }
                    if (msg.logical < 1 || msg.logical > 5 || !batchValid[msg.logical]) {
                        continue; /* peer perdido mientras se enviaba el lote */
                    }
                    if (session.peerPath(batchRemote[msg.logical]) == "none") continue;
                    const bool ok = session.sendToPeer(batchRemote[msg.logical],
                                                       msg.payload.data(), msg.payload.size());
                    if (!ok) break;
                }
                if (sentCount < batch.size()) {
                    std::lock_guard<retronet::SpinLock> lock(mutex_);
                    for (size_t i = batch.size(); i > sentCount; --i) {
                        outQueue_.push_front(std::move(batch[i - 1]));
                    }
                }
                loopStage_ = 42;
                /* Log fuera del mutex: la E/S de disco no debe bloquear al hilo
                 * de juego cuando consulta colas/estado. */
                for (const std::string &line : pendingLogs) logLine(line);

                loopStage_ = 5;
                for (;;) {
                    uint32_t fromRemote = 0;
                    std::vector<uint8_t> payload;
                    if (!session.pollMessage(&fromRemote, payload)) break;
                    std::lock_guard<retronet::SpinLock> lock(mutex_);
                    uint8_t logical = 0;
                    auto it = remoteToLogical_.find(fromRemote);
                    if (it != remoteToLogical_.end()) {
                        logical = it->second;
                    } else {
                        for (int candidate = 1; candidate <= 5; ++candidate) {
                            if (!logicalValid_[candidate]) {
                                logical = static_cast<uint8_t>(candidate);
                                logicalValid_[candidate] = true;
                                logicalRemote_[candidate] = fromRemote;
                                remoteToLogical_[fromRemote] = logical;
                                break;
                            }
                        }
                    }
                    if (logical != 0) inQueue_.push_back({logical, std::move(payload)});
                }

                if (!session.running()) break;
                loopStage_ = 6;
                retronet::sleepMs(5);
            }
            logLine("multi_host_session_ended error=" + session.lastError() +
                    " stop=" + (stopRequested_.load() ? "1" : "0"));
            session.close();
            {
                std::lock_guard<retronet::SpinLock> lock(mutex_);
                connected_ = false;
                connectedGuests_ = 0;
                pathKind_ = "none";
                roomCode_.clear();
                clearLogicalMap();
                outQueue_.clear();
            }
            if (stopRequested_.load()) break;
            sleepInterruptible(stopRequested_, 1000);
        }
    }

    void guestLoop() {
        retronet::GuestOptions opts;
        opts.rendezvousUrl = config_.lobbyUrl;
        opts.roomId = config_.roomCode;
        opts.name = config_.username.empty() ? std::string("invitado") : config_.username;
        opts.password = config_.password;
        opts.forceRelay = config_.forceRelay;
        opts.connectTimeoutMs = config_.connectTimeoutMs;
        opts.peerHeartbeatMs = 40000;
        opts.reliable.mtu = static_cast<size_t>(config_.reliableMtu);
        opts.reliable.window = kReliableWindow;
        opts.reliable.rtoMs = 200;
        opts.reliable.maxRtoMs = 1000;
        opts.reliable.maxMessageSize = kReliableMaxMessage;
        opts.relayMode = "auto";
        opts.lan = true;
        opts.log = config_.log;
        /* En produccion (curl real) el poll/heartbeat del lobby corre en un hilo
         * aparte para no bloquear el bucle de red durante la partida. */
        opts.asyncLobby = !injectedDeps_;

        retronet::GuestSession session;
        std::string error;
        if (stopRequested_.load()) return;
        logLine("multi_guest_connect room=" + config_.roomCode);
        if (!session.connect(opts, http_, wsFactory_, &error)) {
            logLine("multi_guest_connect_failed error=" +
                    (error.empty() ? std::string("connect") : error));
            if (!stopRequested_.load()) {
                setErrorStatus(error.empty() ? std::string("No se pudo conectar a la sala") : error,
                               "Sin conexion");
            }
            return;
        }
        logLine("multi_guest_connected path=" + session.path().kind +
                " peerId=" + std::to_string(session.joinInfo().peerId) +
                " hostId=" + std::to_string(session.joinInfo().hostId));
        {
            std::lock_guard<retronet::SpinLock> lock(mutex_);
            connected_ = true;
            error_.clear();
            pathKind_ = session.path().kind;
            status_ = "Conectado";
        }
        std::string lastPath = session.path().kind;
        while (!stopRequested_.load()) {
            loopBeatMs_.store(static_cast<uint32_t>(nowMs()));
            ++loopIteration_;
            loopStage_ = 1;
            session.update();
            if (!session.running()) break;
            if (session.path().kind != lastPath) {
                lastPath = session.path().kind;
                logLine("multi_guest_path path=" + lastPath);
            }
            loopStage_ = 2;
            {
                std::lock_guard<retronet::SpinLock> lock(mutex_);
                while (!outQueue_.empty()) {
                    OutMsg &msg = outQueue_.front();
                    if (!session.send(msg.payload.data(), msg.payload.size())) break;
                    outQueue_.pop_front();
                }
                const bool live = session.running() && !session.path().kind.empty();
                connected_ = live;
                pathKind_ = live ? session.path().kind : std::string("none");
                if (live) status_ = "Conectado";
            }
            loopStage_ = 3;
            std::vector<uint8_t> incoming;
            while (session.pollMessage(incoming)) {
                std::lock_guard<retronet::SpinLock> lock(mutex_);
                inQueue_.push_back({0, std::move(incoming)});
            }
            loopStage_ = 4;
            retronet::sleepMs(5);
        }
        if (!stopRequested_.load()) {
            const std::string lastError = session.lastError();
            logLine("multi_guest_session_ended error=" +
                    (lastError.empty() ? std::string("sin_detalle") : lastError));
            std::lock_guard<retronet::SpinLock> lock(mutex_);
            connected_ = false;
            pathKind_ = "none";
            status_ = "Desconectado";
            if (!lastError.empty()) error_ = lastError;
            else if (error_.empty()) error_ = "Se perdio la conexion con el anfitrion";
        }
        session.close();
    }

    void noteMain(int stage) const {
        mainStage_.store(stage, std::memory_order_relaxed);
        mainBeatMs_.store(static_cast<uint32_t>(static_cast<uint64_t>(nowMs())),
                          std::memory_order_relaxed);
    }

    bool queueSend(uint8_t logical, const uint8_t *data, size_t len) {
        if (!data || len == 0) return false;
        noteMain(110); /* main: antes de lock en queueSend (110/111/112) */
        std::lock_guard<retronet::SpinLock> lock(mutex_);
        noteMain(111);
        if (config_.host) {
            if (logical != 0xFF && (logical < 1 || logical > 5)) return false;
            if (logical != 0xFF && !logicalValid_[logical]) return false;
        } else {
            if (logical != 0 && logical != 0xFF) return false;
        }
        if (outQueue_.size() >= 512) return false;
        outQueue_.push_back({logical, std::vector<uint8_t>(data, data + len)});
        noteMain(112);
        return true;
    }

    bool popIncoming(uint8_t *logical, std::vector<uint8_t> &out) {
        noteMain(120); /* main: popIncoming (120/121/122) */
        std::lock_guard<retronet::SpinLock> lock(mutex_);
        noteMain(121);
        if (inQueue_.empty()) return false;
        if (logical) *logical = inQueue_.front().logical;
        out = std::move(inQueue_.front().payload);
        inQueue_.pop_front();
        noteMain(122);
        return true;
    }

    bool popDisconnectedLogical(uint8_t *logical) {
        noteMain(130); /* main: popDisconnected (130/131) */
        std::lock_guard<retronet::SpinLock> lock(mutex_);
        noteMain(131);
        if (disconnectedQueue_.empty()) return false;
        if (logical) *logical = disconnectedQueue_.front();
        disconnectedQueue_.pop_front();
        return true;
    }

    std::string getString(const std::string &which) const {
        noteMain(140); /* main: getString (140/141/142) */
        std::lock_guard<retronet::SpinLock> lock(mutex_);
        noteMain(141);
        std::string result;
        if (which == "room") result = roomCode_;
        else if (which == "path") result = pathKind_;
        else if (which == "error") result = error_;
        else result = status_;
        noteMain(142);
        return result;
    }
};

MultiBridge::MultiBridge() = default;
MultiBridge::~MultiBridge() { stop(); }

bool MultiBridge::start(const Config &config, const Deps *deps) {
    if (impl_) impl_->stop();
    impl_.reset(new Impl());
    if (!impl_->start(config, deps)) {
        impl_.reset();
        return false;
    }
    return true;
}

void MultiBridge::stop() {
    if (impl_) {
        impl_->stop();
        impl_.reset();
    }
}

bool MultiBridge::running() const {
    return impl_ && impl_->running_.load();
}

bool MultiBridge::connected() const {
    return impl_ && impl_->connected_.load();
}

int MultiBridge::connectedGuests() const {
    return impl_ ? impl_->connectedGuests_.load() : 0;
}

bool MultiBridge::sendTo(uint8_t logicalPeer, const uint8_t *data, size_t len) {
    return impl_ && impl_->queueSend(logicalPeer, data, len);
}

bool MultiBridge::broadcast(const uint8_t *data, size_t len) {
    return impl_ && impl_->queueSend(0xFF, data, len);
}

bool MultiBridge::popMessage(uint8_t *logicalPeer, std::vector<uint8_t> &out) {
    return impl_ && impl_->popIncoming(logicalPeer, out);
}

bool MultiBridge::popDisconnected(uint8_t *logicalPeer) {
    return impl_ && impl_->popDisconnectedLogical(logicalPeer);
}

std::string MultiBridge::roomCode() const {
    return impl_ ? impl_->getString("room") : std::string();
}

std::string MultiBridge::pathKind() const {
    return impl_ ? impl_->getString("path") : std::string("none");
}

std::string MultiBridge::lastError() const {
    return impl_ ? impl_->getString("error") : std::string();
}

std::string MultiBridge::status() const {
    return impl_ ? impl_->getString("status") : std::string();
}

} /* namespace netplay_retronet */
} /* namespace retrou */
