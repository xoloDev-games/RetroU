/*
 * netplay_buffer.hpp - Fase 1.4 buffer circular de estados
 *
 * Estados guardados y entradas por frame, con marca de confirmado
 * o especulativo. Tamano segun R_max.
 */

#ifndef RETROU_NETPLAY_BUFFER_HPP
#define RETROU_NETPLAY_BUFFER_HPP

#include "netplay.hpp"
#include "netplay_format.hpp"

/*
 * Tamano del buffer circular.
 * Debe ser al menos 2 * R_max para permitir resimulacion.
 */
#define NETPLAY_BUFFER_SIZE 32

/*
 * Tipo de entrada por frame.
 */
typedef struct {
    uint8_t port;
    uint8_t device;
    uint16_t buttons;
} netplay_input;

/*
 * Estado del buffer.
 */
typedef enum {
    NETPLAY_BUF_OK,
    NETPLAY_BUF_FULL,
    NETPLAY_BUF_EMPTY,
    NETPLAY_BUF_ERROR
} netplay_buf_status;

/*
 * Estructura del buffer circular.
 */
typedef struct {
    netplay_input inputs[NETPLAY_BUFFER_SIZE];
    uint8_t *states[NETPLAY_BUFFER_SIZE];
    size_t state_sizes[NETPLAY_BUFFER_SIZE];
    bool confirmed[NETPLAY_BUFFER_SIZE];
    uint32_t head;
    uint32_t tail;
    uint32_t count;
} netplay_buffer;

/*
 * Inicializar el buffer circular.
 */
netplay_buf_status netplay_buffer_init(netplay_buffer *buf);

/*
 * Limpiar el buffer circular.
 */
void netplay_buffer_cleanup(netplay_buffer *buf);

/*
 * Agregar una entrada al buffer.
 *
 * buf: puntero al buffer.
 * input: entrada a agregar.
 * state: estado del core despues de este frame.
 * state_size: tamano del estado en bytes.
 *
 * Devuelve NETPLAY_BUF_OK si se agrego correctamente,
 * NETPLAY_BUF_FULL si el buffer esta lleno,
 * o NETPLAY_BUF_ERROR si hay un error.
 */
netplay_buf_status netplay_buffer_push(netplay_buffer *buf,
                                        const netplay_input *input,
                                        const uint8_t *state,
                                        size_t state_size);

/*
 * Retirar la entrada mas antigua para reciclar el buffer.
 *
 * Devuelve NETPLAY_BUF_OK, NETPLAY_BUF_EMPTY o NETPLAY_BUF_ERROR.
 */
netplay_buf_status netplay_buffer_pop(netplay_buffer *buf);

/*
 * Tomar una entrada del buffer.
 *
 * buf: puntero al buffer.
 * index: indice de la entrada a tomar.
 * input: puntero donde se escribe la entrada.
 *
 * Devuelve la entrada en el indice especificado,
 * o una entrada vacia si el indice es invalido.
 */
netplay_input netplay_buffer_get_input(const netplay_buffer *buf, uint32_t index);

/*
 * Tomar un estado del buffer.
 *
 * buf: puntero al buffer.
 * index: indice del estado a tomar.
 * state: puntero al buffer donde se copia el estado.
 * max_size: tamano maximo del buffer.
 *
 * Devuelve el tamano del estado copiado, o 0 si el indice es invalido.
 */
size_t netplay_buffer_get_state(const netplay_buffer *buf, uint32_t index,
                                 uint8_t *state, size_t max_size);

/*
 * Marcar una entrada como confirmada.
 *
 * buf: puntero al buffer.
 * index: indice de la entrada a marcar.
 */
void netplay_buffer_mark_confirmed(netplay_buffer *buf, uint32_t index);

/*
 * Hacer rollback al buffer.
 *
 * buf: puntero al buffer.
 * index: indice al que hacer rollback.
 *
 * Devuelve el tamano del estado en el indice especificado,
 * o 0 si el indice es invalido.
 */
size_t netplay_buffer_rollback(netplay_buffer *buf, uint32_t index);

/*
 * Obtener el numero de entradas en el buffer.
 */
uint32_t netplay_buffer_count(const netplay_buffer *buf);

/*
 * Comprobar si el buffer esta lleno.
 */
bool netplay_buffer_is_full(const netplay_buffer *buf);

/*
 * Comprobar si el buffer esta vacio.
 */
bool netplay_buffer_is_empty(const netplay_buffer *buf);

/*
 * Obtener el tamano de un estado en el buffer.
 *
 * buf: puntero al buffer.
 * index: indice del estado.
 *
 * Devuelve el tamano del estado, o 0 si el indice es invalido.
 */
size_t netplay_buffer_get_state_size(const netplay_buffer *buf, uint32_t index);

/*
 * Actualizar un estado en el buffer.
 *
 * buf: puntero al buffer.
 * index: indice del estado a actualizar.
 * state: puntero al nuevo estado.
 * state_size: tamano del nuevo estado en bytes.
 *
 * Devuelve true si se actualizo correctamente, false en caso contrario.
 */
bool netplay_buffer_update_state(netplay_buffer *buf, uint32_t index,
                                  const uint8_t *state, size_t state_size);

#endif /* RETROU_NETPLAY_BUFFER_HPP */
