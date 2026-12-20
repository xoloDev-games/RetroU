/*
 * netplay_buffer.cpp - Fase 1.4 implementacion del buffer circular
 *
 * Estados guardados y entradas por frame, con marca de confirmado
 * o especulativo. Cada estado se reserva segun su tamano real para no
 * limitar serializaciones mayores de 4 KiB (por ejemplo FCEUMM NES).
 */

#include "netplay_buffer.hpp"
#include <string.h>
#include <stdlib.h>

/*
 * Inicializar el buffer circular.
 */
netplay_buf_status netplay_buffer_init(netplay_buffer *buf)
{
    if (!buf) {
        return NETPLAY_BUF_ERROR;
    }

    memset(buf, 0, sizeof(netplay_buffer));
    buf->head = 0;
    buf->tail = 0;
    buf->count = 0;

    return NETPLAY_BUF_OK;
}

/*
 * Limpiar el buffer circular.
 */
void netplay_buffer_cleanup(netplay_buffer *buf)
{
    if (!buf) {
        return;
    }

    for (uint32_t i = 0; i < NETPLAY_BUFFER_SIZE; i++) {
        free(buf->states[i]);
        buf->states[i] = NULL;
        buf->state_sizes[i] = 0;
        buf->confirmed[i] = false;
    }

    buf->head = 0;
    buf->tail = 0;
    buf->count = 0;
}

/*
 * Agregar una entrada al buffer.
 */
netplay_buf_status netplay_buffer_push(netplay_buffer *buf,
                                        const netplay_input *input,
                                        const uint8_t *state,
                                        size_t state_size)
{
    if (!buf || !input || (state_size > 0 && !state)) {
        return NETPLAY_BUF_ERROR;
    }

    if (buf->count >= NETPLAY_BUFFER_SIZE) {
        return NETPLAY_BUF_FULL;
    }

    uint8_t *copy = NULL;
    if (state_size > 0) {
        copy = (uint8_t *)malloc(state_size);
        if (!copy) {
            return NETPLAY_BUF_ERROR;
        }
        memcpy(copy, state, state_size);
    }

    buf->inputs[buf->head] = *input;
    free(buf->states[buf->head]);
    buf->states[buf->head] = copy;
    buf->state_sizes[buf->head] = state_size;
    buf->confirmed[buf->head] = false;

    buf->head = (buf->head + 1) % NETPLAY_BUFFER_SIZE;
    buf->count++;

    return NETPLAY_BUF_OK;
}

/*
 * Retirar la entrada mas antigua para reciclar su espacio.
 */
netplay_buf_status netplay_buffer_pop(netplay_buffer *buf)
{
    if (!buf) {
        return NETPLAY_BUF_ERROR;
    }
    if (buf->count == 0) {
        return NETPLAY_BUF_EMPTY;
    }

    free(buf->states[buf->tail]);
    buf->states[buf->tail] = NULL;
    buf->state_sizes[buf->tail] = 0;
    buf->confirmed[buf->tail] = false;

    buf->tail = (buf->tail + 1) % NETPLAY_BUFFER_SIZE;
    buf->count--;
    return NETPLAY_BUF_OK;
}

/*
 * Tomar una entrada del buffer.
 */
netplay_input netplay_buffer_get_input(const netplay_buffer *buf, uint32_t index)
{
    netplay_input empty;
    memset(&empty, 0, sizeof(empty));

    if (!buf || index >= buf->count) {
        return empty;
    }

    uint32_t actual_index = (buf->tail + index) % NETPLAY_BUFFER_SIZE;
    return buf->inputs[actual_index];
}

/*
 * Tomar un estado del buffer.
 */
size_t netplay_buffer_get_state(const netplay_buffer *buf, uint32_t index,
                                 uint8_t *state, size_t max_size)
{
    if (!buf || !state || index >= buf->count) {
        return 0;
    }

    uint32_t actual_index = (buf->tail + index) % NETPLAY_BUFFER_SIZE;
    size_t s_size = buf->state_sizes[actual_index];
    if (!buf->states[actual_index] || s_size == 0 || s_size > max_size) {
        return 0;
    }

    memcpy(state, buf->states[actual_index], s_size);
    return s_size;
}

/*
 * Marcar una entrada como confirmada.
 */
void netplay_buffer_mark_confirmed(netplay_buffer *buf, uint32_t index)
{
    if (!buf || index >= buf->count) {
        return;
    }

    uint32_t actual_index = (buf->tail + index) % NETPLAY_BUFFER_SIZE;
    buf->confirmed[actual_index] = true;
}

/*
 * Hacer rollback al buffer.
 */
size_t netplay_buffer_rollback(netplay_buffer *buf, uint32_t index)
{
    if (!buf || index >= buf->count) {
        return 0;
    }

    uint32_t actual_index = (buf->tail + index) % NETPLAY_BUFFER_SIZE;
    return buf->states[actual_index] ? buf->state_sizes[actual_index] : 0;
}

/*
 * Obtener el numero de entradas en el buffer.
 */
uint32_t netplay_buffer_count(const netplay_buffer *buf)
{
    if (!buf) {
        return 0;
    }

    return buf->count;
}

/*
 * Comprobar si el buffer esta lleno.
 */
bool netplay_buffer_is_full(const netplay_buffer *buf)
{
    if (!buf) {
        return true;
    }

    return buf->count >= NETPLAY_BUFFER_SIZE;
}

/*
 * Comprobar si el buffer esta vacio.
 */
bool netplay_buffer_is_empty(const netplay_buffer *buf)
{
    if (!buf) {
        return true;
    }

    return buf->count == 0;
}

/*
 * Obtener el tamano de un estado en el buffer.
 */
size_t netplay_buffer_get_state_size(const netplay_buffer *buf, uint32_t index)
{
    if (!buf || index >= buf->count) {
        return 0;
    }

    uint32_t actual_index = (buf->tail + index) % NETPLAY_BUFFER_SIZE;
    return buf->states[actual_index] ? buf->state_sizes[actual_index] : 0;
}

/*
 * Actualizar un estado en el buffer.
 */
bool netplay_buffer_update_state(netplay_buffer *buf, uint32_t index,
                                  const uint8_t *state, size_t state_size)
{
    if (!buf || (state_size > 0 && !state) || index >= buf->count) {
        return false;
    }

    uint32_t actual_index = (buf->tail + index) % NETPLAY_BUFFER_SIZE;

    uint8_t *copy = NULL;
    if (state_size > 0) {
        copy = (uint8_t *)malloc(state_size);
        if (!copy) {
            return false;
        }
        memcpy(copy, state, state_size);
    }

    free(buf->states[actual_index]);
    buf->states[actual_index] = copy;
    buf->state_sizes[actual_index] = state_size;
    return true;
}
