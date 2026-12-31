/*
 * rn_session.hpp - Sesiones RetroNet en C++ (anfitrion e invitado).
 *
 * Portacion del cliente JS (host.js/guest.js) para RetroU:
 *   - STUN con el mismo socket UDP que luego perfora NAT.
 *   - Descubrimiento y union por HTTP/JSON (RendezvousClient).
 *   - Hole punching directo (PUNCH/PUNCH_ACK) con gracia de 2,5 s.
 *   - Relay WebSocket de respaldo (wss://.../v1/relay?token=...) con
 *     reconexion y re-perforacion al reconectar.
 *   - Capa fiable ordenada (ReliableEndpoint) sobre paquetes RN DATA por peer.
 *
 * Las llamadas a update()/connect() pueden hacer HTTP bloqueante (curl), por lo
 * que deben ejecutarse desde un hilo de red, no desde el hilo de render.
 * No se enlaza aun en las apps RetroU: modulo aislado con pruebas host.
 */

#ifndef RETROU_RETRONET_SESSION_HPP
#define RETROU_RETRONET_SESSION_HPP

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "rn_net.hpp"
#include "rn_protocol.hpp"
#include "rn_reliable.hpp"
#include "rn_rendezvous.hpp"
#include "rn_spinlock.hpp"
#include "rn_stun.hpp"
#include "rn_ws.hpp"

namespace retrou {
namespace retronet {

struct SessionOptions {
    std::string rendezvousUrl;
    std::string stunHost; /* vacio = usar el del lobby */
    uint16_t stunPort = 0;
    std::string relayMode = "auto"; /* auto | never */
    bool lan = true;
    int connectTimeoutMs = 20000;
    int pollIntervalMs = 0; /* 0 = usar pollIntervalMs del lobby */
    int peerHeartbeatMs = 0; /* guest: 0 = 15000; max util < peerTtlSeconds del lobby */
    void (*log)(const char *message) = nullptr; /* diagnostico opcional */
    /* true: host hace poll/heartbeat al lobby y guest hace heartbeat de peer en
     * un hilo propio, para que una peticion HTTPS lenta/colgada no bloquee el
     * bucle de red (keepalives, relay, reenvios) durante la partida. */
    bool asyncLobby = false;
    ReliableConfig reliable;
};

struct HostOptions : SessionOptions {
    std::string name;
    std::string game;
    std::string system;
    std::string hostName = "RetroU";
    std::string fingerprint;
    std::string password;
    bool listed = true; /* false = sala personalizada (no aparece en listados) */
    std::string code;
    int maxPlayers = 4;
    double roomTtlSeconds = 0; /* 0 = usar roomTtlSeconds del lobby */
    std::vector<std::string> tags;
};

struct HostPeerInfo {
    uint32_t peerId = 0;
    std::string name;
    std::string path; /* "none" | "direct" | "relay" */
};

class HostSession {
public:
    HostSession();
    ~HostSession();
    HostSession(const HostSession &) = delete;
    HostSession &operator=(const HostSession &) = delete;

    bool start(const HostOptions &options, HttpTransport *http, WebSocketFactory wsFactory,
               std::string *error = nullptr);
    void update();
    bool sendToPeer(uint32_t peerId, const uint8_t *data, size_t len);
    void broadcast(const uint8_t *data, size_t len);
    bool pollMessage(uint32_t *fromPeerId, std::vector<uint8_t> &out);
    std::vector<HostPeerInfo> peers() const;
    std::string peerPath(uint32_t peerId) const;

    const CreateRoomResponse &room() const { return room_; }
    const RelayInfo &relay() const { return relay_; }
    const ServiceConfig &config() const { return cfg_; }
    uint16_t localPort() const { return localPort_; }
    bool publicEndpoint(StunMapped *out = nullptr) const;
    bool running() const { return active_; }
    const std::string &lastError() const { return lastError_; }
    void close();

private:
    struct Peer {
        explicit Peer(const ReliableConfig &cfg) : reliable(cfg) {}
        uint32_t peerId = 0;
        std::string name;
        std::string fingerprint;
        std::vector<Candidate> candidates;
        bool relayAllowed = false;
        bool spectator = false;
        bool provisional = true;
        bool unreachableLogged = false;
        bool directFailed = false; /* el directo dejo de responder; usar relay */
        std::string pathKind; /* "" | direct | relay */
        uint32_t directIp = 0;
        uint16_t directPort = 0;
        uint64_t createdAtMs = 0;
        uint64_t lastSeenMs = 0;
        uint64_t lastDirectSeenMs = 0;
        uint64_t connectedAtMs = 0;
        ReliableEndpoint reliable;
    };

    Peer *ensurePeer(uint32_t peerId, bool viaRelay);
    void mergePeerInfo(const HostPeer &info);
    void processPacket(const uint8_t *data, size_t len, bool viaRelay, uint32_t fromIp, uint16_t fromPort);
    void setPeerPath(Peer &peer, const std::string &kind, uint32_t ip, uint16_t port);
    void sendDirectPunches(const Peer &peer);
    void sendRelayPunch(const Peer &peer);
    void sendRelayBind();
    bool sendViaRelay(const std::vector<uint8_t> &packet);
    bool sendToPeerPath(const Peer &peer, const std::vector<uint8_t> &packet);
    std::vector<uint8_t> makePacket(uint8_t type, uint32_t targetId, const uint8_t *payload = nullptr,
                                    size_t payloadLen = 0) const;
    void handleWsOpen();
    void handleWsClose();
    void serviceWs();
    void tick(uint64_t now);
    void pollPeers(uint64_t now);
    void heartbeatRoom(uint64_t now);
    void startLobbyThread();
    void stopLobbyThread();
    void lobbyLoop();
    void drainLobbyResults();

    HostOptions options_;
    ServiceConfig cfg_;
    HttpTransport *http_ = nullptr;
    std::unique_ptr<RendezvousClient> client_;
    WebSocketFactory wsFactory_;
    UdpSocket socket_;
    uint16_t localPort_ = 0;
    StunMapped publicEndpoint_{};
    bool hasPublicEndpoint_ = false;
    uint8_t sessionId_[kSessionIdSize] = {};
    uint32_t hostId_ = 0;
    CreateRoomResponse room_;
    RelayInfo relay_;
    bool relayIsWs_ = false;
    std::unique_ptr<WebSocketTransport> ws_;
    int wsBackoffMs_ = 500;
    uint64_t nextWsReconnectMs_ = 0;
    std::map<uint32_t, std::unique_ptr<Peer>> peers_;
    std::deque<std::pair<uint32_t, std::vector<uint8_t>>> inbox_;
    bool active_ = false;
    std::string lastError_;
    int lastSeq_ = 0;
    int pollIntervalMs_ = 2000;
    uint64_t startedMs_ = 0;
    uint64_t lastTickMs_ = 0;
    uint64_t lastKeepaliveMs_ = 0;
    uint64_t nextPollMs_ = 0;
    uint64_t nextHeartbeatMs_ = 0;
    uint64_t heartbeatEveryMs_ = 15000;
    uint64_t lastWsBindMs_ = 0;
    int tickCount_ = 0;

    /* Hilo auxiliar de lobby (solo con options_.asyncLobby). */
    std::thread lobbyThread_;
    std::atomic<bool> lobbyStop_{false};
    std::atomic<bool> lobbyRoomGone_{false};
    mutable retronet::SpinLock lobbyMutex_;
    std::deque<PollPeersResponse> lobbyPollQueue_;
    std::deque<uint32_t> lobbyLeaveQueue_;
    std::string lobbyError_;
    uint64_t lobbyPollEveryMs_ = 5000;
    uint64_t lobbyHeartbeatEveryMs_ = 15000;
    std::string lobbyRoomId_;
    std::string lobbyHostToken_;
    std::unique_ptr<RendezvousClient> lobbyClient_;
    int lobbySeq_ = 0;
    std::vector<std::pair<uint32_t, uint64_t>> lobbyLeftPeers_; /* ids expulsados/limpiados recientemente */
};

struct GuestOptions : SessionOptions {
    std::string roomId;
    std::string name = "invitado";
    std::string fingerprint;
    std::string password;
    bool forceRelay = false;
    bool spectator = false;
    uint32_t peerId = 0; /* 0 = generar */
};

struct GuestPath {
    std::string kind; /* "" | direct | relay */
    uint32_t directIp = 0;
    uint16_t directPort = 0;
};

class GuestSession {
public:
    GuestSession();
    ~GuestSession();
    GuestSession(const GuestSession &) = delete;
    GuestSession &operator=(const GuestSession &) = delete;

    /* Bloqueante: completa union + perforacion hasta conectar o agotar timeout. */
    bool connect(const GuestOptions &options, HttpTransport *http, WebSocketFactory wsFactory,
                 std::string *error = nullptr);
    void update();
    bool send(const uint8_t *data, size_t len);
    bool pollMessage(std::vector<uint8_t> &out);
    const GuestPath &path() const { return path_; }
    const JoinRoomResponse &joinInfo() const { return join_; }
    const RelayInfo &relay() const { return relay_; }
    uint16_t localPort() const { return localUdpPort_; }
    bool running() const { return active_; }
    const std::string &lastError() const { return lastError_; }
    void close();

private:
    void processPacket(const uint8_t *data, size_t len, bool viaRelay, uint32_t fromIp, uint16_t fromPort);
    void setPath(const std::string &kind, uint32_t ip, uint16_t port);
    void sendDirectPunch();
    void sendRelayPunch();
    void sendRelayBind();
    bool sendViaRelay(const std::vector<uint8_t> &packet);
    bool sendViaPath(const std::vector<uint8_t> &packet);
    std::vector<uint8_t> makePacket(uint8_t type, const uint8_t *payload = nullptr,
                                    size_t payloadLen = 0) const;
    void handleWsOpen();
    void handleWsClose();
    void serviceWs(uint64_t now);
    void step(uint64_t now, bool connecting);
    void drainReliable();
    void startPeerHeartbeatThread();
    void stopPeerHeartbeatThread();
    void peerHeartbeatLoop();

    GuestOptions options_;
    ServiceConfig cfg_;
    HttpTransport *http_ = nullptr;
    std::unique_ptr<RendezvousClient> client_;
    WebSocketFactory wsFactory_;
    UdpSocket socket_;
    uint16_t localUdpPort_ = 0;
    uint8_t sessionId_[kSessionIdSize] = {};
    uint32_t peerId_ = 0;
    uint32_t hostId_ = 0;
    JoinRoomResponse join_;
    RelayInfo relay_;
    bool relayIsWs_ = false;
    bool directEnabled_ = true;
    std::vector<Candidate> hostCandidates_;
    std::unique_ptr<WebSocketTransport> ws_;
    int wsBackoffMs_ = 500;
    uint64_t nextWsReconnectMs_ = 0;
    GuestPath path_;
    uint32_t directIp_ = 0;
    uint16_t directPort_ = 0;
    std::unique_ptr<ReliableEndpoint> reliable_;
    std::deque<std::vector<uint8_t>> inbox_;
    bool active_ = false;
    std::string lastError_;
    uint64_t startedMs_ = 0;
    uint64_t connectedAtMs_ = 0;
    uint64_t lastTickMs_ = 0;
    uint64_t lastKeepaliveMs_ = 0;
    uint64_t lastRelayBindMs_ = 0;
    uint64_t lastPeerHeartbeatMs_ = 0;
    uint64_t lastHostSeenMs_ = 0;
    uint64_t lastDirectHostSeenMs_ = 0;
    bool peerRegistered_ = false;
    bool directFailed_ = false; /* el directo dejo de responder; usar relay */

    /* Hilo auxiliar de heartbeat de peer (solo con options_.asyncLobby). */
    std::thread peerHeartbeatThread_;
    std::atomic<bool> peerHeartbeatStop_{false};
    std::atomic<bool> peerRoomGone_{false};
    mutable retronet::SpinLock peerHeartbeatMutex_;
    std::string peerHeartbeatError_;
    uint64_t peerHeartbeatEveryMs_ = 40000;
    std::string peerHeartbeatRoomId_;
    uint32_t peerHeartbeatPeerId_ = 0;
    std::unique_ptr<RendezvousClient> peerHeartbeatClient_;
};

} /* namespace retronet */
} /* namespace retrou */

#endif /* RETROU_RETRONET_SESSION_HPP */
