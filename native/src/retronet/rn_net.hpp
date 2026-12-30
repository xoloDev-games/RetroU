/*
 * rn_net.hpp - Utilidades de red portables (Wii U/WUT, Windows, POSIX).
 * UDP no bloqueante con la misma semantica que el cliente JS.
 */

#ifndef RETROU_RETRONET_NET_HPP
#define RETROU_RETRONET_NET_HPP

#include <cstddef>
#include <cstdint>
#include <string>

namespace retrou {
namespace retronet {

uint64_t nowMs();
void sleepMs(int ms);

/* Resuelve un hostname o IPv4 a uint32 en orden de host (a.b.c.d como 0xAABBCCDD). */
bool resolveIpv4(const std::string &host, uint32_t &outIp);
std::string ipv4ToString(uint32_t ip);
bool parseIpv4(const std::string &text, uint32_t &outIp);

class UdpSocket {
public:
    UdpSocket();
    ~UdpSocket();
    UdpSocket(const UdpSocket &) = delete;
    UdpSocket &operator=(const UdpSocket &) = delete;

    bool open(uint16_t port = 0);
    void close();
    bool isOpen() const { return fd_ >= 0; }
    uint16_t localPort() const;
    bool setNonBlocking(bool enabled);

    bool sendTo(uint32_t ip, uint16_t port, const void *data, size_t len);
    bool sendTo(const std::string &ip, uint16_t port, const void *data, size_t len);

    /* >0 bytes recibidos; 0 si no hay datos (no bloqueante); <0 error. */
    int recvFrom(void *buffer, size_t capacity, uint32_t *fromIp, uint16_t *fromPort);
    int recvFrom(void *buffer, size_t capacity, std::string *fromIp, uint16_t *fromPort);

private:
    intptr_t fd_ = -1;
};

/* IP local que el sistema usaria para salir hacia remoteIp:port (0 si falla). */
uint32_t localIpv4For(uint32_t remoteIp, uint16_t remotePort);

} /* namespace retronet */
} /* namespace retrou */

#endif /* RETROU_RETRONET_NET_HPP */
