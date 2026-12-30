#include "rn_rendezvous.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../update_json.hpp"

namespace retrou {
namespace retronet {
namespace {

using JsonValue = update::json::Value;
using update::json::Reader;

const JsonValue *member(const JsonValue &value, const char *key) {
    if (value.kind != JsonValue::Object) return nullptr;
    const auto it = value.object.find(key);
    return (it == value.object.end()) ? nullptr : &it->second;
}

bool numberValue(const JsonValue *value, double &out) {
    if (!value || value->kind != JsonValue::Number) return false;
    char *end = nullptr;
    const double parsed = std::strtod(value->text.c_str(), &end);
    if (end == value->text.c_str() || *end != '\0' || !std::isfinite(parsed)) return false;
    out = parsed;
    return true;
}

bool int64Value(const JsonValue *value, int64_t &out) {
    if (!value || value->kind != JsonValue::Number) return false;
    char *end = nullptr;
    const long long parsed = std::strtoll(value->text.c_str(), &end, 10);
    if (end == value->text.c_str() || *end != '\0') return false;
    out = int64_t(parsed);
    return true;
}

bool uint32Value(const JsonValue *value, uint32_t &out) {
    if (!value || value->kind != JsonValue::Number) return false;
    char *end = nullptr;
    const unsigned long long parsed = std::strtoull(value->text.c_str(), &end, 10);
    if (end == value->text.c_str() || *end != '\0' || parsed > 0xffffffffULL) return false;
    out = uint32_t(parsed);
    return true;
}

std::string stringValue(const JsonValue *value, const std::string &fallback = std::string()) {
    if (!value || value->kind != JsonValue::String) return fallback;
    return value->text;
}

bool boolValue(const JsonValue *value, bool fallback = false) {
    if (!value || value->kind != JsonValue::Bool) return fallback;
    return value->text == "true";
}

bool parseCandidates(const JsonValue *value, std::vector<Candidate> &out) {
    out.clear();
    if (!value || value->kind == JsonValue::Null) return true;
    if (value->kind != JsonValue::Array) return false;
    for (const JsonValue &item : value->array) {
        if (item.kind != JsonValue::Object) return false;
        Candidate candidate;
        candidate.type = stringValue(member(item, "type"));
        candidate.host = stringValue(member(item, "host"));
        double port = 0;
        if (candidate.host.empty() || !numberValue(member(item, "port"), port) || port < 1 || port > 65535) {
            return false;
        }
        candidate.port = uint16_t(port);
        out.push_back(candidate);
    }
    return true;
}

bool parseRelay(const JsonValue *value, RelayInfo &out) {
    out = RelayInfo{};
    if (!value || value->kind == JsonValue::Null) return true;
    if (value->kind != JsonValue::Object) return false;
    out.present = true;
    out.transport = stringValue(member(*value, "transport"));
    out.url = stringValue(member(*value, "url"));
    out.host = stringValue(member(*value, "host"));
    out.token = stringValue(member(*value, "token"));
    double port = 0;
    if (numberValue(member(*value, "port"), port) && port >= 0 && port <= 65535) {
        out.port = uint16_t(port);
    }
    return true;
}

std::vector<std::string> parseTags(const JsonValue *value) {
    std::vector<std::string> out;
    if (!value || value->kind != JsonValue::Array) return out;
    for (const JsonValue &item : value->array) {
        if (item.kind == JsonValue::String) out.push_back(item.text);
    }
    return out;
}

bool parseRoomSummary(const JsonValue &value, RoomSummary &out) {
    if (value.kind != JsonValue::Object) return false;
    out = RoomSummary{};
    out.roomId = stringValue(member(value, "roomId"));
    out.name = stringValue(member(value, "name"));
    out.game = stringValue(member(value, "game"));
    out.system = stringValue(member(value, "system"));
    out.hostName = stringValue(member(value, "hostName"));
    out.fingerprint = stringValue(member(value, "fingerprint"));
    double number = 0;
    if (numberValue(member(value, "maxPlayers"), number)) out.maxPlayers = int(number);
    if (numberValue(member(value, "players"), number)) out.players = int(number);
    else if (numberValue(member(value, "playerCount"), number)) out.players = int(number);
    if (numberValue(member(value, "peers"), number)) out.peers = int(number);
    else if (numberValue(member(value, "peerCount"), number)) out.peers = int(number);
    const JsonValue *listed = member(value, "listed");
    out.listed = true;
    if (listed && listed->kind == JsonValue::Bool) out.listed = listed->text == "true";
    else if (listed && listed->kind == JsonValue::Number) out.listed = listed->text != "0";
    out.passwordRequired = boolValue(member(value, "passwordRequired"));
    out.tags = parseTags(member(value, "tags"));
    out.relayAvailable = boolValue(member(value, "relayAvailable"));
    int64_t big = 0;
    if (int64Value(member(value, "createdAt"), big)) out.createdAt = big;
    if (int64Value(member(value, "expiresAt"), big)) out.expiresAt = big;
    if (numberValue(member(value, "ttlSeconds"), number)) out.ttlSeconds = number;
    return !out.roomId.empty();
}

bool parsePeer(const JsonValue &value, HostPeer &out) {
    if (value.kind != JsonValue::Object) return false;
    out = HostPeer{};
    if (!uint32Value(member(value, "peerId"), out.peerId) || out.peerId == 0) return false;
    out.name = stringValue(member(value, "name"));
    out.fingerprint = stringValue(member(value, "fingerprint"));
    if (!parseCandidates(member(value, "candidates"), out.candidates)) return false;
    out.relay = boolValue(member(value, "relay"));
    out.spectator = boolValue(member(value, "spectator"));
    int64_t big = 0;
    if (int64Value(member(value, "joinedAt"), big)) out.joinedAt = big;
    return true;
}

ApiResult errorFromResponse(long status, const std::string &body) {
    ApiResult result;
    result.ok = false;
    result.status = status;
    result.errorCode = "http_" + std::to_string(status);
    result.errorMessage = "HTTP " + std::to_string(status);
    if (!body.empty()) {
        try {
            const JsonValue root = Reader(body).read();
            const std::string code = stringValue(member(root, "error"));
            const std::string message = stringValue(member(root, "message"));
            if (!code.empty()) result.errorCode = code;
            if (!message.empty()) result.errorMessage = message;
            else if (!code.empty()) result.errorMessage = code;
        } catch (...) {
            // cuerpo no JSON: se conserva el mensaje HTTP generico
        }
    }
    return result;
}

} /* namespace */

std::string jsonEscape(const std::string &text) {
    static const char *hex = "0123456789abcdef";
    std::string out;
    out.reserve(text.size() + 8);
    for (const unsigned char c : text) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                out += "\\u00";
                out += hex[(c >> 4) & 0xf];
                out += hex[c & 0xf];
            } else {
                out += char(c);
            }
            break;
        }
    }
    return out;
}

std::string urlEncode(const std::string &text) {
    static const char *hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(text.size() + 8);
    for (const unsigned char c : text) {
        const bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                                (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
        if (unreserved) {
            out += char(c);
        } else {
            out += '%';
            out += hex[(c >> 4) & 0xf];
            out += hex[c & 0xf];
        }
    }
    return out;
}

std::string RendezvousClient::buildCandidatesJson(const std::vector<Candidate> &candidates) {
    std::string out = "[";
    bool first = true;
    for (const Candidate &candidate : candidates) {
        if (!first) out += ",";
        first = false;
        out += "{\"type\":\"" + jsonEscape(candidate.type.empty() ? std::string("other") : candidate.type) + "\"";
        out += ",\"host\":\"" + jsonEscape(candidate.host) + "\"";
        out += ",\"port\":" + std::to_string(unsigned(candidate.port)) + "}";
    }
    out += "]";
    return out;
}

std::string RendezvousClient::buildTagsJson(const std::vector<std::string> &tags) {
    std::string out = "[";
    for (size_t i = 0; i < tags.size(); ++i) {
        if (i) out += ",";
        out += "\"" + jsonEscape(tags[i]) + "\"";
    }
    out += "]";
    return out;
}

RendezvousClient::RendezvousClient(std::string baseUrl, HttpTransport *transport)
    : baseUrl_(std::move(baseUrl)), transport_(transport) {
    while (!baseUrl_.empty() && baseUrl_.back() == '/') baseUrl_.pop_back();
}

ApiResult RendezvousClient::perform(const std::string &method, const std::string &path,
                                    const std::string &query, const std::string &body,
                                    const std::string &authToken, int timeoutMs,
                                    std::string &responseBody, long *statusOut) const {
    ApiResult result;
    if (!transport_) {
        result.errorCode = "network_error";
        result.errorMessage = "sin transporte HTTP";
        return result;
    }
    HttpRequest request;
    request.method = method;
    request.url = baseUrl_ + path + (query.empty() ? std::string() : ("?" + query));
    request.body = body;
    request.timeoutMs = timeoutMs;
    request.headers.emplace_back("Accept", "application/json");
    if (!body.empty()) request.headers.emplace_back("Content-Type", "application/json");
    if (!authToken.empty()) request.headers.emplace_back("Authorization", "Bearer " + authToken);

    const HttpResponse response = transport_->request(request);
    if (!response.ok) {
        result.status = 0;
        result.errorCode = "network_error";
        result.errorMessage = response.error.empty() ? std::string("sin conexion con el lobby") : response.error;
        return result;
    }
    if (statusOut) *statusOut = response.status;
    if (response.status >= 200 && response.status < 300) {
        result.ok = true;
        result.status = response.status;
        responseBody = response.body;
        return result;
    }
    return errorFromResponse(response.status, response.body);
}

ApiResult RendezvousClient::getConfig(ServiceConfig &out) const {
    std::string body;
    long status = 0;
    ApiResult result = perform("GET", "/v1/config", "", "", "", 8000, body, &status);
    if (!result.ok) return result;
    try {
        const JsonValue root = Reader(body).read();
        if (root.kind != JsonValue::Object) throw std::runtime_error("config");
        const JsonValue *stun = member(root, "stun");
        if (stun && stun->kind == JsonValue::Object) {
            out.stunHost = stringValue(member(*stun, "host"), out.stunHost);
            double port = 0;
            if (numberValue(member(*stun, "port"), port) && port >= 1 && port <= 65535) {
                out.stunPort = uint16_t(port);
            }
        }
        if (!parseRelay(member(root, "relay"), out.relay)) throw std::runtime_error("relay");
        double number = 0;
        if (numberValue(member(root, "roomTtlSeconds"), number)) out.roomTtlSeconds = int(number);
        if (numberValue(member(root, "peerTtlSeconds"), number)) out.peerTtlSeconds = int(number);
        out.longPoll = boolValue(member(root, "longPoll"), true);
        if (numberValue(member(root, "pollIntervalMs"), number) && number > 0) {
            out.pollIntervalMs = int(number);
        }
        return result;
    } catch (...) {
        ApiResult failed;
        failed.status = status;
        failed.errorCode = "bad_json";
        failed.errorMessage = "Respuesta /v1/config invalida";
        return failed;
    }
}

ApiResult RendezvousClient::listRooms(const RoomFilter &filter, std::vector<RoomSummary> &out,
                                      int *total) const {
    out.clear();
    std::string query;
    auto add = [&query](const char *name, const std::string &value) {
        if (value.empty()) return;
        if (!query.empty()) query += "&";
        query += name;
        query += "=";
        query += urlEncode(value);
    };
    add("q", filter.q);
    add("game", filter.game);
    add("system", filter.system);
    add("tag", filter.tag);
    add("fingerprint", filter.fingerprint);
    if (filter.limit > 0) add("limit", std::to_string(filter.limit));
    std::string body;
    long status = 0;
    ApiResult result = perform("GET", "/v1/rooms", query, "", "", 8000, body, &status);
    if (!result.ok) return result;
    try {
        const JsonValue root = Reader(body).read();
        const JsonValue *rooms = member(root, "rooms");
        if (!rooms || rooms->kind != JsonValue::Array) throw std::runtime_error("rooms");
        for (const JsonValue &item : rooms->array) {
            RoomSummary summary;
            if (!parseRoomSummary(item, summary)) throw std::runtime_error("room");
            out.push_back(std::move(summary));
        }
        if (total) {
            double number = 0;
            *total = numberValue(member(root, "total"), number) ? int(number) : int(out.size());
        }
        return result;
    } catch (...) {
        ApiResult failed;
        failed.status = status;
        failed.errorCode = "bad_json";
        failed.errorMessage = "Respuesta /v1/rooms invalida";
        return failed;
    }
}

ApiResult RendezvousClient::getRoom(const std::string &roomId, RoomSummary &out) const {
    out = RoomSummary{};
    std::string body;
    long status = 0;
    ApiResult result = perform("GET", "/v1/rooms/" + urlEncode(roomId), "", "", "", 6000, body, &status);
    if (!result.ok) return result;
    try {
        const JsonValue root = Reader(body).read();
        if (!parseRoomSummary(root, out)) throw std::runtime_error("room");
        return result;
    } catch (...) {
        ApiResult failed;
        failed.status = status;
        failed.errorCode = "bad_json";
        failed.errorMessage = "Respuesta /v1/rooms/:id invalida";
        return failed;
    }
}

ApiResult RendezvousClient::createRoom(const CreateRoomRequest &request, CreateRoomResponse &out) const {
    const uint32_t hostId = request.hostId ? request.hostId : randomId32();
    std::string sessionHex = request.sessionId;
    if (sessionHex.empty()) {
        uint8_t session[kSessionIdSize];
        randomBytes(session, sizeof(session));
        sessionHex = sessionIdToHex(session);
    }
    std::string body = "{";
    body += "\"name\":\"" + jsonEscape(request.name) + "\"";
    body += ",\"game\":\"" + jsonEscape(request.game) + "\"";
    body += ",\"system\":\"" + jsonEscape(request.system) + "\"";
    body += ",\"hostName\":\"" + jsonEscape(request.hostName) + "\"";
    body += ",\"fingerprint\":\"" + jsonEscape(request.fingerprint) + "\"";
    body += ",\"maxPlayers\":" + std::to_string(request.maxPlayers);
    body += ",\"tags\":" + buildTagsJson(request.tags);
    body += ",\"candidates\":" + buildCandidatesJson(request.candidates);
    body += std::string(",\"relay\":") + (request.relay ? "true" : "false");
    body += std::string(",\"listed\":") + (request.listed ? "true" : "false");
    body += ",\"hostId\":" + std::to_string(hostId);
    body += ",\"sessionId\":\"" + jsonEscape(sessionHex) + "\"";
    if (!request.password.empty()) body += ",\"password\":\"" + jsonEscape(request.password) + "\"";
    if (!request.code.empty()) body += ",\"code\":\"" + jsonEscape(request.code) + "\"";
    if (request.ttlSeconds > 0) {
        char number[32];
        std::snprintf(number, sizeof(number), "%g", request.ttlSeconds);
        body += std::string(",\"ttl\":") + number;
    }
    body += "}";

    std::string responseBody;
    long status = 0;
    ApiResult result = perform("POST", "/v1/rooms", "", body, "", 8000, responseBody, &status);
    if (!result.ok) return result;
    try {
        const JsonValue root = Reader(responseBody).read();
        out = CreateRoomResponse{};
        out.roomId = stringValue(member(root, "roomId"));
        out.hostToken = stringValue(member(root, "hostToken"));
        if (out.roomId.empty() || out.hostToken.empty()) throw std::runtime_error("room");
        if (!uint32Value(member(root, "hostId"), out.hostId)) out.hostId = hostId;
        out.sessionId = stringValue(member(root, "sessionId"), sessionHex);
        double number = 0;
        if (numberValue(member(root, "ttlSeconds"), number)) out.ttlSeconds = number;
        int64_t big = 0;
        if (int64Value(member(root, "expiresAt"), big)) out.expiresAt = big;
        if (!parseRelay(member(root, "relay"), out.relay)) throw std::runtime_error("relay");
        return result;
    } catch (...) {
        ApiResult failed;
        failed.status = status;
        failed.errorCode = "bad_json";
        failed.errorMessage = "Respuesta de creacion de sala invalida";
        return failed;
    }
}

ApiResult RendezvousClient::heartbeatRoom(const std::string &roomId, const std::string &hostToken,
                                          int64_t *expiresAt, double *ttlSeconds) const {
    std::string body;
    long status = 0;
    ApiResult result = perform("POST", "/v1/rooms/" + urlEncode(roomId) + "/heartbeat", "", "",
                               hostToken, 4000, body, &status);
    if (!result.ok) return result;
    if (expiresAt || ttlSeconds) {
        try {
            const JsonValue root = Reader(body).read();
            int64_t big = 0;
            double number = 0;
            if (expiresAt && int64Value(member(root, "expiresAt"), big)) *expiresAt = big;
            if (ttlSeconds && numberValue(member(root, "ttlSeconds"), number)) *ttlSeconds = number;
        } catch (...) {
            // respuesta no critica
        }
    }
    return result;
}

ApiResult RendezvousClient::deleteRoom(const std::string &roomId, const std::string &hostToken) const {
    std::string body;
    long status = 0;
    return perform("DELETE", "/v1/rooms/" + urlEncode(roomId), "", "", hostToken, 4000, body, &status);
}

ApiResult RendezvousClient::joinRoom(const std::string &roomId, const JoinRoomRequest &request,
                                     JoinRoomResponse &out) const {
    const uint32_t peerId = request.peerId ? request.peerId : randomId32();
    std::string body = "{";
    body += "\"peerId\":" + std::to_string(peerId);
    body += ",\"name\":\"" + jsonEscape(request.name) + "\"";
    body += ",\"fingerprint\":\"" + jsonEscape(request.fingerprint) + "\"";
    body += std::string(",\"relay\":") + (request.relay ? "true" : "false");
    if (request.spectator) body += ",\"spectator\":true";
    body += ",\"candidates\":" + buildCandidatesJson(request.candidates);
    if (!request.password.empty()) body += ",\"password\":\"" + jsonEscape(request.password) + "\"";
    body += "}";

    std::string responseBody;
    long status = 0;
    ApiResult result = perform("POST", "/v1/rooms/" + urlEncode(roomId) + "/peers", "", body, "", 8000,
                               responseBody, &status);
    if (!result.ok) return result;
    try {
        const JsonValue root = Reader(responseBody).read();
        out = JoinRoomResponse{};
        out.roomId = stringValue(member(root, "roomId"), roomId);
        if (!uint32Value(member(root, "peerId"), out.peerId) || out.peerId == 0) out.peerId = peerId;
        if (!uint32Value(member(root, "hostId"), out.hostId)) throw std::runtime_error("hostId");
        out.sessionId = stringValue(member(root, "sessionId"));
        if (out.sessionId.size() != 16) throw std::runtime_error("sessionId");
        out.hostName = stringValue(member(root, "hostName"));
        out.game = stringValue(member(root, "game"));
        out.system = stringValue(member(root, "system"));
        out.fingerprint = stringValue(member(root, "fingerprint"));
        if (!parseCandidates(member(root, "hostCandidates"), out.hostCandidates)) throw std::runtime_error("candidates");
        if (!parseRelay(member(root, "relay"), out.relay)) throw std::runtime_error("relay");
        double number = 0;
        if (numberValue(member(root, "ttlSeconds"), number)) out.ttlSeconds = number;
        int64_t big = 0;
        if (int64Value(member(root, "expiresAt"), big)) out.expiresAt = big;
        return result;
    } catch (...) {
        ApiResult failed;
        failed.status = status;
        failed.errorCode = "bad_json";
        failed.errorMessage = "Respuesta de union a sala invalida";
        return failed;
    }
}

ApiResult RendezvousClient::hostPollPeers(const std::string &roomId, const std::string &hostToken,
                                          int since, int waitMs, PollPeersResponse &out) const {
    if (waitMs < 0) waitMs = 0;
    const std::string query = "since=" + std::to_string(since) + "&wait=" + std::to_string(waitMs);
    std::string body;
    long status = 0;
    ApiResult result = perform("GET", "/v1/rooms/" + urlEncode(roomId) + "/peers", query, "", hostToken,
                               waitMs + 8000, body, &status);
    if (!result.ok) return result;
    try {
        const JsonValue root = Reader(body).read();
        out = PollPeersResponse{};
        double number = 0;
        if (numberValue(member(root, "seq"), number)) out.seq = int(number);
        const JsonValue *peers = member(root, "peers");
        if (!peers || peers->kind != JsonValue::Array) throw std::runtime_error("peers");
        for (const JsonValue &item : peers->array) {
            HostPeer peer;
            if (!parsePeer(item, peer)) throw std::runtime_error("peer");
            out.peers.push_back(std::move(peer));
        }
        if (numberValue(member(root, "ttlSeconds"), number)) out.ttlSeconds = number;
        int64_t big = 0;
        if (int64Value(member(root, "expiresAt"), big)) out.expiresAt = big;
        return result;
    } catch (...) {
        ApiResult failed;
        failed.status = status;
        failed.errorCode = "bad_json";
        failed.errorMessage = "Respuesta de peers invalida";
        return failed;
    }
}

ApiResult RendezvousClient::heartbeatPeer(const std::string &roomId, uint32_t peerId,
                                          int64_t *expiresAt) const {
    std::string body;
    long status = 0;
    ApiResult result = perform("POST", "/v1/rooms/" + urlEncode(roomId) + "/peers/" +
                                           std::to_string(peerId) + "/heartbeat",
                               "", "", "", 4000, body, &status);
    if (result.ok && expiresAt) {
        try {
            const JsonValue root = Reader(body).read();
            int64_t big = 0;
            if (int64Value(member(root, "expiresAt"), big)) *expiresAt = big;
        } catch (...) {
            // ignorar
        }
    }
    return result;
}

ApiResult RendezvousClient::leaveRoom(const std::string &roomId, uint32_t peerId) const {
    std::string body;
    long status = 0;
    return perform("DELETE", "/v1/rooms/" + urlEncode(roomId) + "/peers/" + std::to_string(peerId),
                   "", "", "", 4000, body, &status);
}

} /* namespace retronet */
} /* namespace retrou */
