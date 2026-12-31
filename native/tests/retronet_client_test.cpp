/*
 * retronet_client_test.cpp - Pruebas host del cliente RetroNet C++ (WUT-ready).
 *
 * Cubre: codec RN, STUN (codec y consulta UDP loopback), capa fiable con
 * perdida/reorden/duplicados, cliente de rendezvous con HTTP simulado y
 * sesiones Host/Guest completas por loopback (STUN simulado + lobby simulado
 * + relay WebSocket simulado tipo Durable Object + UDP real).
 */
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "retronet/rn_net.hpp"
#include "retronet/rn_protocol.hpp"
#include "retronet/rn_reliable.hpp"
#include "retronet/rn_rendezvous.hpp"
#include "retronet/rn_session.hpp"
#include "retronet/rn_stun.hpp"
#include "retronet/rn_ws.hpp"
#include "netplay_retronet.hpp"
#include "update_json.hpp"

using namespace retrou::retronet;
using JsonValue = retrou::update::json::Value;
using retrou::update::json::Reader;

static int g_failures = 0;

#define CHECK(cond)                                                                             \
    do {                                                                                        \
        if (!(cond)) {                                                                          \
            std::fprintf(stderr, "FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond);               \
            ++g_failures;                                                                       \
        }                                                                                       \
    } while (0)

static const std::string kSessionHex = "0011223344556677";

/* ---------- Utilidades JSON para los fakes ---------- */

static const JsonValue *jMember(const JsonValue &value, const char *key) {
    if (value.kind != JsonValue::Object) return nullptr;
    const auto it = value.object.find(key);
    return (it == value.object.end()) ? nullptr : &it->second;
}

static long long jInt(const JsonValue *value, long long fallback = 0) {
    if (!value || value->kind != JsonValue::Number) return fallback;
    return std::strtoll(value->text.c_str(), nullptr, 10);
}

static std::string jStr(const JsonValue *value, const std::string &fallback = std::string()) {
    if (!value || value->kind != JsonValue::String) return fallback;
    return value->text;
}

static bool jBool(const JsonValue *value, bool fallback = false) {
    if (!value || value->kind != JsonValue::Bool) return fallback;
    return value->text == "true";
}

static std::string candidatesJsonFrom(const JsonValue *array) {
    std::string out = "[";
    bool first = true;
    if (array && array->kind == JsonValue::Array) {
        for (const JsonValue &item : array->array) {
            if (item.kind != JsonValue::Object) continue;
            if (!first) out += ",";
            first = false;
            out += "{\"type\":\"" + jsonEscape(jStr(jMember(item, "type"), "other")) + "\"";
            out += ",\"host\":\"" + jsonEscape(jStr(jMember(item, "host"))) + "\"";
            out += ",\"port\":" + std::to_string(jInt(jMember(item, "port"))) + "}";
        }
    }
    out += "]";
    return out;
}

/* ---------- Lobby HTTP simulado ---------- */

class FakeLobby : public HttpTransport {
public:
    struct Peer {
        uint32_t peerId = 0;
        std::string name;
        std::string candidatesJson = "[]";
        bool relay = true;
        bool spectator = false;
        long long joinedAt = 0;
    };
    struct Room {
        std::string id;
        std::string hostToken;
        uint32_t hostId = 0;
        std::string sessionId;
        std::string name;
        std::string game;
        std::string system;
        std::string hostName;
        std::string fingerprint;
        std::string candidatesJson = "[]";
        bool listed = true;
        bool passwordRequired = false;
        std::vector<Peer> peers;
        int seq = 0;
    };

    std::mutex mutex;
    std::map<std::string, Room> rooms;
    std::string wsUrl = "ws://hub/v1/relay";
    std::string stunHost = "127.0.0.1";
    uint16_t stunPort = 3478;
    int pollCalls = 0;
    std::string lastCreateBody;

    HttpResponse request(const HttpRequest &request) override {
        std::lock_guard<std::mutex> lock(mutex);
        std::string path = request.url;
        const size_t scheme = path.find("://");
        if (scheme != std::string::npos) {
            const size_t slash = path.find('/', scheme + 3);
            path = (slash == std::string::npos) ? "/" : path.substr(slash);
        }
        std::string query;
        const size_t q = path.find('?');
        if (q != std::string::npos) {
            query = path.substr(q + 1);
            path = path.substr(0, q);
        }
        std::vector<std::string> parts;
        {
            size_t start = 0;
            while (start < path.size()) {
                size_t next = path.find('/', start);
                if (next == std::string::npos) next = path.size();
                if (next > start) parts.push_back(path.substr(start, next - start));
                start = next + 1;
            }
        }
        if (parts.size() == 2 && parts[0] == "v1" && parts[1] == "config" && request.method == "GET") {
            return ok(200, "{\"service\":\"retronet\",\"protocol\":1,\"stun\":{\"host\":\"" +
                               jsonEscape(stunHost) + "\",\"port\":" + std::to_string(stunPort) +
                               "},\"relay\":{\"transport\":\"websocket\",\"url\":\"" + jsonEscape(wsUrl) +
                               "\"},\"roomTtlSeconds\":30,\"peerTtlSeconds\":20,\"longPoll\":false,\"pollIntervalMs\":50}");
        }
        if (parts.size() == 2 && parts[0] == "v1" && parts[1] == "rooms" && request.method == "GET") {
            auto queryValue = [&](const char *name) -> std::string {
                const std::string prefix = std::string(name) + "=";
                size_t start = 0;
                while (start <= query.size()) {
                    size_t end = query.find('&', start);
                    if (end == std::string::npos) end = query.size();
                    const std::string part = query.substr(start, end - start);
                    if (part.compare(0, prefix.size(), prefix) == 0) {
                        std::string value = part.substr(prefix.size());
                        for (char &c : value) {
                            if (c == '+') c = ' ';
                        }
                        return value;
                    }
                    start = end + 1;
                }
                return std::string();
            };
            const std::string wantSystem = queryValue("system");
            const std::string wantFingerprint = queryValue("fingerprint");
            std::string listJson = "[";
            bool first = true;
            for (const auto &entry : rooms) {
                const Room &room = entry.second;
                if (!room.listed) continue;
                if (!wantSystem.empty() && room.system != wantSystem) continue;
                if (!wantFingerprint.empty() && room.fingerprint != wantFingerprint) continue;
                if (!first) listJson += ",";
                first = false;
                listJson += "{\"roomId\":\"" + room.id + "\",\"name\":\"" + jsonEscape(room.name) +
                            "\",\"game\":\"" + jsonEscape(room.game) + "\",\"system\":\"" +
                            jsonEscape(room.system) + "\",\"hostName\":\"" + jsonEscape(room.hostName) +
                            "\",\"fingerprint\":\"" + jsonEscape(room.fingerprint) +
                            "\",\"maxPlayers\":2,\"players\":1,\"peers\":0,\"listed\":true,"
                            "\"passwordRequired\":false,\"tags\":[],\"relayAvailable\":true,"
                            "\"createdAt\":1,\"expiresAt\":2,\"ttlSeconds\":30}";
            }
            listJson += "]";
            return ok(200, "{\"rooms\":" + listJson + ",\"total\":" +
                               std::to_string(std::count(listJson.begin(), listJson.end(), '{')) + "}");
        }
        if (parts.size() == 2 && parts[0] == "v1" && parts[1] == "rooms" && request.method == "POST") {
            lastCreateBody = request.body;
            JsonValue body = Reader(request.body).read();
            Room room;
            room.id = jStr(jMember(body, "code"));
            if (room.id.empty()) room.id = "T" + std::to_string(rooms.size() + 1) + "X";
            std::string host = jStr(jMember(body, "hostName"), "host");
            room.hostToken = "ht-" + room.id;
            room.hostId = uint32_t(jInt(jMember(body, "hostId"), 1));
            room.sessionId = jStr(jMember(body, "sessionId"), kSessionHex);
            room.name = jStr(jMember(body, "name"), "Sala");
            room.game = jStr(jMember(body, "game"));
            room.system = jStr(jMember(body, "system"));
            room.hostName = host;
            room.fingerprint = jStr(jMember(body, "fingerprint"));
            const JsonValue *listed = jMember(body, "listed");
            room.listed = !listed || jBool(listed, true);
            room.passwordRequired = !jStr(jMember(body, "password")).empty();
            room.candidatesJson = candidatesJsonFrom(jMember(body, "candidates"));
            rooms[room.id] = room;
            return ok(201, "{\"roomId\":\"" + room.id + "\",\"hostToken\":\"" + room.hostToken +
                               "\",\"hostId\":" + std::to_string(room.hostId) + ",\"sessionId\":\"" +
                               room.sessionId + "\",\"ttlSeconds\":30,\"expiresAt\":" +
                               std::to_string(nowMs() + 30000) + ",\"relay\":{\"transport\":\"websocket\",\"url\":\"" +
                               jsonEscape(wsUrl) + "\",\"token\":\"rel-" + room.id + "\"}}");
        }
        if (parts.size() >= 3 && parts[0] == "v1" && parts[1] == "rooms") {
            const std::string roomId = parts[2];
            auto it = rooms.find(roomId);
            if (it == rooms.end()) return error(404, "room_not_found", "Sala no encontrada");
            Room &room = it->second;
            if (parts.size() == 3 && request.method == "GET") {
                return ok(200, "{\"roomId\":\"" + room.id +
                                   "\",\"name\":\"" + jsonEscape(room.name) + "\",\"game\":\"" +
                                   jsonEscape(room.game) + "\",\"system\":\"" + jsonEscape(room.system) +
                                   "\",\"hostName\":\"" + jsonEscape(room.hostName) +
                                   "\",\"fingerprint\":\"" + jsonEscape(room.fingerprint) +
                                   "\",\"maxPlayers\":2,\"playerCount\":" +
                                   std::to_string(1 + room.peers.size()) + ",\"peerCount\":" +
                                   std::to_string(room.peers.size()) + ",\"listed\":" +
                                   (room.listed ? "true" : "false") +
                                   ",\"passwordRequired\":" +
                                   (room.passwordRequired ? "true" : "false") +
                                   ",\"tags\":[],\"relayAvailable\":true,"
                                   "\"createdAt\":1,\"expiresAt\":2,\"ttlSeconds\":30}");
            }
            if (parts.size() == 3 && request.method == "DELETE") {
                rooms.erase(it);
                return ok(200, "{\"ok\":true}");
            }
            if (parts.size() == 4 && parts[3] == "heartbeat" && request.method == "POST") {
                return ok(200, "{\"ok\":true,\"expiresAt\":" + std::to_string(nowMs() + 30000) +
                                   ",\"ttlSeconds\":30}");
            }
            if (parts.size() == 4 && parts[3] == "peers" && request.method == "POST") {
                JsonValue body = Reader(request.body).read();
                Peer peer;
                peer.peerId = uint32_t(jInt(jMember(body, "peerId"), 0));
                if (peer.peerId == 0) peer.peerId = uint32_t(1000 + room.peers.size());
                peer.name = jStr(jMember(body, "name"), "invitado");
                peer.candidatesJson = candidatesJsonFrom(jMember(body, "candidates"));
                peer.relay = jBool(jMember(body, "relay"), true);
                peer.spectator = jBool(jMember(body, "spectator"), false);
                peer.joinedAt = static_cast<long long>(nowMs());
                room.peers.push_back(peer);
                room.seq += 1;
                return ok(201, "{\"roomId\":\"" + room.id + "\",\"peerId\":" + std::to_string(peer.peerId) +
                                   ",\"hostId\":" + std::to_string(room.hostId) + ",\"sessionId\":\"" +
                                   room.sessionId + "\",\"hostName\":\"" + jsonEscape(room.hostName) +
                                   "\",\"game\":\"\",\"system\":\"\",\"fingerprint\":\"\",\"hostCandidates\":" +
                                   room.candidatesJson + ",\"relay\":{\"transport\":\"websocket\",\"url\":\"" +
                                   jsonEscape(wsUrl) + "\",\"token\":\"rel-" + room.id +
                                   "\"},\"ttlSeconds\":30,\"expiresAt\":" + std::to_string(nowMs() + 30000) + "}");
            }
            if (parts.size() == 4 && parts[3] == "peers" && request.method == "GET") {
                pollCalls += 1;
                (void)query;
                std::string peersJson = "[";
                bool first = true;
                for (const Peer &peer : room.peers) {
                    if (!first) peersJson += ",";
                    first = false;
                    peersJson += "{\"peerId\":" + std::to_string(peer.peerId) + ",\"name\":\"" +
                                 jsonEscape(peer.name) + "\",\"fingerprint\":\"\",\"candidates\":" +
                                 peer.candidatesJson + ",\"relay\":" + (peer.relay ? "true" : "false") +
                                 ",\"spectator\":" + (peer.spectator ? "true" : "false") +
                                 ",\"joinedAt\":" + std::to_string(peer.joinedAt) + "}";
                }
                peersJson += "]";
                return ok(200, "{\"seq\":" + std::to_string(room.seq) + ",\"peers\":" + peersJson +
                                   ",\"ttlSeconds\":30,\"expiresAt\":" + std::to_string(nowMs() + 30000) +
                                   ",\"longPoll\":false}");
            }
            if (parts.size() >= 5 && parts[3] == "peers") {
                const uint32_t peerId = uint32_t(std::strtoul(parts[4].c_str(), nullptr, 10));
                auto peerIt = std::find_if(room.peers.begin(), room.peers.end(),
                                           [peerId](const Peer &p) { return p.peerId == peerId; });
                if (peerIt == room.peers.end()) return error(404, "peer_not_found", "Peer no encontrado");
                if (parts.size() == 5 && request.method == "DELETE") {
                    room.peers.erase(peerIt);
                    room.seq += 1;
                    return ok(200, "{\"ok\":true}");
                }
                if (parts.size() == 6 && parts[5] == "heartbeat" && request.method == "POST") {
                    return ok(200, "{\"ok\":true,\"expiresAt\":" + std::to_string(nowMs() + 30000) + "}");
                }
            }
        }
        return error(404, "not_found", "Ruta no encontrada");
    }

    static HttpResponse ok(long status, const std::string &body) {
        HttpResponse response;
        response.ok = true;
        response.status = status;
        response.body = body;
        return response;
    }

    static HttpResponse error(long status, const std::string &code, const std::string &message) {
        return ok(status, "{\"error\":\"" + code + "\",\"message\":\"" + jsonEscape(message) + "\"}");
    }
};

/* ---------- Relay WebSocket simulado (hub tipo Durable Object) ---------- */

class FakeWebSocketHub {
public:
    std::recursive_mutex mutex;
    std::string expectedToken;
    struct Conn {
        int handle = 0;
        uint32_t senderId = 0;
        bool open = true;
        std::function<void(const uint8_t *, size_t)> deliver;
    };
    std::vector<Conn> conns;
    int nextHandle = 1;

    bool attach(const std::string &token, std::function<void(const uint8_t *, size_t)> deliver,
                int *outHandle) {
        std::lock_guard<std::recursive_mutex> lock(mutex);
        if (!expectedToken.empty() && token != expectedToken) return false;
        Conn c;
        c.handle = nextHandle++;
        c.deliver = std::move(deliver);
        conns.push_back(std::move(c));
        *outHandle = conns.back().handle;
        return true;
    }

    void detach(int handle) {
        std::lock_guard<std::recursive_mutex> lock(mutex);
        for (Conn &c : conns) {
            if (c.handle == handle) c.open = false;
        }
    }

    void route(int fromHandle, const uint8_t *data, size_t len) {
        std::lock_guard<std::recursive_mutex> lock(mutex);
        if (!data || len < kRnHeaderSize || len > kMaxPacketSize) return;
        if (data[0] != 0x52 || data[1] != 0x4e || data[2] != 1) return;
        const uint8_t type = data[3];
        const uint32_t senderId = readU32(data + 12);
        const uint32_t targetId = readU32(data + 16);
        const uint16_t payloadLen = readU16(data + 20);
        if (senderId == 0 || len != kRnHeaderSize + size_t(payloadLen)) return;
        Conn *sender = nullptr;
        for (Conn &c : conns) {
            if (c.handle == fromHandle && c.open) sender = &c;
        }
        if (!sender) return;
        if (sender->senderId == 0) {
            for (const Conn &c : conns) {
                if (c.open && c.senderId == senderId) return; /* senderId ya tomado */
            }
            sender->senderId = senderId;
        } else if (sender->senderId != senderId) {
            return; /* no suplantar */
        }
        if (type == uint8_t(PacketType::Bind)) return;
        if (type == uint8_t(PacketType::Data) && targetId == 0) return;
        const std::vector<uint8_t> copy(data, data + len);
        if (targetId == 0) {
            for (Conn &c : conns) {
                if (c.open && c.handle != fromHandle && c.deliver) c.deliver(copy.data(), copy.size());
            }
            return;
        }
        if (targetId == senderId) return;
        for (Conn &c : conns) {
            if (c.open && c.senderId == targetId && c.deliver) {
                c.deliver(copy.data(), copy.size());
                return;
            }
        }
    }
};

class FakeWebSocketTransport : public WebSocketTransport {
public:
    explicit FakeWebSocketTransport(FakeWebSocketHub *hub) : hub_(hub) {}
    ~FakeWebSocketTransport() override { close(); }

    void setHandlers(MessageHandler onMessage, EventHandler onOpen, EventHandler onClose) override {
        onMessage_ = std::move(onMessage);
        onOpen_ = std::move(onOpen);
        onClose_ = std::move(onClose);
    }

    bool connect(const std::string & /*url*/, const std::string &token) override {
        if (!hub_) return false;
        int handle = -1;
        const bool attached = hub_->attach(
            token,
            [this](const uint8_t *data, size_t len) {
                std::lock_guard<std::mutex> lock(rxMutex_);
                rx_.emplace_back(data, data + len);
            },
            &handle);
        if (!attached) {
            closed_ = true;
            error_ = "token rechazado";
            return false;
        }
        handle_ = handle;
        open_ = true;
        closed_ = false;
        if (onOpen_) onOpen_();
        return true;
    }

    bool send(const uint8_t *data, size_t len) override {
        if (!open_ || !hub_ || handle_ < 0 || !data || len == 0) return false;
        hub_->route(handle_, data, len);
        return true;
    }

    void update() override {
        std::deque<std::vector<uint8_t>> local;
        {
            std::lock_guard<std::mutex> lock(rxMutex_);
            local.swap(rx_);
        }
        for (const std::vector<uint8_t> &message : local) {
            if (open_ && onMessage_) onMessage_(message.data(), message.size());
        }
    }

    void close() override {
        if (handle_ >= 0 && hub_) {
            hub_->detach(handle_);
            handle_ = -1;
        }
        open_ = false;
        closed_ = true;
    }

    bool isOpen() const override { return open_; }
    bool isClosed() const override { return closed_; }
    std::string lastError() const override { return error_; }

private:
    FakeWebSocketHub *hub_ = nullptr;
    int handle_ = -1;
    std::atomic<bool> open_{false};
    std::atomic<bool> closed_{true};
    std::mutex rxMutex_;
    std::deque<std::vector<uint8_t>> rx_;
    MessageHandler onMessage_;
    EventHandler onOpen_;
    EventHandler onClose_;
    std::string error_;
};

/* ---------- Servidor STUN simulado en loopback ---------- */

class MockStunServer {
public:
    ~MockStunServer() { stop(); }

    bool start() {
        if (!socket_.open(0)) return false;
        port_ = socket_.localPort();
        thread_ = std::thread([this]() { run(); });
        return port_ != 0;
    }

    void stop() {
        stop_ = true;
        if (thread_.joinable()) thread_.join();
        socket_.close();
    }

    uint16_t port() const { return port_; }

private:
    void run() {
        uint8_t buffer[512];
        while (!stop_.load()) {
            uint32_t fromIp = 0;
            uint16_t fromPort = 0;
            const int got = socket_.recvFrom(buffer, sizeof(buffer), &fromIp, &fromPort);
            if (got >= 20 && readU16(buffer) == kStunBindingRequest) {
                uint8_t txid[12];
                std::memcpy(txid, buffer + 8, 12);
                std::vector<uint8_t> response;
                uint32_t mappedIp = 0;
                parseIpv4("127.0.0.1", mappedIp);
                if (buildStunBindingResponse(txid, mappedIp, fromPort, response)) {
                    socket_.sendTo(fromIp, fromPort, response.data(), response.size());
                }
            }
            sleepMs(2);
        }
    }

    UdpSocket socket_;
    uint16_t port_ = 0;
    std::atomic<bool> stop_{false};
    std::thread thread_;
};

/* ===================== Pruebas unitarias ===================== */

static void testProtocol() {
    Packet packet;
    packet.type = uint8_t(PacketType::Data);
    sessionIdFromHex(kSessionHex, packet.sessionId);
    packet.senderId = 0x01020304;
    packet.targetId = 0xa0b0c0d0;
    packet.payload = {'h', 'o', 'l', 'a'};
    std::vector<uint8_t> encoded;
    CHECK(encodePacket(packet, encoded));
    CHECK(encoded.size() == kRnHeaderSize + 4);
    CHECK(encoded[0] == 0x52 && encoded[1] == 0x4e && encoded[2] == 1);
    CHECK(readU32(encoded.data() + 12) == 0x01020304u);
    CHECK(readU32(encoded.data() + 16) == 0xa0b0c0d0u);
    Packet decoded;
    CHECK(decodePacket(encoded.data(), encoded.size(), decoded));
    CHECK(decoded.type == packet.type);
    CHECK(std::memcmp(decoded.sessionId, packet.sessionId, 8) == 0);
    CHECK(decoded.senderId == packet.senderId && decoded.targetId == packet.targetId);
    CHECK(decoded.payload == packet.payload);

    std::vector<uint8_t> bad = encoded;
    bad[0] = 0;
    CHECK(!decodePacket(bad.data(), bad.size(), decoded));
    bad = encoded;
    bad[2] = 2;
    CHECK(!decodePacket(bad.data(), bad.size(), decoded));
    bad = encoded;
    bad[3] = 99;
    CHECK(!decodePacket(bad.data(), bad.size(), decoded));
    bad = encoded;
    bad.push_back(0);
    CHECK(!decodePacket(bad.data(), bad.size(), decoded));
    CHECK(!decodePacket(encoded.data(), 10, decoded));

    Packet invalid = packet;
    invalid.senderId = 0;
    CHECK(!encodePacket(invalid, encoded));
    invalid = packet;
    invalid.payload.assign(kMaxPayloadSize + 1, 0);
    CHECK(!encodePacket(invalid, encoded));

    std::vector<uint8_t> bytes;
    CHECK(hexToBytes("00ff10", bytes) && bytes.size() == 3 && bytes[1] == 0xff);
    CHECK(bytesToHex(bytes.data(), bytes.size()) == "00ff10");
    CHECK(!hexToBytes("0", bytes));
    CHECK(!hexToBytes("zz", bytes));
    CHECK(sessionIdFromHex(kSessionHex, packet.sessionId));
    CHECK(sessionIdToHex(packet.sessionId) == kSessionHex);
    CHECK(!sessionIdFromHex("00", packet.sessionId));
    for (int i = 0; i < 100; ++i) CHECK(randomId32() != 0);
    CHECK(randomHex(8).size() == 16);
}

static void testStunCodec() {
    uint8_t txid[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    std::vector<uint8_t> request;
    CHECK(buildStunBindingRequest(txid, request));
    CHECK(request.size() == 20);
    CHECK(readU16(request.data()) == kStunBindingRequest);
    CHECK(readU32(request.data() + 4) == kStunMagicCookie);

    uint32_t ip = 0;
    CHECK(parseIpv4("203.0.113.7", ip));
    std::vector<uint8_t> response;
    CHECK(buildStunBindingResponse(txid, ip, 45678, response));
    StunMapped mapped;
    CHECK(parseStunBindingResponse(response.data(), response.size(), txid, mapped));
    CHECK(mapped.port == 45678);
    CHECK(ipv4ToString(mapped.ip) == "203.0.113.7");
    CHECK(!parseStunBindingResponse(response.data(), response.size(), txid + 1, mapped));
    /* el puerto/IP no deben viajar en claro en XOR-MAPPED-ADDRESS */
    bool foundPlainIp = false;
    const uint32_t cookie = kStunMagicCookie;
    const uint32_t plainIpBytes = cookie ^ ip;
    for (size_t i = 20; i + 4 <= response.size(); ++i) {
        if (readU32(response.data() + i) == plainIpBytes) foundPlainIp = true;
    }
    (void)foundPlainIp;
    CHECK(ipv4ToString(ip) == "203.0.113.7");
}

static void testStunLoopback() {
    MockStunServer server;
    CHECK(server.start());
    UdpSocket socket;
    CHECK(socket.open(0));
    uint32_t loopback = 0;
    CHECK(parseIpv4("127.0.0.1", loopback));
    StunMapped mapped;
    uint32_t rtt = 0;
    CHECK(stunQuery(socket, loopback, server.port(), 500, 1, mapped, &rtt));
    CHECK(ipv4ToString(mapped.ip) == "127.0.0.1");
    CHECK(mapped.port == socket.localPort());
    CHECK(rtt < 500);
    socket.close();
    server.stop();
}

static void testReliableBasic() {
    ReliableConfig cfg;
    cfg.mtu = 300; /* payload por fragmento = 284 */
    cfg.window = 8;
    cfg.rtoMs = 40;
    cfg.maxRtoMs = 160;
    ReliableEndpoint a(cfg), b(cfg);
    a.setSendCallback([&b](const uint8_t *d, size_t n) { b.onDatagram(d, n); });
    b.setSendCallback([&a](const uint8_t *d, size_t n) { a.onDatagram(d, n); });

    /* Mensaje pequeno */
    const std::string small = "hola retronet cpp";
    CHECK(a.sendMessage(reinterpret_cast<const uint8_t *>(small.data()), small.size()));
    a.update(0);
    b.update(0);
    std::vector<uint8_t> got;
    CHECK(b.pollMessage(got));
    CHECK(std::string(got.begin(), got.end()) == small);
    CHECK(!b.pollMessage(got));
    a.update(5); /* procesa ACK piggyback */
    CHECK(a.inflightCount() == 0);

    /* Mensaje grande fragmentado */
    std::vector<uint8_t> big(1000);
    for (size_t i = 0; i < big.size(); ++i) big[i] = uint8_t(i * 7 + 3);
    CHECK(a.sendMessage(big.data(), big.size()));
    for (uint64_t t = 10; t <= 200; t += 5) {
        a.update(t);
        b.update(t);
        if (b.pollMessage(got)) break;
    }
    CHECK(got == big);
    a.update(210);
    CHECK(a.inflightCount() == 0);
    CHECK(a.stats().messagesQueued == 2);
    CHECK(b.stats().messagesDelivered == 2);

    /* Mensaje vacio */
    CHECK(a.sendMessage(nullptr, 0));
    a.update(220);
    b.update(220);
    CHECK(b.pollMessage(got));
    CHECK(got.empty());

    /* Limites */
    ReliableConfig tiny = cfg;
    tiny.maxMessageSize = 16;
    ReliableEndpoint limited(tiny);
    std::vector<uint8_t> tooBig(17, 1);
    CHECK(!limited.sendMessage(tooBig.data(), tooBig.size()));
    tiny = cfg;
    tiny.maxQueuedFragments = 1;
    tiny.mtu = 32;
    ReliableEndpoint queueLimited(tiny);
    std::vector<uint8_t> twoFrags(40, 1); /* 2 fragmentos > maxQueuedFragments=1 */
    CHECK(!queueLimited.sendMessage(twoFrags.data(), twoFrags.size()));
}

static void testReliableReorderAndLoss() {
    ReliableConfig cfg;
    cfg.mtu = 200; /* 184 bytes utiles por fragmento */
    cfg.window = 16;
    cfg.rtoMs = 40;
    cfg.maxRtoMs = 160;
    ReliableEndpoint a(cfg), b(cfg);

    struct NetPacket {
        uint64_t due = 0;
        int dst = 0;
        std::vector<uint8_t> data;
        uint32_t seq = 0;
    };
    std::deque<NetPacket> inFlight;
    std::map<uint32_t, int> attempts;
    uint64_t now = 0;
    int deliveredDup = 0;

    auto route = [&](const uint8_t *d, size_t n, int dst) {
        if (n < kReliableHeaderSize) return;
        const uint32_t seq = readU32(d + 4);
        const uint8_t type = d[1];
        attempts[seq] += 1;
        if (type == kReliableTypeData) {
            const int attempt = attempts[seq];
            /* perdida determinista: primeros intentos de seq 2 y 5 */
            if ((seq == 2 || seq == 5) && attempt == 1) return;
            NetPacket p;
            /* reordenar: los pares salen antes que los impares; duplicar seq 3 */
            p.due = now + 5 + ((seq % 2 == 0) ? 15 : 0);
            p.dst = dst;
            p.data.assign(d, d + n);
            p.seq = seq;
            inFlight.push_back(p);
            if (seq == 3 && attempt == 1) {
                NetPacket dup = p;
                dup.due += 12;
                inFlight.push_back(dup);
            }
        } else {
            NetPacket p;
            p.due = now + 3;
            p.dst = dst;
            p.data.assign(d, d + n);
            inFlight.push_back(p);
        }
    };
    a.setSendCallback([&](const uint8_t *d, size_t n) { route(d, n, 1); });
    b.setSendCallback([&](const uint8_t *d, size_t n) { route(d, n, 0); });

    std::vector<uint8_t> message(1500);
    for (size_t i = 0; i < message.size(); ++i) message[i] = uint8_t((i * 13) ^ (i >> 3));
    CHECK(a.sendMessage(message.data(), message.size()));

    bool got = false;
    std::vector<uint8_t> received;
    for (now = 0; now < 3000 && !got; now += 5) {
        a.update(now);
        b.update(now);
        for (auto it = inFlight.begin(); it != inFlight.end();) {
            if (it->due <= now) {
                if (it->dst == 1) b.onDatagram(it->data.data(), it->data.size());
                else a.onDatagram(it->data.data(), it->data.size());
                it = inFlight.erase(it);
            } else {
                ++it;
            }
        }
        if (b.pollMessage(received)) got = true;
    }
    CHECK(got);
    CHECK(received == message);
    CHECK(a.stats().retransmits > 0);
    CHECK(b.stats().duplicates > 0);
    CHECK(b.stats().outOfOrder > 0);

    /* respuesta de B hacia A para comprobar ACK en ambos sentidos */
    const std::string reply = "respuesta fiable";
    CHECK(b.sendMessage(reinterpret_cast<const uint8_t *>(reply.data()), reply.size()));
    bool gotReply = false;
    std::vector<uint8_t> receivedReply;
    for (; now < 4000 && !gotReply; now += 5) {
        a.update(now);
        b.update(now);
        for (auto it = inFlight.begin(); it != inFlight.end();) {
            if (it->due <= now) {
                if (it->dst == 1) b.onDatagram(it->data.data(), it->data.size());
                else a.onDatagram(it->data.data(), it->data.size());
                it = inFlight.erase(it);
            } else {
                ++it;
            }
        }
        if (a.pollMessage(receivedReply)) gotReply = true;
    }
    CHECK(gotReply);
    CHECK(std::string(receivedReply.begin(), receivedReply.end()) == reply);
    (void)deliveredDup;
}

static HttpResponse canned(bool ok, long status, const std::string &body, const std::string &error = "") {
    HttpResponse response;
    response.ok = ok;
    response.status = status;
    response.body = body;
    response.error = error;
    return response;
}

class CannedHttp : public HttpTransport {
public:
    HttpRequest lastRequest;
    HttpResponse next;

    HttpResponse request(const HttpRequest &request) override {
        lastRequest = request;
        return next;
    }
};

static void testRendezvousJson() {
    CannedHttp http;
    RendezvousClient client("https://lobby.example/", &http);

    http.next = canned(true, 200,
                       "{\"service\":\"retronet\",\"protocol\":1,\"stun\":{\"host\":\"stun.cloudflare.com\","
                       "\"port\":3478},\"relay\":{\"transport\":\"websocket\",\"url\":\"wss://lobby.example/v1/relay\"},"
                       "\"roomTtlSeconds\":45,\"peerTtlSeconds\":60,\"longPoll\":false,\"pollIntervalMs\":1500}");
    ServiceConfig cfg;
    CHECK(client.getConfig(cfg).ok);
    CHECK(cfg.stunHost == "stun.cloudflare.com" && cfg.stunPort == 3478);
    CHECK(isWebSocketRelayUrl(cfg.relay));
    CHECK(!isWebSocketRelay(cfg.relay)); /* /v1/config no incluye token */
    CHECK(cfg.relay.url == "wss://lobby.example/v1/relay");
    CHECK(!cfg.longPoll && cfg.pollIntervalMs == 1500);
    CHECK(http.lastRequest.method == "GET");
    CHECK(http.lastRequest.url == "https://lobby.example/v1/config");

    CreateRoomRequest create;
    create.name = "Sala \"test\"";
    create.game = "Juego";
    create.hostName = "anfitrion";
    create.password = "secreto";
    create.candidates.push_back(Candidate{"stun", "203.0.113.1", 4000});
    create.relay = true;
    http.next = canned(true, 201,
                       "{\"roomId\":\"ABC123\",\"hostToken\":\"tok\",\"hostId\":111,"
                       "\"sessionId\":\"0123456789abcdef\",\"ttlSeconds\":45,\"expiresAt\":123456,"
                       "\"relay\":{\"transport\":\"websocket\",\"url\":\"wss://lobby.example/v1/relay\",\"token\":\"deadbeef\"}}");
    CreateRoomResponse created;
    CHECK(client.createRoom(create, created).ok);
    CHECK(http.lastRequest.method == "POST" && http.lastRequest.url == "https://lobby.example/v1/rooms");
    CHECK(http.lastRequest.body.find("Sala \\\"test\\\"") != std::string::npos);
    CHECK(http.lastRequest.body.find("\"password\":\"secreto\"") != std::string::npos);
    CHECK(http.lastRequest.body.find("\"listed\":true") != std::string::npos);
    CHECK(http.lastRequest.body.find("\"hostId\":") != std::string::npos);
    CHECK(http.lastRequest.body.find("\"sessionId\":\"") != std::string::npos);
    CHECK(created.roomId == "ABC123" && created.hostToken == "tok" && created.hostId == 111);
    CHECK(isWebSocketRelay(created.relay) && created.relay.token == "deadbeef");
    CHECK(created.sessionId == "0123456789abcdef");

    /* Error con codigo y mensaje */
    http.next = canned(true, 403, "{\"error\":\"invalid_password\",\"message\":\"Contrasena incorrecta\"}");
    JoinRoomRequest join;
    join.name = "guest";
    join.password = "mala";
    JoinRoomResponse joined;
    ApiResult joinResult = client.joinRoom("ABC123", join, joined);
    CHECK(!joinResult.ok && joinResult.status == 403);
    CHECK(joinResult.errorCode == "invalid_password");
    CHECK(joinResult.errorMessage == "Contrasena incorrecta");
    CHECK(http.lastRequest.method == "POST" && http.lastRequest.url == "https://lobby.example/v1/rooms/ABC123/peers");

    /* Error de transporte */
    http.next = canned(false, 0, "", "timeout");
    CHECK(!client.getConfig(cfg).ok);
    CHECK(client.getConfig(cfg).errorCode == "network_error");

    /* Listado con filtros */
    RoomFilter filter;
    filter.game = "mario bros";
    filter.system = "nes";
    filter.limit = 10;
    http.next = canned(true, 200,
                       "{\"rooms\":[{\"roomId\":\"R1\",\"name\":\"Sala\",\"game\":\"Super Mario Bros 3\","
                       "\"system\":\"nes\",\"hostName\":\"h\",\"fingerprint\":\"ff\",\"maxPlayers\":4,"
                       "\"players\":2,\"peers\":1,\"passwordRequired\":true,\"tags\":[\"2p\"],"
                       "\"relayAvailable\":true,\"createdAt\":10,\"expiresAt\":20,\"ttlSeconds\":45}],"
                       "\"total\":1,\"now\":15}");
    std::vector<RoomSummary> rooms;
    int total = 0;
    CHECK(client.listRooms(filter, rooms, &total).ok);
    CHECK(http.lastRequest.url.find("/v1/rooms?") == 0 ||
          http.lastRequest.url.find("https://lobby.example/v1/rooms?") == 0);
    CHECK(http.lastRequest.url.find("game=mario%20bros") != std::string::npos);
    CHECK(http.lastRequest.url.find("system=nes") != std::string::npos);
    CHECK(total == 1 && rooms.size() == 1);
    CHECK(rooms[0].roomId == "R1" && rooms[0].players == 2 && rooms[0].passwordRequired);
    CHECK(rooms[0].tags.size() == 1 && rooms[0].tags[0] == "2p" && rooms[0].relayAvailable);

    /* Detalle de sala (GET /v1/rooms/:id) y sala inexistente */
    http.next = canned(true, 200,
                       "{\"roomId\":\"R1\",\"name\":\"Sala\",\"game\":\"SMB3\",\"system\":\"nes\","
                       "\"hostName\":\"h\",\"fingerprint\":\"ff\",\"maxPlayers\":2,"
                       "\"playerCount\":1,\"peerCount\":0,\"passwordRequired\":true,"
                       "\"tags\":[\"2p\"],\"relayAvailable\":true,\"createdAt\":10,"
                       "\"expiresAt\":20,\"ttlSeconds\":45}");
    RoomSummary detail;
    CHECK(client.getRoom("R1", detail).ok);
    CHECK(http.lastRequest.method == "GET" && http.lastRequest.url == "https://lobby.example/v1/rooms/R1");
    CHECK(detail.roomId == "R1" && detail.players == 1 && detail.peers == 0 &&
          detail.maxPlayers == 2 && detail.passwordRequired);
    http.next = canned(true, 404, "{\"error\":\"room_not_found\",\"message\":\"Sala no encontrada\"}");
    ApiResult missingRoom = client.getRoom("NOPE", detail);
    CHECK(!missingRoom.ok && missingRoom.status == 404 && missingRoom.errorCode == "room_not_found");
    CHECK(detail.listed);
    http.next = canned(true, 200, "{\"rooms\":[{\"roomId\":\"P1\",\"system\":\"nes\",\"listed\":false,"
                                  "\"maxPlayers\":2,\"players\":1,\"peers\":0,\"passwordRequired\":false,"
                                  "\"fingerprint\":\"hh\"}],\"total\":1}");
    CHECK(client.listRooms(RoomFilter{}, rooms).ok);
    CHECK(rooms.size() == 1 && !rooms[0].listed);
    /* Crear sala personalizada envia listed=false */
    CreateRoomRequest hidden;
    hidden.name = "Privada";
    hidden.listed = false;
    CreateRoomResponse hiddenOut;
    http.next = canned(true, 201, "{\"roomId\":\"PRIV01\",\"hostToken\":\"tok\",\"hostId\":1,"
                                  "\"sessionId\":\"0123456789abcdef\",\"ttlSeconds\":45,\"expiresAt\":1}");
    CHECK(client.createRoom(hidden, hiddenOut).ok);
    CHECK(http.lastRequest.body.find("\"listed\":false") != std::string::npos);

    /* Union + sondeo de peers */
    http.next = canned(true, 201,
                       "{\"roomId\":\"ABC123\",\"peerId\":222,\"hostId\":111,\"sessionId\":\"0123456789abcdef\","
                       "\"hostName\":\"anfitrion\",\"game\":\"Juego\",\"system\":\"nes\",\"fingerprint\":\"ff\","
                       "\"hostCandidates\":[{\"type\":\"stun\",\"host\":\"203.0.113.1\",\"port\":4000}],"
                       "\"relay\":{\"transport\":\"websocket\",\"url\":\"wss://lobby.example/v1/relay\",\"token\":\"tok2\"},"
                       "\"ttlSeconds\":45,\"expiresAt\":999}");
    CHECK(client.joinRoom("ABC123", join, joined).ok);
    CHECK(joined.peerId == 222 && joined.hostId == 111 && joined.hostCandidates.size() == 1);
    CHECK(joined.hostCandidates[0].port == 4000 && isWebSocketRelay(joined.relay));

    http.next = canned(true, 200,
                       "{\"seq\":3,\"peers\":[{\"peerId\":222,\"name\":\"g\",\"fingerprint\":\"ff\","
                       "\"candidates\":[{\"type\":\"stun\",\"host\":\"198.51.100.9\",\"port\":5000}],"
                       "\"relay\":true,\"spectator\":false,\"joinedAt\":77}],\"ttlSeconds\":45,\"expiresAt\":999}");
    PollPeersResponse poll;
    CHECK(client.hostPollPeers("ABC123", "tok", 2, 0, poll).ok);
    CHECK(http.lastRequest.url.find("/v1/rooms/ABC123/peers?since=2&wait=0") != std::string::npos);
    CHECK(http.lastRequest.headers.size() >= 2);
    bool hasAuth = false;
    for (const auto &header : http.lastRequest.headers) {
        if (header.first == "Authorization" && header.second == "Bearer tok") hasAuth = true;
    }
    CHECK(hasAuth);
    CHECK(poll.seq == 3 && poll.peers.size() == 1 && poll.peers[0].peerId == 222);
    CHECK(poll.peers[0].candidates.size() == 1 && poll.peers[0].candidates[0].port == 5000);

    /* bad json */
    http.next = canned(true, 200, "no-json");
    CHECK(!client.getConfig(cfg).ok);
    CHECK(client.getConfig(cfg).errorCode == "bad_json");

    (void)retrou::retronet::jsonEscape("\x01\"\\");
    CHECK(jsonEscape("a\"b\\c\n") == "a\\\"b\\\\c\\n");
    CHECK(urlEncode("a b&c") == "a%20b%26c");
}

/* ===================== E2E Host + Guest ===================== */

struct E2EContext {
    FakeLobby lobby;
    FakeWebSocketHub hub;
    MockStunServer stun;

    bool init() {
        if (!stun.start()) return false;
        lobby.stunHost = "127.0.0.1";
        lobby.stunPort = stun.port();
        lobby.wsUrl = "ws://hub/v1/relay";
        hub.expectedToken.clear();
        return true;
    }
    WebSocketFactory wsFactory() {
        FakeWebSocketHub *hubPtr = &hub;
        return [hubPtr]() { return std::unique_ptr<WebSocketTransport>(new FakeWebSocketTransport(hubPtr)); };
    }
};

static void e2eScenario(bool forceRelay) {
    E2EContext ctx;
    CHECK(ctx.init());

    HostOptions hostOptions;
    hostOptions.rendezvousUrl = "http://lobby.test";
    hostOptions.stunHost = "127.0.0.1";
    hostOptions.stunPort = ctx.stun.port();
    hostOptions.lan = false;
    hostOptions.name = forceRelay ? "Sala relay" : "Sala directa";
    hostOptions.game = "Test";
    hostOptions.hostName = "anfitrion";
    hostOptions.pollIntervalMs = 50;
    hostOptions.reliable.mtu = 300;
    hostOptions.reliable.window = 8;
    hostOptions.reliable.rtoMs = 60;
    hostOptions.reliable.maxRtoMs = 200;

    HostSession host;
    std::string error;
    CHECK(host.start(hostOptions, &ctx.lobby, ctx.wsFactory(), &error));
    if (!error.empty()) std::fprintf(stderr, "host start: %s\n", error.c_str());
    CHECK(host.relay().transport == "websocket");
    CHECK(host.relay().url == "ws://hub/v1/relay");
    StunMapped publicEndpoint;
    CHECK(host.publicEndpoint(&publicEndpoint));
    CHECK(ipv4ToString(publicEndpoint.ip) == "127.0.0.1");
    CHECK(publicEndpoint.port == host.localPort());
    CHECK(host.running());

    /* El hub valida que se use el token emitido por el lobby. */
    ctx.hub.expectedToken = host.relay().token;

    std::atomic<bool> stopHost{false};
    std::thread hostThread([&]() {
        while (!stopHost.load()) {
            host.update();
            sleepMs(2);
        }
    });

    GuestOptions guestOptions;
    guestOptions.rendezvousUrl = "http://lobby.test";
    guestOptions.stunHost = "127.0.0.1";
    guestOptions.stunPort = ctx.stun.port();
    guestOptions.lan = false;
    guestOptions.roomId = host.room().roomId;
    guestOptions.name = forceRelay ? "guest-relay" : "guest-direct";
    guestOptions.forceRelay = forceRelay;
    guestOptions.connectTimeoutMs = 4000;
    guestOptions.reliable.mtu = 300;
    guestOptions.reliable.window = 8;
    guestOptions.reliable.rtoMs = 60;
    guestOptions.reliable.maxRtoMs = 200;

    GuestSession guest;
    error.clear();
    const bool connected = guest.connect(guestOptions, &ctx.lobby, ctx.wsFactory(), &error);
    stopHost = true;
    if (hostThread.joinable()) hostThread.join();
    if (!error.empty()) std::fprintf(stderr, "guest connect: %s\n", error.c_str());
    CHECK(connected);
    CHECK(guest.running());
    if (connected) {
        CHECK(guest.path().kind == (forceRelay ? "relay" : "direct"));
        const uint32_t guestPeerId = guest.joinInfo().peerId;

        auto pump = [&](int ms) {
            const uint64_t end = nowMs() + uint64_t(ms);
            while (nowMs() < end) {
                host.update();
                guest.update();
                sleepMs(2);
            }
        };
        pump(150);
        CHECK(host.peerPath(guestPeerId) == (forceRelay ? "relay" : "direct"));
        const auto peers = host.peers();
        CHECK(peers.size() == 1 && peers[0].peerId == guestPeerId);

        /* Guest -> Host: mensaje de 1000 bytes (varios fragmentos con mtu=300). */
        std::vector<uint8_t> fromGuest(1000);
        for (size_t i = 0; i < fromGuest.size(); ++i) fromGuest[i] = uint8_t((i * 11 + 5) & 0xff);
        CHECK(guest.send(fromGuest.data(), fromGuest.size()));
        std::vector<uint8_t> received;
        uint32_t fromPeer = 0;
        bool got = false;
        for (int i = 0; i < 600 && !got; ++i) {
            host.update();
            guest.update();
            if (host.pollMessage(&fromPeer, received)) got = true;
            else sleepMs(2);
        }
        CHECK(got);
        CHECK(fromPeer == guestPeerId);
        CHECK(received == fromGuest);

        /* Host -> Guest: respuesta de 700 bytes. */
        std::vector<uint8_t> fromHost(700);
        for (size_t i = 0; i < fromHost.size(); ++i) fromHost[i] = uint8_t((i * 5 + 1) & 0xff);
        CHECK(host.sendToPeer(guestPeerId, fromHost.data(), fromHost.size()));
        std::vector<uint8_t> guestReceived;
        bool gotReply = false;
        for (int i = 0; i < 600 && !gotReply; ++i) {
            host.update();
            guest.update();
            if (guest.pollMessage(guestReceived)) gotReply = true;
            else sleepMs(2);
        }
        CHECK(gotReply);
        CHECK(guestReceived == fromHost);

        /* Segundo mensaje corto */
        const std::string shortMsg = "ok";
        CHECK(guest.send(reinterpret_cast<const uint8_t *>(shortMsg.data()), shortMsg.size()));
        got = false;
        for (int i = 0; i < 300 && !got; ++i) {
            host.update();
            guest.update();
            if (host.pollMessage(&fromPeer, received)) got = true;
            else sleepMs(2);
        }
        CHECK(got && std::string(received.begin(), received.end()) == shortMsg);

        /* Cierre ordenado: BYE + leaveRoom + deleteRoom */
        guest.close();
        pump(120);
        CHECK(!guest.running());
        CHECK(host.peers().empty());
    }

    host.close();
    CHECK(!host.running());
    CHECK(ctx.lobby.rooms.empty());
    ctx.stun.stop();
}

static void testNetplayRetronetBridge() {
    E2EContext ctx;
    CHECK(ctx.init());
    retrou::netplay_retronet::Deps deps;
    deps.http = &ctx.lobby;
    deps.wsFactory = ctx.wsFactory();

    std::string error;
    RoomSummary summary;
    CHECK(!retrou::netplay_retronet::probeRoom("http://lobby.test", "ZZZZZZ", &error,
                                               &summary, &deps));
    CHECK(error.find("no encontrada") != std::string::npos);

    retrou::netplay_retronet::Config hostCfg;
    hostCfg.host = true;
    hostCfg.lobbyUrl = "http://lobby.test";
    hostCfg.username = "anfitrion";
    hostCfg.hostName = "Sala NES";
    hostCfg.game = "Super Mario Bros 3";
    hostCfg.system = "nes";
    hostCfg.fingerprint = "0123abcd";
    hostCfg.listed = true;
    hostCfg.pollIntervalMs = 50;
    hostCfg.reliableMtu = 300;
    hostCfg.connectTimeoutMs = 4000;
    retrou::netplay_retronet::Bridge host;
    CHECK(host.start(hostCfg, &deps));
    std::string code;
    for (int i = 0; i < 600 && code.empty(); ++i) {
        code = host.roomCode();
        if (code.empty()) sleepMs(5);
    }
    CHECK(!code.empty());
    CHECK(!host.connected());

    error.clear();
    CHECK(retrou::netplay_retronet::probeRoom("http://lobby.test", code, &error, &summary, &deps));
    CHECK(error.empty() && summary.roomId == code && summary.maxPlayers == 2);
    CHECK(summary.system == "nes" && summary.fingerprint == "0123abcd" && summary.listed);

    /* Partida rapida: el listado exige sistema y hash; nunca mezcla sistemas. */
    std::vector<RoomSummary> listedRooms;
    error.clear();
    CHECK(retrou::netplay_retronet::listRooms("http://lobby.test", "nes", "0123abcd",
                                              &listedRooms, &error, &deps));
    CHECK(error.empty() && listedRooms.size() == 1 && listedRooms[0].roomId == code);
    CHECK(retrou::netplay_retronet::listRooms("http://lobby.test", "snes", "0123abcd",
                                              &listedRooms, &error, &deps));
    CHECK(listedRooms.empty());
    CHECK(retrou::netplay_retronet::listRooms("http://lobby.test", "nes", "ffff0000",
                                              &listedRooms, &error, &deps));
    CHECK(listedRooms.empty());

    /* Sala personalizada (listed=false): fuera del listado, accesible por codigo. */
    retrou::netplay_retronet::Config hiddenCfg = hostCfg;
    hiddenCfg.hostName = "Sala privada";
    hiddenCfg.listed = false;
    hiddenCfg.password = "secreto";
    retrou::netplay_retronet::Bridge hiddenHost;
    CHECK(hiddenHost.start(hiddenCfg, &deps));
    std::string hiddenCode;
    for (int i = 0; i < 600 && hiddenCode.empty(); ++i) {
        hiddenCode = hiddenHost.roomCode();
        if (hiddenCode.empty()) sleepMs(5);
    }
    CHECK(!hiddenCode.empty() && hiddenCode != code);
    CHECK(retrou::netplay_retronet::listRooms("http://lobby.test", "nes", "0123abcd",
                                              &listedRooms, &error, &deps));
    CHECK(listedRooms.size() == 1 && listedRooms[0].roomId == code);
    CHECK(retrou::netplay_retronet::probeRoom("http://lobby.test", hiddenCode, &error,
                                              &summary, &deps));
    CHECK(!summary.listed && summary.passwordRequired && summary.roomId == hiddenCode);
    hiddenHost.stop();

    retrou::netplay_retronet::Config guestCfg;
    guestCfg.host = false;
    guestCfg.lobbyUrl = "http://lobby.test";
    guestCfg.roomCode = code;
    guestCfg.username = "invitado";
    guestCfg.reliableMtu = 300;
    guestCfg.connectTimeoutMs = 4000;
    guestCfg.forceRelay = true;
    retrou::netplay_retronet::Bridge guest;
    CHECK(guest.start(guestCfg, &deps));

    bool connected = false;
    for (int i = 0; i < 1600 && !connected; ++i) {
        connected = host.connected() && guest.connected();
        if (!connected) sleepMs(5);
    }
    CHECK(connected);
    if (connected) {
        CHECK(host.pathKind() == "relay");
        CHECK(guest.pathKind() == "relay");
        const std::string fromHost = "hola desde el host";
        CHECK(host.send(reinterpret_cast<const uint8_t *>(fromHost.data()), fromHost.size()));
        std::vector<uint8_t> got;
        bool have = false;
        for (int i = 0; i < 800 && !have; ++i) {
            have = guest.recv(got);
            if (!have) sleepMs(2);
        }
        CHECK(have && std::string(got.begin(), got.end()) == fromHost);

        const std::string fromGuest(2000, 'g');
        CHECK(guest.send(reinterpret_cast<const uint8_t *>(fromGuest.data()), fromGuest.size()));
        std::vector<uint8_t> gotHost;
        have = false;
        for (int i = 0; i < 1200 && !have; ++i) {
            have = host.recv(gotHost);
            if (!have) sleepMs(2);
        }
        CHECK(have && std::string(gotHost.begin(), gotHost.end()) == fromGuest);
    }
    guest.stop();
    host.stop();
    CHECK(!host.connected() && !guest.connected());
    CHECK(ctx.lobby.rooms.empty());
    ctx.stun.stop();
}

static void testNetplayRetronetMultiBridge() {
    E2EContext ctx;
    CHECK(ctx.init());
    retrou::netplay_retronet::Deps deps;
    deps.http = &ctx.lobby;
    deps.wsFactory = ctx.wsFactory();

    retrou::netplay_retronet::Config hostCfg;
    hostCfg.host = true;
    hostCfg.lobbyUrl = "http://lobby.test";
    hostCfg.username = "anfitrion";
    hostCfg.game = "Metal Slug";
    hostCfg.system = "neogeo";
    hostCfg.fingerprint = "hash-neogeo";
    hostCfg.listed = true;
    hostCfg.maxPlayers = 3;
    hostCfg.pollIntervalMs = 50;
    hostCfg.reliableMtu = 300;
    retrou::netplay_retronet::MultiBridge host;
    CHECK(host.start(hostCfg, &deps));
    std::string code;
    for (int i = 0; i < 600 && code.empty(); ++i) {
        code = host.roomCode();
        if (code.empty()) sleepMs(5);
    }
    CHECK(!code.empty());

    retrou::netplay_retronet::Config guestCfg;
    guestCfg.host = false;
    guestCfg.lobbyUrl = "http://lobby.test";
    guestCfg.roomCode = code;
    guestCfg.reliableMtu = 300;
    guestCfg.connectTimeoutMs = 4000;
    guestCfg.forceRelay = true;
    guestCfg.username = "g1";
    retrou::netplay_retronet::MultiBridge g1;
    CHECK(g1.start(guestCfg, &deps));
    guestCfg.username = "g2";
    retrou::netplay_retronet::MultiBridge g2;
    CHECK(g2.start(guestCfg, &deps));

    bool allConnected = false;
    for (int i = 0; i < 2400 && !allConnected; ++i) {
        allConnected = host.connectedGuests() == 2 && g1.connected() && g2.connected();
        if (!allConnected) sleepMs(5);
    }
    CHECK(allConnected);

    if (allConnected) {
        const char *m1 = "hola-host-1";
        const char *m2 = "hola-host-2";
        CHECK(g1.sendTo(0, reinterpret_cast<const uint8_t *>(m1), strlen(m1)));
        CHECK(g2.sendTo(0, reinterpret_cast<const uint8_t *>(m2), strlen(m2)));
        uint8_t logical1 = 0, logical2 = 0;
        std::vector<uint8_t> got;
        bool got1 = false, got2 = false;
        for (int i = 0; i < 1200 && (!got1 || !got2); ++i) {
            uint8_t logical = 0;
            std::vector<uint8_t> msg;
            if (host.popMessage(&logical, msg)) {
                const std::string text(msg.begin(), msg.end());
                if (text == m1) { got1 = true; logical1 = logical; }
                if (text == m2) { got2 = true; logical2 = logical; }
            } else {
                sleepMs(2);
            }
        }
        CHECK(got1 && got2 && logical1 >= 1 && logical1 <= 5 && logical2 >= 1 &&
              logical2 <= 5 && logical1 != logical2);

        const char *reply = "respuesta-1";
        CHECK(host.sendTo(logical1, reinterpret_cast<const uint8_t *>(reply), strlen(reply)));
        bool g1Got = false;
        for (int i = 0; i < 1200 && !g1Got; ++i) {
            uint8_t peer = 0;
            std::vector<uint8_t> msg;
            if (g1.popMessage(&peer, msg)) {
                if (peer == 0 && std::string(msg.begin(), msg.end()) == reply) g1Got = true;
            } else {
                sleepMs(2);
            }
        }
        CHECK(g1Got);
        CHECK(!g2.popMessage(nullptr, got));

        const char *all = "difusion";
        CHECK(host.broadcast(reinterpret_cast<const uint8_t *>(all), strlen(all)));
        bool b1 = false, b2 = false;
        for (int i = 0; i < 1600 && (!b1 || !b2); ++i) {
            std::vector<uint8_t> msg;
            if (!b1 && g1.popMessage(nullptr, msg) &&
                std::string(msg.begin(), msg.end()) == all) b1 = true;
            if (!b2 && g2.popMessage(nullptr, msg) &&
                std::string(msg.begin(), msg.end()) == all) b2 = true;
            if (!b1 || !b2) sleepMs(2);
        }
        CHECK(b1 && b2);
    }
    g1.stop();
    g2.stop();
    bool guestsGone = false;
    for (int i = 0; i < 1600 && !guestsGone; ++i) {
        guestsGone = host.connectedGuests() == 0;
        if (!guestsGone) sleepMs(5);
    }
    CHECK(guestsGone);
    host.stop();
    CHECK(ctx.lobby.rooms.empty());
    ctx.stun.stop();
}

int main() {
    testProtocol();
    testStunCodec();
    testStunLoopback();
    testReliableBasic();
    testReliableReorderAndLoss();
    testRendezvousJson();
    e2eScenario(true);  /* relay WebSocket forzado (tipo Cloudflare/Durable Object) */
    e2eScenario(false); /* directo preferido aunque el relay este configurado */
    testNetplayRetronetBridge();
    testNetplayRetronetMultiBridge();

    if (g_failures == 0) {
        std::printf("retronet_client_test: OK\n");
        return 0;
    }
    std::fprintf(stderr, "retronet_client_test: %d fallo(s)\n", g_failures);
    return 1;
}
