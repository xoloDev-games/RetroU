/*
 * rn_stun.hpp - STUN minimo (RFC 5389, IPv4): Binding Request / Success.
 * El cliente usa el mismo UdpSocket que luego se emplea para hole punching.
 */

#ifndef RETROU_RETRONET_STUN_HPP
#define RETROU_RETRONET_STUN_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "rn_net.hpp"

namespace retrou {
namespace retronet {

constexpr uint32_t kStunMagicCookie = 0x2112a442u;
constexpr uint16_t kStunBindingRequest = 0x0001;
constexpr uint16_t kStunBindingSuccess = 0x0101;
constexpr uint16_t kStunBindingError = 0x0111;

struct StunMapped {
    uint32_t ip = 0; /* orden de host */
    uint16_t port = 0;
};

bool buildStunBindingRequest(const uint8_t txid[12], std::vector<uint8_t> &out);
bool buildStunBindingResponse(const uint8_t txid[12], uint32_t ip, uint16_t port,
                              std::vector<uint8_t> &out);
bool parseStunBindingResponse(const uint8_t *data, size_t len, const uint8_t txid[12],
                              StunMapped &out, bool *isError = nullptr);

/* Consulta STUN de forma bloqueante con timeouts cortos sobre un socket abierto. */
bool stunQuery(UdpSocket &socket, uint32_t serverIp, uint16_t serverPort, int timeoutMs,
               int retries, StunMapped &out, uint32_t *rttMs = nullptr,
               std::string *error = nullptr);

} /* namespace retronet */
} /* namespace retrou */

#endif /* RETROU_RETRONET_STUN_HPP */
