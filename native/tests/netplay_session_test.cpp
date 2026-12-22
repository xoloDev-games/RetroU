/*
 * netplay_session_test.cpp - Fase 1.11 pruebas de la sesion de rollback
 *
 * Lanza dos procesos (host y guest) sobre 127.0.0.1 con un core falso
 * deterministico de estado mayor que 4 KiB (> 4096 bytes). Valida:
 *   - handshake READY/START y sesion PLAYING
 *   - retardo de entrada 0, 2 y 10 frames aplicado en ambos pares
 *   - mas de 32 frames (reciclado del buffer circular)
 *   - rollback cuando la entrada remota real difiere de la predicha
 *   - supresion marcada con repeating=true durante la resimulacion
 *   - deteccion de desync mediante hashes periodicos en frame exacto
 *   - hashes sincronizados en frames confirmados sin desviaciones
 *
 * Compilacion (MSVC, host):
 *   cl /O2 /std:c++17 /EHsc /W4 /I native\src
 *       native\tests\netplay_session_test.cpp
 *       native\src\netplay.cpp
 *       native\src\netplay_format.cpp
 *       native\src\netplay_buffer.cpp
 *       native\src\netplay_session.cpp
 *       native\src\netplay_delay.cpp
 *       native\src\netplay_desync.cpp
 *       /Fo:native\build\ /Fe:native\build\netplay-session-test.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <string>

#include "netplay_session.hpp"
#include "netplay_delay.hpp"
#include "netplay_desync.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <process.h>
#else
#include <unistd.h>
#endif

#define FAKE_STATE_SIZE 6000u
#define FAKE_LARGE_STATE_SIZE 200000u
#define RECORD_MAX 1024u
#define CHECK_HASH_FRAME 120u
#define DEFAULT_TOTAL_FRAMES 140u

enum FakeScenario {
    SCENARIO_NORMAL = 0,
    SCENARIO_ROLLBACK,
    SCENARIO_DESYNC,
    SCENARIO_JOIN,
    SCENARIO_KICK,
    SCENARIO_PROFILE,
    SCENARIO_PASSWORD_OK,
    SCENARIO_PASSWORD_BAD,
    SCENARIO_SOLO,
    SCENARIO_TIMEOUT,
    SCENARIO_DELAY_ONLY,
    SCENARIO_READY_GATE
};

static netplay_peer_id g_role = NETPLAY_PEER_NONE;
static FakeScenario g_scenario = SCENARIO_NORMAL;
static uint8_t g_state[FAKE_LARGE_STATE_SIZE];
static size_t g_fake_state_size = FAKE_STATE_SIZE;
static netplay_input g_pending_local;
static netplay_input g_pending_remote;
static bool g_pending_repeating = false;
static bool g_saw_repeating = false;
static uint32_t g_capture_counter = 0;
static uint16_t g_record_local[RECORD_MAX];
static uint16_t g_record_remote[RECORD_MAX];
static bool g_record_valid[RECORD_MAX];
static bool g_log_desync = false;
static bool g_log_handshake = false;
static bool g_log_rollback = false;
static bool g_log_stall = false;
static int g_sync_end_count = 0;
static int g_sync_applied_count = 0;
static bool g_log_join = false;
static bool g_log_local_kick = false;
static bool g_log_remote_kick = false;
static bool g_log_profile_sent = false;
static bool g_log_profile_applied = false;
static bool g_log_auth_ok = false;
static bool g_log_username = false;
static bool g_log_hot = false;
static bool g_log_ready_unblocked = false;
static std::string g_appliedProfile;

static unsigned long now_ms(void)
{
#ifdef _WIN32
    return GetTickCount();
#else
    return 0;
#endif
}

static void sleep_ms(unsigned long ms)
{
#ifdef _WIN32
    Sleep(ms);
#else
    (void)ms;
#endif
}

static uint32_t read_le32(const uint8_t *data)
{
    return (uint32_t)data[0] |
           ((uint32_t)data[1] << 8) |
           ((uint32_t)data[2] << 16) |
           ((uint32_t)data[3] << 24);
}

static void write_le32(uint8_t *data, uint32_t value)
{
    data[0] = (uint8_t)(value & 0xFFu);
    data[1] = (uint8_t)((value >> 8) & 0xFFu);
    data[2] = (uint8_t)((value >> 16) & 0xFFu);
    data[3] = (uint8_t)((value >> 24) & 0xFFu);
}

static uint16_t schedule_input(netplay_peer_id role, uint32_t frame)
{
    if (role == NETPLAY_PEER_HOST) {
        uint16_t value = 0;
        if (frame & 1u) value |= 0x0001u;
        if (frame & 2u) value |= 0x0002u;
        if (frame % 5u == 0u) value |= 0x0010u;
        return value;
    }
    uint16_t value = 0;
    if (frame & 1u) value |= 0x0004u;
    if ((frame + 1u) & 2u) value |= 0x0008u;
    if (frame % 3u == 0u) value |= 0x0020u;
    return value;
}

static uint16_t expected_applied(netplay_peer_id role, int delay, uint32_t frame)
{
    if (delay < 0) delay = 0;
    if ((int)frame < delay) {
        return 0;
    }
    return schedule_input(role, frame - (uint32_t)delay);
}

static netplay_input fake_get_input(void)
{
    netplay_input input;
    memset(&input, 0, sizeof(input));
    input.port = 0;
    input.device = 1;
    input.buttons = schedule_input(g_role, g_capture_counter);
    g_capture_counter++;
    return input;
}

static void fake_set_input(const netplay_input *local, const netplay_input *remote,
                           bool repeating)
{
    if (local) g_pending_local = *local;
    if (remote) g_pending_remote = *remote;
    g_pending_repeating = repeating;
    if (repeating) g_saw_repeating = true;
}

static void fake_core_run(void)
{
    const uint32_t frame = read_le32(g_state);
    if (frame < RECORD_MAX) {
        g_record_local[frame] = g_pending_local.buttons;
        g_record_remote[frame] = g_pending_remote.buttons;
        g_record_valid[frame] = true;
    }
    if (g_scenario == SCENARIO_DESYNC && g_role == NETPLAY_PEER_GUEST &&
        frame == 100u) {
        g_state[5000] ^= 0x5Au;
    }

    write_le32(g_state, frame + 1u);
    uint32_t acc = read_le32(g_state + 4);
    acc = acc * 1664525u + 1013904223u;
    const uint16_t p1 = g_role == NETPLAY_PEER_HOST ? g_pending_local.buttons
                                                    : g_pending_remote.buttons;
    const uint16_t p2 = g_role == NETPLAY_PEER_HOST ? g_pending_remote.buttons
                                                    : g_pending_local.buttons;
    acc ^= (uint32_t)p1 | ((uint32_t)p2 << 16);
    write_le32(g_state + 4, acc);
    g_state[8] = (uint8_t)(g_state[8] + (uint8_t)(acc >> 24) + 1u);
    (void)g_pending_repeating;
}

static void fake_core_reset(void)
{
    memset(g_state, 0, sizeof(g_state));
}

static bool fake_get_fingerprint(netplay_fingerprint *out)
{
    if (!out) return false;
    netplay_fingerprint_reset(out);
    out->protocol = NETPLAY_PROTOCOL_VERSION;
    strcpy(out->app, "0.10.1");
    memset(out->core, 0x11, sizeof(out->core));
    memset(out->content, 0x22, sizeof(out->content));
    memset(out->bios, 0x33, sizeof(out->bios));
    memset(out->profile, g_role == NETPLAY_PEER_HOST ? 0xAA : 0xBB,
           sizeof(out->profile));
    return true;
}

static bool fake_get_profile(uint8_t *out, size_t out_cap, size_t *out_len)
{
    const char *text = g_role == NETPLAY_PEER_HOST ? "ram=ff\n" : "ram=00\n";
    const size_t len = strlen(text);
    if (!out || !out_len || len > out_cap) return false;
    memcpy(out, text, len);
    *out_len = len;
    return true;
}

static bool fake_apply_profile(const uint8_t *data, size_t len)
{
    if (!data && len > 0) return false;
    g_appliedProfile.assign(reinterpret_cast<const char *>(data), len);
    return true;
}

static size_t fake_core_serialize_size(void)
{
    return g_fake_state_size;
}

static bool fake_core_serialize(void *out, size_t size)
{
    if (!out || size != g_fake_state_size) {
        return false;
    }
    memcpy(out, g_state, g_fake_state_size);
    return true;
}

static bool fake_core_unserialize(const void *in, size_t size)
{
    if (!in || size != g_fake_state_size) {
        return false;
    }
    memcpy(g_state, in, g_fake_state_size);
    return true;
}

static uint32_t fake_core_state_hash(void)
{
    return netplay_desync_calculate_state_hash(g_state, g_fake_state_size);
}

static void test_logger(const char *message)
{
    if (!message) return;
    if (getenv("NETPLAY_TEST_LOG")) {
        fprintf(stderr, "[%s] %s\n", g_role == NETPLAY_PEER_HOST ? "host" : "guest", message);
    }
    if (strstr(message, "desync frame=")) g_log_desync = true;
    if (strstr(message, "handshake_complete")) {
        g_log_handshake = true;
        /* El host puede jugar en solo durante el handshake; tras el START
         * ambos reinician la linea de tiempo y deben empezar en el frame 0. */
        write_le32(g_state, 0);
        g_capture_counter = 0;
    }
    if (strstr(message, "rollback earliest=")) g_log_rollback = true;
    if (strstr(message, "stall frame=")) g_log_stall = true;
    if (strstr(message, "sync_end_sent")) g_sync_end_count++;
    if (strstr(message, "sync_applied")) g_sync_applied_count++;
    if (strstr(message, "join_handle") || strstr(message, "join_request_sent") ||
        strstr(message, "join_state_captured")) g_log_join = true;
    if (strstr(message, "local_kick")) g_log_local_kick = true;
    if (strstr(message, "remote_kick")) g_log_remote_kick = true;
    if (strstr(message, "profile_sent")) g_log_profile_sent = true;
    if (strstr(message, "profile_applied")) g_log_profile_applied = true;
    if (strstr(message, "auth_ok")) g_log_auth_ok = true;
    if (strstr(message, "username_received")) g_log_username = true;
    if (strstr(message, "guest_connecting_hot")) g_log_hot = true;
    if (strstr(message, "ready_unblocked")) g_log_ready_unblocked = true;
}

static FakeScenario parse_scenario(const char *name)
{
    if (name && strcmp(name, "rollback") == 0) return SCENARIO_ROLLBACK;
    if (name && strcmp(name, "desync") == 0) return SCENARIO_DESYNC;
    if (name && strcmp(name, "join") == 0) return SCENARIO_JOIN;
    if (name && strcmp(name, "kick") == 0) return SCENARIO_KICK;
    if (name && strcmp(name, "profile") == 0) return SCENARIO_PROFILE;
    if (name && strcmp(name, "password") == 0) return SCENARIO_PASSWORD_OK;
    if (name && strcmp(name, "password_bad") == 0) return SCENARIO_PASSWORD_BAD;
    if (name && strcmp(name, "solo") == 0) return SCENARIO_SOLO;
    if (name && strcmp(name, "timeout") == 0) return SCENARIO_TIMEOUT;
    if (name && strcmp(name, "delay_only") == 0) return SCENARIO_DELAY_ONLY;
    if (name && strcmp(name, "ready_gate") == 0) return SCENARIO_READY_GATE;
    return SCENARIO_NORMAL;
}

static int run_peer(netplay_peer_id role, int port, int delay,
                    FakeScenario scenario, int total_frames)
{
    g_role = role;
    g_scenario = scenario;
    g_fake_state_size = scenario == SCENARIO_DELAY_ONLY
                            ? FAKE_LARGE_STATE_SIZE
                            : FAKE_STATE_SIZE;
    g_pending_local = netplay_input{};
    g_pending_remote = netplay_input{};
    g_pending_repeating = false;
    g_saw_repeating = false;
    g_capture_counter = 0;
    g_log_desync = g_log_handshake = g_log_rollback = g_log_stall = false;
    g_sync_end_count = 0;
    g_sync_applied_count = 0;
    g_log_join = false;
    g_log_local_kick = false;
    g_log_remote_kick = false;
    g_log_profile_sent = false;
    g_log_profile_applied = false;
    g_log_auth_ok = false;
    g_log_username = false;
    g_log_hot = false;
    g_log_ready_unblocked = false;
    g_appliedProfile.clear();
    memset(g_record_local, 0, sizeof(g_record_local));
    memset(g_record_remote, 0, sizeof(g_record_remote));
    memset(g_record_valid, 0, sizeof(g_record_valid));
    memset(g_state, 0, sizeof(g_state));
    for (uint32_t i = 0; i < g_fake_state_size; ++i) {
        g_state[i] = (uint8_t)((i * 37u + 11u) & 0xFFu);
    }
    write_le32(g_state, 0);
    write_le32(g_state + 4, 0x12345678u);

    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = role;
    config.host_ip = "127.0.0.1";
    config.host_port = port;
    config.input_delay = delay;
    snprintf(config.username, sizeof(config.username), "%s",
             role == NETPLAY_PEER_HOST ? "HostTest" : "GuestTest");
    if (scenario == SCENARIO_PASSWORD_OK) {
        config.has_password = true;
        memset(config.password_hash, 0x5A, sizeof(config.password_hash));
    } else if (scenario == SCENARIO_PASSWORD_BAD) {
        config.has_password = true;
        memset(config.password_hash, role == NETPLAY_PEER_HOST ? 0x5A : 0xA5,
               sizeof(config.password_hash));
    }

    if (!netplay_init(&config)) {
        fprintf(stderr, "netplay_init fallo\n");
        return 1;
    }

    netplay_session session;
    if (!netplay_session_init(&session, &config)) {
        fprintf(stderr, "netplay_session_init fallo\n");
        netplay_cleanup();
        return 1;
    }
    netplay_session_set_logger(&session, test_logger);
    bool ready_gate_active = false;
    if (role == NETPLAY_PEER_GUEST && scenario == SCENARIO_READY_GATE) {
        netplay_session_block_ready(&session, true);
        ready_gate_active = true;
    }

    netplay_session_callbacks callbacks;
    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.core_run = fake_core_run;
    callbacks.core_reset = fake_core_reset;
    callbacks.core_serialize_size = fake_core_serialize_size;
    callbacks.core_serialize = fake_core_serialize;
    callbacks.core_unserialize = fake_core_unserialize;
    callbacks.core_state_hash = fake_core_state_hash;
    callbacks.get_input = fake_get_input;
    callbacks.set_input = fake_set_input;
    if (scenario == SCENARIO_PROFILE) {
        callbacks.get_fingerprint = fake_get_fingerprint;
        callbacks.get_profile = fake_get_profile;
        callbacks.apply_profile = fake_apply_profile;
    }

    const unsigned long start = now_ms();
    bool failed = false;
    bool join_sent = false;
    bool kick_sent = false;
    bool kick_end = false;
    bool bad_end = false;
    bool timeout_end = false;
    bool stall_injected = false;
    unsigned long gate_released_ms = 0;
    if (role == NETPLAY_PEER_HOST && scenario != SCENARIO_SOLO) {
        /* En el resto de escenarios el host espera la conexion antes de
         * avanzar, para validar el handshake desde el frame 0. */
        const unsigned long wait_start = now_ms();
        while (!netplay_peer_is_connected(session.remote_peer) &&
               now_ms() - wait_start < 10000u) {
            netplay_session_poll(&session);
            if (session.sync_rejected || session.connection_lost) break;
            sleep_ms(2);
        }
    }
    while (now_ms() - start < 15000u) {
        const bool synced = role == NETPLAY_PEER_HOST ? session.sync_send_done
                                                      : session.sync_applied;
        if (scenario != SCENARIO_KICK && scenario != SCENARIO_PASSWORD_BAD &&
            synced &&
            netplay_session_get_state(&session) == NETPLAY_SESSION_PLAYING &&
            session.frame_count >= total_frames + 12 &&
            session.confirmed_count >= (uint32_t)total_frames) {
            break;
        }
        if (scenario == SCENARIO_KICK && role == NETPLAY_PEER_HOST &&
            !kick_sent && netplay_session_get_state(&session) == NETPLAY_SESSION_PLAYING &&
            session.frame_count >= 20) {
            if (!netplay_session_kick(&session, (uint8_t)NETPLAY_PEER_GUEST)) {
                failed = true;
                fprintf(stderr, "netplay_session_kick fallo\n");
                break;
            }
            kick_sent = true;
        }
        if (scenario == SCENARIO_JOIN && role == NETPLAY_PEER_GUEST &&
            !join_sent && netplay_session_get_state(&session) == NETPLAY_SESSION_PLAYING &&
            session.frame_count >= 20) {
            if (!netplay_session_send_join_request(&session, &callbacks)) {
                failed = true;
                fprintf(stderr, "netplay_session_send_join_request fallo\n");
                break;
            }
            join_sent = true;
        }
        const bool slow_guest = scenario == SCENARIO_ROLLBACK &&
                                role == NETPLAY_PEER_GUEST &&
                                netplay_session_get_state(&session) == NETPLAY_SESSION_PLAYING &&
                                session.frame_count < 20;
        if (slow_guest) {
            sleep_ms(25);
        }
        if (ready_gate_active && now_ms() - start >= 250u) {
            if (session.local_ready_sent) {
                fprintf(stderr, "READY enviado antes de desbloquear SRAM\n");
                failed = true;
                break;
            }
            netplay_session_block_ready(&session, false);
            ready_gate_active = false;
            gate_released_ms = now_ms();
        }
        if (scenario == SCENARIO_DELAY_ONLY && role == NETPLAY_PEER_GUEST &&
            !stall_injected &&
            netplay_session_get_state(&session) == NETPLAY_SESSION_PLAYING &&
            session.frame_count >= 30) {
            /* Simula un atasco de red/ventana: la emulacion debe recuperar
             * el tiempo perdido en rafaga, no quedarse lenta. */
            sleep_ms(100);
            stall_injected = true;
        }
        if (!netplay_session_frame(&session, &callbacks)) {
            if (scenario == SCENARIO_KICK) {
                kick_end = true;
                break;
            }
            if (scenario == SCENARIO_PASSWORD_BAD) {
                bad_end = true;
                break;
            }
            if (scenario == SCENARIO_TIMEOUT) {
                timeout_end = true;
                break;
            }
            failed = true;
            fprintf(stderr, "netplay_session_frame devolvio false\n");
            break;
        }
        sleep_ms(2);
    }
    if (scenario == SCENARIO_KICK && !kick_end) {
        fprintf(stderr, "la expulsion no cerro la sesion\n");
        failed = true;
    }
    if (scenario == SCENARIO_PASSWORD_BAD && !bad_end) {
        fprintf(stderr, "contrasena incorrecta no cerro la sesion\n");
        failed = true;
    }
    if (scenario == SCENARIO_TIMEOUT) {
        if (!timeout_end || session.reject_code != NETPLAY_REJECT_OTHER ||
            strstr(session.reject_reason, "Sala no encontrada") == nullptr) {
            fprintf(stderr, "timeout de sala inexistente incorrecto (end=%d code=%u reason=%s)\n",
                    timeout_end ? 1 : 0, (unsigned)session.reject_code,
                    session.reject_reason);
            failed = true;
        }
        if (!failed) {
            printf("  guest sin sala: timeout de %u ms con aviso '%s' OK\n",
                   (unsigned)NETPLAY_CONNECT_TIMEOUT_MS,
                   session.reject_reason);
        }
        netplay_session_cleanup(&session);
        netplay_cleanup();
        return failed ? 1 : 0;
    }
    if (failed) {
        netplay_session_cleanup(&session);
        netplay_cleanup();
        return 1;
    }

    /* Dar margen al par para terminar su bucle antes de cerrar la sesion. */
    sleep_ms(300);
    const uint32_t hash_slot = CHECK_HASH_FRAME % NETPLAY_SESSION_HASH_SLOTS;
    if (scenario != SCENARIO_KICK && scenario != SCENARIO_PASSWORD_BAD) {
        const unsigned long hash_wait = now_ms();
        while (now_ms() - hash_wait < 2000u) {
            if (session.hash_compared[hash_slot] &&
                session.hash_local_frames[hash_slot] == CHECK_HASH_FRAME &&
                session.hash_remote_frames[hash_slot] == CHECK_HASH_FRAME) {
                break;
            }
            netplay_session_poll(&session);
            sleep_ms(2);
        }
    }

    const int effective_delay = session.input_delay;
    bool ok = true;
    if (scenario == SCENARIO_KICK) {
        if (role == NETPLAY_PEER_HOST && (!kick_sent || !g_log_local_kick)) {
            fprintf(stderr, "host no registro local_kick\n");
            ok = false;
        }
        if (role == NETPLAY_PEER_GUEST && !g_log_remote_kick) {
            fprintf(stderr, "guest no registro remote_kick\n");
            ok = false;
        }
    } else if (scenario == SCENARIO_PASSWORD_BAD) {
        if (session.reject_code != (uint8_t)NETPLAY_REJECT_PASSWORD) {
            fprintf(stderr, "rechazo de contrasena esperado (code=%u reason=%s)\n",
                    (unsigned)session.reject_code, session.reject_reason);
            ok = false;
        }
    } else if (session.frame_count < total_frames) {
        fprintf(stderr, "frame_count insuficiente: %d\n", session.frame_count);
        ok = false;
    }
    if (scenario != SCENARIO_PASSWORD_BAD) {
        if (effective_delay < NETPLAY_AUTO_DELAY_MIN ||
            effective_delay > NETPLAY_MAX_DELAY) {
            fprintf(stderr, "retardo automatico fuera de rango: %d\n", effective_delay);
            ok = false;
        }
        if (role == NETPLAY_PEER_HOST) {
            if (!session.sync_send_done) {
                fprintf(stderr, "host no envio estado sincronizado\n");
                ok = false;
            }
        } else {
            if (!session.sync_applied) {
                fprintf(stderr, "guest no aplico estado sincronizado\n");
                ok = false;
            }
        }
        if (!session.controls_negotiated) {
            fprintf(stderr, "controles no negociados\n");
            ok = false;
        }
    }
    if (scenario == SCENARIO_JOIN) {
        const bool sync_ok = role == NETPLAY_PEER_HOST
                                 ? g_sync_end_count >= 2
                                 : g_sync_applied_count >= 2;
        if (!g_log_join || !sync_ok) {
            fprintf(stderr,
                    "union en caliente incompleta (join=%d end=%d applied=%d)\n",
                    g_log_join ? 1 : 0, g_sync_end_count, g_sync_applied_count);
            ok = false;
        }
    }
    if (scenario == SCENARIO_PROFILE) {
        if (role == NETPLAY_PEER_HOST && !g_log_profile_sent) {
            fprintf(stderr, "host no envio perfil\n");
            ok = false;
        }
        if (role == NETPLAY_PEER_GUEST &&
            (!g_log_profile_applied || g_appliedProfile != "ram=ff\n")) {
            fprintf(stderr, "guest no aplico perfil del host (applied=%s)\n",
                    g_appliedProfile.c_str());
            ok = false;
        }
    }
    if (scenario == SCENARIO_PASSWORD_OK && !g_log_auth_ok) {
        fprintf(stderr, "contrasena correcta no aceptada\n");
        ok = false;
    }
    if (scenario != SCENARIO_PASSWORD_BAD) {
        const char *want = role == NETPLAY_PEER_HOST ? "GuestTest" : "HostTest";
        if (!g_log_username || !session.remote_username_received ||
            strcmp(session.remote_username, want) != 0) {
            fprintf(stderr, "nombre remoto incorrecto: '%s' (esperado '%s')\n",
                    session.remote_username, want);
            ok = false;
        }
    }
    if ((scenario == SCENARIO_SOLO || scenario == SCENARIO_READY_GATE) &&
        role == NETPLAY_PEER_HOST) {
        if (!g_log_hot || session.solo_frames == 0) {
            fprintf(stderr, "host no jugo en solo antes del guest (hot=%d solo=%u)\n",
                    g_log_hot ? 1 : 0, (unsigned)session.solo_frames);
            ok = false;
        }
    }
    if (scenario == SCENARIO_READY_GATE) {
        if (role == NETPLAY_PEER_GUEST &&
            (!g_log_ready_unblocked || ready_gate_active ||
             gate_released_ms == 0)) {
            fprintf(stderr, "gate de READY no se desbloqueo correctamente\n");
            ok = false;
        }
        if (role == NETPLAY_PEER_HOST && session.host_handshake_phase) {
            fprintf(stderr, "host no completo handshake tras desbloquear READY\n");
            ok = false;
        }
    }
    if (scenario == SCENARIO_DELAY_ONLY && role == NETPLAY_PEER_GUEST) {
        if (session.delay_catchups <= 0) {
            fprintf(stderr, "scheduler delay-only no recupero frames (catchups=%d waits=%d)\n",
                    session.delay_catchups, session.delay_waits);
            ok = false;
        }
    }
    if (scenario != SCENARIO_KICK && scenario != SCENARIO_PASSWORD_BAD) {
        if (session.confirmed_count < (uint32_t)total_frames) {
            fprintf(stderr, "confirmed_count insuficiente: %u\n",
                    (unsigned)session.confirmed_count);
            ok = false;
        }
        if (!g_log_handshake) {
            fprintf(stderr, "handshake no registrado\n");
            ok = false;
        }
        if (!session.hash_compared[hash_slot] ||
            session.hash_local_frames[hash_slot] != CHECK_HASH_FRAME ||
            session.hash_remote_frames[hash_slot] != CHECK_HASH_FRAME) {
            fprintf(stderr, "hash no comparado en frame %u (slot=%u local=%d remoto=%d)\n",
                    CHECK_HASH_FRAME, (unsigned)hash_slot,
                    session.hash_local_valid[hash_slot] ? 1 : 0,
                    session.hash_remote_valid[hash_slot] ? 1 : 0);
            ok = false;
        } else {
            const bool mismatch = netplay_desync_check(session.hash_local_values[hash_slot],
                                                       session.hash_remote_values[hash_slot]);
            if (scenario == SCENARIO_DESYNC) {
                if (!mismatch || session.desyncs <= 0 || !g_log_desync) {
                    fprintf(stderr, "desync esperado no detectado (desyncs=%d)\n",
                            session.desyncs);
                    ok = false;
                }
            } else if (mismatch || session.desyncs != 0 || g_log_desync) {
                fprintf(stderr, "desync inesperado (desyncs=%d)\n", session.desyncs);
                ok = false;
            }
        }
    }

    const uint32_t check_frames = session.confirmed_count < (uint32_t)total_frames
                                      ? (uint32_t)session.confirmed_count
                                      : (uint32_t)total_frames;
    const netplay_peer_id other = role == NETPLAY_PEER_HOST ? NETPLAY_PEER_GUEST
                                                           : NETPLAY_PEER_HOST;
    if (scenario != SCENARIO_JOIN && scenario != SCENARIO_SOLO &&
        scenario != SCENARIO_KICK && scenario != SCENARIO_PASSWORD_BAD) {
        for (uint32_t frame = 0; frame < check_frames; ++frame) {
            if (!g_record_valid[frame]) {
                fprintf(stderr, "frame %u no simulado\n", (unsigned)frame);
                ok = false;
                break;
            }
            const uint16_t want_local = expected_applied(role, effective_delay, frame);
            const uint16_t want_remote = expected_applied(other, effective_delay, frame);
            if (g_record_local[frame] != want_local ||
                g_record_remote[frame] != want_remote) {
                fprintf(stderr,
                        "entradas incorrectas frame %u: local=%04x esperado=%04x remoto=%04x esperado=%04x\n",
                        (unsigned)frame, g_record_local[frame], want_local,
                        g_record_remote[frame], want_remote);
                ok = false;
                break;
            }
        }
        if (read_le32(g_state) != (uint32_t)session.frame_count) {
            fprintf(stderr, "contador del core desalineado: %u vs %d\n",
                    (unsigned)read_le32(g_state), session.frame_count);
            ok = false;
        }
    }
    if (scenario == SCENARIO_ROLLBACK && role == NETPLAY_PEER_HOST) {
        if (session.rollbacks <= 0 || !g_saw_repeating || !g_log_rollback) {
            fprintf(stderr, "rollback no ejercitado (rollbacks=%d repeating=%d)\n",
                    session.rollbacks, g_saw_repeating ? 1 : 0);
            ok = false;
        }
    }

    const int rollbacks = session.rollbacks;
    const int stalls = session.stalls;
    const int desyncs = session.desyncs;
    netplay_session_close(&session);
    sleep_ms(20);
    netplay_session_poll(&session);
    netplay_session_cleanup(&session);
    netplay_cleanup();

    if (!ok) {
        return 1;
    }
    printf("  %s delay=%d (efectivo=%d) frames=%d rollbacks=%d stalls=%d desyncs=%d OK\n",
           role == NETPLAY_PEER_HOST ? "host" : "guest",
           delay, effective_delay, total_frames, rollbacks, stalls, desyncs);
    return 0;
}

#ifdef _WIN32
static int wait_child(intptr_t handle)
{
    int status = -1;
    if (_cwait(&status, handle, 0) == -1) {
        return -1;
    }
    return status;
}
#endif

static bool unit_checks(void)
{
    static_assert(NETPLAY_MAX_STATE_SIZE >= 823407u,
                  "NETPLAY_MAX_STATE_SIZE debe cubrir el savestate de Snes9x");
    netplay_session session;
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 20;
    snprintf(config.username, sizeof(config.username), "HostPrueba");

    if (!netplay_session_init(&session, &config)) return false;
    bool ok = netplay_session_get_state(&session) == NETPLAY_SESSION_PLAYING &&
              session.local_peer == NETPLAY_PEER_HOST &&
              session.remote_peer == NETPLAY_PEER_GUEST &&
              session.input_delay == NETPLAY_MAX_DELAY &&
              !netplay_session_is_repeating(&session) &&
              NETPLAY_MAX_STATE_SIZE >= 823407u;
    netplay_session_force_delay(&session, 5);
    ok = ok && session.input_delay == 5 && session.delay_forced == 1 &&
         session.auto_delay == 0;
    session.ever_connected = true;
    session.connection_lost = true;
    snprintf(session.remote_username, sizeof(session.remote_username), "GuestPrueba");
    netplay_session_reset_host(&session);
    ok = ok && session.state == NETPLAY_SESSION_PLAYING &&
         session.local_peer == NETPLAY_PEER_HOST &&
         session.remote_peer == NETPLAY_PEER_GUEST &&
         !session.ever_connected && !session.connection_lost &&
         !session.remote_closed && !session.remote_kicked &&
         session.remote_username[0] == '\0' &&
         strcmp(session.local_username, "HostPrueba") == 0 &&
         session.input_delay == 5 && session.delay_forced == 1 &&
         session.forced_delay == 5;
    netplay_session_cleanup(&session);
    if (!ok) return false;

    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_GUEST;
    config.input_delay = -5;
    if (!netplay_session_init(&session, &config)) return false;
    const bool ok2 = session.local_peer == NETPLAY_PEER_GUEST &&
                     session.remote_peer == NETPLAY_PEER_HOST &&
                     session.input_delay == NETPLAY_MIN_DELAY;
    netplay_session_cleanup(&session);
    if (!ok2) return false;

    if (netplay_session_init(NULL, &config)) return false;
    if (netplay_session_init(&session, NULL)) return false;
    netplay_session_cleanup(NULL);
    return netplay_session_get_state(NULL) == NETPLAY_SESSION_OFF;
}

int main(int argc, char **argv)
{
    if (argc >= 6 &&
        (strcmp(argv[1], "host") == 0 || strcmp(argv[1], "guest") == 0)) {
        const netplay_peer_id role = strcmp(argv[1], "host") == 0
                                         ? NETPLAY_PEER_HOST
                                         : NETPLAY_PEER_GUEST;
        const int port = atoi(argv[2]);
        const int delay = atoi(argv[3]);
        const FakeScenario scenario = parse_scenario(argv[4]);
        const int total = atoi(argv[5]);
        return run_peer(role, port, delay, scenario, total);
    }

    printf("Fase 1.11 - Pruebas de la sesion de rollback\n");
    printf("============================================\n\n");

    if (!unit_checks()) {
        fprintf(stderr, "Fallo en comprobaciones unitarias de la sesion\n");
        return 1;
    }
    printf("  comprobaciones unitarias... OK\n");

#ifdef _WIN32
    char self[MAX_PATH];
    const DWORD self_len = GetModuleFileNameA(NULL, self, MAX_PATH);
    if (self_len == 0 || self_len >= MAX_PATH) {
        fprintf(stderr, "No se pudo obtener la ruta del ejecutable\n");
        return 1;
    }

    struct ScenarioRun {
        const char *name;
        int delay;
        const char *scenario;
    };
    const ScenarioRun runs[] = {
        {"normal delay=0", 0, "normal"},
        {"normal delay=2", 2, "normal"},
        {"normal delay=10", 10, "normal"},
        {"rollback remoto tardio", 2, "rollback"},
        {"desync inducido", 2, "desync"},
        {"union en caliente", 2, "join"},
        {"expulsion del host", 2, "kick"},
        {"perfil host a guest", 2, "profile"},
        {"contrasena correcta", 2, "password"},
        {"contrasena incorrecta", 2, "password_bad"},
        {"host inicia solo y guest en caliente", 2, "solo"},
        {"guest sin sala existente", 2, "timeout"},
        {"delay only estado grande", 2, "delay_only"},
        {"READY bloqueado hasta elegir SRAM", 2, "ready_gate"}
    };

    const int base_port = 46000 + (int)(GetTickCount() % 10000u);
    for (int i = 0; i < (int)(sizeof(runs) / sizeof(runs[0])); ++i) {
        const int port = base_port + i * 3;
        char port_text[16], delay_text[16], total_text[16];
        snprintf(port_text, sizeof(port_text), "%d", port);
        snprintf(delay_text, sizeof(delay_text), "%d", runs[i].delay);
        snprintf(total_text, sizeof(total_text), "%d", DEFAULT_TOTAL_FRAMES);

        printf("Escenario: %s\n", runs[i].name);
        if (strcmp(runs[i].scenario, "timeout") == 0) {
            intptr_t guest = _spawnl(_P_NOWAIT, self, self, "guest", port_text,
                                     delay_text, runs[i].scenario, total_text,
                                     (char *)NULL);
            if (guest == -1) {
                fprintf(stderr, "No se pudo lanzar el guest\n");
                return 1;
            }
            const int guest_status = wait_child(guest);
            if (guest_status != 0) {
                fprintf(stderr, "Fallo %s: guest=%d\n", runs[i].name, guest_status);
                return 1;
            }
            continue;
        }
        intptr_t host = _spawnl(_P_NOWAIT, self, self, "host", port_text,
                                delay_text, runs[i].scenario, total_text,
                                (char *)NULL);
        if (host == -1) {
            fprintf(stderr, "No se pudo lanzar el host\n");
            return 1;
        }
        sleep_ms(150);
        intptr_t guest = _spawnl(_P_NOWAIT, self, self, "guest", port_text,
                                 delay_text, runs[i].scenario, total_text,
                                 (char *)NULL);
        if (guest == -1) {
            fprintf(stderr, "No se pudo lanzar el guest\n");
            return 1;
        }
        const int guest_status = wait_child(guest);
        const int host_status = wait_child(host);
        if (guest_status != 0 || host_status != 0) {
            fprintf(stderr, "Fallo %s: host=%d guest=%d\n",
                    runs[i].name, host_status, guest_status);
            return 1;
        }
    }

    printf("\nTodas las pruebas pasaron.\n");
    return 0;
#else
    (void)argv;
    printf("Esta prueba de loopback requiere Windows (spawn de procesos).\n");
    return 0;
#endif
}
