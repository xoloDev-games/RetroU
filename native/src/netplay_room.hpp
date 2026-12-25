/*
 * netplay_room.hpp - Fase 6: modelo aislado de sala multijugador (FBNeo).
 *
 * Logica pura, sin sockets ni core, para poder probarla en host antes de
 * integrarla en el frontend. Un peer (0 = host, 1..5 = guests) puede poseer
 * varios slots de jugador; el maximo total es 6 (limite de FBNeo).
 */

#ifndef RETROU_NETPLAY_ROOM_HPP
#define RETROU_NETPLAY_ROOM_HPP

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace retrou {
namespace netplay_room {

constexpr int kMaxPlayers = 6;
constexpr int kMaxGuests = 5;
constexpr uint8_t kNoOwner = 0xFF;

struct SlotInput {
    uint16_t buttons = 0;
    int16_t axes[4] = {0, 0, 0, 0};
};

struct FrameInputs {
    uint32_t frame = 0;
    SlotInput slots[kMaxPlayers];
};

/* Bytes de un FRAME con 6 slots: 4 de frame + 6 * 10 (botones + 4 ejes). */
constexpr size_t kFrameInputsSize = 4 + kMaxPlayers * (2 + 4 * 2);

/* Tabla host-autoritativa slot -> peer. */
struct Ownership {
    uint8_t owner[kMaxPlayers];

    Ownership();
    void clear();

    bool ownerValid(uint8_t peer) const;
    int ownedCount(uint8_t peer) const;
    int freeCount() const;
    int activeSlots() const;

    /* Asigna slots libres al peer; devuelve cuantos asigno (hasta maxSlots). */
    int assignFreeSlots(uint8_t peer, int maxSlots);
    bool assignSlot(uint8_t peer, int slot);
    bool releaseSlot(int slot);
    void releasePeer(uint8_t peer);
    const char *ownerName(uint8_t peer) const;
    std::vector<int> ownedSlots(uint8_t peer) const;
};

/* Nombre visible: indice 0 = usuario; 1 = "invitado de usuario";
 * 2 = "invitado 2 de usuario"; 3 = "invitado 3 de usuario"; etc. */
std::string formatPeerSlotName(const std::string &username, int slotIndexInPeer);

/* Codificacion little-endian byte a byte (Wii U es big-endian). */
void encodeFrameInputs(const FrameInputs &in, uint8_t *out);
bool decodeFrameInputs(const uint8_t *data, size_t len, FrameInputs *out);

/* Mensajes de sala (formato independiente del netplay v6 de NES/SNES). */
enum class MsgType : uint8_t {
    Hello = 1,      /* guest -> host: version, username, fingerprint */
    Welcome = 2,    /* host -> guest: peerId, slots, players */
    Reject = 3,     /* host -> guest: motivo */
    StateStart = 4, /* host -> guest: frame, size */
    StateChunk = 5, /* host -> guest: offset, datos */
    StateEnd = 6,   /* host -> guest */
    Ready = 7,      /* guest -> host: estado aplicado */
    Input = 8,      /* peer -> host: frame + entradas de sus slots */
    Frame = 9,      /* host -> todos: FrameInputs combinado */
    Pause = 10,     /* host -> todos: pausa/reanudacion */
    Kick = 11,      /* host -> guest: expulsado */
    Close = 12,     /* cualquiera: cierre */
    Reset = 13,     /* host -> todos: reiniciar partida y volver a frame 0 */
    PeerPorts = 14, /* peer -> host: puertos locales ocupados */
    SlotRemap = 15, /* host -> todos: nueva tabla owner[6] */
    Hash = 16       /* guest -> host: hash de estado para desync */
};

struct Hello {
    uint8_t protocol = 1;
    char username[24] = {};
    uint8_t fingerprint[16] = {};
    uint8_t auth[32] = {};
};

struct Welcome {
    uint8_t peerId = 0;
    uint8_t slotMask = 0; /* bits 0..5 de los slots asignados */
    uint8_t players = 2;
    uint32_t frame = 0;
};

struct InputMessage {
    uint8_t peerId = 0;
    uint32_t frame = 0;
    uint8_t slotMask = 0;
    SlotInput slots[kMaxPlayers];
};

constexpr size_t kHelloSize = 1 + 24 + 16 + 32;
constexpr size_t kWelcomeSize = 1 + 1 + 1 + 4;
constexpr size_t kInputSize = 1 + 4 + 1 + kMaxPlayers * 10;

void encodeHello(const Hello &in, uint8_t *out);
bool decodeHello(const uint8_t *data, size_t len, Hello *out);
void encodeWelcome(const Welcome &in, uint8_t *out);
bool decodeWelcome(const uint8_t *data, size_t len, Welcome *out);
void encodeInput(const InputMessage &in, uint8_t *out);
bool decodeInput(const uint8_t *data, size_t len, InputMessage *out);

/* Mezcla las entradas de un peer en el frame global (solo slots propios). */
bool mergePeerInput(FrameInputs *frame, const Ownership &own,
                    const InputMessage &in);

} /* namespace netplay_room */
} /* namespace retrou */

#endif /* RETROU_NETPLAY_ROOM_HPP */
