#include "rn_protocol.hpp"

#include <chrono>
#include <cstring>
#include <mutex>

namespace retrou {
namespace retronet {
namespace {

bool validType(uint8_t type) {
    return type >= uint8_t(PacketType::Punch) && type <= uint8_t(PacketType::Bind);
}

uint64_t seedValue() {
    /* Sin std::random_device ni TLS: WUT/elf2rpl no soporta relocaciones TLS.
     * La entropia viene del reloj y de la direccion de una variable local. */
    uint64_t value = uint64_t(std::chrono::steady_clock::now().time_since_epoch().count());
    value ^= reinterpret_cast<uintptr_t>(&value) << 17;
    value ^= 0xa0761d6478bd642fULL;
    return value;
}

uint64_t nextRandom64() {
    /* PPC32 no tiene atomicos de 64 bits; contador protegido por mutex. */
    static std::mutex counterMutex;
    static uint64_t counter = 0;
    uint64_t c = 0;
    {
        std::lock_guard<std::mutex> lock(counterMutex);
        c = counter++;
    }
    uint64_t z = seedValue() ^ (c * 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

int hexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

} /* namespace */

bool encodePacket(const Packet &packet, std::vector<uint8_t> &out) {
    if (!validType(packet.type)) return false;
    if (packet.senderId == 0) return false;
    if (packet.payload.size() > kMaxPayloadSize) return false;
    out.assign(kRnHeaderSize + packet.payload.size(), 0);
    out[0] = 0x52; /* R */
    out[1] = 0x4e; /* N */
    out[2] = 1;
    out[3] = packet.type;
    std::memcpy(out.data() + 4, packet.sessionId, kSessionIdSize);
    writeU32(out.data() + 12, packet.senderId);
    writeU32(out.data() + 16, packet.targetId);
    writeU16(out.data() + 20, uint16_t(packet.payload.size()));
    writeU16(out.data() + 22, packet.flags);
    if (!packet.payload.empty()) {
        std::memcpy(out.data() + kRnHeaderSize, packet.payload.data(), packet.payload.size());
    }
    return true;
}

bool decodePacket(const uint8_t *data, size_t len, Packet &out) {
    if (!data || len < kRnHeaderSize || len > kMaxPacketSize) return false;
    if (data[0] != 0x52 || data[1] != 0x4e || data[2] != 1) return false;
    if (!validType(data[3])) return false;
    const uint16_t payloadLen = readU16(data + 20);
    if (payloadLen > kMaxPayloadSize) return false;
    if (len != kRnHeaderSize + size_t(payloadLen)) return false;
    out.type = data[3];
    std::memcpy(out.sessionId, data + 4, kSessionIdSize);
    out.senderId = readU32(data + 12);
    out.targetId = readU32(data + 16);
    out.flags = readU16(data + 22);
    out.payload.assign(data + kRnHeaderSize, data + kRnHeaderSize + payloadLen);
    return true;
}

bool sessionIdFromHex(const std::string &hex, uint8_t out[kSessionIdSize]) {
    if (hex.size() != kSessionIdSize * 2) return false;
    for (size_t i = 0; i < kSessionIdSize; ++i) {
        const int hi = hexNibble(hex[i * 2]);
        const int lo = hexNibble(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = uint8_t((hi << 4) | lo);
    }
    return true;
}

std::string sessionIdToHex(const uint8_t id[kSessionIdSize]) {
    return bytesToHex(id, kSessionIdSize);
}

std::string bytesToHex(const uint8_t *data, size_t len) {
    static const char *digits = "0123456789abcdef";
    std::string out;
    out.resize(len * 2);
    for (size_t i = 0; i < len; ++i) {
        out[i * 2] = digits[data[i] >> 4];
        out[i * 2 + 1] = digits[data[i] & 0x0f];
    }
    return out;
}

bool hexToBytes(const std::string &hex, std::vector<uint8_t> &out) {
    if (hex.size() % 2 != 0) return false;
    out.resize(hex.size() / 2);
    for (size_t i = 0; i < out.size(); ++i) {
        const int hi = hexNibble(hex[i * 2]);
        const int lo = hexNibble(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = uint8_t((hi << 4) | lo);
    }
    return true;
}

uint32_t randomId32() {
    for (;;) {
        const uint32_t value = uint32_t(nextRandom64());
        if (value != 0) return value;
    }
}

void randomBytes(uint8_t *out, size_t len) {
    size_t offset = 0;
    while (offset < len) {
        const uint64_t value = nextRandom64();
        const size_t chunk = (len - offset < 8) ? (len - offset) : 8;
        std::memcpy(out + offset, &value, chunk);
        offset += chunk;
    }
}

std::string randomHex(size_t bytes) {
    std::vector<uint8_t> buffer(bytes);
    if (!buffer.empty()) randomBytes(buffer.data(), buffer.size());
    return bytesToHex(buffer.data(), buffer.size());
}

} /* namespace retronet */
} /* namespace retrou */
