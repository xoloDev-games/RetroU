/*
 * rn_rendezvous.hpp - Cliente HTTP/JSON del lobby RetroNet (misma API que
 * cloudflare/src/worker.js y src/rendezvous.js).
 *
 * El transporte HTTP es inyectable (HttpTransport). En Wii U/WUT se usa
 * CurlHttpTransport (rn_curl.hpp) con el CA bundle del actualizador; en las
 * pruebas host se usa un transporte simulado.
 */

#ifndef RETROU_RETRONET_RENDEZVOUS_HPP
#define RETROU_RETRONET_RENDEZVOUS_HPP

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "rn_protocol.hpp"

namespace retrou {
namespace retronet {

struct HttpRequest {
    std::string method = "GET";
    std::string url;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
    int timeoutMs = 8000;
};

struct HttpResponse {
    bool ok = false; /* true si hubo respuesta HTTP (cualquier status) */
    long status = 0;
    std::string body;
    std::string error; /* error de transporte */
};

class HttpTransport {
public:
    virtual ~HttpTransport() = default;
    virtual HttpResponse request(const HttpRequest &request) = 0;
};

struct RelayInfo {
    bool present = false;
    std::string transport; /* "websocket" o vacio/"udp" */
    std::string url;       /* wss://.../v1/relay si transport=websocket */
    std::string host;      /* relay UDP si aplica */
    uint16_t port = 0;
    std::string token;
};

/* El anuncio de /v1/config no lleva token; las respuestas de sala si. */
inline bool isWebSocketRelayUrl(const RelayInfo &info) {
    return info.present && info.transport == "websocket" && !info.url.empty();
}
inline bool isWebSocketRelay(const RelayInfo &info) {
    return isWebSocketRelayUrl(info) && !info.token.empty();
}

struct ServiceConfig {
    std::string stunHost = "stun.cloudflare.com";
    uint16_t stunPort = 3478;
    RelayInfo relay;
    int roomTtlSeconds = 45;
    int peerTtlSeconds = 60;
    bool longPoll = true;
    int pollIntervalMs = 2000;
};

struct RoomSummary {
    std::string roomId;
    std::string name;
    std::string game;
    std::string system;
    std::string hostName;
    std::string fingerprint;
    int maxPlayers = 0;
    int players = 0;
    int peers = 0;
    bool listed = true;
    bool passwordRequired = false;
    std::vector<std::string> tags;
    bool relayAvailable = false;
    int64_t createdAt = 0;
    int64_t expiresAt = 0;
    double ttlSeconds = 0;
};

struct RoomFilter {
    std::string q;
    std::string game;
    std::string system;
    std::string tag;
    std::string fingerprint;
    int limit = 50;
};

struct CreateRoomRequest {
    std::string name;
    std::string game;
    std::string system;
    std::string hostName = "host";
    std::string fingerprint;
    int maxPlayers = 4;
    std::string password;
    bool listed = true; /* false = sala personalizada (oculta en GET /v1/rooms) */
    std::vector<std::string> tags;
    std::vector<Candidate> candidates;
    bool relay = true;
    std::string code;
    uint32_t hostId = 0;   /* 0 = generar */
    std::string sessionId; /* vacio = generar */
    double ttlSeconds = 0; /* 0 = usar el del servidor */
};

struct CreateRoomResponse {
    std::string roomId;
    std::string hostToken;
    uint32_t hostId = 0;
    std::string sessionId;
    double ttlSeconds = 0;
    int64_t expiresAt = 0;
    RelayInfo relay;
};

struct JoinRoomRequest {
    uint32_t peerId = 0; /* 0 = generar */
    std::string name = "invitado";
    std::string fingerprint;
    std::string password;
    bool relay = true;
    bool spectator = false;
    std::vector<Candidate> candidates;
};

struct HostPeer {
    uint32_t peerId = 0;
    std::string name;
    std::string fingerprint;
    std::vector<Candidate> candidates;
    bool relay = false;
    bool spectator = false;
    int64_t joinedAt = 0;
};

struct JoinRoomResponse {
    std::string roomId;
    uint32_t peerId = 0;
    uint32_t hostId = 0;
    std::string sessionId;
    std::string hostName;
    std::string game;
    std::string system;
    std::string fingerprint;
    std::vector<Candidate> hostCandidates;
    RelayInfo relay;
    double ttlSeconds = 0;
    int64_t expiresAt = 0;
};

struct PollPeersResponse {
    int seq = 0;
    std::vector<HostPeer> peers;
    double ttlSeconds = 0;
    int64_t expiresAt = 0;
};

struct ApiResult {
    bool ok = false;
    long status = 0;
    std::string errorCode;
    std::string errorMessage;

    explicit operator bool() const { return ok; }
};

std::string jsonEscape(const std::string &text);
std::string urlEncode(const std::string &text);

class RendezvousClient {
public:
    RendezvousClient(std::string baseUrl, HttpTransport *transport);

    ApiResult getConfig(ServiceConfig &out) const;
    ApiResult listRooms(const RoomFilter &filter, std::vector<RoomSummary> &out,
                        int *total = nullptr) const;
    ApiResult getRoom(const std::string &roomId, RoomSummary &out) const;
    ApiResult createRoom(const CreateRoomRequest &request, CreateRoomResponse &out) const;
    ApiResult heartbeatRoom(const std::string &roomId, const std::string &hostToken,
                            int64_t *expiresAt = nullptr, double *ttlSeconds = nullptr) const;
    ApiResult deleteRoom(const std::string &roomId, const std::string &hostToken) const;
    ApiResult joinRoom(const std::string &roomId, const JoinRoomRequest &request,
                       JoinRoomResponse &out) const;
    ApiResult hostPollPeers(const std::string &roomId, const std::string &hostToken, int since,
                            int waitMs, PollPeersResponse &out) const;
    ApiResult heartbeatPeer(const std::string &roomId, uint32_t peerId,
                            int64_t *expiresAt = nullptr) const;
    ApiResult leaveRoom(const std::string &roomId, uint32_t peerId) const;

    /* Helpers publicos para pruebas y serializacion. */
    static std::string buildCandidatesJson(const std::vector<Candidate> &candidates);
    static std::string buildTagsJson(const std::vector<std::string> &tags);

private:
    std::string baseUrl_;
    HttpTransport *transport_;

    ApiResult perform(const std::string &method, const std::string &path,
                      const std::string &query, const std::string &body,
                      const std::string &authToken, int timeoutMs,
                      std::string &responseBody, long *statusOut) const;
};

} /* namespace retronet */
} /* namespace retrou */

#endif /* RETROU_RETRONET_RENDEZVOUS_HPP */
