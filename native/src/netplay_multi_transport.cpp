#include "netplay_multi_transport.hpp"

#include <algorithm>
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET mt_socket;
#define MT_INVALID INVALID_SOCKET
#define MT_CLOSE closesocket
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#ifdef __WUT__
#include <nsysnet/_socket.h>
#endif
typedef int mt_socket;
#define MT_INVALID (-1)
#define MT_CLOSE close
#endif

namespace retrou {
namespace netplay_multi {

namespace {

bool would_block()
{
#ifdef _WIN32
    const int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS || e == WSAEALREADY;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS;
#endif
}

int raw_socket(mt_socket fd)
{
#ifdef _WIN32
    return static_cast<int>(fd);
#else
    return fd;
#endif
}

void set_nonblocking(mt_socket fd)
{
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(fd, FIONBIO, &mode);
#elif defined(__WUT__)
    int mode = 1;
    setsockopt(fd, SOL_SOCKET, SO_NBIO, &mode, sizeof(mode));
#else
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
#endif
}

void put32(std::vector<uint8_t> &out, uint32_t v)
{
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(v & 0xFF));
}

uint32_t get32(const uint8_t *p)
{
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

} /* namespace */

MultiTransport::MultiTransport()
{
#ifdef _WIN32
    static bool wsaStarted = false;
    if (!wsaStarted) {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0) wsaStarted = true;
    }
#endif
    for (int i = 0; i < kMaxGuests; ++i) conns_[i].peerId = static_cast<uint8_t>(i + 1);
}

MultiTransport::~MultiTransport()
{
    stop();
}

bool MultiTransport::startHost(int port)
{
    stop();
    host_ = true;
    mt_socket fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == MT_INVALID) return false;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char *>(&one), sizeof(one));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (bind(fd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) != 0 ||
        listen(fd, kMaxGuests) != 0) {
        MT_CLOSE(fd);
        return false;
    }
#ifdef _WIN32
    int len = sizeof(addr);
#else
    socklen_t len = sizeof(addr);
#endif
    getsockname(fd, reinterpret_cast<struct sockaddr *>(&addr), &len);
    boundPort_ = ntohs(addr.sin_port);
    set_nonblocking(fd);
    listenFd_ = raw_socket(fd);
    return true;
}

int MultiTransport::socketNonBlockingConnect(const std::string &host, int port,
                                             bool *inProgress)
{
    *inProgress = false;
    mt_socket fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == MT_INVALID) return -1;
    set_nonblocking(fd);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    addr.sin_addr.s_addr = inet_addr(host.c_str());
    if (addr.sin_addr.s_addr == INADDR_NONE) {
        MT_CLOSE(fd);
        return -1;
    }
    int rc = connect(fd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr));
    if (rc != 0) {
        if (!would_block()) {
            MT_CLOSE(fd);
            return -1;
        }
        *inProgress = true;
    }
    return raw_socket(fd);
}

bool MultiTransport::startGuest(const std::string &host, int port)
{
    stop();
    host_ = false;
    bool inProgress = false;
    const int fd = socketNonBlockingConnect(host, port, &inProgress);
    if (fd < 0) return false;
    guestConn_ = Conn{};
    guestConn_.fd = fd;
    guestConn_.connecting = inProgress;
    return true;
}

void MultiTransport::closeConn(Conn &c)
{
    if (c.fd >= 0) {
#ifdef _WIN32
        MT_CLOSE(static_cast<mt_socket>(c.fd));
#else
        MT_CLOSE(c.fd);
#endif
    }
    c = Conn{};
    c.fd = -1;
}

void MultiTransport::stop()
{
#ifdef RETROU_RETRONET
    if (retronet_) {
        retronet_->stop();
        retronet_.reset();
    }
    pendingRetronetTx_.clear();
    disconnectedPeers_.clear();
#endif
    if (listenFd_ >= 0) {
#ifdef _WIN32
        MT_CLOSE(static_cast<mt_socket>(listenFd_));
#else
        MT_CLOSE(listenFd_);
#endif
    }
    listenFd_ = -1;
    boundPort_ = 0;
    closeConn(guestConn_);
    for (int i = 0; i < kMaxGuests; ++i) {
        closeConn(conns_[i]);
        conns_[i].peerId = static_cast<uint8_t>(i + 1);
    }
    inbox_.clear();
    host_ = false;
    peerId_ = 0;
}

#ifdef RETROU_RETRONET
bool MultiTransport::startHostRetronet(const netplay_retronet::Config &config)
{
    stop();
    host_ = true;
    retronet_.reset(new netplay_retronet::MultiBridge());
    if (!retronet_->start(config, nullptr)) {
        retronet_.reset();
        host_ = false;
        return false;
    }
    return true;
}

bool MultiTransport::startGuestRetronet(const netplay_retronet::Config &config)
{
    stop();
    host_ = false;
    retronet_.reset(new netplay_retronet::MultiBridge());
    if (!retronet_->start(config, nullptr)) {
        retronet_.reset();
        return false;
    }
    return true;
}

std::string MultiTransport::retronetRoomCode() const
{
    return retronet_ ? retronet_->roomCode() : std::string();
}

std::string MultiTransport::retronetPathKind() const
{
    return retronet_ ? retronet_->pathKind() : std::string("none");
}

std::string MultiTransport::retronetError() const
{
    return retronet_ ? retronet_->lastError() : std::string();
}

std::string MultiTransport::retronetStatus() const
{
    return retronet_ ? retronet_->status() : std::string();
}

bool MultiTransport::popDisconnected(uint8_t *peerId)
{
    if (disconnectedPeers_.empty()) return false;
    if (peerId) *peerId = disconnectedPeers_.front();
    disconnectedPeers_.pop_front();
    return true;
}
#endif

int MultiTransport::connectedGuests() const
{
#ifdef RETROU_RETRONET
    if (retronet_) return retronet_->connectedGuests();
#endif
    int n = 0;
    for (int i = 0; i < kMaxGuests; ++i) {
        if (conns_[i].fd >= 0 && !conns_[i].connecting) ++n;
    }
    return n;
}

bool MultiTransport::guestConnected() const
{
#ifdef RETROU_RETRONET
    if (retronet_) return retronet_->connected();
#endif
    return !host_ && guestConn_.fd >= 0 && !guestConn_.connecting;
}

void MultiTransport::acceptNew()
{
    if (!host_ || listenFd_ < 0) return;
    for (;;) {
        struct sockaddr_in from;
        memset(&from, 0, sizeof(from));
#ifdef _WIN32
        int len = sizeof(from);
#else
        socklen_t len = sizeof(from);
#endif
        mt_socket fd = accept(static_cast<mt_socket>(listenFd_),
                              reinterpret_cast<struct sockaddr *>(&from), &len);
        if (fd == MT_INVALID) break;
        set_nonblocking(fd);
        bool placed = false;
        for (int i = 0; i < kMaxGuests; ++i) {
            if (conns_[i].fd < 0) {
                conns_[i] = Conn{};
                conns_[i].fd = raw_socket(fd);
                conns_[i].peerId = static_cast<uint8_t>(i + 1);
                placed = true;
                break;
            }
        }
        if (!placed) {
            MT_CLOSE(fd);
        }
    }
}

void MultiTransport::connectStep()
{
    if (host_ || guestConn_.fd < 0 || !guestConn_.connecting) return;
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
#ifdef _WIN32
    int len = sizeof(addr);
#else
    socklen_t len = sizeof(addr);
#endif
    if (getpeername(static_cast<mt_socket>(guestConn_.fd),
                    reinterpret_cast<struct sockaddr *>(&addr), &len) == 0) {
#if defined(_WIN32) || defined(__WUT__)
        if (send(static_cast<mt_socket>(guestConn_.fd), "", 0, 0) != 0) return;
#endif
        guestConn_.connecting = false;
    }
}

void MultiTransport::serviceConn(Conn &c)
{
    if (c.fd < 0) return;
    /* Flush cola de envio. */
    while (!c.tx.empty()) {
        const auto &front = c.tx.front();
        const char *ptr = reinterpret_cast<const char *>(front.data()) + c.txOffset;
        const size_t left = front.size() - c.txOffset;
        const int n = send(static_cast<mt_socket>(c.fd), ptr, static_cast<int>(left), 0);
        if (n > 0) {
            c.txOffset += static_cast<size_t>(n);
            if (c.txOffset >= front.size()) {
                c.tx.pop_front();
                c.txOffset = 0;
            }
        } else if (n < 0 && would_block()) {
            break;
        } else {
            closeConn(c);
            return;
        }
    }
    uint8_t buf[2048];
    for (;;) {
        const int n = recv(static_cast<mt_socket>(c.fd),
                           reinterpret_cast<char *>(buf), sizeof(buf), 0);
        if (n > 0) {
            c.rx.insert(c.rx.end(), buf, buf + n);
            if (c.rx.size() > (kMaxPayload + 4) * 128) {
                closeConn(c);
                return;
            }
            continue;
        }
        if (n == 0) {
            closeConn(c);
            return;
        }
        if (would_block()) break;
        closeConn(c);
        return;
    }
    while (c.rx.size() >= 4) {
        const uint32_t len = get32(c.rx.data());
        if (len > kMaxPayload) {
            closeConn(c);
            return;
        }
        if (c.rx.size() < 4 + len) break;
        Message msg;
        msg.peerId = c.peerId;
        msg.payload.assign(c.rx.begin() + 4, c.rx.begin() + 4 + len);
        inbox_.push_back(std::move(msg));
        c.rx.erase(c.rx.begin(), c.rx.begin() + 4 + len);
    }
}

void MultiTransport::update()
{
#ifdef RETROU_RETRONET
    if (retronet_) {
        while (!pendingRetronetTx_.empty()) {
            PendingTx &msg = pendingRetronetTx_.front();
            const bool ok = retronet_->sendTo(msg.peerId, msg.payload.data(), msg.payload.size());
            if (!ok) break;
            pendingRetronetTx_.pop_front();
        }
        uint8_t logical = 0;
        std::vector<uint8_t> payload;
        while (retronet_->popMessage(&logical, payload)) {
            Message msg;
            msg.peerId = logical;
            msg.payload = std::move(payload);
            inbox_.push_back(std::move(msg));
        }
        while (retronet_->popDisconnected(&logical)) {
            disconnectedPeers_.push_back(logical);
        }
        return;
    }
#endif
    if (host_) {
        acceptNew();
        for (int i = 0; i < kMaxGuests; ++i) serviceConn(conns_[i]);
    } else if (guestConn_.fd >= 0) {
        connectStep();
        if (!guestConn_.connecting) serviceConn(guestConn_);
    }
}

bool MultiTransport::sendTo(uint8_t peerId, const void *data, size_t len)
{
    if (!data || len > kMaxPayload) return false;
#ifdef RETROU_RETRONET
    if (retronet_) {
        if (host_) {
            /* Host: no encolar para un peer logico inexistente (evita entregar
             * un Reject/estado viejo a un invitado futuro que reutilice el id). */
            return peerId == 0xFF
                ? retronet_->broadcast(static_cast<const uint8_t *>(data), len)
                : retronet_->sendTo(peerId, static_cast<const uint8_t *>(data), len);
        }
        if (peerId != 0 && peerId != 0xFF) return false;
        if (pendingRetronetTx_.size() >= 512) return false;
        PendingTx msg;
        msg.peerId = peerId;
        msg.payload.assign(static_cast<const uint8_t *>(data),
                           static_cast<const uint8_t *>(data) + len);
        pendingRetronetTx_.push_back(std::move(msg));
        return true;
    }
#endif
    Conn *c = nullptr;
    if (host_) {
        if (peerId == 0) return false;
        c = findPeer(peerId);
    } else {
        if (peerId != 0) return false;
        c = &guestConn_;
    }
    if (!c || c->fd < 0) return false;
    std::vector<uint8_t> frame;
    frame.reserve(4 + len);
    put32(frame, static_cast<uint32_t>(len));
    const uint8_t *bytes = static_cast<const uint8_t *>(data);
    frame.insert(frame.end(), bytes, bytes + len);
    c->tx.push_back(std::move(frame));
    return true;
}

bool MultiTransport::broadcast(const void *data, size_t len)
{
#ifdef RETROU_RETRONET
    if (retronet_) {
        if (!host_ || !data || len > kMaxPayload) return false;
        return retronet_->broadcast(static_cast<const uint8_t *>(data), len);
    }
#endif
    if (!host_) return false;
    bool any = false;
    for (int i = 0; i < kMaxGuests; ++i) {
        if (conns_[i].fd >= 0) {
            if (sendTo(conns_[i].peerId, data, len)) any = true;
        }
    }
    return any;
}

bool MultiTransport::popMessage(Message *out)
{
    if (!out || inbox_.empty()) return false;
    *out = std::move(inbox_.front());
    inbox_.pop_front();
    return true;
}

MultiTransport::Conn *MultiTransport::findPeer(uint8_t peerId)
{
    if (peerId < 1 || peerId > kMaxGuests) return nullptr;
    return &conns_[peerId - 1];
}

} /* namespace netplay_multi */
} /* namespace retrou */

