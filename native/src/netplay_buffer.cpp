/*
 * netplay_buffer.cpp - Fase 1.4 implementacion del buffer circular
 *
 * Estados guardados y entradas por frame, con marca de confirmado
 * o especulativo. Tamano segun R_max.
 */

#include "netplay_buffer.hpp"
#include <string.h>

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

    memset(buf, 0, sizeof(netplay_buffer));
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
    if (!buf || !input || !state) {
        return NETPLAY_BUF_ERROR;
    }

    if (buf->count >= NETPLAY_BUFFER_SIZE) {
        return NETPLAY_BUF_FULL;
    }

    /* Agregar entrada */
    buf->inputs[buf->head] = *input;

    /* Copiar estado */
    if (state_size > 0) {
        memcpy(buf->state_sizes[buf->head], state, state_size);
    }

    buf->head = (buf->head + 1) % NETPLAY_BUFFER_SIZE;
    buf->count++;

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
    size_t state_size = buf->state_sizes[actual_index];

    if (state_size > max_size) {
        return 0;
    }

    memcpy(state, buf->states[actual_index], state_size);

    return state_size;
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
    return buf->state_sizes[actual_index];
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
