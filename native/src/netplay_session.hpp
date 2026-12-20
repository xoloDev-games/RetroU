/*
 * netplay_session.hpp - Fase 1.11 sesion de rollback sobre transporte TCP
 *
 * En cada frame nuevo: captura la entrada fisica local una vez, la agenda
 * con retardo configurable, la envia al par, predice la entrada remota si
 * aun no llega, guarda el estado previo y avanza el core. Si llega una
 * entrada remota distinta de la predicha se restaura el estado previo y se
 * reemula con la marca repeating para suprimir audio/video/vibracion.
 *
 * Handshake READY/START, pausa/reanudacion y comprobacion periodica de
 * hashes de regiones de memoria se coordinan por los mismos mensajes.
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
 * Funciones del core que usa la sesion.
 * set_input recibe local, remota y si el frame es resimulacion (repeating).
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
} netplay_session_callbacks;

typedef void (*netplay_session_log_fn)(const char *message);

/*
 * Estructura de la sesion.
 */
typedef struct {
    netplay_session_state state;
    netplay_peer_id local_peer;
    netplay_peer_id remote_peer;
    netplay_buffer buf;
    uint32_t buffer_base;
    int frame_count;
    int input_delay;
    bool repeating;

    bool local_ready_sent;
    bool remote_ready;
    bool start_sent;
    bool start_received;
    bool local_seeded;
    bool connection_lost;
    bool ever_connected;
    bool local_paused;
    bool remote_paused;
    bool remote_closed;
    uint32_t confirmed_count;
    uint32_t next_hash_frame;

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

    uint32_t hash_local_frames[NETPLAY_SESSION_HASH_SLOTS];
    uint32_t hash_local_values[NETPLAY_SESSION_HASH_SLOTS];
    bool hash_local_valid[NETPLAY_SESSION_HASH_SLOTS];
    uint32_t hash_remote_frames[NETPLAY_SESSION_HASH_SLOTS];
    uint32_t hash_remote_values[NETPLAY_SESSION_HASH_SLOTS];
    bool hash_remote_valid[NETPLAY_SESSION_HASH_SLOTS];
    bool hash_compared[NETPLAY_SESSION_HASH_SLOTS];

    bool has_last_remote_real;
    uint32_t last_remote_real_frame;
    uint16_t last_remote_real_buttons;

    uint8_t *scratch;
    size_t scratch_size;

    bool logged_stall;
    int rollbacks;
    int rollback_frames;
    int desyncs;
    int stale_rollbacks;
    int stalls;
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
 * Comprobar si la sesion esta repitiendo frames (resimulacion).
 */
bool netplay_session_is_repeating(const netplay_session *session);

#endif /* RETROU_NETPLAY_SESSION_HPP */
