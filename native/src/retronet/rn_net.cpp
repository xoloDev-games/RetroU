#include "rn_net.hpp"

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#ifdef __WUT__
#include <coreinit/time.h>
#include <coreinit/thread.h>
#include "../netplay_socket_lib.hpp"
#endif
#endif

namespace retrou {
namespace retronet {
namespace {

#ifdef _WIN32
bool ensureWinsock() {
    static const bool ready = []() {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return ready;
}
using NativeSocket = SOCKET;
constexpr NativeSocket kInvalidSocket = INVALID_SOCKET;
#else
using NativeSocket = int;
constexpr NativeSocket kInvalidSocket = -1;
#endif

NativeSocket nativeFromInt(intptr_t value) {
    return static_cast<NativeSocket>(value);
}

bool setNonBlockingNative(NativeSocket fd, bool enabled) {
#ifdef _WIN32
    u_long mode = enabled ? 1 : 0;
    return ioctlsocket(fd, FIONBIO, &mode) == 0;
#else
    const int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return false;
    const int next = enabled ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK);
    return fcntl(fd, F_SETFL, next) == 0;
#endif
}

} /* namespace */

uint64_t nowMs() {
#ifdef _WIN32
    return uint64_t(GetTickCount64());
#elif defined(__WUT__)
    return uint64_t(OSTicksToMilliseconds(OSGetSystemTime()));
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return uint64_t(ts.tv_sec) * 1000ULL + uint64_t(ts.tv_nsec) / 1000000ULL;
#endif
}

void sleepMs(int ms) {
    if (ms <= 0) return;
#ifdef _WIN32
    Sleep(static_cast<DWORD>(ms));
#elif defined(__WUT__)
    const OSTime ticks = OSMillisecondsToTicks(static_cast<uint32_t>(ms));
    OSSleepTicks(ticks > 0 ? ticks : 1);
#else
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long(ms % 1000)) * 1000000L;
    nanosleep(&ts, nullptr);
#endif
}

bool parseIpv4(const std::string &text, uint32_t &outIp) {
    in_addr addr;
    if (inet_pton(AF_INET, text.c_str(), &addr) != 1) return false;
    outIp = ntohl(addr.s_addr);
    return true;
}

std::string ipv4ToString(uint32_t ip) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%u.%u.%u.%u",
                  (ip >> 24) & 0xff, (ip >> 16) & 0xff, (ip >> 8) & 0xff, ip & 0xff);
    return std::string(buffer);
}

bool resolveIpv4(const std::string &host, uint32_t &outIp) {
    if (parseIpv4(host, outIp)) return true;
#ifdef _WIN32
    if (!ensureWinsock()) return false;
#endif
    addrinfo hints;
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo *result = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &result) != 0 || !result) return false;
    bool ok = false;
    for (addrinfo *it = result; it; it = it->ai_next) {
        if (it->ai_family == AF_INET && it->ai_addr) {
            outIp = ntohl(reinterpret_cast<sockaddr_in *>(it->ai_addr)->sin_addr.s_addr);
            ok = true;
            break;
        }
    }
    freeaddrinfo(result);
    return ok;
}

UdpSocket::UdpSocket() = default;

UdpSocket::~UdpSocket() {
    close();
}

bool UdpSocket::open(uint16_t port) {
    close();
#ifdef _WIN32
    if (!ensureWinsock()) return false;
#elif defined(__WUT__)
    netplay_socket_lib::acquire();
#endif
    const NativeSocket fd = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd == kInvalidSocket) {
#ifdef __WUT__
        netplay_socket_lib::release();
#endif
        return false;
    }
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    if (::bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0) {
#ifdef _WIN32
        closesocket(fd);
#else
        ::close(fd);
#endif
#ifdef __WUT__
        netplay_socket_lib::release();
#endif
        return false;
    }
    setNonBlockingNative(fd, true);
    fd_ = static_cast<intptr_t>(fd);
    return true;
}

void UdpSocket::close() {
    if (fd_ < 0) return;
    const NativeSocket fd = nativeFromInt(fd_);
#ifdef _WIN32
    closesocket(fd);
#else
    ::close(fd);
#endif
#ifdef __WUT__
    netplay_socket_lib::release();
#endif
    fd_ = -1;
}

uint16_t UdpSocket::localPort() const {
    if (fd_ < 0) return 0;
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
#ifdef _WIN32
    int len = sizeof(addr);
#else
    socklen_t len = sizeof(addr);
#endif
    if (getsockname(nativeFromInt(fd_), reinterpret_cast<sockaddr *>(&addr), &len) != 0) return 0;
    return ntohs(addr.sin_port);
}

bool UdpSocket::setNonBlocking(bool enabled) {
    if (fd_ < 0) return false;
    return setNonBlockingNative(nativeFromInt(fd_), enabled);
}

bool UdpSocket::sendTo(uint32_t ip, uint16_t port, const void *data, size_t len) {
    if (fd_ < 0 || !data || len == 0) return false;
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(ip);
    addr.sin_port = htons(port);
    const int sent = static_cast<int>(::sendto(nativeFromInt(fd_), static_cast<const char *>(data),
                                               static_cast<int>(len), 0,
                                               reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)));
    return sent == static_cast<int>(len);
}

bool UdpSocket::sendTo(const std::string &ip, uint16_t port, const void *data, size_t len) {
    uint32_t address = 0;
    if (!resolveIpv4(ip, address)) return false;
    return sendTo(address, port, data, len);
}

int UdpSocket::recvFrom(void *buffer, size_t capacity, uint32_t *fromIp, uint16_t *fromPort) {
    if (fd_ < 0 || !buffer || capacity == 0) return -1;
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
#ifdef _WIN32
    int len = sizeof(addr);
#else
    socklen_t len = sizeof(addr);
#endif
    const int got = static_cast<int>(::recvfrom(nativeFromInt(fd_), static_cast<char *>(buffer),
                                                static_cast<int>(capacity), 0,
                                                reinterpret_cast<sockaddr *>(&addr), &len));
    if (got < 0) {
#ifdef _WIN32
        const int err = WSAGetLastError();
        if (err == WSAEWOULDBLOCK || err == WSAECONNRESET) return 0;
#else
        if (errno == EAGAIN || errno == EWOULDBLOCK) return 0;
#endif
        return -1;
    }
    if (fromIp) *fromIp = ntohl(addr.sin_addr.s_addr);
    if (fromPort) *fromPort = ntohs(addr.sin_port);
    return got;
}

int UdpSocket::recvFrom(void *buffer, size_t capacity, std::string *fromIp, uint16_t *fromPort) {
    uint32_t ip = 0;
    uint16_t port = 0;
    const int got = recvFrom(buffer, capacity, &ip, &port);
    if (got > 0) {
        if (fromIp) *fromIp = ipv4ToString(ip);
        if (fromPort) *fromPort = port;
    }
    return got;
}

uint32_t localIpv4For(uint32_t remoteIp, uint16_t remotePort) {
#ifdef _WIN32
    if (!ensureWinsock()) return 0;
#elif defined(__WUT__)
    netplay_socket_lib::acquire();
#endif
    const NativeSocket fd = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd == kInvalidSocket) {
#ifdef __WUT__
        netplay_socket_lib::release();
#endif
        return 0;
    }
    sockaddr_in remote;
    std::memset(&remote, 0, sizeof(remote));
    remote.sin_family = AF_INET;
    remote.sin_addr.s_addr = htonl(remoteIp);
    remote.sin_port = htons(remotePort);
    uint32_t local = 0;
    if (::connect(fd, reinterpret_cast<sockaddr *>(&remote), sizeof(remote)) == 0) {
        sockaddr_in addr;
        std::memset(&addr, 0, sizeof(addr));
#ifdef _WIN32
        int len = sizeof(addr);
#else
        socklen_t len = sizeof(addr);
#endif
        if (getsockname(fd, reinterpret_cast<sockaddr *>(&addr), &len) == 0) {
            local = ntohl(addr.sin_addr.s_addr);
        }
    }
#ifdef _WIN32
    closesocket(fd);
#else
    ::close(fd);
#endif
#ifdef __WUT__
    netplay_socket_lib::release();
#endif
    return local;
}

} /* namespace retronet */
} /* namespace retrou */
