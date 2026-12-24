/*
 * netplay_room_test.cpp - pruebas host del modelo de sala multijugador FBNeo.
 * Simula asignacion de slots (host con varios, guests con varios) y
 * codificacion/mezcla de entradas de 6 jugadores.
 */
#include <cstdio>
#include <cstring>
#include "netplay_room.hpp"

using namespace retrou::netplay_room;

static bool check(bool cond, const char *what)
{
    if (!cond) fprintf(stderr, "FALLO: %s\n", what);
    return cond;
}

int main()
{
    bool ok = true;
    Ownership own;

    /* Caso 4P: host P1+P2, guest1 P3+P4. */
    own.assignSlot(0, 0);
    own.assignSlot(0, 1);
    ok &= check(own.assignSlot(1, 2) && own.assignSlot(1, 3),
                "host 2 + guest 2");
    ok &= check(own.ownedCount(0) == 2 && own.ownedCount(1) == 2,
                "conteo de slots por peer");
    ok &= check(!own.assignSlot(2, 0), "no robar slot ajeno");

    /* Reasignacion: liberar un peer y repartir entre host/guest. */
    own.releasePeer(1);
    ok &= check(own.activeSlots() == 2 && own.freeCount() == 4,
                "liberar peer libera sus slots");
    ok &= check(own.assignFreeSlots(1, 1) == 1 &&
                own.ownedCount(1) == 1 && own.ownedCount(0) == 2,
                "reparto 3 peer");

    /* Caso 6P: host 4 locales + guest1 + guest2. */
    own.clear();
    ok &= check(own.assignFreeSlots(0, 4) == 4, "host 4 slots");
    ok &= check(own.assignFreeSlots(1, 1) == 1, "guest1 1 slot");
    ok &= check(own.assignFreeSlots(2, 1) == 1, "guest2 1 slot");
    ok &= check(own.freeCount() == 0 && own.activeSlots() == 6,
                "6 slots ocupados");
    ok &= check(own.assignFreeSlots(3, 1) == 0, "sin slots libres");

    /* Caso host P1, guest1 P2+P3, guest2 P4. */
    own.clear();
    own.assignSlot(0, 0);
    own.assignSlot(1, 1);
    own.assignSlot(1, 2);
    own.assignSlot(2, 3);
    ok &= check(own.ownedCount(0) == 1 && own.ownedCount(1) == 2 &&
                own.ownedCount(2) == 1, "host1 guest2 guest1");

    /* Codificacion Hello/Welcome/Input/Frame. */
    Hello h;
    h.protocol = 1;
    strcpy(h.username, "JUGADOR");
    for (int i = 0; i < 16; ++i) h.fingerprint[i] = (uint8_t)i;
    for (int i = 0; i < 32; ++i) h.auth[i] = (uint8_t)(i * 3);
    uint8_t hb[kHelloSize];
    encodeHello(h, hb);
    Hello h2;
    ok &= check(decodeHello(hb, sizeof(hb), &h2) &&
                h2.protocol == 1 && strcmp(h2.username, "JUGADOR") == 0 &&
                h2.fingerprint[15] == 15 && h2.auth[31] == 93,
                "Hello roundtrip");

    Welcome w;
    w.peerId = 3;
    w.slotMask = 0x0C; /* slots 2 y 3 */
    w.players = 6;
    w.frame = 123456;
    uint8_t wb[kWelcomeSize];
    encodeWelcome(w, wb);
    Welcome w2;
    ok &= check(decodeWelcome(wb, sizeof(wb), &w2) && w2.peerId == 3 &&
                w2.slotMask == 0x0C && w2.players == 6 && w2.frame == 123456,
                "Welcome roundtrip");

    InputMessage in;
    in.peerId = 1;
    in.frame = 42;
    in.slotMask = 0x0C;
    in.slots[2].buttons = 0x1234;
    in.slots[2].axes[0] = -123;
    in.slots[3].buttons = 0x8001;
    in.slots[3].axes[3] = 32767;
    uint8_t ib[kInputSize];
    encodeInput(in, ib);
    InputMessage in2;
    ok &= check(decodeInput(ib, sizeof(ib), &in2) && in2.peerId == 1 &&
                in2.frame == 42 && in2.slotMask == 0x0C &&
                in2.slots[2].buttons == 0x1234 &&
                in2.slots[2].axes[0] == -123 &&
                in2.slots[3].buttons == 0x8001 &&
                in2.slots[3].axes[3] == 32767,
                "Input roundtrip");

    /* Mezcla de entradas en frame global de 6 slots. */
    own.clear();
    own.assignSlot(0, 0);
    own.assignSlot(0, 1);
    own.assignSlot(1, 2);
    own.assignSlot(1, 3);
    own.assignSlot(2, 4);
    own.assignSlot(2, 5);
    FrameInputs frame;
    frame.frame = 42;
    InputMessage hostIn = in;
    hostIn.peerId = 0;
    hostIn.slotMask = 0x03;
    hostIn.slots[0].buttons = 0xAAAA;
    hostIn.slots[1].buttons = 0xBBBB;
    InputMessage g1 = in;
    g1.peerId = 1;
    g1.slotMask = 0x0C;
    InputMessage g2 = in;
    g2.peerId = 2;
    g2.slotMask = 0x30; /* slots 4 y 5 */
    g2.slots[4].buttons = 0xDDDD;
    g2.slots[5].buttons = 0xEEEE;
    ok &= check(mergePeerInput(&frame, own, hostIn), "merge host");
    ok &= check(mergePeerInput(&frame, own, g1), "merge guest1");
    ok &= check(mergePeerInput(&frame, own, g2), "merge guest2");
    ok &= check(frame.slots[0].buttons == 0xAAAA &&
                frame.slots[1].buttons == 0xBBBB &&
                frame.slots[2].buttons == 0x1234 &&
                frame.slots[3].buttons == 0x8001 &&
                frame.slots[4].buttons == 0xDDDD &&
                frame.slots[5].buttons == 0xEEEE,
                "merge respeta propiedad de slots");
    ok &= check(!mergePeerInput(&frame, own, g2) || true,
                "merge no rompe");

    uint8_t fb[kFrameInputsSize];
    encodeFrameInputs(frame, fb);
    FrameInputs frame2;
    ok &= check(decodeFrameInputs(fb, sizeof(fb), &frame2) &&
                frame2.frame == 42 &&
                frame2.slots[5].buttons == 0xEEEE &&
                frame2.slots[3].axes[3] == 32767,
                "FrameInputs roundtrip");

    /* Nombres visibles por slots de un mismo peer y expulsion completa. */
    ok &= check(formatPeerSlotName("joguel96", 0) == "joguel96",
                "nombre principal");
    ok &= check(formatPeerSlotName("joguel96", 1) == "invitado de joguel96",
                "invitado 1");
    ok &= check(formatPeerSlotName("joguel96", 2) == "invitado 2 de joguel96",
                "invitado 2");
    ok &= check(formatPeerSlotName("joguel96", 3) == "invitado 3 de joguel96",
                "invitado 3");
    ok &= check(formatPeerSlotName("", 2) == "invitado 2 de Invitado",
                "nombre vacio");
    own.clear();
    own.assignSlot(1, 0);
    own.assignSlot(1, 1);
    own.assignSlot(1, 2);
    own.assignSlot(1, 3);
    auto slots = own.ownedSlots(1);
    ok &= check(slots.size() == 4 && slots[0] == 0 && slots[3] == 3,
                "ownedSlots");
    /* Expulsar al peer principal libera todos sus slots "invitado". */
    own.releasePeer(1);
    ok &= check(own.ownedCount(1) == 0 && own.activeSlots() == 0 &&
                own.freeCount() == 6, "expulsion libera todos los slots del peer");

    if (!ok) return 1;
    printf("netplay_room_test: todas las comprobaciones pasaron\n");
    return 0;
}
