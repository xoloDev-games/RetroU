/*
 * netplay_multi_transport.hpp - Fase 6: transporte TCP multi-peer aislado.
 *
 * Host: escucha y acepta hasta 5 guests (peers 1..5). Guest: una conexion.
 * Mensajes con prefijo de longitud de 4 bytes (big-endian) y payload maximo
 * 4096. Pensado para pruebas host y para integrarse despues en FBNeo.
 */

#ifndef RETROU_NETPLAY_MULTI_TRANSPORT_HPP
#define RETROU_NETPLAY_MULTI_TRANSPORT_HPP

#include <stdint.h>
#include <stddef.h>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#ifdef RETROU_RETRONET
#include "netplay_retronet.hpp"
#endif

namespace retrou {
namespace netplay_multi {

constexpr int kMaxGuests = 5;
constexpr size_t kMaxPayload = 4096;

struct Message {
    uint8_t peerId = 0;
    std::vector<uint8_t> payload;
};

class MultiTransport {
public:
    MultiTransport();
    ~MultiTransport();
    MultiTransport(const MultiTransport &) = delete;
    MultiTransport &operator=(const MultiTransport &) = delete;

    bool startHost(int port = 0);
    bool startGuest(const std::string &host, int port);
#ifdef RETROU_RETRONET
    bool startHostRetronet(const netplay_retronet::Config &config);
    bool startGuestRetronet(const netplay_retronet::Config &config);
    bool retronetMode() const { return retronet_ != nullptr; }
    std::string retronetRoomCode() const;
    std::string retronetPathKind() const;
    std::string retronetError() const;
    std::string retronetStatus() const;
    bool retronetRunning() const { return retronet_ && retronet_->running(); }
    bool popDisconnected(uint8_t *peerId);
#endif
    void stop();

    int boundPort() const { return boundPort_; }
    bool isHost() const { return host_; }
    bool hostListening() const { return listenFd_ >= 0; }
    int connectedGuests() const;
    bool guestConnected() const;
    uint8_t localPeerId() const { return host_ ? 0 : peerId_; }
    void setLocalPeerId(uint8_t id) { peerId_ = id; }

    void update();
    bool sendTo(uint8_t peerId, const void *data, size_t len);
    bool broadcast(const void *data, size_t len);
    bool popMessage(Message *out);

private:
    struct Conn {
        int fd = -1;
        uint8_t peerId = 0;
        std::vector<uint8_t> rx;
        std::deque<std::vector<uint8_t>> tx;
        size_t txOffset = 0;
        bool connecting = false;
    };

    bool host_ = false;
    int listenFd_ = -1;
    int boundPort_ = 0;
    Conn guestConn_;
    Conn conns_[kMaxGuests];
    std::deque<Message> inbox_;
    uint8_t peerId_ = 0;
#ifdef RETROU_RETRONET
    std::unique_ptr<netplay_retronet::MultiBridge> retronet_;
    struct PendingTx {
        uint8_t peerId = 0;
        std::vector<uint8_t> payload;
    };
    std::deque<PendingTx> pendingRetronetTx_;
    std::deque<uint8_t> disconnectedPeers_;
#endif

    Conn *findPeer(uint8_t peerId);
    void acceptNew();
    void connectStep();
    void serviceConn(Conn &c);
    void closeConn(Conn &c);
    static int socketNonBlockingConnect(const std::string &host, int port,
                                        bool *inProgress);
};

} /* namespace netplay_multi */
} /* namespace retrou */

#endif /* RETROU_NETPLAY_MULTI_TRANSPORT_HPP */
