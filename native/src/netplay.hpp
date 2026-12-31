/*
 * netplay.hpp - Fase 1 modulo aislado de netplay
 *
 * Interfaz minima de transporte: send, recv, peer.
 * El netcode no sabe si hay TCP o UDP debajo.
 *
 * Compilacion (Wii U, toolchain):
 *   powerpc-eabi-gcc -c -O2 -mrvx -mabi=elf -I src
 *       -I /opt/devkitpro/portlibs/ppc/include
 *       src/netplay.cpp -o netplay.o
 */

#ifndef RETROU_NETPLAY_HPP
#define RETROU_NETPLAY_HPP

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/*
 * Tipo de identificador de par.
 */
typedef uint32_t netplay_peer_id;

/*
 * Valores de identificador.
 */
#define NETPLAY_PEER_NONE 0
#define NETPLAY_PEER_HOST 1
#define NETPLAY_PEER_GUEST 2

/* Nombre local de usuario para anunciar la conexion. */
#define NETPLAY_USERNAME_MAX 24

/* RetroNet (NET-14/NET-15): lobby HTTPS, codigo de sala y contrasena en claro
 * solo en memoria para el registro/union en el lobby. */
#define NETPLAY_RETRONET_LOBBY_MAX 159
#define NETPLAY_RETRONET_ROOM_MAX 15
#define NETPLAY_RETRONET_PASSWORD_MAX 64
#define NETPLAY_RETRONET_GAME_MAX 95
#define NETPLAY_RETRONET_SYSTEM_MAX 31
#define NETPLAY_RETRONET_HASH_MAX 127
#define NETPLAY_ROOM_ID_MAX 15
#define NETPLAY_ROOM_HOST_MAX 31

/* Metadatos de una sala RetroNet expuestos a la UI (sin token ni secretos). */
typedef struct {
    char room_id[NETPLAY_ROOM_ID_MAX + 1];
    char system[NETPLAY_RETRONET_SYSTEM_MAX + 1];
    char fingerprint[NETPLAY_RETRONET_HASH_MAX + 1];
    char game[NETPLAY_RETRONET_GAME_MAX + 1];
    char host_name[NETPLAY_ROOM_HOST_MAX + 1];
    int players;
    int max_players;
    bool password_required;
    bool listed;
} netplay_room_info;

/*
 * Estados de la sesion.
 */
typedef enum {
    NETPLAY_STATE_OFF,
    NETPLAY_STATE_CONNECTING,
    NETPLAY_STATE_SYNCING,
    NETPLAY_STATE_PLAYING,
    NETPLAY_STATE_PAUSED,
    NETPLAY_STATE_CLOSING
} netplay_state;

/*
 * Estructura de configuracion de la sesion.
 */
typedef struct {
    netplay_peer_id peer_id;
    const char *host_ip;
    int host_port;
    int input_delay;
    bool has_password;
    uint8_t password_hash[32];
    char username[NETPLAY_USERNAME_MAX + 1];
    /* Transporte RetroNet (solo si se compila con RETROU_RETRONET; si no, se
     * ignora y se usa el TCP directo clasico). */
    bool retronet;
    bool retronet_force_relay;
    bool retronet_listed; /* true = partida abierta (Partida rapida); false = personalizada */
    char retronet_lobby[NETPLAY_RETRONET_LOBBY_MAX + 1];
    char retronet_room[NETPLAY_RETRONET_ROOM_MAX + 1];
    char retronet_password[NETPLAY_RETRONET_PASSWORD_MAX + 1];
    char retronet_game[NETPLAY_RETRONET_GAME_MAX + 1];
    char retronet_system[NETPLAY_RETRONET_SYSTEM_MAX + 1];
    char retronet_hash[NETPLAY_RETRONET_HASH_MAX + 1]; /* SHA-256 del contenido de la ROM */
} netplay_config;

/*
 * Inicializar el modulo de netplay.
 *
 * Devuelve true si se pudo inicializar, false en caso contrario.
 * Se debe llamar antes de cualquier otra funcion.
 */
bool netplay_init(const netplay_config *config);

/*
 * Limpiar el modulo de netplay.
 *
 * Cierra cualquier conexion abierta y libera recursos.
 */
void netplay_cleanup(void);

/*
 * Cerrar solo la conexion con el par actual sin cerrar el listener del host.
 * El host queda listo para aceptar otro invitado.
 */
void netplay_drop_connection(void);

/*
 * Comprobar si hay una sala aceptando conexiones TCP en host_ip:port.
 * Se usa antes de lanzar la ROM como guest para no arrancar el juego si la
 * sala no existe o no responde dentro de timeout_ms.
 */
bool netplay_probe_room(const char *host_ip, int host_port, int timeout_ms);

/*
 * Avanzar el transporte sin bloquear (aceptar, conectar, leer, escribir).
 *
 * Debe llamarse periodicamente mientras haya una sesion activa.
 */
void netplay_update(void);

/*
 * Enviar datos a un par.
 *
 * peer: identificador del par (NETPLAY_PEER_HOST o NETPLAY_PEER_GUEST).
 * data: puntero a los datos a enviar.
 * len: longitud de los datos en bytes.
 *
 * Devuelve true si se envio correctamente, false en caso contrario.
 * Si peer es NETPLAY_PEER_NONE, se envia a todos los pares.
 */
bool netplay_send(netplay_peer_id peer, const uint8_t *data, size_t len);

/*
 * Recibir datos de un par.
 *
 * peer: puntero donde se escribe el identificador del par remitente.
 * buffer: puntero al buffer donde se leen los datos.
 * max_len: longitud maxima del buffer.
 *
 * Devuelve la longitud de los datos recibidos, o 0 si no hay datos.
 * Si peer es NULL, se ignora el identificador del par.
 */
size_t netplay_recv(netplay_peer_id *peer, uint8_t *buffer, size_t max_len);

/*
 * Obtener el estado actual de la sesion.
 */
netplay_state netplay_get_state(void);

/*
 * Establecer el estado de la sesion.
 *
 * state: nuevo estado de la sesion.
 */
void netplay_set_state(netplay_state state);

/*
 * Obtener el identificador del par local.
 */
netplay_peer_id netplay_get_local_peer_id(void);

/*
 * Comprobar si hay datos pendientes de recibir.
 *
 * Devuelve true si hay datos disponibles, false en caso contrario.
 */
bool netplay_has_data(void);

/*
 * Obtener el numero de pares conectados.
 */
int netplay_get_peer_count(void);

/*
 * Obtener el estado de conexion de un par.
 *
 * peer: identificador del par.
 *
 * Devuelve true si el par esta conectado, false en caso contrario.
 */
bool netplay_peer_is_connected(netplay_peer_id peer);

/*
 * Detectar la IP local de la consola/equipo para mostrarla al invitar.
 * No requiere netplay_init. Devuelve false si no hay interfaz disponible.
 */
bool netplay_local_ip(char *out, size_t out_cap);

/*
 * Obtener el retraso de entrada actual en frames.
 */
int netplay_get_input_delay(void);

/*
 * Establecer el retraso de entrada actual en frames.
 *
 * delay: nuevo retraso en frames (0 a 10).
 */
void netplay_set_input_delay(int delay);

/* Logger opcional (bootLog del frontend) para eventos de netplay/RetroNet. */
typedef void (*netplay_log_fn)(const char *message);
void netplay_set_logger(netplay_log_fn logger);

/* Estado RetroNet para la UI (cadena vacia / "none" si no aplica). */
bool netplay_retronet_is_active(void);
const char *netplay_retronet_room_code(void);
const char *netplay_retronet_path(void);
const char *netplay_retronet_error(void);
const char *netplay_retronet_status(void);

/* Estado RetroNet publicado por el stack multi-peer de FBNeo (fbneoMulti) para
 * que Invitar/Diagnostico muestren codigo, ruta, estado y error. */
void netplay_retronet_publish_external(bool active, const char *room, const char *path,
                                       const char *error, const char *status);
void netplay_retronet_set_role(bool host);
void netplay_retronet_set_role_hook(void (*hook)(bool host));
void netplay_retronet_log_line(const char *message);

/* Preflight RetroNet: consulta el lobby (bloqueante) y devuelve los metadatos
 * de la sala. Devuelve false con motivo legible si no existe o falla la red. */
bool netplay_retronet_probe_room(const char *lobby_url, const char *room_code,
                                 netplay_room_info *info,
                                 char *reason, size_t reason_cap);

/* Lista salas abiertas del lobby para el sistema y hash de ROM indicados.
 * Devuelve el numero de salas copiadas (0 si no hay) o -1 si falla la consulta. */
int netplay_retronet_list_rooms(const char *lobby_url, const char *system,
                                const char *content_hash,
                                netplay_room_info *out, int max_rooms,
                                char *reason, size_t reason_cap);

/* Partida rapida asincrona: la consulta HTTP/TLS del lobby se ejecuta en un
 * hilo propio (no en el hilo de UI). start -> pending hasta que termine ->
 * finish (une el hilo y copia salas/error) o cancel. */
bool netplay_retronet_search_start(const char *lobby_url, const char *system,
                                   const char *content_hash);
bool netplay_retronet_search_pending(void);
int netplay_retronet_search_finish(netplay_room_info *out, int max_rooms,
                                   char *reason, size_t reason_cap);
void netplay_retronet_search_cancel(void);

#endif /* RETROU_NETPLAY_HPP */
