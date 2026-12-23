/*
 * netplay_session.cpp - Fase 2 implementacion del bucle de sesion rollback
 *
 * En cada frame nuevo: captura la entrada fisica local una vez, la agenda
 * con retardo configurable, envia la entrada aplicada al par, predice la
 * entrada remota si aun no llega, guarda el estado previo y avanza el core.
 * Al llegar una entrada remota distinta de la predicha se restaura el
 * estado anterior y se reemula desde el primer frame divergente con la marca
 * repeating=true para suprimir audio/video/vibracion.
 *
 * Fase 2: se anaden mensajes de handshake, fingerprint, savestate en trozos,
 * barrera de listos, retardo automatico, slots/controles y union en caliente.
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

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__WUT__)
#include <coreinit/time.h>
#else
#include <time.h>
#endif

#define SESSION_UNKNOWN_FRAME 0xFFFFFFFFu

static netplay_stage_hook_fn g_stage_hook = NULL;

void netplay_session_set_stage_hook(netplay_stage_hook_fn hook)
{
    g_stage_hook = hook;
}

static void session_stage(unsigned stage)
{
    if (g_stage_hook) {
        g_stage_hook(stage);
    }
}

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

static uint32_t session_now_ms(void)
{
#ifdef _WIN32
    return static_cast<uint32_t>(GetTickCount64());
#elif defined(__WUT__)
    return static_cast<uint32_t>(OSTicksToMilliseconds(OSGetSystemTime()));
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return static_cast<uint32_t>(ts.tv_sec) * 1000u +
           static_cast<uint32_t>(ts.tv_nsec / 1000000u);
#endif
}

static uint64_t session_now_us(void)
{
#ifdef _WIN32
    static LARGE_INTEGER frequency{};
    if (frequency.QuadPart == 0) {
        QueryPerformanceFrequency(&frequency);
    }
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (frequency.QuadPart <= 0) {
        return static_cast<uint64_t>(GetTickCount64()) * 1000ull;
    }
    const uint64_t ticks = static_cast<uint64_t>(now.QuadPart);
    const uint64_t freq = static_cast<uint64_t>(frequency.QuadPart);
    return (ticks / freq) * 1000000ull +
           ((ticks % freq) * 1000000ull) / freq;
#elif defined(__WUT__)
    return static_cast<uint64_t>(OSTicksToMicroseconds(OSGetSystemTime()));
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return static_cast<uint64_t>(ts.tv_sec) * 1000000ull +
           static_cast<uint64_t>(ts.tv_nsec / 1000u);
#endif
}

static bool session_ping_allowed(const netplay_session *session)
{
    if (!session) {
        return false;
    }
    if (session->state != NETPLAY_SESSION_PLAYING) {
        return false;
    }
    if (session->local_paused || session->remote_paused) {
        return false;
    }
    if (session->shared_state_pending || session->shared_state_recv_active) {
        return false;
    }
    return true;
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

/* ---- Envio y rechazo ---- */

static bool session_send_message(netplay_session *session, netplay_msg_type type,
                                 const uint8_t *payload, size_t payload_len)
{
    session_stage(NETPLAY_STAGE_TRANSPORT_SEND);
    uint8_t message[NETPLAY_HEADER_SIZE + NETPLAY_MAX_PAYLOAD];
    const size_t total = netplay_message_write(message, sizeof(message), type,
                                               payload, payload_len);
    if (total == 0) {
        return false;
    }
    return netplay_send(session->remote_peer, message, total);
}

#define NETPLAY_SHARED_STATE_CHUNKS_PER_POLL 64

static size_t slot_state_start_write(uint8_t *out, uint8_t slot, uint8_t action,
                                     uint32_t state_size)
{
    if (!out) {
        return 0;
    }
    out[0] = slot;
    out[1] = action;
    out[2] = static_cast<uint8_t>(state_size & 0xFFu);
    out[3] = static_cast<uint8_t>((state_size >> 8) & 0xFFu);
    out[4] = static_cast<uint8_t>((state_size >> 16) & 0xFFu);
    out[5] = static_cast<uint8_t>((state_size >> 24) & 0xFFu);
    return NETPLAY_SLOT_STATE_START_PAYLOAD_SIZE;
}

static bool slot_state_start_read(const uint8_t *payload, size_t len,
                                  uint8_t *slot, uint8_t *action,
                                  uint32_t *state_size)
{
    if (!payload || len < NETPLAY_SLOT_STATE_START_PAYLOAD_SIZE || !slot ||
        !action || !state_size) {
        return false;
    }
    *slot = payload[0];
    *action = payload[1];
    *state_size = static_cast<uint32_t>(payload[2]) |
                  (static_cast<uint32_t>(payload[3]) << 8) |
                  (static_cast<uint32_t>(payload[4]) << 16) |
                  (static_cast<uint32_t>(payload[5]) << 24);
    return true;
}

static size_t slot_state_ack_write(uint8_t *out, uint8_t slot, uint8_t action)
{
    if (!out) {
        return 0;
    }
    out[0] = slot;
    out[1] = action;
    return NETPLAY_SLOT_STATE_ACK_PAYLOAD_SIZE;
}

static bool slot_state_ack_read(const uint8_t *payload, size_t len,
                                uint8_t *slot, uint8_t *action)
{
    if (!payload || len < NETPLAY_SLOT_STATE_ACK_PAYLOAD_SIZE || !slot ||
        !action) {
        return false;
    }
    *slot = payload[0];
    *action = payload[1];
    return true;
}

static void session_note_connection_lost(netplay_session *session)
{
    session->connection_lost = true;
    if (session->state != NETPLAY_SESSION_CLOSING) {
        session->state = NETPLAY_SESSION_CLOSING;
    }
    netplay_set_state(NETPLAY_STATE_CLOSING);
    session_logf(session, "connection_lost");
}

static void session_reject_code(netplay_session *session, uint8_t code,
                                const char *reason)
{
    const char *text = reason ? reason : "unknown";
    session_logf(session, "session_rejected reason=%s", text);
    session->reject_code = code;
    snprintf(session->reject_reason, sizeof(session->reject_reason), "%s",
             text);
    session->sync_rejected = true;
    free(session->sync_buffer);
    session->sync_buffer = NULL;
    session->sync_buffer_size = 0;
    session->sync_total_size = 0;
    session->sync_received_size = 0;
    session->sync_chunks_received = 0;
    session->sync_state = NETPLAY_SYNC_OFF;
    if (session->state != NETPLAY_SESSION_OFF) {
        session->state = NETPLAY_SESSION_CLOSING;
        netplay_set_state(NETPLAY_STATE_CLOSING);
    }
    if (netplay_peer_is_connected(session->remote_peer)) {
        uint8_t payload[NETPLAY_REJECT_PAYLOAD_SIZE];
        if (netplay_reject_payload_write(payload, code, text) ==
            NETPLAY_REJECT_PAYLOAD_SIZE) {
            session_send_message(session, NETPLAY_MSG_REJECT, payload,
                                 NETPLAY_REJECT_PAYLOAD_SIZE);
        }
    }
}

static void session_reject(netplay_session *session, const char *reason)
{
    session_reject_code(session, NETPLAY_REJECT_STATE, reason);
}

/* ---- Sincronizacion de savestate ---- */

static bool session_send_sync_start(netplay_session *session, size_t state_size)
{
    uint8_t payload[NETPLAY_SYNC_START_PAYLOAD_SIZE];
    if (netplay_sync_start_payload_write(payload, (uint32_t)state_size) !=
        NETPLAY_SYNC_START_PAYLOAD_SIZE) {
        return false;
    }
    return session_send_message(session, NETPLAY_MSG_SYNC_START, payload,
                                NETPLAY_SYNC_START_PAYLOAD_SIZE);
}

static bool session_send_sync_chunk(netplay_session *session, uint32_t offset,
                                    uint16_t chunk_size, const uint8_t *data)
{
    uint8_t payload[NETPLAY_SYNC_CHUNK_PAYLOAD_SIZE];
    const size_t total = netplay_sync_chunk_payload_write(payload, offset,
                                                          chunk_size, data);
    if (total == 0) {
        return false;
    }
    return session_send_message(session, NETPLAY_MSG_SYNC_CHUNK, payload,
                                total);
}

static bool session_send_sync_end(netplay_session *session, uint32_t total_size)
{
    uint8_t payload[NETPLAY_SYNC_END_PAYLOAD_SIZE];
    if (netplay_sync_end_payload_write(payload, total_size) !=
        NETPLAY_SYNC_END_PAYLOAD_SIZE) {
        return false;
    }
    return session_send_message(session, NETPLAY_MSG_SYNC_END, payload,
                                NETPLAY_SYNC_END_PAYLOAD_SIZE);
}

static void session_reset_receive_sync(netplay_session *session)
{
    free(session->sync_buffer);
    session->sync_buffer = NULL;
    session->sync_buffer_size = 0;
    session->sync_total_size = 0;
    session->sync_received_size = 0;
    session->sync_chunk_offset = 0;
    session->sync_chunk_size = 0;
    session->sync_chunks_received = 0;
    session->sync_state = NETPLAY_SYNC_OFF;
}

static bool session_allocate_sync_buffer(netplay_session *session, size_t size)
{
    if (size == 0 || size > NETPLAY_MAX_STATE_SIZE) {
        return false;
    }
    session_reset_receive_sync(session);
    session->sync_buffer = (uint8_t *)malloc(size);
    if (!session->sync_buffer) {
        session_logf(session, "sync_buffer_alloc_failed size=%u",
                     (unsigned)size);
        return false;
    }
    session->sync_buffer_size = size;
    session->sync_total_size = (uint32_t)size;
    session->sync_received_size = 0;
    session->sync_chunks_received = 0;
    session->sync_state = NETPLAY_SYNC_RECEIVING;
    return true;
}

static bool session_receive_sync_chunk(netplay_session *session,
                                       const uint8_t *payload, size_t payload_len)
{
    uint32_t offset = 0;
    uint16_t chunk_size = 0;
    const uint8_t *data = NULL;
    if (!netplay_sync_chunk_payload_read(payload, payload_len, &offset,
                                         &chunk_size, &data)) {
        session_logf(session, "bad_sync_chunk_payload len=%u",
                     (unsigned)payload_len);
        return false;
    }
    if (session->sync_buffer == NULL) {
        session_logf(session, "sync_buffer_null offset=%u", (unsigned)offset);
        return false;
    }
    if (session->sync_chunks_received >= NETPLAY_SESSION_MAX_SYNC_CHUNKS) {
        session_logf(session, "sync_chunk_limit chunks=%u",
                     (unsigned)session->sync_chunks_received);
        return false;
    }
    if (offset != session->sync_received_size) {
        session_logf(session, "sync_chunk_offset expected=%u got=%u",
                     (unsigned)session->sync_received_size, (unsigned)offset);
        return false;
    }
    if (offset > session->sync_total_size ||
        chunk_size > session->sync_total_size - offset) {
        session_logf(session, "sync_chunk_overflow offset=%u size=%u total=%u",
                     (unsigned)offset, (unsigned)chunk_size,
                     (unsigned)session->sync_total_size);
        return false;
    }
    memcpy(session->sync_buffer + offset, data, chunk_size);
    session->sync_received_size += chunk_size;
    session->sync_chunks_received++;
    session->sync_chunk_offset = offset;
    session->sync_chunk_size = chunk_size;
    return true;
}

static void session_clear_timeline(netplay_session *session)
{
    session->buffer_base = 0;
    session->frame_count = 0;
    session->confirmed_count = 0;
    session->next_hash_frame = NETPLAY_SYNC_INTERVAL;
    session->local_seeded = false;
    session->repeating = false;
    session->logged_stall = false;
    session->local_paused = false;
    session->remote_paused = false;
    session->delay_initial_sent = false;
    session->delay_input_queued = false;
    session->delay_clock_started = false;
    session->delay_waiting = false;
    session->delay_next_frame_us = 0;
    session->delay_waits = 0;
    session->delay_catchups = 0;
    session->ping_outstanding = false;
    session->last_ping_ms = 0;
    session->last_rtt_log_ms = 0;
    session->handshake_min_rtt_ms = 0;
    session->has_last_remote_real = false;
    session->last_remote_real_frame = 0;
    session->last_remote_real_buttons = 0;

    memset(session->local_frames, 0, sizeof(session->local_frames));
    memset(session->local_buttons, 0, sizeof(session->local_buttons));
    memset(session->local_valid, 0, sizeof(session->local_valid));
    memset(session->remote_frames, 0, sizeof(session->remote_frames));
    memset(session->remote_buttons, 0, sizeof(session->remote_buttons));
    memset(session->remote_valid, 0, sizeof(session->remote_valid));
    memset(session->sim_frames, 0, sizeof(session->sim_frames));
    memset(session->sim_remote_buttons, 0, sizeof(session->sim_remote_buttons));
    memset(session->sim_remote_real, 0, sizeof(session->sim_remote_real));
    memset(session->sim_valid, 0, sizeof(session->sim_valid));
    memset(session->hash_local_frames, 0, sizeof(session->hash_local_frames));
    memset(session->hash_local_values, 0, sizeof(session->hash_local_values));
    memset(session->hash_local_valid, 0, sizeof(session->hash_local_valid));
    memset(session->hash_remote_frames, 0, sizeof(session->hash_remote_frames));
    memset(session->hash_remote_values, 0, sizeof(session->hash_remote_values));
    memset(session->hash_remote_valid, 0, sizeof(session->hash_remote_valid));
    memset(session->hash_compared, 0, sizeof(session->hash_compared));
}

static bool session_reset_timeline(netplay_session *session)
{
    netplay_buffer_cleanup(&session->buf);
    if (netplay_buffer_init(&session->buf) != NETPLAY_BUF_OK) {
        session_logf(session, "buffer_reset_failed");
        return false;
    }
    session_clear_timeline(session);
    return true;
}

static bool session_prepare_state_send(netplay_session *session,
                                       const netplay_session_callbacks *callbacks)
{
    session_stage(NETPLAY_STAGE_SYNC_CAPTURE);
    if (!callbacks->core_serialize_size || !callbacks->core_serialize) {
        return false;
    }
    const size_t state_size = callbacks->core_serialize_size();
    if (state_size == 0) {
        session_logf(session, "serialize_size_zero");
        return false;
    }
    if (state_size > NETPLAY_MAX_STATE_SIZE) {
        session_logf(session, "sync_state_too_large size=%u",
                     (unsigned)state_size);
        session_reject(session, "state_too_large");
        return false;
    }
    free(session->sync_send_buffer);
    session->sync_send_buffer = (uint8_t *)malloc(state_size);
    if (!session->sync_send_buffer) {
        session_logf(session, "sync_send_alloc_failed size=%u",
                     (unsigned)state_size);
        return false;
    }
    if (!callbacks->core_serialize(session->sync_send_buffer, state_size)) {
        session_logf(session, "serialize_failed size=%u", (unsigned)state_size);
        free(session->sync_send_buffer);
        session->sync_send_buffer = NULL;
        return false;
    }
    session->sync_send_size = (uint32_t)state_size;
    session->sync_send_offset = 0;
    session->sync_send_chunks = 0;
    session->sync_send_done = false;
    session->sync_start_sent = false;
    session->sync_end_sent = false;
    session->sync_ack_received = false;
    session->sync_ack_sent = false;
    session->sync_applied = false;
    session->local_start_sent = false;
    session->remote_start_received = false;
    session->join_state_size = (uint32_t)state_size;
    return true;
}

static bool session_process_sync_send(netplay_session *session)
{
    session_stage(NETPLAY_STAGE_SYNC_SEND);
    if (!session->sync_start_sent) {
        if (!session_send_sync_start(session, session->sync_send_size)) {
            if (!netplay_peer_is_connected(session->remote_peer)) {
                session_note_connection_lost(session);
                return false;
            }
            return true;
        }
        session->sync_start_sent = true;
        session_logf(session, "sync_start_sent state_size=%u",
                     (unsigned)session->sync_send_size);
    }
    if (session->sync_send_done) {
        return true;
    }
    if (session->sync_send_buffer == NULL) {
        session_logf(session, "sync_send_buffer_null");
        session_reject(session, "send_buffer_null");
        return false;
    }

    int sent_this_frame = 0;
    while (sent_this_frame < NETPLAY_SESSION_SYNC_CHUNKS_PER_FRAME &&
           session->sync_send_offset < session->sync_send_size) {
        const uint32_t remaining =
            session->sync_send_size - session->sync_send_offset;
        const uint16_t chunk_size =
            (uint16_t)(remaining > NETPLAY_SYNC_CHUNK_DATA_MAX
                           ? NETPLAY_SYNC_CHUNK_DATA_MAX
                           : remaining);
        if (!session_send_sync_chunk(session, session->sync_send_offset,
                                     chunk_size,
                                     session->sync_send_buffer +
                                         session->sync_send_offset)) {
            if (!netplay_peer_is_connected(session->remote_peer)) {
                session_note_connection_lost(session);
                return false;
            }
            return true;
        }
        session->sync_send_offset += chunk_size;
        session->sync_send_chunks++;
        sent_this_frame++;
    }

    if (session->sync_send_offset >= session->sync_send_size) {
        if (!session_send_sync_end(session, session->sync_send_size)) {
            if (!netplay_peer_is_connected(session->remote_peer)) {
                session_note_connection_lost(session);
                return false;
            }
            return true;
        }
        session->sync_end_sent = true;
        session->sync_send_done = true;
        free(session->sync_send_buffer);
        session->sync_send_buffer = NULL;
        session_logf(session, "sync_end_sent state_size=%u chunks=%u",
                     (unsigned)session->sync_send_size,
                     (unsigned)session->sync_send_chunks);
    }
    return true;
}

static bool session_apply_received_state(netplay_session *session,
                                         const netplay_session_callbacks *callbacks)
{
    session_stage(NETPLAY_STAGE_SYNC_APPLY);
    if (session->sync_state != NETPLAY_SYNC_COMPLETE || session->sync_applied) {
        return true;
    }
    if (session->sync_buffer == NULL || !callbacks->core_unserialize) {
        session_logf(session, "sync_buffer_null");
        session_reject(session, "sync_buffer_null");
        return false;
    }
    const size_t local_size = callbacks->core_serialize_size
                                  ? callbacks->core_serialize_size()
                                  : 0;
    if (local_size != session->sync_total_size ||
        session->sync_received_size != session->sync_total_size) {
        session_logf(session, "sync_size_mismatch expected=%u got=%u received=%u",
                     (unsigned)local_size,
                     (unsigned)session->sync_total_size,
                     (unsigned)session->sync_received_size);
        session_reject(session, "sync_size_mismatch");
        return false;
    }
    if (!callbacks->core_unserialize(session->sync_buffer,
                                     session->sync_total_size)) {
        session_logf(session, "sync_unserialize_failed");
        session_reject(session, "unserialize_failed");
        return false;
    }
    session_logf(session, "sync_applied state_size=%u chunks=%u",
                 (unsigned)session->sync_total_size,
                 (unsigned)session->sync_chunks_received);
    session_reset_receive_sync(session);
    session->sync_applied = true;
    if (!session_reset_timeline(session)) {
        return false;
    }
    if (!session->sync_ack_sent) {
        if (session_send_message(session, NETPLAY_MSG_READY, NULL, 0)) {
            session->sync_ack_sent = true;
            session_logf(session, "sync_ready_sent");
        } else if (!netplay_peer_is_connected(session->remote_peer)) {
            session_note_connection_lost(session);
            return false;
        }
    }
    return true;
}

/* ---- Huella, perfil y autenticacion ---- */

static bool session_process_handshake(netplay_session *session,
                                      const netplay_session_callbacks *callbacks)
{
    session_stage(NETPLAY_STAGE_HANDSHAKE);
    /* Contrasena: cada lado conoce la suya y valida la del par. */
    if (session->remote_auth_received && !session->remote_auth_checked) {
        session->remote_auth_checked = true;
        if (session->has_password &&
            memcmp(session->local_password, session->remote_password,
                   NETPLAY_AUTH_PAYLOAD_SIZE) != 0) {
            session_reject_code(session, NETPLAY_REJECT_PASSWORD,
                                "contrasena incorrecta");
            return false;
        }
        session->auth_ok = true;
        session_logf(session, "auth_ok");
    }

    if (!session->local_fingerprint_sent) {
        if (callbacks->get_fingerprint) {
            netplay_fingerprint_reset(&session->local_fingerprint);
            if (!callbacks->get_fingerprint(&session->local_fingerprint)) {
                session_logf(session, "fingerprint_local_failed");
                session_reject_code(session, NETPLAY_REJECT_OTHER,
                                    "no se pudo calcular la huella");
                return false;
            }
            session->fingerprint_enabled = true;
            uint8_t payload[NETPLAY_FINGERPRINT_PAYLOAD_SIZE];
            if (netplay_fingerprint_payload_write(
                    payload, &session->local_fingerprint) !=
                NETPLAY_FINGERPRINT_PAYLOAD_SIZE) {
                session_reject_code(session, NETPLAY_REJECT_OTHER,
                                    "huella invalida");
                return false;
            }
            if (!session_send_message(session, NETPLAY_MSG_FINGERPRINT, payload,
                                      NETPLAY_FINGERPRINT_PAYLOAD_SIZE)) {
                if (!netplay_peer_is_connected(session->remote_peer)) {
                    session_note_connection_lost(session);
                    return false;
                }
                return true;
            }
            session->local_fingerprint_sent = true;
            session_logf(session, "fingerprint_sent");
        } else {
            session->fingerprint_enabled = false;
            session->local_fingerprint_sent = true;
            session->fingerprint_base_checked = true;
            session->fingerprint_base_ok = true;
            session->profile_ok = true;
            session_logf(session, "fingerprint_skipped");
        }
    }

    if (session->fingerprint_enabled && session->local_fingerprint_sent &&
        session->remote_fingerprint_received) {
        if (!session->fingerprint_base_checked) {
            const netplay_fingerprint &local = session->local_fingerprint;
            const netplay_fingerprint &remote = session->remote_fingerprint;
            if (remote.protocol != local.protocol) {
                session_logf(session, "fingerprint_mismatch field=protocol");
                session_reject_code(session, NETPLAY_REJECT_PROTOCOL,
                                    "version de protocolo distinta");
                return false;
            }
            if (strncmp(remote.app, local.app, NETPLAY_APP_VERSION_MAX) != 0) {
                session_logf(session, "fingerprint_mismatch field=app");
                session_reject_code(session, NETPLAY_REJECT_APP,
                                    "version de la aplicacion distinta");
                return false;
            }
            if (memcmp(remote.core, local.core,
                       NETPLAY_FINGERPRINT_HASH_SIZE) != 0) {
                session_logf(session, "fingerprint_mismatch field=core");
                session_reject_code(session, NETPLAY_REJECT_CORE,
                                    "compilacion del core distinta");
                return false;
            }
            if (memcmp(remote.content, local.content,
                       NETPLAY_FINGERPRINT_HASH_SIZE) != 0) {
                session_logf(session, "fingerprint_mismatch field=content");
                session_reject_code(session, NETPLAY_REJECT_ROM,
                                    "ROM distinta");
                return false;
            }
            if (memcmp(remote.bios, local.bios,
                       NETPLAY_FINGERPRINT_HASH_SIZE) != 0) {
                session_logf(session, "fingerprint_mismatch field=bios");
                session_reject_code(session, NETPLAY_REJECT_BIOS,
                                    "BIOS distinta");
                return false;
            }
            session->fingerprint_base_checked = true;
            session->fingerprint_base_ok = true;
            session_logf(session, "fingerprint_ok");
        }

        if (memcmp(session->local_fingerprint.profile,
                   session->remote_fingerprint.profile,
                   NETPLAY_FINGERPRINT_HASH_SIZE) == 0) {
            if (!session->profile_ok) {
                session->profile_ok = true;
                session_logf(session, "profile_same");
            }
        } else if (session->local_peer == NETPLAY_PEER_HOST) {
            if (!session->local_profile_sent) {
                uint8_t serialized[NETPLAY_PROFILE_MAX];
                size_t length = 0;
                if (!callbacks->get_profile ||
                    !callbacks->get_profile(serialized, sizeof(serialized),
                                            &length) ||
                    length > sizeof(serialized)) {
                    session_logf(session, "profile_send_failed");
                    session_reject_code(session, NETPLAY_REJECT_PROFILE,
                                        "no se pudo obtener el perfil");
                    return false;
                }
                uint8_t payload[NETPLAY_PROFILE_PAYLOAD_MAX];
                memcpy(payload, session->local_fingerprint.profile,
                       NETPLAY_PROFILE_PREFIX_SIZE);
                if (length > 0) {
                    memcpy(payload + NETPLAY_PROFILE_PREFIX_SIZE, serialized,
                           length);
                }
                const size_t total = NETPLAY_PROFILE_PREFIX_SIZE + length;
                if (!session_send_message(session, NETPLAY_MSG_PROFILE, payload,
                                          total)) {
                    if (!netplay_peer_is_connected(session->remote_peer)) {
                        session_note_connection_lost(session);
                        return false;
                    }
                    return true;
                }
                session->local_profile_sent = true;
                session_logf(session, "profile_sent bytes=%u",
                             (unsigned)length);
            }
            if (!session->profile_ok) {
                session->profile_ok = true;
                session_logf(session, "profile_ready");
            }
        } else {
            if (session->remote_profile_received && !session->profile_ok) {
                if (session->profile_payload_len < NETPLAY_PROFILE_PREFIX_SIZE ||
                    memcmp(session->profile_payload,
                           session->remote_fingerprint.profile,
                           NETPLAY_PROFILE_PREFIX_SIZE) != 0) {
                    session_logf(session, "profile_hash_mismatch");
                    session_reject_code(session, NETPLAY_REJECT_PROFILE,
                                        "el perfil recibido no coincide con la huella");
                    return false;
                }
                const uint8_t *data =
                    session->profile_payload + NETPLAY_PROFILE_PREFIX_SIZE;
                const size_t length =
                    session->profile_payload_len - NETPLAY_PROFILE_PREFIX_SIZE;
                if (callbacks->apply_profile &&
                    !callbacks->apply_profile(data, length)) {
                    session_logf(session, "profile_apply_failed");
                    session_reject_code(session, NETPLAY_REJECT_PROFILE,
                                        "no se pudo guardar o aplicar el perfil");
                    return false;
                }
                session->profile_ok = true;
                session_logf(session, "profile_applied bytes=%u",
                             (unsigned)length);
            }
        }
    }

    bool ready = session->local_auth_sent && session->auth_ok &&
                 session->local_username_sent &&
                 session->remote_username_received;
    if (session->fingerprint_enabled) {
        ready = ready && session->fingerprint_base_checked &&
                session->fingerprint_base_ok && session->profile_ok;
    }
    if (ready && !session->local_ready_sent && !session->preflight_only &&
        !session->ready_gate_blocked) {
        if (session_send_message(session, NETPLAY_MSG_READY, NULL, 0)) {
            session->local_ready_sent = true;
            session_logf(session, "ready_sent");
        } else if (!netplay_peer_is_connected(session->remote_peer)) {
            session_note_connection_lost(session);
            return false;
        }
    }
    return true;
}

/* ---- Controles y slots ---- */

static void session_update_controls_negotiation(netplay_session *session)
{
    if (!session->remote_controls_received) {
        return;
    }
    const uint8_t local_ports = session->local_ports ? session->local_ports : 1;
    const uint8_t remote_ports =
        session->remote_ports ? session->remote_ports : 1;
    uint8_t ports = local_ports < remote_ports ? local_ports : remote_ports;
    if (ports < 1) {
        ports = 1;
    }
    unsigned total_gamepads = (unsigned)session->local_gamepads +
                              (unsigned)session->remote_gamepads;
    if (total_gamepads < 1) {
        total_gamepads = 1;
    }
    if (total_gamepads > ports) {
        total_gamepads = ports;
    }
    session->ports = ports;
    session->gamepads = (uint8_t)total_gamepads;
    session->controls_flags = (uint16_t)(session->local_controls_flags &
                                         session->remote_controls_flags);
    if (!session->controls_negotiated) {
        session->controls_negotiated = true;
        session_logf(session, "controls_negotiated ports=%u gamepads=%u flags=%u",
                     (unsigned)session->ports, (unsigned)session->gamepads,
                     (unsigned)session->controls_flags);
    }
}

/* ---- Historial de hashes ---- */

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

/* ---- Mensajes ---- */

static void process_session_message(netplay_session *session,
                                    const netplay_session_callbacks *callbacks,
                                    netplay_msg_type type,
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
            } else if (session->sync_start_sent && !session->sync_ack_received) {
                session->sync_ack_received = true;
                session_logf(session, "ready_ack_received");
            }
            break;
        case NETPLAY_MSG_START:
            if (!session->remote_start_received) {
                session->remote_start_received = true;
                session_logf(session, "start_received");
            }
            break;
        case NETPLAY_MSG_PAUSE:
            session->remote_paused = true;
            session->delay_clock_started = false;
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
                session->delay_clock_started = false;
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
        case NETPLAY_MSG_KICK: {
            uint8_t peer = 0;
            if (!netplay_kick_payload_read(payload, payload_len, &peer)) {
                session_logf(session, "bad_kick_payload len=%u",
                             (unsigned)payload_len);
                return;
            }
            session->remote_closed = true;
            session->remote_kicked = true;
            if (session->state != NETPLAY_SESSION_OFF) {
                session->state = NETPLAY_SESSION_CLOSING;
                netplay_set_state(NETPLAY_STATE_CLOSING);
            }
            session_logf(session, "remote_kick peer=%u", (unsigned)peer);
            break;
        }
        case NETPLAY_MSG_HANDSHAKE:
            session->remote_handshake_received = true;
            session_logf(session, "handshake_received");
            break;
        case NETPLAY_MSG_FINGERPRINT: {
            netplay_fingerprint fp;
            if (netplay_fingerprint_payload_read(payload, payload_len, &fp)) {
                session->remote_fingerprint = fp;
                session->remote_fingerprint_received = true;
                session_logf(session, "fingerprint_received");
            } else {
                session_logf(session, "bad_fingerprint_payload len=%u",
                             (unsigned)payload_len);
            }
            break;
        }
        case NETPLAY_MSG_PROFILE: {
            if (payload_len > NETPLAY_PROFILE_PAYLOAD_MAX) {
                session_logf(session, "profile_payload_too_large len=%u",
                             (unsigned)payload_len);
                session_reject_code(session, NETPLAY_REJECT_PROFILE,
                                    "perfil demasiado grande");
                return;
            }
            if (payload_len > 0 && payload) {
                memcpy(session->profile_payload, payload, payload_len);
            }
            session->profile_payload_len = payload_len;
            session->remote_profile_received = true;
            session_logf(session, "profile_received bytes=%u",
                         (unsigned)payload_len);
            if (session->local_peer == NETPLAY_PEER_GUEST &&
                session->profile_ok &&
                (session->state == NETPLAY_SESSION_PLAYING ||
                 session->state == NETPLAY_SESSION_PAUSED)) {
                if (callbacks && callbacks->apply_profile &&
                    payload_len >= NETPLAY_PROFILE_PREFIX_SIZE) {
                    const uint8_t *data = payload + NETPLAY_PROFILE_PREFIX_SIZE;
                    const size_t length = payload_len - NETPLAY_PROFILE_PREFIX_SIZE;
                    if (callbacks->apply_profile(data, length)) {
                        session_logf(session, "profile_update_applied bytes=%u",
                                     (unsigned)length);
                    } else {
                        session_logf(session, "profile_update_apply_failed");
                    }
                } else {
                    session_logf(session, "profile_update_apply_failed");
                }
            }
            break;
        }
        case NETPLAY_MSG_AUTH: {
            uint8_t hash[NETPLAY_AUTH_PAYLOAD_SIZE];
            if (netplay_auth_payload_read(payload, payload_len, hash)) {
                memcpy(session->remote_password, hash, sizeof(hash));
                session->remote_auth_received = true;
                session_logf(session, "auth_received");
            } else {
                session_logf(session, "bad_auth_payload len=%u",
                             (unsigned)payload_len);
            }
            break;
        }
        case NETPLAY_MSG_USERNAME: {
            char name[NETPLAY_USERNAME_MAX + 1];
            if (netplay_username_payload_read(payload, payload_len, name)) {
                snprintf(session->remote_username,
                         sizeof(session->remote_username), "%s", name);
                session->remote_username_received = true;
                session_logf(session, "username_received name=%s", name);
            } else {
                session_logf(session, "bad_username_payload len=%u",
                             (unsigned)payload_len);
            }
            break;
        }
        case NETPLAY_MSG_REJECT: {
            uint8_t code = 0;
            char text[NETPLAY_REJECT_TEXT_MAX + 1];
            if (netplay_reject_payload_read(payload, payload_len, &code, text)) {
                session->remote_rejected = true;
                session->sync_rejected = true;
                session->reject_code = code;
                snprintf(session->reject_reason, sizeof(session->reject_reason),
                         "%s", text);
                if (session->state != NETPLAY_SESSION_OFF) {
                    session->state = NETPLAY_SESSION_CLOSING;
                    netplay_set_state(NETPLAY_STATE_CLOSING);
                }
                session_logf(session, "remote_reject code=%u reason=%s",
                             (unsigned)code, text);
            } else {
                session_logf(session, "bad_reject_payload len=%u",
                             (unsigned)payload_len);
            }
            break;
        }
        case NETPLAY_MSG_SYNC_START: {
            if (session->local_peer != NETPLAY_PEER_GUEST) {
                session_logf(session, "sync_start_unexpected");
                return;
            }
            uint32_t state_size = 0;
            if (!netplay_sync_start_payload_read(payload, payload_len, &state_size)) {
                session_logf(session, "bad_sync_start_payload len=%u",
                             (unsigned)payload_len);
                session_reject(session, "bad_sync_start");
                return;
            }
            const uint32_t expected_chunks =
                (state_size + NETPLAY_SYNC_CHUNK_DATA_MAX - 1) /
                NETPLAY_SYNC_CHUNK_DATA_MAX;
            if (state_size == 0 || state_size > NETPLAY_MAX_STATE_SIZE ||
                expected_chunks > NETPLAY_SESSION_MAX_SYNC_CHUNKS) {
                session_logf(session, "sync_start_invalid size=%u chunks=%u",
                             (unsigned)state_size, (unsigned)expected_chunks);
                session_reject(session, "sync_size_invalid");
                return;
            }
            if (!session_allocate_sync_buffer(session, state_size)) {
                session_reject(session, "sync_alloc_failed");
                return;
            }
            session->sync_applied = false;
            session->sync_ack_sent = false;
            session_logf(session, "sync_start_received state_size=%u chunks=%u",
                         (unsigned)state_size, (unsigned)expected_chunks);
            break;
        }
        case NETPLAY_MSG_SYNC_CHUNK: {
            if (session->sync_state != NETPLAY_SYNC_RECEIVING) {
                session_logf(session, "sync_chunk_unexpected state=%u",
                             (unsigned)session->sync_state);
                return;
            }
            if (!session_receive_sync_chunk(session, payload, payload_len)) {
                session_reject(session, "sync_chunk_invalid");
            }
            break;
        }
        case NETPLAY_MSG_SYNC_END: {
            uint32_t total_size = 0;
            if (!netplay_sync_end_payload_read(payload, payload_len, &total_size)) {
                session_logf(session, "bad_sync_end_payload len=%u",
                             (unsigned)payload_len);
                session_reject(session, "bad_sync_end");
                return;
            }
            if (session->sync_state != NETPLAY_SYNC_RECEIVING ||
                session->sync_buffer == NULL) {
                session_logf(session, "sync_end_unexpected state=%u",
                             (unsigned)session->sync_state);
                session_reject(session, "sync_end_unexpected");
                return;
            }
            if (total_size != session->sync_total_size ||
                session->sync_received_size != total_size) {
                session_logf(session,
                             "sync_size_mismatch expected=%u got=%u received=%u",
                             (unsigned)session->sync_total_size,
                             (unsigned)total_size,
                             (unsigned)session->sync_received_size);
                session_reject(session, "sync_size_mismatch");
                return;
            }
            session->sync_state = NETPLAY_SYNC_COMPLETE;
            session_logf(session, "sync_complete state_size=%u chunks=%u",
                         (unsigned)total_size,
                         (unsigned)session->sync_chunks_received);
            break;
        }
        case NETPLAY_MSG_CONTROLS: {
            uint8_t ports = 0;
            uint8_t gamepads = 0;
            uint16_t flags = 0;
            if (netplay_controls_payload_read(payload, payload_len, &ports,
                                              &gamepads, &flags)) {
                session->remote_ports = ports;
                session->remote_gamepads = gamepads;
                session->remote_controls_flags = flags;
                session->remote_controls_received = true;
                session_logf(session, "controls_received ports=%u gamepads=%u",
                             (unsigned)ports, (unsigned)gamepads);
                session_update_controls_negotiation(session);
            } else {
                session_logf(session, "bad_controls_payload len=%u",
                             (unsigned)payload_len);
            }
            break;
        }
        case NETPLAY_MSG_DELAY: {
            uint8_t delay = 0;
            uint8_t forced = 0;
            if (netplay_delay_payload_read(payload, payload_len, &delay, &forced)) {
                if (delay > NETPLAY_MAX_DELAY) {
                    delay = NETPLAY_MAX_DELAY;
                }
                session_logf(session, "delay_received delay=%u forced=%u",
                             (unsigned)delay, (unsigned)forced);
                if (forced) {
                    session->input_delay = delay;
                    session->delay_forced = 1;
                    session->auto_delay = 0;
                    session_logf(session, "delay_applied delay=%u forced=1",
                                 (unsigned)delay);
                } else if (!session->delay_forced &&
                           session->state != NETPLAY_SESSION_PLAYING &&
                           session->state != NETPLAY_SESSION_PAUSED) {
                    session->input_delay = delay;
                    session->auto_delay = 1;
                    session_logf(session, "delay_applied delay=%u forced=0",
                                 (unsigned)delay);
                }
            } else {
                session_logf(session, "bad_delay_payload len=%u",
                             (unsigned)payload_len);
            }
            break;
        }
        case NETPLAY_MSG_JOIN: {
            uint32_t state_size = 0;
            if (netplay_join_payload_read(payload, payload_len, &state_size)) {
                session->join_requested = true;
                session_logf(session, "join_requested state_size=%u",
                             (unsigned)state_size);
            } else {
                session_logf(session, "bad_join_payload len=%u",
                             (unsigned)payload_len);
            }
            break;
        }
        case NETPLAY_MSG_SLOT_STATE_START: {
            if (session->local_peer != NETPLAY_PEER_GUEST) {
                session_logf(session, "slot_state_start_unexpected");
                break;
            }
            uint8_t slot = 0, action = 0;
            uint32_t state_size = 0;
            if (!slot_state_start_read(payload, payload_len, &slot, &action,
                                       &state_size) ||
                slot >= 4 ||
                action > NETPLAY_SLOT_STATE_ACTION_LOAD ||
                state_size == 0 || state_size > NETPLAY_MAX_STATE_SIZE) {
                session_logf(session, "slot_state_start_invalid len=%u slot=%u action=%u size=%u",
                             (unsigned)payload_len, (unsigned)slot,
                             (unsigned)action, (unsigned)state_size);
                break;
            }
            free(session->shared_state_recv_buffer);
            session->shared_state_recv_buffer = NULL;
            session->shared_state_recv_buffer = (uint8_t *)malloc(state_size);
            if (!session->shared_state_recv_buffer) {
                session_logf(session, "slot_state_alloc_failed size=%u",
                             (unsigned)state_size);
                break;
            }
            session->shared_state_recv_active = true;
            session->shared_state_recv_slot = slot;
            session->shared_state_recv_action = action;
            session->shared_state_recv_size = state_size;
            session->shared_state_recv_offset = 0;
            session->shared_state_recv_total = 0;
            session_logf(session,
                         "shared_state_start_received action=%u slot=%u bytes=%u",
                         (unsigned)action, (unsigned)slot,
                         (unsigned)state_size);
            break;
        }
        case NETPLAY_MSG_SLOT_STATE_CHUNK: {
            if (!session->shared_state_recv_active ||
                !session->shared_state_recv_buffer) {
                session_logf(session, "slot_state_chunk_unexpected");
                break;
            }
            uint32_t offset = 0;
            uint16_t chunk_size = 0;
            const uint8_t *data = NULL;
            if (!netplay_sync_chunk_payload_read(payload, payload_len, &offset,
                                                 &chunk_size, &data) ||
                offset != session->shared_state_recv_offset ||
                chunk_size == 0 ||
                chunk_size > session->shared_state_recv_size - offset) {
                session_logf(session,
                             "slot_state_chunk_invalid offset=%u size=%u",
                             (unsigned)offset, (unsigned)chunk_size);
                break;
            }
            memcpy(session->shared_state_recv_buffer + offset, data, chunk_size);
            session->shared_state_recv_offset += chunk_size;
            session->shared_state_recv_total += chunk_size;
            break;
        }
        case NETPLAY_MSG_SLOT_STATE_END: {
            uint32_t total = 0;
            if (!session->shared_state_recv_active ||
                !session->shared_state_recv_buffer ||
                !netplay_sync_end_payload_read(payload, payload_len, &total) ||
                total != session->shared_state_recv_size ||
                session->shared_state_recv_total != total) {
                session_logf(session,
                             "slot_state_end_invalid active=%d total=%u",
                             session->shared_state_recv_active ? 1 : 0,
                             (unsigned)total);
                break;
            }
            bool applied = false;
            if (callbacks && callbacks->apply_shared_state) {
                applied = callbacks->apply_shared_state(
                    session->shared_state_recv_buffer,
                    session->shared_state_recv_size,
                    session->shared_state_recv_slot,
                    session->shared_state_recv_action);
            } else if (callbacks && callbacks->core_unserialize) {
                applied = callbacks->core_unserialize(
                    session->shared_state_recv_buffer,
                    session->shared_state_recv_size);
            }
            const uint8_t slot = session->shared_state_recv_slot;
            const uint8_t action = session->shared_state_recv_action;
            const size_t size = session->shared_state_recv_size;
            free(session->shared_state_recv_buffer);
            session->shared_state_recv_buffer = NULL;
            session->shared_state_recv_active = false;
            session->shared_state_recv_size = 0;
            session->shared_state_recv_offset = 0;
            session->shared_state_recv_total = 0;
            if (!applied) {
                session_logf(session,
                             "shared_state_apply_failed action=%u slot=%u bytes=%u",
                             (unsigned)action, (unsigned)slot,
                             (unsigned)size);
                session_reject_code(session, NETPLAY_REJECT_OTHER,
                                    "no se pudo aplicar el estado");
                return;
            }
            const bool localPaused = session->local_paused;
            const bool remotePaused = session->remote_paused;
            if (!session_reset_timeline(session)) {
                session_reject_code(session, NETPLAY_REJECT_OTHER,
                                    "no se pudo reiniciar la linea de tiempo");
                return;
            }
            session->local_paused = localPaused;
            session->remote_paused = remotePaused;
            if (session->state != NETPLAY_SESSION_OFF &&
                session->state != NETPLAY_SESSION_CLOSING) {
                session->state = NETPLAY_SESSION_PAUSED;
                netplay_set_state(NETPLAY_STATE_PAUSED);
            }
            session_logf(session,
                         "shared_state_applied action=%u slot=%u bytes=%u",
                         (unsigned)action, (unsigned)slot, (unsigned)size);
            uint8_t ack[NETPLAY_SLOT_STATE_ACK_PAYLOAD_SIZE];
            if (slot_state_ack_write(ack, slot, action) ==
                NETPLAY_SLOT_STATE_ACK_PAYLOAD_SIZE) {
                session_send_message(session, NETPLAY_MSG_SLOT_STATE_ACK, ack,
                                     sizeof(ack));
            }
            break;
        }
        case NETPLAY_MSG_SLOT_STATE_ACK: {
            uint8_t slot = 0, action = 0;
            if (session->local_peer != NETPLAY_PEER_HOST ||
                !session->shared_state_pending ||
                !slot_state_ack_read(payload, payload_len, &slot, &action) ||
                slot != session->shared_state_slot ||
                action != session->shared_state_action) {
                session_logf(session, "slot_state_ack_invalid");
                break;
            }
            free(session->shared_state_send_buffer);
            session->shared_state_send_buffer = NULL;
            session->shared_state_send_size = 0;
            session->shared_state_send_offset = 0;
            session->shared_state_send_started = false;
            session->shared_state_send_done = false;
            session->shared_state_pending = false;
            session_logf(session, "shared_state_ack slot=%u action=%u",
                         (unsigned)slot, (unsigned)action);
            break;
        }
        case NETPLAY_MSG_PING:
            session_send_message(session, NETPLAY_MSG_PONG, NULL, 0);
            break;
        case NETPLAY_MSG_PONG:
            if (session->ping_outstanding) {
                session->ping_outstanding = false;
                if (!session_ping_allowed(session)) {
                    break;
                }
                const uint32_t now = session_now_ms();
                const uint32_t rtt = now >= session->ping_sent_ms
                                         ? now - session->ping_sent_ms
                                         : 0;
                session->last_rtt_ms = rtt;
                session->last_rtt_valid = true;
                if (session->local_peer == NETPLAY_PEER_HOST &&
                    session->host_handshake_phase && rtt > 0 &&
                    (session->handshake_min_rtt_ms == 0 ||
                     rtt < session->handshake_min_rtt_ms)) {
                    /* Las pausas de carga/dialogo del guest no deben inflar
                     * el retardo fijo de la partida: usar el mejor RTT base. */
                    session->handshake_min_rtt_ms = rtt;
                }
                /* Durante el juego se evita escribir al log cada segundo
                 * (I/O sincrono en SD puede causar tirones). */
                if (session->host_handshake_phase ||
                    session->last_rtt_log_ms == 0 ||
                    now - session->last_rtt_log_ms >= 30000u) {
                    session->last_rtt_log_ms = now;
                    session_logf(session,
                                 "rtt_ms=%u waits=%d catchups=%d",
                                 (unsigned)rtt, session->delay_waits,
                                 session->delay_catchups);
                }
                netplay_session_update_auto_delay(session);
            }
            break;
        default:
            session_logf(session, "unsupported_message type=%u", (unsigned)type);
            break;
    }
}

static void drain_messages(netplay_session *session,
                           const netplay_session_callbacks *callbacks)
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
        session_stage(NETPLAY_STAGE_TRANSPORT_MESSAGE);
        process_session_message(session, callbacks, (netplay_msg_type)header.type,
                                payload, payload_len);
        if (session->sync_rejected || session->state == NETPLAY_SESSION_CLOSING) {
            break;
        }
    }
}

static void process_transport(netplay_session *session,
                              const netplay_session_callbacks *callbacks)
{
    if (!session || session->state == NETPLAY_SESSION_OFF) {
        return;
    }

    session_stage(NETPLAY_STAGE_TRANSPORT);
    session_stage(NETPLAY_STAGE_TRANSPORT_PUMP);
    netplay_update();
    session_stage(NETPLAY_STAGE_TRANSPORT_PEER);
    const bool connected = netplay_peer_is_connected(session->remote_peer);
    if (session->ever_connected && !connected && !session->connection_lost) {
        session_note_connection_lost(session);
    }

    if (connected && !session->ever_connected) {
        session->ever_connected = true;
        if (session->local_peer == NETPLAY_PEER_HOST &&
            (session->state == NETPLAY_SESSION_PLAYING ||
             session->state == NETPLAY_SESSION_PAUSED)) {
            /* El host ya estaba jugando solo: validar en caliente sin congelar
             * la partida mientras se comprueban credenciales/huella/perfil. */
            if (session->state == NETPLAY_SESSION_PLAYING) {
                session->host_handshake_phase = true;
            } else {
                session->state = NETPLAY_SESSION_CONNECTING;
            }
            session_logf(session, "guest_connecting_hot solo_frames=%u",
                         (unsigned)session->solo_frames);
        }
        if (!session->host_handshake_phase) {
            netplay_set_state(NETPLAY_STATE_SYNCING);
        }
        session_logf(session, "connected local=%u remote=%u",
                     (unsigned)session->local_peer,
                     (unsigned)session->remote_peer);
    }

    if (connected && session->state == NETPLAY_SESSION_CONNECTING) {
        session->state = NETPLAY_SESSION_SYNCING;
    }

    if (connected && !session->connection_lost) {
        if (!session->local_handshake_sent) {
            if (session_send_message(session, NETPLAY_MSG_HANDSHAKE, NULL, 0)) {
                session->local_handshake_sent = true;
                session_logf(session, "handshake_sent");
            }
        }
        if (session->forced_delay >= 0 && !session->local_delay_sent) {
            uint8_t delayPayload[NETPLAY_DELAY_PAYLOAD_SIZE];
            if (netplay_delay_payload_write(delayPayload,
                                            (uint8_t)session->input_delay,
                                            1) == NETPLAY_DELAY_PAYLOAD_SIZE) {
                if (session_send_message(session, NETPLAY_MSG_DELAY,
                                         delayPayload,
                                         NETPLAY_DELAY_PAYLOAD_SIZE)) {
                    session->local_delay_sent = true;
                    session_logf(session, "delay_forced_sent delay=%d",
                                 session->input_delay);
                }
            }
        }
        if (!session->local_auth_sent) {
            uint8_t authPayload[NETPLAY_AUTH_PAYLOAD_SIZE];
            if (netplay_auth_payload_write(authPayload,
                                           session->local_password) ==
                NETPLAY_AUTH_PAYLOAD_SIZE) {
                if (session_send_message(session, NETPLAY_MSG_AUTH, authPayload,
                                         NETPLAY_AUTH_PAYLOAD_SIZE)) {
                    session->local_auth_sent = true;
                    session_logf(session, "auth_sent");
                }
            }
        }
        if (!session->local_username_sent) {
            uint8_t namePayload[NETPLAY_USERNAME_PAYLOAD_SIZE];
            if (netplay_username_payload_write(namePayload,
                                               session->local_username) ==
                NETPLAY_USERNAME_PAYLOAD_SIZE) {
                if (session_send_message(session, NETPLAY_MSG_USERNAME,
                                         namePayload,
                                         NETPLAY_USERNAME_PAYLOAD_SIZE)) {
                    session->local_username_sent = true;
                    session_logf(session, "username_sent name=%s",
                                 session->local_username);
                }
            }
        }
        if (!session->local_controls_sent) {
            uint8_t payload[NETPLAY_CONTROLS_PAYLOAD_SIZE];
            if (netplay_controls_payload_write(payload, session->local_ports,
                                               session->local_gamepads,
                                               session->local_controls_flags) ==
                NETPLAY_CONTROLS_PAYLOAD_SIZE) {
                if (session_send_message(session, NETPLAY_MSG_CONTROLS, payload,
                                         NETPLAY_CONTROLS_PAYLOAD_SIZE)) {
                    session->local_controls_sent = true;
                    session_logf(session, "controls_sent ports=%u gamepads=%u",
                                 (unsigned)session->local_ports,
                                 (unsigned)session->local_gamepads);
                }
            }
        }
        const uint32_t now = session_now_ms();
        if (!session_ping_allowed(session)) {
            /* No medir latencia durante sync/pausa/estado compartido:
             * incluiria la pausa local y falsearia HUD y retardo. */
            session->ping_outstanding = false;
            session->last_ping_ms = 0;
        } else if (!session->ping_outstanding &&
                   (session->last_ping_ms == 0 ||
                    now - session->last_ping_ms >= 1000u)) {
            if (session_send_message(session, NETPLAY_MSG_PING, NULL, 0)) {
                session->ping_outstanding = true;
                session->ping_sent_ms = now;
                session->last_ping_ms = now;
            }
        }
    }

    if (!connected && !session->ever_connected &&
        session->local_peer == NETPLAY_PEER_GUEST &&
        !session->connection_lost && !session->sync_rejected) {
        const uint32_t now = session_now_ms();
        if (now - session->connect_started_ms >= NETPLAY_CONNECT_TIMEOUT_MS) {
            session_logf(session, "connection_timeout peer=%u",
                         (unsigned)session->remote_peer);
            session->reject_code = NETPLAY_REJECT_OTHER;
            snprintf(session->reject_reason, sizeof(session->reject_reason),
                     "Sala no encontrada o host no disponible");
            session->sync_rejected = true;
            if (session->state != NETPLAY_SESSION_OFF) {
                session->state = NETPLAY_SESSION_CLOSING;
                netplay_set_state(NETPLAY_STATE_CLOSING);
            }
        }
    }

    if (connected && !session->connection_lost) {
        session_stage(NETPLAY_STAGE_TRANSPORT_DRAIN);
        drain_messages(session, callbacks);
    }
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

    session->local_peer = config->peer_id;
    session->remote_peer = config->peer_id == NETPLAY_PEER_HOST
                               ? NETPLAY_PEER_GUEST
                               : NETPLAY_PEER_HOST;
    /* El host inicia la ROM de inmediato; los invitados entran en caliente. */
    session->state = config->peer_id == NETPLAY_PEER_HOST
                         ? NETPLAY_SESSION_PLAYING
                         : NETPLAY_SESSION_CONNECTING;
    int delay = config->input_delay;
    if (delay < NETPLAY_MIN_DELAY) delay = NETPLAY_MIN_DELAY;
    if (delay > NETPLAY_MAX_DELAY) delay = NETPLAY_MAX_DELAY;
    session->input_delay = delay;
    session->next_hash_frame = NETPLAY_SYNC_INTERVAL;
    session->local_ports = 2;
    session->local_gamepads = 1;
    session->local_controls_flags = 0;
    session->forced_delay = -1;
    session->last_auto_delay_sent = -1;
    session->connect_started_ms = session_now_ms();
    session->has_password = config->has_password;
    if (config->has_password) {
        memcpy(session->local_password, config->password_hash,
               sizeof(session->local_password));
    }
    if (config->username[0] != '\0') {
        snprintf(session->local_username, sizeof(session->local_username),
                 "%.*s", NETPLAY_USERNAME_MAX, config->username);
    } else {
        snprintf(session->local_username, sizeof(session->local_username),
                 "%s", config->peer_id == NETPLAY_PEER_HOST ? "Anfitrion"
                                                            : "Invitado");
    }
    session->solo_frames = 0;
    session->ports = 2;
    session->gamepads = 1;
    session->controls_flags = 0;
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
    free(session->sync_buffer);
    session->sync_buffer = NULL;
    session->sync_buffer_size = 0;
    free(session->sync_send_buffer);
    session->sync_send_buffer = NULL;
    free(session->shared_state_send_buffer);
    session->shared_state_send_buffer = NULL;
    free(session->shared_state_recv_buffer);
    session->shared_state_recv_buffer = NULL;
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

static void process_shared_state_send(netplay_session *session)
{
    if (!session || !session->shared_state_pending ||
        !session->shared_state_send_buffer) {
        return;
    }
    if (!netplay_peer_is_connected(session->remote_peer)) {
        return;
    }
    if (!session->shared_state_send_started) {
        uint8_t payload[NETPLAY_SLOT_STATE_START_PAYLOAD_SIZE];
        if (slot_state_start_write(payload, session->shared_state_slot,
                                   session->shared_state_action,
                                   (uint32_t)session->shared_state_send_size) !=
            NETPLAY_SLOT_STATE_START_PAYLOAD_SIZE) {
            return;
        }
        if (!session_send_message(session, NETPLAY_MSG_SLOT_STATE_START, payload,
                                  sizeof(payload))) {
            if (!netplay_peer_is_connected(session->remote_peer)) {
                session_note_connection_lost(session);
            }
            return;
        }
        session->shared_state_send_started = true;
        session_logf(session, "shared_state_start_sent action=%u slot=%u bytes=%u",
                     (unsigned)session->shared_state_action,
                     (unsigned)session->shared_state_slot,
                     (unsigned)session->shared_state_send_size);
    }
    int sent = 0;
    while (!session->shared_state_send_done &&
           session->shared_state_send_offset < session->shared_state_send_size &&
           sent < NETPLAY_SHARED_STATE_CHUNKS_PER_POLL) {
        const uint32_t remaining = (uint32_t)(session->shared_state_send_size -
                                              session->shared_state_send_offset);
        const uint16_t chunk_size =
            (uint16_t)(remaining > NETPLAY_SYNC_CHUNK_DATA_MAX
                           ? NETPLAY_SYNC_CHUNK_DATA_MAX
                           : remaining);
        uint8_t payload[NETPLAY_SYNC_CHUNK_PAYLOAD_SIZE];
        if (netplay_sync_chunk_payload_write(
                payload, (uint32_t)session->shared_state_send_offset, chunk_size,
                session->shared_state_send_buffer +
                    session->shared_state_send_offset) == 0) {
            return;
        }
        if (!session_send_message(session, NETPLAY_MSG_SLOT_STATE_CHUNK, payload,
                                  NETPLAY_SYNC_CHUNK_HEADER_SIZE + chunk_size)) {
            if (!netplay_peer_is_connected(session->remote_peer)) {
                session_note_connection_lost(session);
            }
            return;
        }
        session->shared_state_send_offset += chunk_size;
        ++sent;
    }
    if (!session->shared_state_send_done &&
        session->shared_state_send_offset >= session->shared_state_send_size) {
        uint8_t payload[NETPLAY_SYNC_END_PAYLOAD_SIZE];
        if (netplay_sync_end_payload_write(
                payload, (uint32_t)session->shared_state_send_size) !=
            NETPLAY_SYNC_END_PAYLOAD_SIZE) {
            return;
        }
        if (!session_send_message(session, NETPLAY_MSG_SLOT_STATE_END, payload,
                                  sizeof(payload))) {
            if (!netplay_peer_is_connected(session->remote_peer)) {
                session_note_connection_lost(session);
            }
            return;
        }
        session->shared_state_send_done = true;
        session_logf(session, "shared_state_end_sent bytes=%u",
                     (unsigned)session->shared_state_send_size);
    }
}

void netplay_session_poll(netplay_session *session)
{
    netplay_session_poll_ex(session, NULL);
}

void netplay_session_poll_ex(netplay_session *session,
                             const netplay_session_callbacks *callbacks)
{
    if (!session || session->state == NETPLAY_SESSION_OFF) {
        return;
    }
    process_transport(session, callbacks);
    process_shared_state_send(session);
}

static bool run_solo_host_frame(netplay_session *session,
                                const netplay_session_callbacks *callbacks)
{
    session->local_seeded = true;
    session_stage(NETPLAY_STAGE_SOLO_INPUT);
    const netplay_input physical = callbacks->get_input();
    const netplay_input local = make_input(0, physical.buttons);
    const netplay_input remote = make_input(1, 0);
    session->repeating = false;
    session_stage(NETPLAY_STAGE_SOLO_SET_INPUT);
    callbacks->set_input(&local, &remote, false);
    session_stage(NETPLAY_STAGE_SOLO_CORE);
    callbacks->core_run();
    session->frame_count++;
    session->confirmed_count = (uint32_t)session->frame_count;
    session->solo_frames++;
    return true;
}

static void compute_delay_only_hash(netplay_session *session,
                                    const netplay_session_callbacks *callbacks)
{
    if ((uint32_t)session->frame_count < session->next_hash_frame) {
        return;
    }
    const uint32_t hash_frame = (uint32_t)session->frame_count;
    session->next_hash_frame = hash_frame + NETPLAY_SYNC_INTERVAL;
    const uint32_t hash = callbacks->core_state_hash
                              ? callbacks->core_state_hash()
                              : 0;
    store_local_hash(session, hash_frame, hash);
    uint8_t payload[NETPLAY_HASH_PAYLOAD_SIZE];
    if (netplay_hash_payload_write(payload, hash_frame, hash) ==
        NETPLAY_HASH_PAYLOAD_SIZE) {
        session_send_message(session, NETPLAY_MSG_STATE_HASH, payload,
                             NETPLAY_HASH_PAYLOAD_SIZE);
    }
    compare_hash(session, hash_frame);
}

typedef enum {
    DELAY_STEP_ERROR = 0,
    DELAY_STEP_WAITING,
    DELAY_STEP_RAN
} delay_step_result;

static delay_step_result run_delay_only_step(
    netplay_session *session, const netplay_session_callbacks *callbacks)
{
    const uint32_t frame = (uint32_t)session->frame_count;
    uint8_t input_payload[NETPLAY_INPUT_PAYLOAD_SIZE];
    if (!session->delay_initial_sent) {
        for (uint32_t f = 0; f < (uint32_t)session->input_delay; ++f) {
            netplay_input_payload_write(input_payload, f, 0, 1, 0);
            if (!session_send_message(session, NETPLAY_MSG_INPUT,
                                      input_payload,
                                      NETPLAY_INPUT_PAYLOAD_SIZE)) {
                if (!netplay_peer_is_connected(session->remote_peer)) {
                    session_note_connection_lost(session);
                    return DELAY_STEP_ERROR;
                }
                return DELAY_STEP_WAITING;
            }
        }
        session->delay_initial_sent = true;
        session->local_seeded = true;
    }

    if (!session->delay_input_queued) {
        session_stage(NETPLAY_STAGE_DELAY_SEND_INPUT);
        const netplay_input physical = callbacks->get_input();
        const uint32_t target_frame = frame + (uint32_t)session->input_delay;
        store_local_input(session, target_frame, physical.buttons);
        netplay_input_payload_write(input_payload, target_frame, 0, 1,
                                    physical.buttons);
        if (!session_send_message(session, NETPLAY_MSG_INPUT, input_payload,
                                  NETPLAY_INPUT_PAYLOAD_SIZE)) {
            if (!netplay_peer_is_connected(session->remote_peer)) {
                session_note_connection_lost(session);
                return DELAY_STEP_ERROR;
            }
            return DELAY_STEP_WAITING;
        }
        session->delay_input_queued = true;
    }

    session_stage(NETPLAY_STAGE_DELAY_LOOKUP);
    uint16_t remote_buttons = 0;
    if (!lookup_remote_input(session, frame, &remote_buttons)) {
        return DELAY_STEP_WAITING; /* espera la entrada remota real */
    }
    uint16_t local_buttons = 0;
    if (!lookup_local_input(session, frame, &local_buttons)) {
        local_buttons = 0;
    }
    const uint32_t idx = history_index(frame);
    session->sim_frames[idx] = frame;
    session->sim_remote_buttons[idx] = remote_buttons;
    session->sim_remote_real[idx] = true;
    session->sim_valid[idx] = true;
    const netplay_input local = make_input(0, local_buttons);
    const netplay_input remote = make_input(1, remote_buttons);
    session->repeating = false;
    callbacks->set_input(&local, &remote, false);
    session_stage(NETPLAY_STAGE_DELAY_CORE);
    callbacks->core_run();
    session->frame_count++;
    session->confirmed_count = (uint32_t)session->frame_count;
    session->delay_input_queued = false;
    session_stage(NETPLAY_STAGE_DELAY_HASH);
    compute_delay_only_hash(session, callbacks);
    return DELAY_STEP_RAN;
}

/*
 * Modo delay-only (SNES): el core avanza segun reloj real a ~59,94 Hz.
 * Si falta la entrada remota de un frame, la espera no consume tiempo de
 * emulacion: al llegar la entrada se recuperan los frames atrasados en
 * rafaga (hasta MAX_CATCHUP por vuelta, presentando solo el ultimo) para
 * mantener la velocidad real del core sin serializar el estado por frame.
 */
static bool run_delay_only_scheduler(
    netplay_session *session, const netplay_session_callbacks *callbacks)
{
    uint64_t now = session_now_us();
    const uint64_t period = NETPLAY_DELAY_ONLY_FRAME_US;
    const uint64_t tolerance = NETPLAY_DELAY_ONLY_EARLY_TOLERANCE_US;
    if (!session->delay_clock_started) {
        session->delay_clock_started = true;
        session->delay_next_frame_us = now;
        session_logf(session, "delay_only_clock_started frame=%d",
                     session->frame_count);
    }
    if (now + tolerance < session->delay_next_frame_us) {
        return true; /* aun no toca el siguiente frame */
    }

    const uint64_t max_backlog = period * NETPLAY_DELAY_ONLY_MAX_BACKLOG_FRAMES;
    if (session->delay_next_frame_us + max_backlog < now) {
        session->delay_next_frame_us = now - max_backlog;
    }

    int ran = 0;
    while (ran < NETPLAY_DELAY_ONLY_MAX_CATCHUP) {
        if (ran > 0) {
            now = session_now_us();
            if (now + tolerance < session->delay_next_frame_us) {
                break;
            }
        }
        const delay_step_result result =
            run_delay_only_step(session, callbacks);
        if (result == DELAY_STEP_ERROR) {
            return false;
        }
        if (result == DELAY_STEP_WAITING) {
            if (!session->delay_waiting) {
                session->delay_waiting = true;
                session->delay_waits++;
            }
            break;
        }
        session->delay_waiting = false;
        ++ran;
        session->delay_next_frame_us += period;
    }
    if (ran > 1) {
        session->delay_catchups++;
    }
    return true;
}

bool netplay_session_frame(netplay_session *session,
                           const netplay_session_callbacks *callbacks)
{
    if (!session || !callbacks) {
        return false;
    }
    session_stage(NETPLAY_STAGE_FRAME_ENTER);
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
    if (!session->delay_mode_checked && callbacks->core_serialize_size) {
        session->delay_mode_checked = true;
        const size_t state_size = callbacks->core_serialize_size();
        if (state_size > NETPLAY_ROLLBACK_MAX_STATE_SIZE) {
            session->delay_only = true;
            session_logf(session,
                         "delay_only_mode state_size=%u (sin rollback por frame)",
                         (unsigned)state_size);
        }
    }

    process_transport(session, callbacks);
    if (session->connection_lost || session->remote_closed ||
        session->sync_rejected ||
        session->state == NETPLAY_SESSION_CLOSING) {
        return false;
    }
    if (!netplay_peer_is_connected(session->remote_peer)) {
        if (session->local_peer == NETPLAY_PEER_HOST &&
            session->state == NETPLAY_SESSION_PLAYING) {
            return run_solo_host_frame(session, callbacks);
        }
        return true;
    }

    if (session->local_peer == NETPLAY_PEER_HOST &&
        session->state == NETPLAY_SESSION_PLAYING &&
        session->host_handshake_phase) {
        if (!session_process_handshake(session, callbacks)) {
            return false;
        }
        if (session->local_ready_sent && session->remote_ready) {
            session->host_handshake_phase = false;
            session->state = NETPLAY_SESSION_SYNCING;
            netplay_set_state(NETPLAY_STATE_SYNCING);
            session_logf(session, "handshake_ready_for_sync");
            return true;
        }
        return run_solo_host_frame(session, callbacks);
    }

    if (session->state == NETPLAY_SESSION_CONNECTING ||
        session->state == NETPLAY_SESSION_SYNCING) {
        if (!session_process_handshake(session, callbacks)) {
            return false;
        }
        if (session->state != NETPLAY_SESSION_CLOSING &&
            session->local_peer == NETPLAY_PEER_HOST &&
            session->local_ready_sent && session->remote_ready) {
            session->state = NETPLAY_SESSION_SYNCING;
            netplay_set_state(NETPLAY_STATE_SYNCING);
        }

        if (session->local_peer == NETPLAY_PEER_HOST) {
            if (!session->join_transfer) {
                if (!session->local_ready_sent || !session->remote_ready) {
                    return true;
                }
            }
            if (!session->sync_start_sent && !session->sync_send_done &&
                session->sync_send_buffer == NULL) {
                if (!session_prepare_state_send(session, callbacks)) {
                    return false;
                }
                session_logf(session, "sync_state_captured size=%u",
                             (unsigned)session->sync_send_size);
            }
            if (!session->sync_send_done) {
                return session_process_sync_send(session);
            }
            if (session->sync_send_done && session->sync_ack_received) {
                if (!session->local_start_sent) {
                    if (!session_send_message(session, NETPLAY_MSG_START,
                                              NULL, 0)) {
                        if (!netplay_peer_is_connected(session->remote_peer)) {
                            session_note_connection_lost(session);
                            return false;
                        }
                        return true;
                    }
                    session->local_start_sent = true;
                    session_logf(session, "start_sent");
                    if (!session_reset_timeline(session)) {
                        return false;
                    }
                }
                session->state = NETPLAY_SESSION_PLAYING;
                netplay_set_state(NETPLAY_STATE_PLAYING);
                session_logf(session, "handshake_complete role=host delay=%d",
                             session->input_delay);
                session->join_transfer = false;
                session->join_sent = false;
            }
            return true;
        }

        if (!session_apply_received_state(session, callbacks)) {
            return false;
        }
        if (session->sync_applied) {
            if (!session->sync_ack_sent) {
                if (session_send_message(session, NETPLAY_MSG_READY, NULL, 0)) {
                    session->sync_ack_sent = true;
                    session_logf(session, "sync_ready_sent");
                } else if (!netplay_peer_is_connected(session->remote_peer)) {
                    session_note_connection_lost(session);
                    return false;
                }
                return true;
            }
            if (session->remote_start_received) {
                session->state = NETPLAY_SESSION_PLAYING;
                netplay_set_state(NETPLAY_STATE_PLAYING);
                session_logf(session, "handshake_complete role=guest delay=%d",
                             session->input_delay);
                session->join_transfer = false;
                session->join_sent = false;
            }
        }
        return true;
    }

    if (session->state != NETPLAY_SESSION_PLAYING) {
        return true;
    }

    if (session->join_requested) {
        if (session->local_peer == NETPLAY_PEER_HOST) {
            if (!netplay_session_handle_join(session, callbacks)) {
                return false;
            }
            return true;
        }
        session->join_requested = false;
    }

    if (session->delay_only) {
        return run_delay_only_scheduler(session, callbacks);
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
                    session_note_connection_lost(session);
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
            session_note_connection_lost(session);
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
        session->delay_clock_started = false;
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
        session->delay_clock_started = false;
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

bool netplay_session_kick(netplay_session *session, uint8_t peer_id)
{
    if (!session || session->local_peer != NETPLAY_PEER_HOST) {
        return false;
    }
    if (session->state == NETPLAY_SESSION_OFF ||
        session->state == NETPLAY_SESSION_CLOSING) {
        return false;
    }
    uint8_t payload[NETPLAY_KICK_PAYLOAD_SIZE];
    if (netplay_kick_payload_write(payload, peer_id) !=
        NETPLAY_KICK_PAYLOAD_SIZE) {
        return false;
    }
    if (!netplay_peer_is_connected(session->remote_peer)) {
        return false;
    }
    if (!session_send_message(session, NETPLAY_MSG_KICK, payload,
                              NETPLAY_KICK_PAYLOAD_SIZE)) {
        return false;
    }
    session->remote_closed = true;
    session->state = NETPLAY_SESSION_CLOSING;
    netplay_set_state(NETPLAY_STATE_CLOSING);
    session_logf(session, "local_kick peer=%u", (unsigned)peer_id);
    return true;
}

bool netplay_session_share_state(netplay_session *session,
                                 const netplay_session_callbacks *callbacks,
                                 uint8_t slot, uint8_t action)
{
    if (!session || !callbacks || !callbacks->core_serialize_size ||
        !callbacks->core_serialize) {
        return false;
    }
    if (session->local_peer != NETPLAY_PEER_HOST || slot >= 4 ||
        action > NETPLAY_SLOT_STATE_ACTION_LOAD) {
        return false;
    }
    if (session->state != NETPLAY_SESSION_PAUSED || session->shared_state_pending) {
        return false;
    }
    if (!netplay_peer_is_connected(session->remote_peer)) {
        return false;
    }
    const size_t state_size = callbacks->core_serialize_size();
    if (state_size == 0 || state_size > NETPLAY_MAX_STATE_SIZE) {
        session_logf(session, "shared_state_size_invalid size=%u",
                     (unsigned)state_size);
        return false;
    }
    uint8_t *buffer = (uint8_t *)malloc(state_size);
    if (!buffer) {
        session_logf(session, "shared_state_alloc_failed size=%u",
                     (unsigned)state_size);
        return false;
    }
    if (!callbacks->core_serialize(buffer, state_size)) {
        free(buffer);
        session_logf(session, "shared_state_serialize_failed");
        return false;
    }
    free(session->shared_state_send_buffer);
    session->shared_state_send_buffer = buffer;
    session->shared_state_send_size = state_size;
    session->shared_state_send_offset = 0;
    session->shared_state_send_started = false;
    session->shared_state_send_done = false;
    session->shared_state_slot = slot;
    session->shared_state_action = action;
    session->shared_state_pending = true;
    const bool localPaused = session->local_paused;
    const bool remotePaused = session->remote_paused;
    if (!session_reset_timeline(session)) {
        free(session->shared_state_send_buffer);
        session->shared_state_send_buffer = NULL;
        session->shared_state_pending = false;
        return false;
    }
    session->local_paused = localPaused;
    session->remote_paused = remotePaused;
    session->state = NETPLAY_SESSION_PAUSED;
    netplay_set_state(NETPLAY_STATE_PAUSED);
    session_logf(session, "shared_state_begin action=%u slot=%u bytes=%u",
                 (unsigned)action, (unsigned)slot, (unsigned)state_size);
    return true;
}

bool netplay_session_shared_state_pending(const netplay_session *session)
{
    return session && session->shared_state_pending;
}

bool netplay_session_send_profile_update(netplay_session *session,
                                         const netplay_session_callbacks *callbacks)
{
    if (!session || !callbacks || !callbacks->get_profile) {
        return false;
    }
    if (session->local_peer != NETPLAY_PEER_HOST) {
        return false;
    }
    if (session->state != NETPLAY_SESSION_PLAYING &&
        session->state != NETPLAY_SESSION_PAUSED) {
        return false;
    }
    if (!netplay_peer_is_connected(session->remote_peer)) {
        return false;
    }
    uint8_t serialized[NETPLAY_PROFILE_MAX];
    size_t length = 0;
    if (!callbacks->get_profile(serialized, sizeof(serialized), &length)) {
        session_logf(session, "profile_update_get_failed");
        return false;
    }
    if (length > NETPLAY_PROFILE_MAX ||
        NETPLAY_PROFILE_PREFIX_SIZE + length > NETPLAY_PROFILE_PAYLOAD_MAX) {
        session_logf(session, "profile_update_too_large bytes=%u",
                     (unsigned)length);
        return false;
    }
    uint8_t payload[NETPLAY_PROFILE_PAYLOAD_MAX];
    memcpy(payload, session->local_fingerprint.profile,
           NETPLAY_PROFILE_PREFIX_SIZE);
    if (length > 0) {
        memcpy(payload + NETPLAY_PROFILE_PREFIX_SIZE, serialized, length);
    }
    if (!session_send_message(session, NETPLAY_MSG_PROFILE, payload,
                              NETPLAY_PROFILE_PREFIX_SIZE + length)) {
        return false;
    }
    session_logf(session, "profile_update_sent bytes=%u", (unsigned)length);
    return true;
}

void netplay_session_reset_host(netplay_session *session)
{
    if (!session || session->local_peer != NETPLAY_PEER_HOST) {
        return;
    }
    char local_username[NETPLAY_USERNAME_MAX + 1];
    memcpy(local_username, session->local_username, sizeof(local_username));
    uint8_t local_password[NETPLAY_AUTH_PAYLOAD_SIZE];
    memcpy(local_password, session->local_password, sizeof(local_password));
    const bool has_password = session->has_password;
    const int input_delay = session->input_delay;
    const int forced_delay = session->forced_delay;
    const uint8_t local_ports = session->local_ports;
    const uint8_t local_gamepads = session->local_gamepads;
    const uint16_t local_controls_flags = session->local_controls_flags;
    const netplay_session_log_fn logger = session->logger;

    free(session->scratch);
    session->scratch = NULL;
    free(session->sync_buffer);
    session->sync_buffer = NULL;
    free(session->sync_send_buffer);
    session->sync_send_buffer = NULL;
    free(session->shared_state_send_buffer);
    session->shared_state_send_buffer = NULL;
    free(session->shared_state_recv_buffer);
    session->shared_state_recv_buffer = NULL;
    netplay_buffer_cleanup(&session->buf);

    memset(session, 0, sizeof(*session));
    if (netplay_buffer_init(&session->buf) != NETPLAY_BUF_OK) {
        session->state = NETPLAY_SESSION_OFF;
        return;
    }
    session->local_peer = NETPLAY_PEER_HOST;
    session->remote_peer = NETPLAY_PEER_GUEST;
    session->state = NETPLAY_SESSION_PLAYING;
    netplay_set_state(NETPLAY_STATE_PLAYING);
    memcpy(session->local_username, local_username, sizeof(local_username));
    memcpy(session->local_password, local_password, sizeof(local_password));
    session->has_password = has_password;
    session->input_delay = input_delay;
    session->forced_delay = forced_delay;
    session->delay_forced = forced_delay >= 0 ? 1 : 0;
    session->last_auto_delay_sent = -1;
    session->local_ports = local_ports ? local_ports : 2;
    session->local_gamepads = local_gamepads ? local_gamepads : 1;
    session->local_controls_flags = local_controls_flags;
    session->ports = session->local_ports;
    session->gamepads = session->local_gamepads;
    session->controls_flags = 0;
    session->next_hash_frame = NETPLAY_SYNC_INTERVAL;
    session->connect_started_ms = session_now_ms();
    session->logger = logger;
    session_logf(session, "host_room_reset");
}

bool netplay_session_is_repeating(const netplay_session *session)
{
    if (!session) {
        return false;
    }
    return session->repeating;
}

/* ---- Union en caliente ---- */

void netplay_session_cleanup_join(netplay_session *session)
{
    if (!session) {
        return;
    }
    session->join_requested = false;
    session->join_sent = false;
    session->join_transfer = false;
    session->join_state_size = 0;
    free(session->sync_send_buffer);
    session->sync_send_buffer = NULL;
    session->sync_send_size = 0;
    session->sync_send_offset = 0;
    session->sync_send_chunks = 0;
    session->sync_send_done = false;
    session->sync_start_sent = false;
    session->sync_end_sent = false;
}

bool netplay_session_send_join_request(netplay_session *session,
                                       const netplay_session_callbacks *callbacks)
{
    if (!session || !callbacks || !callbacks->core_serialize_size) {
        return false;
    }
    const size_t state_size = callbacks->core_serialize_size();
    if (state_size == 0 || state_size > NETPLAY_MAX_STATE_SIZE) {
        session_logf(session, "join_serialize_size_invalid size=%u",
                     (unsigned)state_size);
        return false;
    }
    session->join_state_size = (uint32_t)state_size;
    uint8_t payload[NETPLAY_JOIN_PAYLOAD_SIZE];
    if (netplay_join_payload_write(payload, (uint32_t)state_size) !=
        NETPLAY_JOIN_PAYLOAD_SIZE) {
        return false;
    }
    if (!session_send_message(session, NETPLAY_MSG_JOIN, payload,
                              NETPLAY_JOIN_PAYLOAD_SIZE)) {
        return false;
    }
    session->join_sent = true;
    if (session->state == NETPLAY_SESSION_PLAYING ||
        session->state == NETPLAY_SESSION_PAUSED) {
        session->state = NETPLAY_SESSION_SYNCING;
        netplay_set_state(NETPLAY_STATE_SYNCING);
        session->sync_applied = false;
        session->sync_ack_sent = false;
        session->remote_start_received = false;
        session->local_start_sent = false;
        session_reset_receive_sync(session);
        session_logf(session, "join_wait_state");
    }
    session_logf(session, "join_request_sent state_size=%u",
                 (unsigned)state_size);
    return true;
}

bool netplay_session_capture_state_for_join(netplay_session *session,
                                            const netplay_session_callbacks *callbacks)
{
    if (!session || !callbacks) {
        return false;
    }
    if (!session_prepare_state_send(session, callbacks)) {
        session_logf(session, "join_capture_failed");
        return false;
    }
    session->join_transfer = true;
    session->join_state_size = session->sync_send_size;
    session_logf(session, "join_state_captured size=%u",
                 (unsigned)session->join_state_size);
    return true;
}

bool netplay_session_send_join_state(netplay_session *session,
                                     const netplay_session_callbacks *callbacks)
{
    (void)callbacks;
    if (!session) {
        return false;
    }
    return session_process_sync_send(session);
}

bool netplay_session_receive_join_state(netplay_session *session,
                                        const netplay_session_callbacks *callbacks)
{
    if (!session || !callbacks) {
        return false;
    }
    return session_apply_received_state(session, callbacks);
}

bool netplay_session_handle_join(netplay_session *session,
                                 const netplay_session_callbacks *callbacks)
{
    if (!session || !callbacks) {
        return false;
    }
    if (session->local_peer != NETPLAY_PEER_HOST) {
        return false;
    }
    if (!session->join_requested) {
        return false;
    }
    session->join_requested = false;
    if (!session_prepare_state_send(session, callbacks)) {
        session_logf(session, "join_capture_failed");
        return false;
    }
    session->join_transfer = true;
    session->join_state_size = session->sync_send_size;
    session->state = NETPLAY_SESSION_SYNCING;
    netplay_set_state(NETPLAY_STATE_SYNCING);
    session_logf(session, "join_handle state_size=%u",
                 (unsigned)session->join_state_size);
    return true;
}

/* ---- Retardo automatico ---- */

void netplay_session_force_delay(netplay_session *session, int delay)
{
    if (!session) {
        return;
    }
    if (delay < NETPLAY_MIN_DELAY) {
        delay = NETPLAY_MIN_DELAY;
    }
    if (delay > NETPLAY_MAX_DELAY) {
        delay = NETPLAY_MAX_DELAY;
    }
    session->forced_delay = delay;
    session->delay_forced = 1;
    session->auto_delay = 0;
    session->input_delay = delay;
    session->local_delay_sent = false;
    session_logf(session, "force_delay delay=%d", delay);
}

void netplay_session_block_ready(netplay_session *session, bool blocked)
{
    if (!session) {
        return;
    }
    session->ready_gate_blocked = blocked;
    if (!blocked && session->local_peer == NETPLAY_PEER_GUEST) {
        session_logf(session, "ready_unblocked");
    }
}

void netplay_session_update_auto_delay(netplay_session *session)
{
    if (!session || session->delay_forced || !session->last_rtt_valid) {
        return;
    }
    /* El host decide el retardo y lo anuncia para que ambos usen el mismo. */
    if (session->local_peer != NETPLAY_PEER_HOST) {
        return;
    }
    /* Solo se ajusta durante la validacion del guest (antes de sincronizar).
     * Un cambio de retardo a mitad de partida desalinearia las lineas de
     * tiempo de ambos pares. */
    if (!session->host_handshake_phase) {
        return;
    }
    /* Se usa el menor RTT observado durante la validacion (evita que un
     * pico de carga/dialogo del guest fije delay=10). Margen +1 frame. */
    const uint32_t delay_rtt_ms = session->handshake_min_rtt_ms
                                      ? session->handshake_min_rtt_ms
                                      : session->last_rtt_ms;
    int target = (int)((delay_rtt_ms + NETPLAY_FRAME_MS - 1) /
                       NETPLAY_FRAME_MS) + 1;
    if (target < NETPLAY_AUTO_DELAY_MIN) {
        target = NETPLAY_AUTO_DELAY_MIN;
    }
    if (target > NETPLAY_MAX_DELAY) {
        target = NETPLAY_MAX_DELAY;
    }
    session->auto_delay = 1;
    if (target != session->input_delay) {
        session->input_delay = target;
        session_logf(session, "auto_delay delay=%d rtt_ms=%u min_rtt_ms=%u",
                     target, (unsigned)session->last_rtt_ms,
                     (unsigned)delay_rtt_ms);
    }
    if (session->input_delay != session->last_auto_delay_sent &&
        netplay_peer_is_connected(session->remote_peer)) {
        uint8_t payload[NETPLAY_DELAY_PAYLOAD_SIZE];
        if (netplay_delay_payload_write(payload,
                                        (uint8_t)session->input_delay, 0) ==
            NETPLAY_DELAY_PAYLOAD_SIZE) {
            if (session_send_message(session, NETPLAY_MSG_DELAY, payload,
                                     NETPLAY_DELAY_PAYLOAD_SIZE)) {
                session->last_auto_delay_sent = session->input_delay;
                session_logf(session, "delay_auto_sent delay=%d",
                             session->input_delay);
            }
        }
    }
}

/* ---- Controles y retardo por mensaje ---- */

void netplay_session_negotiate_controls(netplay_session *session,
                                        uint8_t ports,
                                        uint8_t gamepads,
                                        uint16_t flags)
{
    if (!session) {
        return;
    }
    session->local_ports = ports;
    session->local_gamepads = gamepads;
    session->local_controls_flags = flags;
    session_update_controls_negotiation(session);
}

bool netplay_session_send_controls(netplay_session *session,
                                   uint8_t ports,
                                   uint8_t gamepads,
                                   uint16_t flags)
{
    if (!session) {
        return false;
    }
    session->local_ports = ports;
    session->local_gamepads = gamepads;
    session->local_controls_flags = flags;
    session_update_controls_negotiation(session);
    uint8_t payload[NETPLAY_CONTROLS_PAYLOAD_SIZE];
    if (netplay_controls_payload_write(payload, ports, gamepads, flags) !=
        NETPLAY_CONTROLS_PAYLOAD_SIZE) {
        return false;
    }
    if (!session_send_message(session, NETPLAY_MSG_CONTROLS, payload,
                              NETPLAY_CONTROLS_PAYLOAD_SIZE)) {
        return false;
    }
    session->local_controls_sent = true;
    session_logf(session, "controls_sent ports=%u gamepads=%u",
                 (unsigned)ports, (unsigned)gamepads);
    return true;
}

bool netplay_session_send_delay(netplay_session *session,
                                uint8_t delay,
                                uint8_t forced)
{
    if (!session) {
        return false;
    }
    if (delay > NETPLAY_MAX_DELAY) {
        delay = NETPLAY_MAX_DELAY;
    }
    if (forced) {
        session->delay_forced = 1;
        session->auto_delay = 0;
        session->input_delay = delay;
        session->forced_delay = delay;
        session->local_delay_sent = false;
        session_logf(session, "delay_forced delay=%u", (unsigned)delay);
    }
    uint8_t payload[NETPLAY_DELAY_PAYLOAD_SIZE];
    if (netplay_delay_payload_write(payload, delay, forced) !=
        NETPLAY_DELAY_PAYLOAD_SIZE) {
        return false;
    }
    const bool sent = session_send_message(session, NETPLAY_MSG_DELAY, payload,
                                           NETPLAY_DELAY_PAYLOAD_SIZE);
    if (sent && forced) {
        session->local_delay_sent = true;
    }
    return sent;
}
