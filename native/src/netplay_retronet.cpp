#include "netplay_retronet.hpp"

#include <algorithm>
#include <atomic>
#include <deque>
#include <mutex>
#include <thread>

#include "retronet/rn_net.hpp"
#include "retronet/rn_session.hpp"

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
    WebSocketFactory wsFactory_;

    std::thread thread_;
    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};

    mutable std::mutex mutex_;
    std::deque<std::vector<uint8_t>> inQueue_;
    std::deque<std::vector<uint8_t>> outQueue_;
    std::string roomCode_;
    std::string pathKind_ = "none";
    std::string error_;
    std::string status_;

    void setError(const std::string &error) {
        std::lock_guard<std::mutex> lock(mutex_);
        error_ = error;
    }

    void setStatus(const std::string &status) {
        std::lock_guard<std::mutex> lock(mutex_);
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
            std::lock_guard<std::mutex> lock(mutex_);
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
        opts.maxPlayers = 2;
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
                std::lock_guard<std::mutex> lock(mutex_);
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
                    std::lock_guard<std::mutex> lock(mutex_);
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
                            std::lock_guard<std::mutex> lock(mutex_);
                            if (outQueue_.empty()) break;
                            message = std::move(outQueue_.front());
                            outQueue_.pop_front();
                        }
                        if (!session.sendToPeer(peerId, message.data(), message.size())) {
                            std::lock_guard<std::mutex> lock(mutex_);
                            outQueue_.push_front(std::move(message));
                            break;
                        }
                    }
                }

                uint32_t fromPeer = 0;
                std::vector<uint8_t> incoming;
                bool hasIncoming = false;
                while (session.pollMessage(&fromPeer, incoming)) {
                    std::lock_guard<std::mutex> lock(mutex_);
                    inQueue_.push_back(std::move(incoming));
                    hasIncoming = true;
                }
                (void)hasIncoming;

                const bool sessionRunning = session.running();
                {
                    std::lock_guard<std::mutex> lock(mutex_);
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
                std::lock_guard<std::mutex> lock(mutex_);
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
            std::lock_guard<std::mutex> lock(mutex_);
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
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (outQueue_.empty() || session.path().kind.empty()) break;
                    message = std::move(outQueue_.front());
                    outQueue_.pop_front();
                }
                if (!session.send(message.data(), message.size())) {
                    std::lock_guard<std::mutex> lock(mutex_);
                    outQueue_.push_front(std::move(message));
                    break;
                }
            }

            std::vector<uint8_t> incoming;
            while (session.pollMessage(incoming)) {
                std::lock_guard<std::mutex> lock(mutex_);
                inQueue_.push_back(std::move(incoming));
            }

            {
                std::lock_guard<std::mutex> lock(mutex_);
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
            std::lock_guard<std::mutex> lock(mutex_);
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
        std::lock_guard<std::mutex> lock(mutex_);
        outQueue_.emplace_back(data, data + len);
        return true;
    }

    bool hasIncoming() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return !inQueue_.empty();
    }

    bool recv(std::vector<uint8_t> &out) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (inQueue_.empty()) return false;
        out = std::move(inQueue_.front());
        inQueue_.pop_front();
        return true;
    }

    std::string getString(const std::string &which) const {
        std::lock_guard<std::mutex> lock(mutex_);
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

} /* namespace netplay_retronet */
} /* namespace retrou */
