/*
 * netplay_multi_session.hpp - Fase 6: sala multi-peer aislada (FBNeo 6P).
 *
 * Capa de mensajes de sala sobre netplay_multi_transport: Hello/Welcome,
 * Input/Frame de hasta 6 slots y propiedad host-autoritativa. Se mantiene
 * separada del netplay v6 de NES/SNES hasta la integracion final en FBNeo.
 */

#ifndef RETROU_NETPLAY_MULTI_SESSION_HPP
#define RETROU_NETPLAY_MULTI_SESSION_HPP

#include "netplay_multi_transport.hpp"
#include "netplay_room.hpp"

#include <array>
#include <deque>
#include <stdint.h>
#include <string>

namespace retrou {
namespace netplay_multi_session {

using netplay_multi::MultiTransport;
using netplay_multi::Message;

struct Config {
    int maxPlayers = 2;
    uint8_t localSlotsMask = 0x01; /* host: slots locales; guest se asigna al conectar */
    std::string username;
    uint8_t fingerprint[16] = {};
    uint8_t auth[32] = {};
};

class Session {
public:
    bool startHost(int port, const Config &cfg);
    bool startGuest(const std::string &host, int port, const Config &cfg);
#ifdef RETROU_RETRONET
    bool startHostRetronet(const netplay_retronet::Config &retronet, const Config &cfg);
    bool startGuestRetronet(const netplay_retronet::Config &retronet, const Config &cfg);
    bool retronetMode() const { return transport_.retronetMode(); }
    std::string retronetRoomCode() const { return transport_.retronetRoomCode(); }
    std::string retronetPathKind() const { return transport_.retronetPathKind(); }
    std::string retronetError() const { return transport_.retronetError(); }
    std::string retronetStatus() const { return transport_.retronetStatus(); }
    bool retronetRunning() const { return transport_.retronetRunning(); }
    bool popDisconnected(uint8_t *peerId) { return transport_.popDisconnected(peerId); }
#endif
    void stop();

    void update();
    bool isHost() const { return host_; }
    bool running() const { return transport_.hostListening() || transport_.guestConnected(); }
    int boundPort() const { return transport_.boundPort(); }
    uint8_t localPeerId() const { return peerId_; }
    uint8_t slotMask() const { return slotMask_; }
    int maxPlayers() const { return maxPlayers_; }
    const netplay_room::Ownership &ownership() const { return own_; }
    bool hostAssignSlots(uint8_t peer, uint8_t mask);

    bool sendLocalInput(const netplay_room::InputMessage &in);
    bool broadcastFrame(const netplay_room::FrameInputs &frame);
    bool popFrame(netplay_room::FrameInputs *out);
    bool popHello(uint8_t *peerId, netplay_room::Hello *out);
    bool popPeerInput(netplay_room::InputMessage *out);
    bool sendWelcome(uint8_t peer, const netplay_room::Welcome &welcome);
    bool sendReject(uint8_t peer, const char *reason);
    bool popReject(std::string *reason);
    bool broadcastReset();
    bool popReset();
    bool sendStateStart(uint8_t peer, uint32_t frame, uint32_t size);
    bool sendStateChunk(uint8_t peer, uint32_t offset, const uint8_t *data, size_t len);
    bool sendStateEnd(uint8_t peer);
    bool popReceivedState(uint32_t *frame, std::vector<uint8_t> *data);
    bool sendReady();
    bool popReady(uint8_t *peer);
    bool sendPeerPorts(uint8_t ports);
    bool popPeerPorts(uint8_t *peer, uint8_t *ports);
    bool broadcastRemap(const uint8_t owners[6]);
    bool popRemap(uint8_t owners[6]);
    void setOwnership(const uint8_t owners[6]);
    bool sendHash(uint32_t frame, uint32_t hash);
    bool popHash(uint8_t *peer, uint32_t *frame, uint32_t *hash);

private:
    MultiTransport transport_;
    bool host_ = false;
    int maxPlayers_ = 2;
    uint8_t peerId_ = 0;
    uint8_t slotMask_ = 0;
    netplay_room::Ownership own_;
    struct PeerHello { uint8_t peerId; netplay_room::Hello hello; };
    std::deque<PeerHello> hellos_;
    std::deque<netplay_room::Welcome> welcomes_;
    std::deque<netplay_room::InputMessage> inputs_;
    std::deque<netplay_room::FrameInputs> frames_;
    std::deque<std::string> rejects_;
    std::deque<uint8_t> resets_;
    std::deque<uint8_t> readies_;
    bool stateRxActive_ = false;
    uint32_t stateRxFrame_ = 0;
    uint32_t stateRxSize_ = 0;
    std::vector<uint8_t> stateRxBuf_;
    struct ReceivedState { uint32_t frame; std::vector<uint8_t> data; };
    std::deque<ReceivedState> states_;
    std::deque<std::pair<uint8_t, uint8_t>> peerPorts_;
    std::deque<std::array<uint8_t, 6>> remaps_;
    struct PeerHash { uint8_t peer; uint32_t frame; uint32_t hash; };
    std::deque<PeerHash> hashes_;
};

} /* namespace netplay_multi_session */
} /* namespace retrou */

#endif /* RETROU_NETPLAY_MULTI_SESSION_HPP */
