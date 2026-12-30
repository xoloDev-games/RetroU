/*
 * rn_protocol.hpp - Codec del protocolo RetroNet (paquetes RN sobre UDP/WS).
 *
 * Cabecera de 24 bytes big-endian, identica a protocol.js:
 *   0..1 magic "RN", 2 version=1, 3 type,
 *   4..11 sessionId (8 bytes), 12..15 senderId, 16..19 targetId,
 *   20..21 payloadLen, 22..23 flags, 24.. payload.
 * Implementacion portable C++17 sin dependencias (host y WUT).
 */

#ifndef RETROU_RETRONET_PROTOCOL_HPP
#define RETROU_RETRONET_PROTOCOL_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace retrou {
namespace retronet {

constexpr size_t kRnHeaderSize = 24;
constexpr size_t kMaxPacketSize = 1400;
constexpr size_t kMaxPayloadSize = kMaxPacketSize - kRnHeaderSize;
constexpr size_t kRelayTokenSize = 16;
constexpr size_t kSessionIdSize = 8;

enum class PacketType : uint8_t {
    Punch = 1,
    PunchAck = 2,
    Data = 3,
    Keepalive = 4,
    Bye = 5,
    Bind = 6
};

struct Packet {
    uint8_t type = 0;
    uint8_t sessionId[kSessionIdSize] = {};
    uint32_t senderId = 0;
    uint32_t targetId = 0;
    uint16_t flags = 0;
    std::vector<uint8_t> payload;
};

struct Candidate {
    std::string type; /* lan | stun | upnp | other */
    std::string host;
    uint16_t port = 0;
};

bool encodePacket(const Packet &packet, std::vector<uint8_t> &out);
bool decodePacket(const uint8_t *data, size_t len, Packet &out);

bool sessionIdFromHex(const std::string &hex, uint8_t out[kSessionIdSize]);
std::string sessionIdToHex(const uint8_t id[kSessionIdSize]);
std::string bytesToHex(const uint8_t *data, size_t len);
bool hexToBytes(const std::string &hex, std::vector<uint8_t> &out);

uint32_t randomId32();
void randomBytes(uint8_t *out, size_t len);
std::string randomHex(size_t bytes);

inline uint32_t readU32(const uint8_t *p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
           (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}
inline uint16_t readU16(const uint8_t *p) {
    return uint16_t((uint16_t(p[0]) << 8) | uint16_t(p[1]));
}
inline void writeU32(uint8_t *p, uint32_t v) {
    p[0] = uint8_t(v >> 24);
    p[1] = uint8_t(v >> 16);
    p[2] = uint8_t(v >> 8);
    p[3] = uint8_t(v);
}
inline void writeU16(uint8_t *p, uint16_t v) {
    p[0] = uint8_t(v >> 8);
    p[1] = uint8_t(v);
}

} /* namespace retronet */
} /* namespace retrou */

#endif /* RETROU_RETRONET_PROTOCOL_HPP */
