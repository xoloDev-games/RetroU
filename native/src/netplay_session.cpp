/*
 * netplay_session.cpp - Fase 1.6 implementacion del bucle de sesion
 *
 * En cada frame: leer entrada local, enviarla, tomar la entrada remota
 * (o predecir repitiendo la última), avanzar el core y guardar el estado.
 * Al llegar entrada real, compararla con la predicha y hacer rollback
 * si difiere.
 *
 * Supresión de audio y vídeo en resimulación: cuando se repiten frames
 * (rollback), la marca "repeating" se activa para descartar el audio,
 * el vídeo y la vibración. Solo el frame presente se muestra.
 */

#include "netplay_session.hpp"
#include <string.h>
#include <stdlib.h>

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
    session->last_input_frame = 0;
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
    session->last_input_frame = 0;
    session->repeating = false;
}

/*
 * Ejecutar un frame de la sesion.
 *
 * Esta funcion implementa el bucle de rollback con supresión de audio/vídeo:
 * 1. Lee la entrada local y la envía al buffer de red.
 * 2. Toma la entrada remota real (o predice repitiendo la última).
 * 3. Avanza el core un frame.
 * 4. Guarda el estado en el buffer.
 * 5. Si la entrada remota real difiere de la predicha, hace rollback
 *    y reemula los frames afectados con repeating = true.
 *
 * Durante la resimulación (repeating = true), el audio, vídeo y vibración
 * se descartan. Solo el frame presente (repeating = false) se muestra.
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

    /* Predecir entrada remota (repetir última) */
    netplay_input predicted_input = session->last_input;
    session->repeating = false;

    /* Tomar entrada remota real (en esta fase, se usa la predicha) */
    netplay_input remote_input = predicted_input;

    /* Verificar si la entrada real coincide con la predicha */
    if (remote_input.buttons != predicted_input.buttons) {
        /* Desync detectado: hacer rollback */
        int rollback_frames = session->frame_count - session->last_input_frame;
        if (rollback_frames > 0 && rollback_frames < NETPLAY_BUFFER_SIZE) {
            /* Restaurar estado anterior */
            size_t state_size = netplay_buffer_get_state_size(&session->buf,
                                                              session->frame_count - rollback_frames);
            uint8_t *state = (uint8_t *)malloc(state_size);
            if (state) {
                netplay_buffer_get_state(&session->buf, session->frame_count - rollback_frames,
                                         state, state_size);

                /* Deserializar estado en el core */
                core_unserialize(state, state_size);
                free(state);

                /* Reemular frames con repeating = true */
                session->repeating = true;
                for (int i = 0; i < rollback_frames; i++) {
                    /* Leer entrada corregida */
                    netplay_input input = netplay_buffer_get_input(&session->buf,
                                                                   session->frame_count - rollback_frames + i);
                    core_run();

                    /* Guardar estado corregido */
                    size_t new_state_size = core_serialize_size();
                    uint8_t *new_state = (uint8_t *)malloc(new_state_size);
                    if (new_state) {
                        core_serialize(new_state, new_state_size);
                        netplay_buffer_update_state(&session->buf,
                                                    session->frame_count - rollback_frames + i,
                                                    new_state, new_state_size);
                        free(new_state);
                    }
                }
                session->repeating = false;
            }
        }
    }

    /* Avanzar el core */
    core_run();

    /* Guardar estado */
    size_t state_size = core_serialize_size();
    uint8_t *state = (uint8_t *)malloc(state_size);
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

    netplay_buffer_push(&session->buf, &input, state, state_size);
    free(state);

    /* Actualizar última entrada */
    session->last_input = local_input;
    session->input_confirmed = true;
    session->last_input_frame = session->frame_count;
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