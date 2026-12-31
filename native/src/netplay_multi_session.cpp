#include "netplay_multi_session.hpp"

#include <algorithm>
#include <cstring>

namespace retrou {
namespace netplay_multi_session {

using namespace netplay_room;

namespace {
constexpr uint8_t kWireHello = static_cast<uint8_t>(MsgType::Hello);
constexpr uint8_t kWireWelcome = static_cast<uint8_t>(MsgType::Welcome);
constexpr uint8_t kWireReject = static_cast<uint8_t>(MsgType::Reject);
constexpr uint8_t kWireInput = static_cast<uint8_t>(MsgType::Input);
constexpr uint8_t kWireFrame = static_cast<uint8_t>(MsgType::Frame);
constexpr uint8_t kWireReset = static_cast<uint8_t>(MsgType::Reset);
constexpr uint8_t kWireStateStart = static_cast<uint8_t>(MsgType::StateStart);
constexpr uint8_t kWireStateChunk = static_cast<uint8_t>(MsgType::StateChunk);
constexpr uint8_t kWireStateEnd = static_cast<uint8_t>(MsgType::StateEnd);
constexpr uint8_t kWireReady = static_cast<uint8_t>(MsgType::Ready);
constexpr uint8_t kWirePeerPorts = static_cast<uint8_t>(MsgType::PeerPorts);
constexpr uint8_t kWireSlotRemap = static_cast<uint8_t>(MsgType::SlotRemap);
constexpr uint8_t kWireHash = static_cast<uint8_t>(MsgType::Hash);

void put32b(uint8_t *p, uint32_t v)
{
    p[0] = static_cast<uint8_t>(v & 0xFF);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFF);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFF);
}
uint32_t get32b(const uint8_t *p)
{
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

std::vector<uint8_t> wrap(uint8_t type, const uint8_t *data, size_t len)
{
    std::vector<uint8_t> out;
    out.reserve(1 + len);
    out.push_back(type);
    if (len) out.insert(out.end(), data, data + len);
    return out;
}
} /* namespace */

bool Session::startHost(int port, const Config &cfg)
{
    stop();
    host_ = true;
    maxPlayers_ = cfg.maxPlayers < 1 ? 1 : (cfg.maxPlayers > kMaxPlayers ? kMaxPlayers : cfg.maxPlayers);
    own_.clear();
    for (int i = 0; i < maxPlayers_; ++i) {
        if (cfg.localSlotsMask & (1u << i)) own_.assignSlot(0, i);
    }
    peerId_ = 0;
    slotMask_ = 0;
    for (int i = 0; i < maxPlayers_; ++i) {
        if (own_.owner[i] == 0) slotMask_ |= static_cast<uint8_t>(1u << i);
    }
    return transport_.startHost(port);
}

bool Session::startGuest(const std::string &host, int port, const Config &cfg)
{
    stop();
    host_ = false;
    own_.clear();
    maxPlayers_ = 1;
    if (!transport_.startGuest(host, port)) return false;
    Hello hello;
    hello.protocol = 1;
    std::strncpy(hello.username, cfg.username.c_str(), sizeof(hello.username) - 1);
    std::memcpy(hello.fingerprint, cfg.fingerprint, sizeof(hello.fingerprint));
    std::memcpy(hello.auth, cfg.auth, sizeof(hello.auth));
    uint8_t body[kHelloSize];
    encodeHello(hello, body);
    return transport_.sendTo(0, wrap(kWireHello, body, kHelloSize).data(),
                             wrap(kWireHello, body, kHelloSize).size());
}

#ifdef RETROU_RETRONET
bool Session::startHostRetronet(const netplay_retronet::Config &retronet, const Config &cfg)
{
    stop();
    host_ = true;
    maxPlayers_ = cfg.maxPlayers < 1 ? 1 : (cfg.maxPlayers > kMaxPlayers ? kMaxPlayers : cfg.maxPlayers);
    own_.clear();
    for (int i = 0; i < maxPlayers_; ++i) {
        if (cfg.localSlotsMask & (1u << i)) own_.assignSlot(0, i);
    }
    peerId_ = 0;
    slotMask_ = 0;
    for (int i = 0; i < maxPlayers_; ++i) {
        if (own_.owner[i] == 0) slotMask_ |= static_cast<uint8_t>(1u << i);
    }
    return transport_.startHostRetronet(retronet);
}

bool Session::startGuestRetronet(const netplay_retronet::Config &retronet, const Config &cfg)
{
    stop();
    host_ = false;
    own_.clear();
    maxPlayers_ = 1;
    if (!transport_.startGuestRetronet(retronet)) return false;
    Hello hello;
    hello.protocol = 1;
    std::strncpy(hello.username, cfg.username.c_str(), sizeof(hello.username) - 1);
    std::memcpy(hello.fingerprint, cfg.fingerprint, sizeof(hello.fingerprint));
    std::memcpy(hello.auth, cfg.auth, sizeof(hello.auth));
    uint8_t body[kHelloSize];
    encodeHello(hello, body);
    return transport_.sendTo(0, wrap(kWireHello, body, kHelloSize).data(),
                             wrap(kWireHello, body, kHelloSize).size());
}
#endif

void Session::stop()
{
    transport_.stop();
    hellos_.clear();
    welcomes_.clear();
    inputs_.clear();
    frames_.clear();
    rejects_.clear();
    resets_.clear();
    readies_.clear();
    peerPorts_.clear();
    remaps_.clear();
    hashes_.clear();
    states_.clear();
    stateRxActive_ = false;
    stateRxBuf_.clear();
    own_.clear();
    peerId_ = 0;
    slotMask_ = 0;
    maxPlayers_ = 2;
}

void Session::update()
{
    transport_.update();
    Message msg;
    while (transport_.popMessage(&msg)) {
        if (msg.payload.empty()) continue;
        const uint8_t type = msg.payload[0];
        const uint8_t *body = msg.payload.data() + 1;
        const size_t len = msg.payload.size() - 1;
        if (type == kWireHello && host_) {
            Hello h;
            if (decodeHello(body, len, &h)) hellos_.push_back({msg.peerId, h});
        } else if (type == kWireWelcome && !host_) {
            Welcome w;
            if (decodeWelcome(body, len, &w)) {
                peerId_ = w.peerId;
                slotMask_ = w.slotMask;
                maxPlayers_ = w.players;
                own_.clear();
                for (int i = 0; i < kMaxPlayers; ++i) {
                    if (slotMask_ & (1u << i)) own_.assignSlot(peerId_, i);
                }
                welcomes_.push_back(w);
            }
        } else if (type == kWireReject && !host_) {
            rejects_.emplace_back(reinterpret_cast<const char *>(body),
                                  len < 126 ? len : 126);
        } else if (type == kWireInput && host_) {
            InputMessage in;
            if (decodeInput(body, len, &in)) inputs_.push_back(in);
        } else if (type == kWireFrame && !host_) {
            FrameInputs f;
            if (decodeFrameInputs(body, len, &f)) frames_.push_back(f);
        } else if (type == kWireReset && !host_) {
            resets_.push_back(msg.peerId);
        } else if (type == kWireStateStart && !host_) {
            if (len >= 8) {
                stateRxFrame_ = get32b(body);
                stateRxSize_ = get32b(body + 4);
                stateRxBuf_.clear();
                stateRxBuf_.reserve(stateRxSize_);
                stateRxActive_ = stateRxSize_ <= 8u * 1024u * 1024u;
            }
        } else if (type == kWireStateChunk && !host_) {
            if (stateRxActive_ && len >= 4) {
                const uint32_t offset = get32b(body);
                if (offset == stateRxBuf_.size() && len - 4 <= stateRxSize_ - stateRxBuf_.size())
                    stateRxBuf_.insert(stateRxBuf_.end(), body + 4, body + len);
            }
        } else if (type == kWireStateEnd && !host_) {
            if (stateRxActive_ && stateRxBuf_.size() == stateRxSize_) {
                states_.push_back({stateRxFrame_, std::move(stateRxBuf_)});
            }
            stateRxActive_ = false;
            stateRxBuf_.clear();
        } else if (type == kWireReady && host_) {
            readies_.push_back(msg.peerId);
        } else if (type == kWirePeerPorts && host_ && len >= 1) {
            peerPorts_.push_back({msg.peerId, body[0]});
        } else if (type == kWireSlotRemap && !host_ && len >= 6) {
            std::array<uint8_t, 6> own{};
            std::memcpy(own.data(), body, 6);
            remaps_.push_back(own);
        } else if (type == kWireHash && host_ && len >= 8) {
            hashes_.push_back({msg.peerId, get32b(body), get32b(body + 4)});
        }
    }
}

bool Session::hostAssignSlots(uint8_t peer, uint8_t mask)
{
    if (!host_ || peer == 0 || peer > kMaxGuests) return false;
    bool any = false;
    for (int i = 0; i < maxPlayers_ && i < kMaxPlayers; ++i) {
        if (mask & (1u << i)) {
            if (!own_.assignSlot(peer, i)) return false;
            any = true;
        }
    }
    return any;
}

bool Session::sendLocalInput(const InputMessage &in)
{
    uint8_t body[kInputSize];
    encodeInput(in, body);
    const auto frame = wrap(kWireInput, body, kInputSize);
    return host_ ? transport_.broadcast(frame.data(), frame.size())
                 : transport_.sendTo(0, frame.data(), frame.size());
}

bool Session::broadcastFrame(const FrameInputs &frame)
{
    if (!host_) return false;
    uint8_t body[kFrameInputsSize];
    encodeFrameInputs(frame, body);
    const auto msg = wrap(kWireFrame, body, kFrameInputsSize);
    return transport_.broadcast(msg.data(), msg.size());
}

bool Session::popFrame(FrameInputs *out)
{
    if (!out || frames_.empty()) return false;
    *out = frames_.front();
    frames_.pop_front();
    return true;
}

bool Session::popHello(uint8_t *peerId, Hello *out)
{
    if (!out || hellos_.empty()) return false;
    if (peerId) *peerId = hellos_.front().peerId;
    *out = hellos_.front().hello;
    hellos_.pop_front();
    return true;
}

bool Session::popPeerInput(InputMessage *out)
{
    if (!out || inputs_.empty()) return false;
    *out = inputs_.front();
    inputs_.pop_front();
    return true;
}

bool Session::sendWelcome(uint8_t peer, const Welcome &welcome)
{
    if (!host_) return false;
    uint8_t body[kWelcomeSize];
    encodeWelcome(welcome, body);
    const auto msg = wrap(kWireWelcome, body, kWelcomeSize);
    return transport_.sendTo(peer, msg.data(), msg.size());
}

bool Session::sendReject(uint8_t peer, const char *reason)
{
    if (!host_ || !reason) return false;
    const size_t n = std::min<size_t>(std::strlen(reason), 126);
    const auto msg = wrap(kWireReject, reinterpret_cast<const uint8_t *>(reason), n);
    return transport_.sendTo(peer, msg.data(), msg.size());
}

bool Session::popReject(std::string *reason)
{
    if (!reason || rejects_.empty()) return false;
    *reason = rejects_.front();
    rejects_.pop_front();
    return true;
}

bool Session::broadcastReset()
{
    if (!host_) return false;
    const uint8_t zero = 0;
    const auto msg = wrap(kWireReset, &zero, 0);
    return transport_.broadcast(msg.data(), msg.size());
}

bool Session::popReset()
{
    if (resets_.empty()) return false;
    resets_.pop_front();
    return true;
}

bool Session::sendStateStart(uint8_t peer, uint32_t frame, uint32_t size)
{
    if (!host_) return false;
    uint8_t body[8];
    put32b(body, frame);
    put32b(body + 4, size);
    const auto msg = wrap(kWireStateStart, body, 8);
    return transport_.sendTo(peer, msg.data(), msg.size());
}

bool Session::sendStateChunk(uint8_t peer, uint32_t offset, const uint8_t *data, size_t len)
{
    if (!host_ || !data || len == 0 || len > netplay_room::kFrameInputsSize + 4096) return false;
    if (len > 1024) len = 1024;
    std::vector<uint8_t> body(4 + len);
    put32b(body.data(), offset);
    std::memcpy(body.data() + 4, data, len);
    const auto msg = wrap(kWireStateChunk, body.data(), body.size());
    return transport_.sendTo(peer, msg.data(), msg.size());
}

bool Session::sendStateEnd(uint8_t peer)
{
    if (!host_) return false;
    const auto msg = wrap(kWireStateEnd, nullptr, 0);
    return transport_.sendTo(peer, msg.data(), msg.size());
}

bool Session::popReceivedState(uint32_t *frame, std::vector<uint8_t> *data)
{
    if (!frame || !data || states_.empty()) return false;
    *frame = states_.front().frame;
    *data = std::move(states_.front().data);
    states_.pop_front();
    return true;
}

bool Session::sendReady()
{
    if (host_) return false;
    const auto msg = wrap(kWireReady, nullptr, 0);
    return transport_.sendTo(0, msg.data(), msg.size());
}

bool Session::popReady(uint8_t *peer)
{
    if (readies_.empty()) return false;
    if (peer) *peer = readies_.front();
    readies_.pop_front();
    return true;
}

bool Session::sendPeerPorts(uint8_t ports)
{
    if (host_) return false;
    const auto msg = wrap(kWirePeerPorts, &ports, 1);
    return transport_.sendTo(0, msg.data(), msg.size());
}

bool Session::popPeerPorts(uint8_t *peer, uint8_t *ports)
{
    if (!peer || !ports || peerPorts_.empty()) return false;
    *peer = peerPorts_.front().first;
    *ports = peerPorts_.front().second;
    peerPorts_.pop_front();
    return true;
}

bool Session::broadcastRemap(const uint8_t owners[6])
{
    if (!host_ || !owners) return false;
    const auto msg = wrap(kWireSlotRemap, owners, 6);
    return transport_.broadcast(msg.data(), msg.size());
}

bool Session::popRemap(uint8_t owners[6])
{
    if (!owners || remaps_.empty()) return false;
    std::memcpy(owners, remaps_.front().data(), 6);
    remaps_.pop_front();
    slotMask_ = 0;
    for (int i = 0; i < kMaxPlayers; ++i)
        if (owners[i] == peerId_) slotMask_ |= static_cast<uint8_t>(1u << i);
    return true;
}

void Session::setOwnership(const uint8_t owners[6])
{
    own_.clear();
    if (!owners) return;
    for (int i = 0; i < kMaxPlayers; ++i)
        if (owners[i] != kNoOwner) own_.assignSlot(owners[i], i);
}

bool Session::sendHash(uint32_t frame, uint32_t hash)
{
    if (host_) return false;
    uint8_t body[8];
    put32b(body, frame);
    put32b(body + 4, hash);
    const auto msg = wrap(kWireHash, body, 8);
    return transport_.sendTo(0, msg.data(), msg.size());
}

bool Session::popHash(uint8_t *peer, uint32_t *frame, uint32_t *hash)
{
    if (!peer || !frame || !hash || hashes_.empty()) return false;
    *peer = hashes_.front().peer;
    *frame = hashes_.front().frame;
    *hash = hashes_.front().hash;
    hashes_.pop_front();
    return true;
}

} /* namespace netplay_multi_session */
} /* namespace retrou */
