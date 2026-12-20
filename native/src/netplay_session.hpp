/*
 * netplay_session.hpp - Fase 1.6 bucle de sesion con supresión de audio/vídeo
 *
 * En cada frame: leer entrada local, enviarla, tomar la entrada remota
 * (o predecir repitiendo la ultima), avanzar el core y guardar el estado.
 * Al llegar entrada real, compararla con la predicha y hacer rollback
 * si difiere.
 *
 * Supresión de audio y vídeo en resimulación: cuando se repiten frames
 * (rollback), la marca "repeating" se activa para descartar el audio,
 * el vídeo y la vibración. Solo el frame presente se muestra.
 */

#ifndef RETROU_NETPLAY_SESSION_HPP
#define RETROU_NETPLAY_SESSION_HPP

#include "netplay.hpp"
#include "netplay_buffer.hpp"

/*
 * Tamano maximo de la entrada por frame.
 */
#define NETPLAY_INPUT_SIZE 4

/*
 * Intervalo de verificacion de desync (en frames).
 */
#define NETPLAY_SYNC_INTERVAL 60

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
 * Estructura de la sesion.
 */
typedef struct {
    netplay_session_state state;
    netplay_buffer buf;
    netplay_input last_input;
    bool input_confirmed;
    int frame_count;
    int last_input_frame;
    int input_delay;
    bool repeating;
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
 * Ejecutar un frame de la sesion.
 *
 * session: puntero a la sesion.
 * core_run: funcion que ejecuta un frame del core.
 * core_reset: funcion que resetea el core.
 * core_serialize_size: funcion que devuelve el tamano del estado.
 * core_serialize: funcion que serializa el estado.
 * core_unserialize: funcion que deserializa el estado.
 * get_input: funcion que obtiene la entrada del jugador.
 * set_input: funcion que establece la entrada del jugador.
 *
 * Devuelve true si el frame se ejecuto correctamente,
 * false si hay un error de sesion.
 */
bool netplay_session_frame(netplay_session *session,
                            void (*core_run)(void),
                            void (*core_reset)(void),
                            size_t (*core_serialize_size)(void),
                            bool (*core_serialize)(void *, size_t),
                            bool (*core_unserialize)(const void *, size_t),
                            netplay_input (*get_input)(void));

/*
 * Obtener el estado de la sesion.
 */
netplay_session_state netplay_session_get_state(const netplay_session *session);

/*
 * Pausar la sesion.
 */
void netplay_session_pause(netplay_session *session);

/*
 * Reanudar la sesion.
 */
void netplay_session_resume(netplay_session *session);

/*
 * Cerrar la sesion.
 */
void netplay_session_close(netplay_session *session);

/*
 * Comprobar si la sesion esta repitiendo frames.
 */
bool netplay_session_is_repeating(const netplay_session *session);

#endif /* RETROU_NETPLAY_SESSION_HPP */
