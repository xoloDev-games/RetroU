#include "rn_stun.hpp"

#include <cstring>

#include "rn_protocol.hpp"

namespace retrou {
namespace retronet {
namespace {

constexpr uint16_t kAttrMappedAddress = 0x0001;
constexpr uint16_t kAttrXorMappedAddress = 0x0020;
constexpr uint16_t kAttrSoftware = 0x8022;

void appendAttr(std::vector<uint8_t> &out, uint16_t type, const uint8_t *value, size_t len) {
    const size_t start = out.size();
    out.resize(start + 4 + len);
    writeU16(out.data() + start, type);
    writeU16(out.data() + start + 2, uint16_t(len));
    if (len) std::memcpy(out.data() + start + 4, value, len);
    while ((out.size() - start) % 4 != 0) out.push_back(0);
}

void writeMessageHeader(std::vector<uint8_t> &out, uint16_t type, size_t bodyLen,
                        const uint8_t txid[12]) {
    out.resize(20);
    writeU16(out.data(), type);
    writeU16(out.data() + 2, uint16_t(bodyLen));
    writeU32(out.data() + 4, kStunMagicCookie);
    std::memcpy(out.data() + 8, txid, 12);
}

} /* namespace */

bool buildStunBindingRequest(const uint8_t txid[12], std::vector<uint8_t> &out) {
    out.clear();
    writeMessageHeader(out, kStunBindingRequest, 0, txid);
    return true;
}

bool buildStunBindingResponse(const uint8_t txid[12], uint32_t ip, uint16_t port,
                              std::vector<uint8_t> &out) {
    out.clear();
    writeMessageHeader(out, kStunBindingSuccess, 0, txid);

    uint8_t xorValue[8];
    xorValue[0] = 0;
    xorValue[1] = 0x01; /* IPv4 */
    writeU16(xorValue + 2, uint16_t(port ^ uint16_t(kStunMagicCookie >> 16)));
    writeU32(xorValue + 4, ip ^ kStunMagicCookie);
    appendAttr(out, kAttrXorMappedAddress, xorValue, sizeof(xorValue));

    uint8_t plain[8];
    plain[0] = 0;
    plain[1] = 0x01;
    writeU16(plain + 2, port);
    writeU32(plain + 4, ip);
    appendAttr(out, kAttrMappedAddress, plain, sizeof(plain));

    static const char *software = "RetroNet-CPP/0.2";
    appendAttr(out, kAttrSoftware, reinterpret_cast<const uint8_t *>(software), std::strlen(software));

    writeU16(out.data() + 2, uint16_t(out.size() - 20));
    return true;
}

bool parseStunBindingResponse(const uint8_t *data, size_t len, const uint8_t txid[12],
                              StunMapped &out, bool *isError) {
    if (isError) *isError = false;
    if (!data || len < 20) return false;
    if (readU32(data + 4) != kStunMagicCookie) return false;
    if (std::memcmp(data + 8, txid, 12) != 0) return false;
    const uint16_t type = readU16(data);
    if (type == kStunBindingError) {
        if (isError) *isError = true;
        return false;
    }
    if (type != kStunBindingSuccess) return false;
    const size_t bodyLen = readU16(data + 2);
    if (bodyLen % 4 != 0 || 20 + bodyLen > len) return false;

    bool haveMapped = false;
    StunMapped plain{};
    size_t offset = 20;
    const size_t end = 20 + bodyLen;
    while (offset + 4 <= end) {
        const uint16_t attrType = readU16(data + offset);
        const uint16_t attrLen = readU16(data + offset + 2);
        const size_t valueStart = offset + 4;
        if (valueStart + attrLen > end) return false;
        if (attrType == kAttrXorMappedAddress && attrLen >= 8 && data[valueStart + 1] == 0x01) {
            out.port = uint16_t(readU16(data + valueStart + 2) ^ uint16_t(kStunMagicCookie >> 16));
            out.ip = readU32(data + valueStart + 4) ^ kStunMagicCookie;
            haveMapped = true;
        } else if (attrType == kAttrMappedAddress && attrLen >= 8 && data[valueStart + 1] == 0x01) {
            plain.port = readU16(data + valueStart + 2);
            plain.ip = readU32(data + valueStart + 4);
        }
        const size_t padded = attrLen + ((4 - (attrLen % 4)) % 4);
        offset = valueStart + padded;
    }
    if (!haveMapped) {
        if (plain.ip == 0 && plain.port == 0) return false;
        out = plain;
    }
    return true;
}

bool stunQuery(UdpSocket &socket, uint32_t serverIp, uint16_t serverPort, int timeoutMs,
               int retries, StunMapped &out, uint32_t *rttMs, std::string *error) {
    if (!socket.isOpen()) {
        if (error) *error = "stun_socket_no_abierto";
        return false;
    }
    if (timeoutMs <= 0) timeoutMs = 1200;
    if (retries < 0) retries = 0;
    for (int attempt = 0; attempt <= retries; ++attempt) {
        uint8_t txid[12];
        randomBytes(txid, sizeof(txid));
        std::vector<uint8_t> request;
        buildStunBindingRequest(txid, request);
        const uint64_t started = nowMs();
        if (!socket.sendTo(serverIp, serverPort, request.data(), request.size())) {
            if (error) *error = "stun_send_failed";
            continue;
        }
        const uint64_t deadline = started + uint64_t(timeoutMs);
        while (nowMs() < deadline) {
            uint8_t buffer[512];
            uint32_t fromIp = 0;
            uint16_t fromPort = 0;
            const int got = socket.recvFrom(buffer, sizeof(buffer), &fromIp, &fromPort);
            if (got > 0) {
                bool isError = false;
                StunMapped mapped{};
                if (parseStunBindingResponse(buffer, size_t(got), txid, mapped, &isError)) {
                    out = mapped;
                    if (rttMs) *rttMs = uint32_t(nowMs() - started);
                    return true;
                }
                if (isError) {
                    if (error) *error = "stun_error_response";
                    break;
                }
            }
            sleepMs(5);
        }
    }
    if (error) *error = "stun_timeout";
    return false;
}

} /* namespace retronet */
} /* namespace retrou */
