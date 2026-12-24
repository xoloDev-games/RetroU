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

void Session::stop()
{
    transport_.stop();
    hellos_.clear();
    welcomes_.clear();
    inputs_.clear();
    frames_.clear();
    rejects_.clear();
    resets_.clear();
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

} /* namespace netplay_multi_session */
} /* namespace retrou */
