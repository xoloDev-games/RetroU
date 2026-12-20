/*
 * netplay_format.hpp - Fase 1.2 formato de mensajes
 *
 * Encabezado con identificador fijo, version de protocolo, tipo y longitud.
 * Todos los enteros en little-endian, escritos y leidos byte a byte.
 * Nunca volcar estructuras en memoria, porque la Wii U es big-endian.
 *
 * Compilacion (Wii U, toolchain):
 *   powerpc-eabi-gcc -c -O2 -mrvx -mabi=elf -I src
 *       -I /opt/devkitpro/portlibs/ppc/include
 *       src/netplay_format.cpp -o netplay_format.o
 */

#ifndef RETROU_NETPLAY_FORMAT_HPP
#define RETROU_NETPLAY_FORMAT_HPP

#include "netplay.hpp"

/*
 * Magic header del protocolo netplay.
 */
#define NETPLAY_MAGIC "NP"

/*
 * Version actual del protocolo.
 */
#define NETPLAY_PROTOCOL_VERSION 1

/*
 * Longitud maxima del payload.
 */
#define NETPLAY_MAX_PAYLOAD 4096

/*
 * Longitud total maxima del mensaje (header + payload).
 */
#define NETPLAY_MAX_MESSAGE (sizeof(netplay_header) + NETPLAY_MAX_PAYLOAD)

/*
 * Tipos de mensaje.
 */
typedef enum {
    NETPLAY_MSG_NONE = 0,
    NETPLAY_MSG_INPUT,
    NETPLAY_MSG_STATE_HASH,
    NETPLAY_MSG_SYNC_START,
    NETPLAY_MSG_SYNC_CHUNK,
    NETPLAY_MSG_SYNC_END,
    NETPLAY_MSG_READY,
    NETPLAY_MSG_START,
    NETPLAY_MSG_PAUSE,
    NETPLAY_MSG_RESUME,
    NETPLAY_MSG_KICK,
    NETPLAY_MSG_CLOSE,
    NETPLAY_MSG_PING,
    NETPLAY_MSG_PONG,
    NETPLAY_MSG_COUNT
} netplay_msg_type;

/*
 * Encabezado del mensaje.
 *
 * Estructura con padding para alineacion.
 * Se escribe y lee byte a byte, nunca se volca en memoria.
 */
#pragma pack(push, 1)
typedef struct {
    char magic[2];
    uint8_t version;
    uint8_t type;
    uint16_t length;
} netplay_header;
#pragma pack(pop)

/*
 * Longitud del encabezado.
 */
#define NETPLAY_HEADER_SIZE sizeof(netplay_header)

/*
 * Verificar si un mensaje tiene un encabezado valido.
 *
 * header: puntero al encabezado a verificar.
 *
 * Devuelve true si el encabezado es valido, false en caso contrario.
 */
bool netplay_header_is_valid(const netplay_header *header);

/*
 * Obtener el tipo de mensaje desde un encabezado.
 *
 * header: puntero al encabezado.
 *
 * Devuelve el tipo de mensaje, o NETPLAY_MSG_NONE si el encabezado es invalido.
 */
netplay_msg_type netplay_header_get_type(const netplay_header *header);

/*
 * Verificar si un tipo de mensaje es valido.
 *
 * type: tipo de mensaje a verificar.
 *
 * Devuelve true si el tipo es valido, false en caso contrario.
 */
bool netplay_type_is_valid(netplay_msg_type type);

/*
 * Leer un encabezado desde un buffer de datos.
 *
 * data: puntero al buffer de datos.
 * len: longitud del buffer en bytes.
 * header: puntero donde se escribe el encabezado leido.
 *
 * Devuelve true si se pudo leer el encabezado, false en caso contrario.
 * Si len es menor que NETPLAY_HEADER_SIZE, se devuelve false.
 */
bool netplay_header_read(const uint8_t *data, size_t len, netplay_header *header);

/*
 * Escribir un encabezado a un buffer de datos.
 *
 * data: puntero al buffer de datos.
 * header: puntero al encabezado a escribir.
 *
 * Devuelve la longitud del encabezado escrito, o 0 si data es NULL.
 */
size_t netplay_header_write(uint8_t *data, const netplay_header *header);

/*
 * Leer un payload desde un buffer de datos.
 *
 * data: puntero al buffer de datos.
 * len: longitud del buffer en bytes.
 * payload: puntero donde se escribe el payload.
 * max_payload: longitud maxima del payload.
 *
 * Devuelve la longitud del payload leido, o 0 si hay un error.
 * Si len es menor que NETPLAY_HEADER_SIZE, se devuelve 0.
 * Si len - NETPLAY_HEADER_SIZE es mayor que max_payload, se devuelve 0.
 */
size_t netplay_payload_read(const uint8_t *data, size_t len, uint8_t *payload, size_t max_payload);

/*
 * Escribir un payload a un buffer de datos.
 *
 * data: puntero al buffer de datos.
 * header: puntero al encabezado a escribir.
 * payload: puntero al payload a escribir.
 * payload_len: longitud del payload en bytes.
 *
 * Devuelve la longitud total del mensaje (header + payload), o 0 si hay un error.
 */
size_t netplay_payload_write(uint8_t *data, const netplay_header *header, const uint8_t *payload, size_t payload_len);

/* Longitud del payload de entrada: frame (u32), puerto, dispositivo y botones (u16). */
#define NETPLAY_INPUT_PAYLOAD_SIZE 8

/* Longitud del payload de hash de estado: frame (u32) y hash (u32). */
#define NETPLAY_HASH_PAYLOAD_SIZE 8

/*
 * Escribir un mensaje completo (encabezado + payload) byte a byte.
 * Devuelve la longitud total o 0 si hay error.
 */
size_t netplay_message_write(uint8_t *out, size_t out_cap, netplay_msg_type type,
                             const uint8_t *payload, size_t payload_len);

/*
 * Validar y separar un mensaje completo. No copia el payload.
 * Devuelve true solo si el encabezado, version, tipo y longitud son validos.
 */
bool netplay_message_read(const uint8_t *data, size_t len, netplay_header *header,
                          const uint8_t **payload, size_t *payload_len);

/*
 * Codificar/decodificar una entrada de jugador asociada a un frame.
 * Todos los enteros se escriben en little-endian byte a byte.
 */
size_t netplay_input_payload_write(uint8_t *out, uint32_t frame, uint8_t port,
                                   uint8_t device, uint16_t buttons);
bool netplay_input_payload_read(const uint8_t *payload, size_t len, uint32_t *frame,
                                uint8_t *port, uint8_t *device, uint16_t *buttons);

/*
 * Codificar/decodificar un hash de estado asociado a un frame.
 */
size_t netplay_hash_payload_write(uint8_t *out, uint32_t frame, uint32_t hash);
bool netplay_hash_payload_read(const uint8_t *payload, size_t len,
                               uint32_t *frame, uint32_t *hash);

#endif /* NETPLAY_FORMAT_HPP */
