#include "netplay_room.hpp"

#include <algorithm>
#include <string.h>

namespace retrou {
namespace netplay_room {

namespace {
void put16(uint8_t *p, uint16_t v)
{
    p[0] = static_cast<uint8_t>(v & 0xFF);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

uint16_t get16(const uint8_t *p)
{
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

void put32(uint8_t *p, uint32_t v)
{
    p[0] = static_cast<uint8_t>(v & 0xFF);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFF);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFF);
}

uint32_t get32(const uint8_t *p)
{
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}
} /* namespace */

Ownership::Ownership()
{
    clear();
}

void Ownership::clear()
{
    for (int i = 0; i < kMaxPlayers; ++i) owner[i] = kNoOwner;
}

bool Ownership::ownerValid(uint8_t peer) const
{
    return peer <= kMaxGuests;
}

int Ownership::ownedCount(uint8_t peer) const
{
    int n = 0;
    for (int i = 0; i < kMaxPlayers; ++i) {
        if (owner[i] == peer) ++n;
    }
    return n;
}

int Ownership::freeCount() const
{
    int n = 0;
    for (int i = 0; i < kMaxPlayers; ++i) {
        if (owner[i] == kNoOwner) ++n;
    }
    return n;
}

int Ownership::activeSlots() const
{
    return kMaxPlayers - freeCount();
}

int Ownership::assignFreeSlots(uint8_t peer, int maxSlots)
{
    if (!ownerValid(peer) || maxSlots <= 0) return 0;
    int assigned = 0;
    for (int i = 0; i < kMaxPlayers && assigned < maxSlots; ++i) {
        if (owner[i] == kNoOwner) {
            owner[i] = peer;
            ++assigned;
        }
    }
    return assigned;
}

bool Ownership::assignSlot(uint8_t peer, int slot)
{
    if (!ownerValid(peer) || slot < 0 || slot >= kMaxPlayers) return false;
    if (owner[slot] != kNoOwner && owner[slot] != peer) return false;
    owner[slot] = peer;
    return true;
}

bool Ownership::releaseSlot(int slot)
{
    if (slot < 0 || slot >= kMaxPlayers || owner[slot] == kNoOwner) {
        return false;
    }
    owner[slot] = kNoOwner;
    return true;
}

void Ownership::releasePeer(uint8_t peer)
{
    for (int i = 0; i < kMaxPlayers; ++i) {
        if (owner[i] == peer) owner[i] = kNoOwner;
    }
}

const char *Ownership::ownerName(uint8_t peer) const
{
    if (peer == 0) return "host";
    if (peer <= kMaxGuests) return "guest";
    return "none";
}

std::vector<int> Ownership::ownedSlots(uint8_t peer) const
{
    std::vector<int> out;
    for (int i = 0; i < kMaxPlayers; ++i) {
        if (owner[i] == peer) out.push_back(i);
    }
    return out;
}

std::string formatPeerSlotName(const std::string &username, int slotIndexInPeer)
{
    const std::string base = username.empty() ? std::string("Invitado") : username;
    if (slotIndexInPeer <= 0) return base;
    if (slotIndexInPeer == 1) return "invitado de " + base;
    return "invitado " + std::to_string(slotIndexInPeer) + " de " + base;
}

void encodeFrameInputs(const FrameInputs &in, uint8_t *out)
{
    put32(out, in.frame);
    size_t at = 4;
    for (int i = 0; i < kMaxPlayers; ++i) {
        put16(out + at, in.slots[i].buttons);
        at += 2;
        for (int a = 0; a < 4; ++a) {
            put16(out + at, static_cast<uint16_t>(in.slots[i].axes[a]));
            at += 2;
        }
    }
}

bool decodeFrameInputs(const uint8_t *data, size_t len, FrameInputs *out)
{
    if (!data || !out || len < kFrameInputsSize) return false;
    out->frame = get32(data);
    size_t at = 4;
    for (int i = 0; i < kMaxPlayers; ++i) {
        out->slots[i].buttons = get16(data + at);
        at += 2;
        for (int a = 0; a < 4; ++a) {
            out->slots[i].axes[a] = static_cast<int16_t>(get16(data + at));
            at += 2;
        }
    }
    return true;
}

void encodeHello(const Hello &in, uint8_t *out)
{
    memset(out, 0, kHelloSize);
    out[0] = in.protocol;
    memcpy(out + 1, in.username, sizeof(in.username));
    memcpy(out + 1 + sizeof(in.username), in.fingerprint,
           sizeof(in.fingerprint));
    memcpy(out + 1 + sizeof(in.username) + sizeof(in.fingerprint), in.auth,
           sizeof(in.auth));
}

bool decodeHello(const uint8_t *data, size_t len, Hello *out)
{
    if (!data || !out || len < kHelloSize) return false;
    out->protocol = data[0];
    memcpy(out->username, data + 1, sizeof(out->username));
    out->username[sizeof(out->username) - 1] = '\0';
    memcpy(out->fingerprint, data + 1 + sizeof(out->username),
           sizeof(out->fingerprint));
    memcpy(out->auth, data + 1 + sizeof(out->username) + sizeof(out->fingerprint),
           sizeof(out->auth));
    return true;
}

void encodeWelcome(const Welcome &in, uint8_t *out)
{
    out[0] = in.peerId;
    out[1] = in.slotMask;
    out[2] = in.players;
    put32(out + 3, in.frame);
}

bool decodeWelcome(const uint8_t *data, size_t len, Welcome *out)
{
    if (!data || !out || len < kWelcomeSize) return false;
    out->peerId = data[0];
    out->slotMask = data[1];
    out->players = data[2];
    out->frame = get32(data + 3);
    return true;
}

void encodeInput(const InputMessage &in, uint8_t *out)
{
    memset(out, 0, kInputSize);
    out[0] = in.peerId;
    put32(out + 1, in.frame);
    out[5] = in.slotMask;
    size_t at = 6;
    for (int i = 0; i < kMaxPlayers; ++i) {
        put16(out + at, in.slots[i].buttons);
        at += 2;
        for (int a = 0; a < 4; ++a) {
            put16(out + at, static_cast<uint16_t>(in.slots[i].axes[a]));
            at += 2;
        }
    }
}

bool decodeInput(const uint8_t *data, size_t len, InputMessage *out)
{
    if (!data || !out || len < kInputSize) return false;
    out->peerId = data[0];
    out->frame = get32(data + 1);
    out->slotMask = data[5];
    size_t at = 6;
    for (int i = 0; i < kMaxPlayers; ++i) {
        out->slots[i].buttons = get16(data + at);
        at += 2;
        for (int a = 0; a < 4; ++a) {
            out->slots[i].axes[a] = static_cast<int16_t>(get16(data + at));
            at += 2;
        }
    }
    return true;
}

bool mergePeerInput(FrameInputs *frame, const Ownership &own,
                    const InputMessage &in)
{
    if (!frame) return false;
    bool merged = false;
    for (int i = 0; i < kMaxPlayers; ++i) {
        if (own.owner[i] != in.peerId) continue;
        if ((in.slotMask & (1u << i)) == 0) continue;
        frame->slots[i] = in.slots[i];
        merged = true;
    }
    return merged;
}

} /* namespace netplay_room */
} /* namespace retrou */
