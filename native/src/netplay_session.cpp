/*
 * netplay_session.cpp - Fase 1.11 implementacion del bucle de sesion rollback
 *
 * En cada frame nuevo: captura la entrada fisica local una vez, la agenda
 * con retardo configurable, envia la entrada aplicada al par, predice la
 * entrada remota si aun no llega, guarda el estado previo y avanza el core.
 * Al llegar una entrada remota distinta de la predicha se restaura el
 * estado anterior y se reemula desde el primer frame divergente con la marca
 * repeating=true para suprimir audio/video/vibracion.
 *
 * El handshake READY/START, pausa/reanudacion, cierre y los hashes periodicos
 * de regiones de memoria viajan por el mismo transporte TCP enmarcado.
 * Ninguna espera bloquea la interfaz: si falta entrada remota se predice hasta
 * el limite de rollback y despues se detiene el avance del core.
 */

#include "netplay_session.hpp"
#include "netplay_desync.hpp"
#include "netplay_delay.hpp"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SESSION_UNKNOWN_FRAME 0xFFFFFFFFu

static void session_logf(const netplay_session *session, const char *fmt, ...)
{
    if (!session || !session->logger || !fmt) {
        return;
    }
    char line[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    line[sizeof(line) - 1] = '\0';
    session->logger(line);
}

static uint32_t history_index(uint32_t frame)
{
    return frame % NETPLAY_SESSION_HISTORY;
}

static void store_local_input(netplay_session *session, uint32_t target_frame,
                              uint16_t buttons)
{
    const uint32_t idx = history_index(target_frame);
    session->local_frames[idx] = target_frame;
    session->local_buttons[idx] = buttons;
    session->local_valid[idx] = true;
}

static bool lookup_local_input(const netplay_session *session, uint32_t frame,
                               uint16_t *buttons)
{
    const uint32_t idx = history_index(frame);
    if (!session->local_valid[idx] || session->local_frames[idx] != frame) {
        return false;
    }
    if (buttons) {
        *buttons = session->local_buttons[idx];
    }
    return true;
}

static void store_remote_input(netplay_session *session, uint32_t frame,
                               uint16_t buttons)
{
    const uint32_t idx = history_index(frame);
    session->remote_frames[idx] = frame;
    session->remote_buttons[idx] = buttons;
    session->remote_valid[idx] = true;
}

static bool lookup_remote_input(const netplay_session *session, uint32_t frame,
                                uint16_t *buttons)
{
    const uint32_t idx = history_index(frame);
    if (!session->remote_valid[idx] || session->remote_frames[idx] != frame) {
        return false;
    }
    if (buttons) {
        *buttons = session->remote_buttons[idx];
    }
    return true;
}

static uint16_t predict_remote_before(const netplay_session *session, uint32_t frame)
{
    const uint32_t lower = frame > NETPLAY_SESSION_HISTORY
                               ? frame - NETPLAY_SESSION_HISTORY
                               : 0;
    for (uint32_t back = frame; back > lower; --back) {
        const uint32_t candidate = back - 1;
        uint16_t buttons = 0;
        if (lookup_remote_input(session, candidate, &buttons)) {
            return buttons;
        }
    }
    if (session->has_last_remote_real &&
        session->last_remote_real_frame < frame) {
        return session->last_remote_real_buttons;
    }
    return 0;
}

static uint8_t *ensure_scratch(netplay_session *session, size_t need)
{
    if (need == 0) {
        return NULL;
    }
    if (session->scratch_size >= need && session->scratch) {
        return session->scratch;
    }
    uint8_t *next = (uint8_t *)malloc(need);
    if (!next) {
        session_logf(session, "scratch_alloc_failed size=%u", (unsigned)need);
        return NULL;
    }
    free(session->scratch);
    session->scratch = next;
    session->scratch_size = need;
    return session->scratch;
}

static netplay_input make_input(uint8_t port, uint16_t buttons)
{
    netplay_input input;
    memset(&input, 0, sizeof(input));
    input.port = port;
    input.device = 1;
    input.buttons = buttons;
    return input;
}

static bool session_send_message(netplay_session *session, netplay_msg_type type,
                                 const uint8_t *payload, size_t payload_len)
{
    uint8_t message[NETPLAY_HEADER_SIZE + NETPLAY_INPUT_PAYLOAD_SIZE];
    const size_t total = netplay_message_write(message, sizeof(message), type,
                                               payload, payload_len);
    if (total == 0) {
        return false;
    }
    return netplay_send(session->remote_peer, message, total);
}

static void store_local_hash(netplay_session *session, uint32_t frame, uint32_t hash)
{
    const uint32_t idx = frame % NETPLAY_SESSION_HASH_SLOTS;
    if (session->hash_local_valid[idx] && session->hash_local_frames[idx] != frame) {
        session->hash_compared[idx] = false;
    }
    session->hash_local_frames[idx] = frame;
    session->hash_local_values[idx] = hash;
    session->hash_local_valid[idx] = true;
    if (session->hash_remote_valid[idx] &&
        session->hash_remote_frames[idx] != frame) {
        session->hash_remote_valid[idx] = false;
        session->hash_compared[idx] = false;
    }
}

static void store_remote_hash(netplay_session *session, uint32_t frame, uint32_t hash)
{
    const uint32_t idx = frame % NETPLAY_SESSION_HASH_SLOTS;
    if (session->hash_remote_valid[idx] && session->hash_remote_frames[idx] != frame) {
        session->hash_compared[idx] = false;
    }
    session->hash_remote_frames[idx] = frame;
    session->hash_remote_values[idx] = hash;
    session->hash_remote_valid[idx] = true;
    if (session->hash_local_valid[idx] &&
        session->hash_local_frames[idx] != frame) {
        session->hash_local_valid[idx] = false;
        session->hash_compared[idx] = false;
    }
}

static void compare_hash(netplay_session *session, uint32_t frame)
{
    const uint32_t idx = frame % NETPLAY_SESSION_HASH_SLOTS;
    if (session->hash_compared[idx]) {
        return;
    }
    if (!session->hash_local_valid[idx] || !session->hash_remote_valid[idx] ||
        session->hash_local_frames[idx] != frame ||
        session->hash_remote_frames[idx] != frame) {
        return;
    }
    const uint32_t local = session->hash_local_values[idx];
    const uint32_t remote = session->hash_remote_values[idx];
    const bool mismatch = netplay_desync_check(local, remote);
    session->hash_compared[idx] = true;

    netplay_desync_state state;
    memset(&state, 0, sizeof(state));
    state.state_hash = local;
    state.input_hash = 0;
    state.frame_count = (int)frame;
    netplay_desync_register_state(&state);

    if (mismatch) {
        session->desyncs++;
        session_logf(session, "desync frame=%u local=%08x remote=%08x",
                     (unsigned)frame, (unsigned)local, (unsigned)remote);
    }
}

static void maybe_complete_handshake(netplay_session *session)
{
    if (!session->local_ready_sent || !session->remote_ready) {
        return;
    }
    if (session->state != NETPLAY_SESSION_CONNECTING &&
        session->state != NETPLAY_SESSION_SYNCING) {
        return;
    }

    if (session->local_peer == NETPLAY_PEER_HOST) {
        if (!session->start_sent) {
            if (!session_send_message(session, NETPLAY_MSG_START, NULL, 0)) {
                return;
            }
            session->start_sent = true;
            session_logf(session, "start_sent");
        }
        session->state = NETPLAY_SESSION_PLAYING;
        netplay_set_state(NETPLAY_STATE_PLAYING);
        session_logf(session, "handshake_complete role=host delay=%d",
                     session->input_delay);
    } else {
        if (!session->start_received) {
            return;
        }
        session->state = NETPLAY_SESSION_PLAYING;
        netplay_set_state(NETPLAY_STATE_PLAYING);
        session_logf(session, "handshake_complete role=guest delay=%d",
                     session->input_delay);
    }
}

static void process_session_message(netplay_session *session, netplay_msg_type type,
                                    const uint8_t *payload, size_t payload_len)
{
    switch (type) {
        case NETPLAY_MSG_INPUT: {
            uint32_t frame = 0;
            uint8_t port = 0, device = 0;
            uint16_t buttons = 0;
            if (!netplay_input_payload_read(payload, payload_len, &frame,
                                            &port, &device, &buttons)) {
                session_logf(session, "bad_input_payload len=%u", (unsigned)payload_len);
                return;
            }
            (void)port;
            (void)device;
            if (session->local_seeded && frame < (uint32_t)session->frame_count) {
                const uint32_t oldest_ok = session->buffer_base;
                if (frame < oldest_ok ||
                    (uint32_t)session->frame_count - frame > NETPLAY_ROLLBACK_LIMIT) {
                    const uint32_t idx = history_index(frame);
                    if (session->sim_valid[idx] &&
                        session->sim_frames[idx] == frame &&
                        session->sim_remote_buttons[idx] != buttons) {
                        session->stale_rollbacks++;
                        session_logf(session,
                                     "rollback_stale frame=%u current=%d",
                                     (unsigned)frame, session->frame_count);
                    }
                }
            }
            store_remote_input(session, frame, buttons);
            if (!session->has_last_remote_real ||
                frame >= session->last_remote_real_frame) {
                session->has_last_remote_real = true;
                session->last_remote_real_frame = frame;
                session->last_remote_real_buttons = buttons;
            }
            break;
        }
        case NETPLAY_MSG_STATE_HASH: {
            uint32_t frame = 0, hash = 0;
            if (!netplay_hash_payload_read(payload, payload_len, &frame, &hash)) {
                session_logf(session, "bad_hash_payload len=%u", (unsigned)payload_len);
                return;
            }
            store_remote_hash(session, frame, hash);
            compare_hash(session, frame);
            break;
        }
        case NETPLAY_MSG_READY:
            if (!session->remote_ready) {
                session->remote_ready = true;
                session_logf(session, "ready_received");
            }
            break;
        case NETPLAY_MSG_START:
            if (!session->start_received) {
                session->start_received = true;
                session_logf(session, "start_received");
            }
            break;
        case NETPLAY_MSG_PAUSE:
            session->remote_paused = true;
            if (session->state != NETPLAY_SESSION_OFF &&
                session->state != NETPLAY_SESSION_CLOSING &&
                session->state != NETPLAY_SESSION_PAUSED) {
                session->state = NETPLAY_SESSION_PAUSED;
                netplay_set_state(NETPLAY_STATE_PAUSED);
                session_logf(session, "remote_pause");
            }
            break;
        case NETPLAY_MSG_RESUME:
            session->remote_paused = false;
            if (!session->local_paused &&
                session->state == NETPLAY_SESSION_PAUSED) {
                session->state = NETPLAY_SESSION_PLAYING;
                netplay_set_state(NETPLAY_STATE_PLAYING);
                session_logf(session, "remote_resume");
            }
            break;
        case NETPLAY_MSG_CLOSE:
            session->remote_closed = true;
            if (session->state != NETPLAY_SESSION_OFF) {
                session->state = NETPLAY_SESSION_CLOSING;
                netplay_set_state(NETPLAY_STATE_CLOSING);
            }
            session_logf(session, "remote_close");
            break;
        case NETPLAY_MSG_KICK:
            session->remote_closed = true;
            if (session->state != NETPLAY_SESSION_OFF) {
                session->state = NETPLAY_SESSION_CLOSING;
                netplay_set_state(NETPLAY_STATE_CLOSING);
            }
            session_logf(session, "remote_kick");
            break;
        case NETPLAY_MSG_PING:
            session_send_message(session, NETPLAY_MSG_PONG, NULL, 0);
            break;
        case NETPLAY_MSG_PONG:
            break;
        default:
            session_logf(session, "unsupported_message type=%u", (unsigned)type);
            break;
    }
}

static void drain_messages(netplay_session *session)
{
    uint8_t message[NETPLAY_MAX_MESSAGE];
    unsigned guard = 0;
    while (guard++ < 256 && netplay_has_data()) {
        netplay_peer_id peer = NETPLAY_PEER_NONE;
        const size_t len = netplay_recv(&peer, message, sizeof(message));
        if (len == 0) {
            break;
        }
        if (peer != session->remote_peer) {
            continue;
        }
        netplay_header header;
        const uint8_t *payload = NULL;
        size_t payload_len = 0;
        if (!netplay_message_read(message, len, &header, &payload, &payload_len)) {
            session_logf(session, "invalid_message len=%u", (unsigned)len);
            continue;
        }
        process_session_message(session, (netplay_msg_type)header.type,
                                payload, payload_len);
    }
}

static void process_transport(netplay_session *session)
{
    if (!session || session->state == NETPLAY_SESSION_OFF) {
        return;
    }

    netplay_update();
    const bool connected = netplay_peer_is_connected(session->remote_peer);
    if (session->ever_connected && !connected && !session->connection_lost) {
        session->connection_lost = true;
        if (session->state != NETPLAY_SESSION_CLOSING) {
            session->state = NETPLAY_SESSION_CLOSING;
        }
        netplay_set_state(NETPLAY_STATE_CLOSING);
        session_logf(session, "connection_lost");
    }

    if (connected && !session->ever_connected) {
        session->ever_connected = true;
        netplay_set_state(NETPLAY_STATE_SYNCING);
        session_logf(session, "connected local=%u remote=%u",
                     (unsigned)session->local_peer,
                     (unsigned)session->remote_peer);
    }

    if (connected && session->state == NETPLAY_SESSION_CONNECTING) {
        session->state = NETPLAY_SESSION_SYNCING;
    }

    if (connected &&
        (session->state == NETPLAY_SESSION_SYNCING ||
         session->state == NETPLAY_SESSION_CONNECTING) &&
        !session->local_ready_sent && !session->connection_lost) {
        if (session_send_message(session, NETPLAY_MSG_READY, NULL, 0)) {
            session->local_ready_sent = true;
            session_logf(session, "ready_sent");
        }
    }

    if (connected && !session->connection_lost) {
        drain_messages(session);
    }
    maybe_complete_handshake(session);
}

static bool serialize_current(netplay_session *session,
                              const netplay_session_callbacks *callbacks,
                              size_t *out_size)
{
    if (!callbacks->core_serialize_size || !callbacks->core_serialize) {
        return false;
    }
    const size_t size = callbacks->core_serialize_size();
    if (size == 0) {
        session_logf(session, "serialize_size_zero");
        return false;
    }
    uint8_t *buffer = ensure_scratch(session, size);
    if (!buffer) {
        return false;
    }
    if (!callbacks->core_serialize(buffer, size)) {
        session_logf(session, "serialize_failed size=%u", (unsigned)size);
        return false;
    }
    if (out_size) {
        *out_size = size;
    }
    return true;
}

static bool compute_hash_at(netplay_session *session,
                            const netplay_session_callbacks *callbacks,
                            uint32_t hash_frame, uint32_t *hash_out)
{
    if (!callbacks->core_state_hash || !callbacks->core_unserialize) {
        return false;
    }
    const uint32_t current = (uint32_t)session->frame_count;
    if (hash_frame > current) {
        return false;
    }
    if (hash_frame == current) {
        *hash_out = callbacks->core_state_hash();
        return true;
    }
    if (hash_frame < session->buffer_base) {
        return false;
    }
    const uint32_t snap_index = hash_frame - session->buffer_base;
    const uint32_t current_index = current - session->buffer_base;
    const size_t snap_size = netplay_buffer_get_state_size(&session->buf, snap_index);
    const size_t current_size = netplay_buffer_get_state_size(&session->buf, current_index);
    if (snap_size == 0 || current_size == 0) {
        return false;
    }
    const size_t need = snap_size > current_size ? snap_size : current_size;
    uint8_t *scratch = ensure_scratch(session, need);
    if (!scratch) {
        return false;
    }
    if (netplay_buffer_get_state(&session->buf, snap_index, scratch, snap_size) != snap_size) {
        return false;
    }
    if (!callbacks->core_unserialize(scratch, snap_size)) {
        session_logf(session, "hash_unserialize_failed frame=%u", (unsigned)hash_frame);
        return false;
    }
    const uint32_t hash = callbacks->core_state_hash();
    if (netplay_buffer_get_state(&session->buf, current_index, scratch, current_size) != current_size) {
        session_logf(session, "hash_restore_read_failed frame=%u", (unsigned)hash_frame);
        return false;
    }
    if (!callbacks->core_unserialize(scratch, current_size)) {
        session_logf(session, "hash_restore_failed frame=%u", (unsigned)hash_frame);
        return false;
    }
    *hash_out = hash;
    return true;
}

static void maybe_compute_hashes(netplay_session *session,
                                 const netplay_session_callbacks *callbacks)
{
    while (session->confirmed_count >= session->next_hash_frame) {
        const uint32_t hash_frame = session->next_hash_frame;
        session->next_hash_frame += NETPLAY_SYNC_INTERVAL;
        if (hash_frame > (uint32_t)session->frame_count) {
            continue;
        }
        uint32_t hash = 0;
        if (!compute_hash_at(session, callbacks, hash_frame, &hash)) {
            session_logf(session, "hash_unavailable frame=%u", (unsigned)hash_frame);
            continue;
        }
        store_local_hash(session, hash_frame, hash);
        uint8_t payload[NETPLAY_HASH_PAYLOAD_SIZE];
        if (netplay_hash_payload_write(payload, hash_frame, hash) ==
            NETPLAY_HASH_PAYLOAD_SIZE) {
            session_send_message(session, NETPLAY_MSG_STATE_HASH, payload,
                                 NETPLAY_HASH_PAYLOAD_SIZE);
        }
        compare_hash(session, hash_frame);
    }
}

static void advance_confirmed(netplay_session *session)
{
    for (;;) {
        const uint32_t frame = session->confirmed_count;
        const uint32_t idx = history_index(frame);
        if (!session->sim_valid[idx] ||
            session->sim_frames[idx] != frame ||
            !session->sim_remote_real[idx]) {
            break;
        }
        session->confirmed_count++;
    }
}

static bool resimulate_from(netplay_session *session,
                            const netplay_session_callbacks *callbacks,
                            uint32_t first_frame)
{
    const uint32_t current = (uint32_t)session->frame_count;
    if (first_frame >= current) {
        return true;
    }
    const uint32_t count = current - first_frame;
    if (count > NETPLAY_ROLLBACK_LIMIT || first_frame < session->buffer_base) {
        return false;
    }
    const uint32_t snap_index = first_frame - session->buffer_base;
    const size_t state_size = netplay_buffer_get_state_size(&session->buf, snap_index);
    if (state_size == 0) {
        return false;
    }
    uint8_t *scratch = ensure_scratch(session, state_size);
    if (!scratch) {
        return false;
    }
    if (netplay_buffer_get_state(&session->buf, snap_index, scratch, state_size) != state_size) {
        return false;
    }
    if (!callbacks->core_unserialize(scratch, state_size)) {
        session_logf(session, "rollback_unserialize_failed frame=%u",
                     (unsigned)first_frame);
        return false;
    }

    uint16_t predicted = 0;
    bool found_prediction = false;
    const uint32_t scan_lower = first_frame > NETPLAY_SESSION_HISTORY
                                    ? first_frame - NETPLAY_SESSION_HISTORY
                                    : 0;
    for (uint32_t back = first_frame; back > scan_lower; --back) {
        uint16_t buttons = 0;
        if (lookup_remote_input(session, back - 1, &buttons)) {
            predicted = buttons;
            found_prediction = true;
            break;
        }
    }
    if (!found_prediction && session->has_last_remote_real &&
        session->last_remote_real_frame < first_frame) {
        predicted = session->last_remote_real_buttons;
    }

    bool ok = true;
    session->repeating = true;
    for (uint32_t frame = first_frame; frame < current; ++frame) {
        uint16_t local_buttons = 0;
        if (!lookup_local_input(session, frame, &local_buttons)) {
            local_buttons = 0;
        }
        const netplay_input local = make_input(0, local_buttons);

        uint16_t remote_buttons = predicted;
        bool remote_real = false;
        uint16_t real_buttons = 0;
        if (lookup_remote_input(session, frame, &real_buttons)) {
            predicted = real_buttons;
            remote_buttons = real_buttons;
            remote_real = true;
        }
        const netplay_input remote = make_input(1, remote_buttons);

        const uint32_t idx = history_index(frame);
        session->sim_frames[idx] = frame;
        session->sim_remote_buttons[idx] = remote_buttons;
        session->sim_remote_real[idx] = remote_real;
        session->sim_valid[idx] = true;

        callbacks->set_input(&local, &remote, true);
        callbacks->core_run();

        const size_t next_size = callbacks->core_serialize_size();
        if (next_size == 0) {
            ok = false;
            break;
        }
        scratch = ensure_scratch(session, next_size);
        if (!scratch) {
            ok = false;
            break;
        }
        if (!callbacks->core_serialize(scratch, next_size)) {
            session_logf(session, "rollback_serialize_failed frame=%u",
                         (unsigned)frame);
            ok = false;
            break;
        }
        const uint32_t next_frame = frame + 1;
        if (next_frame < session->buffer_base) {
            ok = false;
            break;
        }
        const uint32_t bidx = next_frame - session->buffer_base;
        if (!netplay_buffer_update_state(&session->buf, bidx, scratch, next_size)) {
            session_logf(session, "rollback_buffer_failed frame=%u",
                         (unsigned)next_frame);
            ok = false;
            break;
        }
    }
    session->repeating = false;
    if (!ok) {
        return false;
    }

    session->rollbacks++;
    session->rollback_frames += (int)count;
    if (session->rollbacks == 1 || session->rollbacks % 60 == 0) {
        session_logf(session, "rollback earliest=%u frames=%u total=%d",
                     (unsigned)first_frame, (unsigned)count, session->rollbacks);
    }
    return true;
}

static bool apply_received_inputs(netplay_session *session,
                                  const netplay_session_callbacks *callbacks)
{
    if (!session->local_seeded) {
        return true;
    }
    const uint32_t current = (uint32_t)session->frame_count;
    uint32_t oldest = 0;
    if (current > NETPLAY_ROLLBACK_LIMIT) {
        oldest = current - NETPLAY_ROLLBACK_LIMIT;
    }
    if (oldest < session->buffer_base) {
        oldest = session->buffer_base;
    }

    uint32_t earliest = SESSION_UNKNOWN_FRAME;
    for (uint32_t frame = oldest; frame < current; ++frame) {
        const uint32_t idx = history_index(frame);
        if (!session->sim_valid[idx] || session->sim_frames[idx] != frame) {
            continue;
        }
        uint16_t real_buttons = 0;
        if (!lookup_remote_input(session, frame, &real_buttons)) {
            continue;
        }
        if (session->sim_remote_buttons[idx] != real_buttons &&
            frame < earliest) {
            earliest = frame;
        }
    }

    if (earliest != SESSION_UNKNOWN_FRAME) {
        if (!resimulate_from(session, callbacks, earliest)) {
            session_logf(session, "rollback_failed frame=%u", (unsigned)earliest);
            return false;
        }
    }

    for (uint32_t frame = session->confirmed_count; frame < current; ++frame) {
        const uint32_t idx = history_index(frame);
        if (!session->sim_valid[idx] || session->sim_frames[idx] != frame) {
            continue;
        }
        if (session->sim_remote_real[idx]) {
            continue;
        }
        uint16_t real_buttons = 0;
        if (!lookup_remote_input(session, frame, &real_buttons)) {
            continue;
        }
        if (session->sim_remote_buttons[idx] == real_buttons) {
            session->sim_remote_real[idx] = true;
        }
    }
    advance_confirmed(session);
    return true;
}

static bool seed_session(netplay_session *session,
                         const netplay_session_callbacks *callbacks)
{
    size_t size = 0;
    if (!serialize_current(session, callbacks, &size)) {
        return false;
    }
    const netplay_input empty = make_input(0, 0);
    if (netplay_buffer_push(&session->buf, &empty, session->scratch, size) != NETPLAY_BUF_OK) {
        session_logf(session, "seed_buffer_failed");
        return false;
    }
    session->buffer_base = 0;
    session->local_seeded = true;
    session->confirmed_count = 0;
    session->next_hash_frame = NETPLAY_SYNC_INTERVAL;
    session_logf(session, "session_seeded state_size=%u", (unsigned)size);
    return true;
}

bool netplay_session_init(netplay_session *session, const netplay_config *config)
{
    if (!session || !config) {
        return false;
    }
    if (config->peer_id != NETPLAY_PEER_HOST &&
        config->peer_id != NETPLAY_PEER_GUEST) {
        return false;
    }

    memset(session, 0, sizeof(netplay_session));
    if (netplay_buffer_init(&session->buf) != NETPLAY_BUF_OK) {
        return false;
    }

    session->state = NETPLAY_SESSION_CONNECTING;
    session->local_peer = config->peer_id;
    session->remote_peer = config->peer_id == NETPLAY_PEER_HOST
                               ? NETPLAY_PEER_GUEST
                               : NETPLAY_PEER_HOST;
    int delay = config->input_delay;
    if (delay < NETPLAY_MIN_DELAY) delay = NETPLAY_MIN_DELAY;
    if (delay > NETPLAY_MAX_DELAY) delay = NETPLAY_MAX_DELAY;
    session->input_delay = delay;
    session->next_hash_frame = NETPLAY_SYNC_INTERVAL;
    return true;
}

void netplay_session_cleanup(netplay_session *session)
{
    if (!session) {
        return;
    }
    netplay_buffer_cleanup(&session->buf);
    free(session->scratch);
    session->scratch = NULL;
    session->scratch_size = 0;
    memset(session, 0, sizeof(netplay_session));
    session->state = NETPLAY_SESSION_OFF;
}

void netplay_session_set_logger(netplay_session *session, netplay_session_log_fn logger)
{
    if (!session) {
        return;
    }
    session->logger = logger;
}

void netplay_session_poll(netplay_session *session)
{
    if (!session || session->state == NETPLAY_SESSION_OFF) {
        return;
    }
    process_transport(session);
}

bool netplay_session_frame(netplay_session *session,
                           const netplay_session_callbacks *callbacks)
{
    if (!session || !callbacks) {
        return false;
    }
    if (!callbacks->core_run || !callbacks->core_serialize_size ||
        !callbacks->core_serialize || !callbacks->core_unserialize ||
        !callbacks->core_state_hash || !callbacks->get_input ||
        !callbacks->set_input) {
        return false;
    }
    if (session->state == NETPLAY_SESSION_OFF ||
        session->state == NETPLAY_SESSION_CLOSING) {
        return false;
    }

    process_transport(session);
    if (session->connection_lost || session->remote_closed) {
        return false;
    }
    if (session->state == NETPLAY_SESSION_CONNECTING ||
        session->state == NETPLAY_SESSION_SYNCING ||
        session->state == NETPLAY_SESSION_PAUSED) {
        return true;
    }
    if (session->state != NETPLAY_SESSION_PLAYING) {
        return true;
    }

    if (!session->local_seeded) {
        if (!seed_session(session, callbacks)) {
            return false;
        }
    }
    if (!apply_received_inputs(session, callbacks)) {
        return false;
    }
    maybe_compute_hashes(session, callbacks);

    const int pending = session->frame_count - (int)session->confirmed_count;
    if (pending >= NETPLAY_ROLLBACK_LIMIT) {
        session->stalls++;
        if (!session->logged_stall) {
            session->logged_stall = true;
            session_logf(session, "stall frame=%d confirmed=%u",
                         session->frame_count,
                         (unsigned)session->confirmed_count);
        }
        return true;
    }
    session->logged_stall = false;

    const uint32_t frame = (uint32_t)session->frame_count;
    uint8_t input_payload[NETPLAY_INPUT_PAYLOAD_SIZE];

    /*
     * El retardo se envia por adelantado: al capturar en t se comunica al par
     * la entrada aplicada en t+D, de modo que con D >= latencia llegue antes
     * de necesitarse. Los primeros D frames se anuncian neutros una vez.
     */
    if (frame == 0 && session->input_delay > 0) {
        for (uint32_t f = 0; f < (uint32_t)session->input_delay; ++f) {
            netplay_input_payload_write(input_payload, f, 0, 1, 0);
            if (!session_send_message(session, NETPLAY_MSG_INPUT, input_payload,
                                      NETPLAY_INPUT_PAYLOAD_SIZE)) {
                if (!netplay_peer_is_connected(session->remote_peer)) {
                    session->connection_lost = true;
                    session->state = NETPLAY_SESSION_CLOSING;
                    session_logf(session, "connection_lost");
                    return false;
                }
                return true;
            }
        }
    }

    const netplay_input physical = callbacks->get_input();
    const uint32_t target_frame = frame + (uint32_t)session->input_delay;
    store_local_input(session, target_frame, physical.buttons);
    uint16_t local_buttons = 0;
    if (!lookup_local_input(session, frame, &local_buttons)) {
        local_buttons = 0;
    }

    netplay_input_payload_write(input_payload, target_frame, 0, 1,
                                physical.buttons);
    if (!session_send_message(session, NETPLAY_MSG_INPUT, input_payload,
                              NETPLAY_INPUT_PAYLOAD_SIZE)) {
        if (!netplay_peer_is_connected(session->remote_peer)) {
            session->connection_lost = true;
            session->state = NETPLAY_SESSION_CLOSING;
            session_logf(session, "connection_lost");
            return false;
        }
        return true;
    }

    uint16_t real_buttons = 0;
    const bool remote_real = lookup_remote_input(session, frame, &real_buttons);
    const uint16_t remote_buttons = remote_real
                                        ? real_buttons
                                        : predict_remote_before(session, frame);
    const netplay_input local = make_input(0, local_buttons);
    const netplay_input remote = make_input(1, remote_buttons);

    const uint32_t idx = history_index(frame);
    session->sim_frames[idx] = frame;
    session->sim_remote_buttons[idx] = remote_buttons;
    session->sim_remote_real[idx] = remote_real;
    session->sim_valid[idx] = true;

    session->repeating = false;
    callbacks->set_input(&local, &remote, false);
    callbacks->core_run();

    size_t state_size = 0;
    if (!serialize_current(session, callbacks, &state_size)) {
        return false;
    }
    if (netplay_buffer_is_full(&session->buf)) {
        if (netplay_buffer_pop(&session->buf) != NETPLAY_BUF_OK) {
            session_logf(session, "buffer_pop_failed");
            return false;
        }
        session->buffer_base++;
    }
    const netplay_input stored = make_input(0, local_buttons);
    if (netplay_buffer_push(&session->buf, &stored, session->scratch,
                            state_size) != NETPLAY_BUF_OK) {
        session_logf(session, "buffer_push_failed frame=%u", (unsigned)frame);
        return false;
    }
    session->frame_count++;
    advance_confirmed(session);
    maybe_compute_hashes(session, callbacks);
    return true;
}

netplay_session_state netplay_session_get_state(const netplay_session *session)
{
    if (!session) {
        return NETPLAY_SESSION_OFF;
    }
    return session->state;
}

void netplay_session_pause(netplay_session *session)
{
    if (!session) {
        return;
    }
    if (session->state == NETPLAY_SESSION_OFF ||
        session->state == NETPLAY_SESSION_CLOSING) {
        return;
    }
    if (session->state != NETPLAY_SESSION_PLAYING &&
        session->state != NETPLAY_SESSION_PAUSED) {
        return;
    }
    if (!session->local_paused) {
        session->local_paused = true;
        if (netplay_peer_is_connected(session->remote_peer)) {
            session_send_message(session, NETPLAY_MSG_PAUSE, NULL, 0);
        }
        session_logf(session, "local_pause");
    }
    if (session->state != NETPLAY_SESSION_PAUSED) {
        session->state = NETPLAY_SESSION_PAUSED;
        netplay_set_state(NETPLAY_STATE_PAUSED);
    }
}

void netplay_session_resume(netplay_session *session)
{
    if (!session) {
        return;
    }
    if (session->state != NETPLAY_SESSION_PAUSED) {
        return;
    }
    if (session->local_paused) {
        session->local_paused = false;
        if (netplay_peer_is_connected(session->remote_peer)) {
            session_send_message(session, NETPLAY_MSG_RESUME, NULL, 0);
        }
        session_logf(session, "local_resume");
    }
    if (!session->remote_paused) {
        session->state = NETPLAY_SESSION_PLAYING;
        netplay_set_state(NETPLAY_STATE_PLAYING);
    }
}

void netplay_session_close(netplay_session *session)
{
    if (!session) {
        return;
    }
    if (session->state == NETPLAY_SESSION_OFF ||
        session->state == NETPLAY_SESSION_CLOSING) {
        return;
    }
    if (netplay_peer_is_connected(session->remote_peer)) {
        session_send_message(session, NETPLAY_MSG_CLOSE, NULL, 0);
    }
    session->state = NETPLAY_SESSION_CLOSING;
    netplay_set_state(NETPLAY_STATE_CLOSING);
    session_logf(session, "local_close");
}

bool netplay_session_is_repeating(const netplay_session *session)
{
    if (!session) {
        return false;
    }
    return session->repeating;
}
