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

#endif /* RETROU_NETPLAY_HPP */
