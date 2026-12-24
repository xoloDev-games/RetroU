/*
 * netplay_session.hpp - Fase 2 sesion de rollback extendida
 *
 * En cada frame nuevo: captura la entrada fisica local una vez, la agenda
 * con retardo configurable, la envia al par, predice la entrada remota si
 * aun no llega, guarda el estado previo y avanza el core. Si llega una
 * entrada remota distinta de la predicha se restaura el estado previo y se
 * reemula con la marca repeating para suprimir audio/video/vibracion.
 *
 * Fase 2: se anaden mensajes de handshake, fingerprint, savestate en trozos,
 * barrera de listos, retardo automatico, slots/controles y union en caliente.
 *
 * Fase 2.5: union en caliente con transferencia de estado, calculo de retardo
 * automatico y negociacion de controles/slots.
 */

#ifndef RETROU_NETPLAY_SESSION_HPP
#define RETROU_NETPLAY_SESSION_HPP

#include "netplay.hpp"
#include "netplay_buffer.hpp"
#include "netplay_format.hpp"

/*
 * Tamano maximo de la entrada por frame.
 */
#define NETPLAY_INPUT_SIZE 4

/*
 * Intervalo de verificacion de desync (en frames).
 */
#define NETPLAY_SYNC_INTERVAL 60

/*
 * Ventana de historial en frames para entradas y detecciones pendientes.
 */
#define NETPLAY_SESSION_HISTORY 128

/*
 * Slots para hashes locales/remotos pendientes de comparar.
 */
#define NETPLAY_SESSION_HASH_SLOTS 64

/*
 * Profundidad maxima de rollback (deja margen dentro del buffer circular).
 */
#define NETPLAY_ROLLBACK_LIMIT (NETPLAY_BUFFER_SIZE - 4)

/*
 * Tamano maximo del estado para sincronizacion.
 * Snes9x ronda los 823 KiB de savestate; se deja margen para 2 MiB.
 */
#define NETPLAY_MAX_STATE_SIZE (8u * 1024u * 1024u)

/*
 * Por encima de este tamano de estado (p. ej. Snes9x ~823 KiB) no se guarda
 * un savestate completo por frame: se usa solo retardo de entrada y espera
 * hasta recibir la entrada remota del frame, sin rollback ni serializacion
 * por frame.
 */
#define NETPLAY_ROLLBACK_MAX_STATE_SIZE 131072u

/*
 * Maximo de trozos para transferencia de estado.
 */
#define NETPLAY_SESSION_MAX_SYNC_CHUNKS \
    ((NETPLAY_MAX_STATE_SIZE + NETPLAY_SYNC_CHUNK_DATA_MAX - 1) / \
     NETPLAY_SYNC_CHUNK_DATA_MAX)

/*
 * Trozos enviados por frame para no llenar el buffer del transporte.
 */
#define NETPLAY_SESSION_SYNC_CHUNKS_PER_FRAME 64

/*
 * Avance en modo delay-only (estados grandes, p. ej. Snes9x).
 * El core sigue un reloj real de ~59,94 Hz; si un frame se retrasa por
 * esperar entrada remota, se recupera en la siguiente vuelta en rafaga
 * acotada en lugar de perderse (lo que ralentizaba la emulacion).
 */
#define NETPLAY_DELAY_ONLY_FRAME_US 16683ull
#define NETPLAY_DELAY_ONLY_MAX_CATCHUP 3
#define NETPLAY_DELAY_ONLY_MAX_BACKLOG_FRAMES 8
#define NETPLAY_DELAY_ONLY_EARLY_TOLERANCE_US 2000ull

/*
 * Retardo automatico: minimo 3 frames (margen para jitter de red/sondeo en
 * SNES delay-only) y duracion de frame de referencia.
 */
#define NETPLAY_AUTO_DELAY_MIN 3
#define NETPLAY_FRAME_MS 17

/*
 * Tiempo maximo de espera del guest para encontrar la sala.
 */
#define NETPLAY_CONNECT_TIMEOUT_MS 5000u

/*
 * Marcador de frame desconocido.
 */
#define NETPLAY_SESSION_UNKNOWN_FRAME 0xFFFFFFFFu

/*
 * Estados de la sesion.
 */
typedef enum {
    NETPLAY_SESSION_OFF,
    NETPLAY_SESSION_CONNECTING,
    NETPLAY_SESSION_SYNCING,
    NETPLAY_SESSION_PLAYING,
    NETPLAY_SESSION_PAUSED,
    NETPLAY_SESSION_CLOSING
} netplay_session_state;

/*
 * Estados de sincronizacion de savestate.
 */
typedef enum {
    NETPLAY_SYNC_OFF,
    NETPLAY_SYNC_SENDING,
    NETPLAY_SYNC_RECEIVING,
    NETPLAY_SYNC_COMPLETE
} netplay_sync_state;

/*
 * Funciones del core que usa la sesion.
 * set_input recibe local, remota y si el frame es resimulacion (repeating).
 * get_fingerprint es opcional: rellena 32 bytes con la huella de conexion.
 */
typedef struct {
    void (*core_run)(void);
    void (*core_reset)(void);
    size_t (*core_serialize_size)(void);
    bool (*core_serialize)(void *, size_t);
    bool (*core_unserialize)(const void *, size_t);
    uint32_t (*core_state_hash)(void);
    netplay_input (*get_input)(void);
    void (*set_input)(const netplay_input *local, const netplay_input *remote,
                      bool repeating);
    bool (*get_fingerprint)(netplay_fingerprint *out);
    bool (*get_profile)(uint8_t *out, size_t out_cap, size_t *out_len);
    bool (*apply_profile)(const uint8_t *data, size_t len);
    bool (*apply_shared_state)(const uint8_t *data, size_t len, uint8_t slot,
                               uint8_t action);
} netplay_session_callbacks;

typedef void (*netplay_session_log_fn)(const char *message);

/*
 * Estructura de la sesion de rollback extendida.
 */
typedef struct {
    /* Estado basico */
    netplay_session_state state;
    netplay_peer_id local_peer;
    netplay_peer_id remote_peer;

    /* Buffer de estados */
    netplay_buffer buf;
    uint32_t buffer_base;
    int frame_count;
    int input_delay;
    bool repeating;

    /* Historial de frames */
    uint32_t local_frames[NETPLAY_SESSION_HISTORY];
    uint16_t local_buttons[NETPLAY_SESSION_HISTORY];
    bool local_valid[NETPLAY_SESSION_HISTORY];

    uint32_t remote_frames[NETPLAY_SESSION_HISTORY];
    uint16_t remote_buttons[NETPLAY_SESSION_HISTORY];
    bool remote_valid[NETPLAY_SESSION_HISTORY];

    uint32_t sim_frames[NETPLAY_SESSION_HISTORY];
    uint16_t sim_remote_buttons[NETPLAY_SESSION_HISTORY];
    bool sim_remote_real[NETPLAY_SESSION_HISTORY];
    bool sim_valid[NETPLAY_SESSION_HISTORY];

    /* Hashes de comparacion */
    uint32_t hash_local_frames[NETPLAY_SESSION_HASH_SLOTS];
    uint32_t hash_local_values[NETPLAY_SESSION_HASH_SLOTS];
    bool hash_local_valid[NETPLAY_SESSION_HASH_SLOTS];
    uint32_t hash_remote_frames[NETPLAY_SESSION_HASH_SLOTS];
    uint32_t hash_remote_values[NETPLAY_SESSION_HASH_SLOTS];
    bool hash_remote_valid[NETPLAY_SESSION_HASH_SLOTS];
    bool hash_compared[NETPLAY_SESSION_HASH_SLOTS];

    /* Handshake y barrera de listos */
    bool local_handshake_sent;
    bool remote_handshake_received;
    bool local_ready_sent;
    bool remote_ready;
    bool sync_start_sent;
    bool sync_end_sent;
    bool sync_ack_sent;
    bool sync_ack_received;
    bool sync_applied;
    bool local_start_sent;
    bool remote_start_received;
    bool local_seeded;
    uint32_t connect_started_ms;
    bool ever_connected;
    bool connection_lost;
    bool remote_closed;
    bool remote_kicked;
    bool sync_rejected;
    bool preflight_only;        /* guest: valida sin enviar READY ni sincronizar */
    bool host_handshake_phase;  /* host: valida al guest mientras sigue en solo */
    bool delay_mode_checked;
    bool delay_only;            /* estados grandes: sin rollback por frame */
    bool delay_initial_sent;
    bool delay_input_queued;
    bool delay_clock_started;
    bool delay_waiting;
    uint64_t delay_next_frame_us;
    int delay_waits;
    int delay_catchups;
    bool ready_gate_blocked;    /* guest: no enviar READY hasta elegir SRAM */

    /* Huella de conexion, perfil y autenticacion */
    netplay_fingerprint local_fingerprint;
    netplay_fingerprint remote_fingerprint;
    bool local_fingerprint_sent;
    bool remote_fingerprint_received;
    bool fingerprint_enabled;
    bool fingerprint_base_checked;
    bool fingerprint_base_ok;
    bool profile_ok;
    bool local_profile_sent;
    bool remote_profile_received;
    uint8_t profile_payload[NETPLAY_PROFILE_PAYLOAD_MAX];
    size_t profile_payload_len;
    uint8_t local_password[NETPLAY_AUTH_PAYLOAD_SIZE];
    uint8_t remote_password[NETPLAY_AUTH_PAYLOAD_SIZE];
    bool has_password;
    bool local_auth_sent;
    bool remote_auth_received;
    bool remote_auth_checked;
    bool auth_ok;
    uint8_t reject_code;
    char reject_reason[NETPLAY_REJECT_TEXT_MAX + 1];
    bool remote_rejected;

    /* Nombre local del usuario (protocolo v4). */
    char local_username[NETPLAY_USERNAME_MAX + 1];
    char remote_username[NETPLAY_USERNAME_MAX + 1];
    bool local_username_sent;
    bool remote_username_received;
    uint32_t solo_frames;

    /* Envio de estado (host) */
    uint8_t *sync_send_buffer;
    uint32_t sync_send_size;
    uint32_t sync_send_offset;
    uint32_t sync_send_chunks;
    bool sync_send_done;

    /* Recepcion de estado (guest) */
    netplay_sync_state sync_state;
    uint32_t sync_total_size;
    uint32_t sync_received_size;
    uint32_t sync_chunk_offset;
    uint16_t sync_chunk_size;
    uint32_t sync_chunks_received;
    uint8_t *sync_buffer;
    size_t sync_buffer_size;

    /* Controles/slots */
    uint8_t local_ports;
    uint8_t local_gamepads;
    uint16_t local_controls_flags;
    uint8_t remote_ports;
    uint8_t remote_gamepads;
    uint16_t remote_controls_flags;
    bool local_controls_sent;
    bool remote_controls_received;
    bool controls_negotiated;
    uint8_t ports;
    uint8_t gamepads;
    uint16_t controls_flags;

    /* Retardo automatico */
    bool ping_outstanding;
    bool last_rtt_valid;
    uint32_t ping_sent_ms;
    uint32_t last_ping_ms;
    uint32_t last_rtt_log_ms;
    uint32_t last_rtt_ms;
    uint32_t handshake_min_rtt_ms;
    uint8_t auto_delay;
    uint8_t delay_forced;
    int forced_delay;
    int last_auto_delay_sent;
    bool local_delay_sent;

    /* Union en caliente */
    bool join_requested;
    bool join_sent;
    bool join_transfer;
    uint32_t join_state_size;

    /* Pausa y cierre */
    bool local_paused;
    bool remote_paused;
    uint32_t confirmed_count;
    uint32_t next_hash_frame;

    /* Savestates de slots compartidos host -> guest */
    bool shared_state_pending;
    bool shared_state_send_started;
    bool shared_state_send_done;
    uint8_t shared_state_slot;
    uint8_t shared_state_action;
    uint8_t *shared_state_send_buffer;
    size_t shared_state_send_size;
    size_t shared_state_send_offset;
    bool shared_state_recv_active;
    uint8_t shared_state_recv_slot;
    uint8_t shared_state_recv_action;
    uint8_t *shared_state_recv_buffer;
    size_t shared_state_recv_size;
    size_t shared_state_recv_offset;
    size_t shared_state_recv_total;

    /* Estado de pausa/entrada */
    bool has_last_remote_real;
    uint32_t last_remote_real_frame;
    uint16_t last_remote_real_buttons;

    /* Scratch para operaciones */
    uint8_t *scratch;
    size_t scratch_size;

    /* Estadisticas */
    bool logged_stall;
    int rollbacks;
    int rollback_frames;
    int desyncs;
    int stale_rollbacks;
    int stalls;

    /* Logger */
    netplay_session_log_fn logger;
} netplay_session;

/*
 * Inicializar la sesion de netplay.
 */
bool netplay_session_init(netplay_session *session, const netplay_config *config);

/*
 * Limpiar la sesion de netplay.
 */
void netplay_session_cleanup(netplay_session *session);

/*
 * Instalar registro de eventos (rollback, desync, handshake, cierre).
 */
void netplay_session_set_logger(netplay_session *session, netplay_session_log_fn logger);

/*
 * Atender mensajes y cambios de conexion sin avanzar frames.
 * Se puede llamar aunque el menu rapido tenga la sesion pausada.
 */
void netplay_session_poll(netplay_session *session);

/*
 * Igual que netplay_session_poll pero con callbacks vivos para aplicar
 * actualizaciones de perfil/trucos mientras la partida esta en curso.
 */
void netplay_session_poll_ex(netplay_session *session,
                             const netplay_session_callbacks *callbacks);

/*
 * Ejecutar el siguiente frame de la sesion.
 *
 * Devuelve true mientras la sesion siga viva (incluidos espera de conexion,
 * handshake o red); false si hay error o cierre remoto.
 */
bool netplay_session_frame(netplay_session *session,
                           const netplay_session_callbacks *callbacks);

/*
 * Obtener el estado de la sesion.
 */
netplay_session_state netplay_session_get_state(const netplay_session *session);

/*
 * Pausar la sesion y avisar al par.
 */
void netplay_session_pause(netplay_session *session);

/*
 * Reanudar la sesion y avisar al par.
 */
void netplay_session_resume(netplay_session *session);

/*
 * Cerrar la sesion y avisar al par.
 */
void netplay_session_close(netplay_session *session);

/*
 * Enviar KICK al par (solo host). El llamador decide si cierra la sala o
 * reinicia la sesion para esperar otro invitado.
 */
bool netplay_session_kick(netplay_session *session, uint8_t peer_id);

/*
 * Dejar la sesion del host como sala abierta en solo, lista para otro guest.
 * Conserva usuario, contrasena, retardo y logger; libera el estado del peer.
 */
void netplay_session_reset_host(netplay_session *session);

/*
 * Enviar una actualizacion de perfil (opciones/trucos) al guest en partida.
 */
bool netplay_session_send_profile_update(netplay_session *session,
                                         const netplay_session_callbacks *callbacks);

/*
 * Iniciar el envio del estado actual del host al guest (slot/action 0=guardar,
 * 1=cargar). El host debe estar pausado; el guest aplica el mismo estado y
 * ambos reinician la linea de tiempo. Devuelve true si queda pendiente.
 */
bool netplay_session_share_state(netplay_session *session,
                                 const netplay_session_callbacks *callbacks,
                                 uint8_t slot, uint8_t action);

/*
 * Comprobar si hay una transferencia de savestate compartido pendiente.
 */
bool netplay_session_shared_state_pending(const netplay_session *session);

/*
 * Comprobar si la sesion esta repitiendo frames (resimulacion).
 */
bool netplay_session_is_repeating(const netplay_session *session);

/*
 * Enviar solicitud de union en caliente al host.
 */
bool netplay_session_send_join_request(netplay_session *session,
                                       const netplay_session_callbacks *callbacks);

/*
 * Procesar mensaje de union entrante: transferir estado al peer que se une.
 */
bool netplay_session_handle_join(netplay_session *session,
                                 const netplay_session_callbacks *callbacks);

/*
 * Capturar estado actual para union en caliente.
 */
bool netplay_session_capture_state_for_join(netplay_session *session,
                                            const netplay_session_callbacks *callbacks);

/*
 * Enviar estado capturado al peer que se une.
 */
bool netplay_session_send_join_state(netplay_session *session,
                                     const netplay_session_callbacks *callbacks);

/*
 * Recibir estado de union del host.
 */
bool netplay_session_receive_join_state(netplay_session *session,
                                        const netplay_session_callbacks *callbacks);

/*
 * Forzar el retardo de entrada (solo host). Se anuncia al par al conectar.
 */
void netplay_session_force_delay(netplay_session *session, int delay);

/*
 * Bloquear/desbloquear el envio de READY del guest. Se usa para que el
 * host no entre en SYNCING mientras el guest decide el modo de guardado.
 */
void netplay_session_block_ready(netplay_session *session, bool blocked);

/*
 * Diagnostico: sub-etapa actual del bucle de netplay para el watchdog.
 * Sin efecto funcional si no se instala hook.
 */
typedef void (*netplay_stage_hook_fn)(unsigned stage);
void netplay_session_set_stage_hook(netplay_stage_hook_fn hook);

#define NETPLAY_STAGE_NONE 0u
#define NETPLAY_STAGE_FRAME_ENTER 1u
#define NETPLAY_STAGE_TRANSPORT 2u
#define NETPLAY_STAGE_TRANSPORT_PUMP 3u
#define NETPLAY_STAGE_TRANSPORT_PEER 4u
#define NETPLAY_STAGE_TRANSPORT_SEND 5u
#define NETPLAY_STAGE_TRANSPORT_DRAIN 6u
#define NETPLAY_STAGE_TRANSPORT_MESSAGE 7u
#define NETPLAY_STAGE_HANDSHAKE 8u
#define NETPLAY_STAGE_SOLO_INPUT 9u
#define NETPLAY_STAGE_SOLO_SET_INPUT 10u
#define NETPLAY_STAGE_SOLO_CORE 11u
#define NETPLAY_STAGE_DELAY_SEND_INPUT 12u
#define NETPLAY_STAGE_DELAY_LOOKUP 13u
#define NETPLAY_STAGE_DELAY_CORE 14u
#define NETPLAY_STAGE_DELAY_HASH 15u
#define NETPLAY_STAGE_SYNC_SEND 16u
#define NETPLAY_STAGE_SYNC_APPLY 17u
#define NETPLAY_STAGE_SYNC_CAPTURE 18u
#define NETPLAY_STAGE_JOIN_HANDLE 19u

/*
 * Calcular latencia automatica y ajustar retardo.
 */
void netplay_session_update_auto_delay(netplay_session *session);

/*
 * Negociar controles y slots con el peer.
 */
void netplay_session_negotiate_controls(netplay_session *session,
                                        uint8_t ports,
                                        uint8_t gamepads,
                                        uint16_t flags);

/*
 * Enviar controles y slots al peer.
 */
bool netplay_session_send_controls(netplay_session *session,
                                    uint8_t ports,
                                    uint8_t gamepads,
                                    uint16_t flags);

/*
 * Enviar retardo automatico al peer.
 */
bool netplay_session_send_delay(netplay_session *session,
                                uint8_t delay,
                                uint8_t forced);

/*
 * Limpiar la sesion de union en caliente.
 */
void netplay_session_cleanup_join(netplay_session *session);

#endif /* RETROU_NETPLAY_SESSION_HPP */
