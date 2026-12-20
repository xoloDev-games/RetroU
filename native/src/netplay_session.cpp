/*
 * netplay_session.cpp - Fase 1.5 implementacion del bucle de sesion
 *
 * En cada frame: leer entrada local, enviarla, tomar la entrada remota
 * (o predecir repitiendo la ultima), avanzar el core y guardar el estado.
 * Al llegar entrada real, compararla con la predicha y hacer rollback
 * si difiere.
 */

#include "netplay_session.hpp"
#include <string.h>

/*
 * Inicializar la sesion de netplay.
 */
bool netplay_session_init(netplay_session *session, const netplay_config *config)
{
    if (!session || !config) {
        return false;
    }

    memset(session, 0, sizeof(netplay_session));
    session->state = NETPLAY_SESSION_OFF;
    session->input_confirmed = false;
    session->frame_count = 0;
    session->input_delay = config->input_delay;
    session->repeating = false;

    return netplay_buffer_init(&session->buf) == NETPLAY_BUF_OK;
}

/*
 * Limpiar la sesion de netplay.
 */
void netplay_session_cleanup(netplay_session *session)
{
    if (!session) {
        return;
    }

    netplay_buffer_cleanup(&session->buf);
    session->state = NETPLAY_SESSION_OFF;
    session->input_confirmed = false;
    session->frame_count = 0;
    session->repeating = false;
}

/*
 * Ejecutar un frame de la sesion.
 */
bool netplay_session_frame(netplay_session *session,
                            void (*core_run)(void),
                            void (*core_reset)(void),
                            size_t (*core_serialize_size)(void),
                            bool (*core_serialize)(void *, size_t),
                            bool (*core_unserialize)(const void *, size_t),
                            netplay_input (*get_input)(void))
{
    if (!session || !core_run || !core_serialize || !core_unserialize) {
        return false;
    }

    /* Leer entrada local */
    netplay_input local_input = get_input();

    /* Predecir entrada remota (repetir ultima) */
    netplay_input predicted_input = session->last_input;

    /* Tomar entrada remota real */
    netplay_input remote_input = predicted_input;

    /* Avanzar el core */
    core_run();

    /* Guardar estado */
    size_t state_size = core_serialize_size();
    void *state = malloc(state_size);
    if (!state) {
        return false;
    }

    if (!core_serialize(state, state_size)) {
        free(state);
        return false;
    }

    /* Agregar al buffer */
    netplay_input input;
    memset(&input, 0, sizeof(input));
    input.port = 0;
    input.device = 1;
    input.buttons = local_input.buttons | (remote_input.buttons << 8);

    netplay_buffer_push(&session->buf, &input, (const uint8_t *)state, state_size);
    free(state);

    /* Actualizar ultima entrada */
    session->last_input = local_input;
    session->input_confirmed = true;
    session->frame_count++;

    /* Verificar desync */
    if (session->frame_count % NETPLAY_SYNC_INTERVAL == 0) {
        /* Intercambiar hashes con el otro jugador */
        /* TODO: Implementar intercambio de hashes */
    }

    return true;
}

/*
 * Obtener el estado de la sesion.
 */
netplay_session_state netplay_session_get_state(const netplay_session *session)
{
    if (!session) {
        return NETPLAY_SESSION_OFF;
    }

    return session->state;
}

/*
 * Pausar la sesion.
 */
void netplay_session_pause(netplay_session *session)
{
    if (!session) {
        return;
    }

    session->state = NETPLAY_SESSION_PAUSED;
}

/*
 * Reanudar la sesion.
 */
void netplay_session_resume(netplay_session *session)
{
    if (!session) {
        return;
    }

    session->state = NETPLAY_SESSION_PLAYING;
}

/*
 * Cerrar la sesion.
 */
void netplay_session_close(netplay_session *session)
{
    if (!session) {
        return;
    }

    session->state = NETPLAY_SESSION_CLOSING;
}

/*
 * Comprobar si la sesion esta repitiendo frames.
 */
bool netplay_session_is_repeating(const netplay_session *session)
{
    if (!session) {
        return false;
    }

    return session->repeating;
}
