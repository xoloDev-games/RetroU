/*
 * netplay_format.hpp - Fase 2 formato de mensajes extendido
 *
 * Encabezado con identificador fijo, version de protocolo, tipo y longitud.
 * Todos los enteros en little-endian, escritos y leidos byte a byte.
 * Nunca volcar estructuras en memoria, porque la Wii U es big-endian.
 *
 * Fase 2: se aaden mensajes de handshake, fingerprint, savestate en trozos,
 * barrera de listos, retardo automatico, slots/controles y union en caliente.
 *
 * Compilacion (Wii U, toolchain):
 *   powerpc-eabi-gcc -c -O2 -mrvx -mabi=elf -I src
 *       -I /opt/devkitpro/portlibs/ppc/include
 *       src/netplay_format.cpp -o netplay_format.o
 */

#ifndef RETROU_NETPLAY_FORMAT_HPP
#define RETROU_NETPLAY_FORMAT_HPP

#include <stdint.h>
#include <stddef.h>

/*
 * Magic header del protocolo netplay.
 */
#define NETPLAY_MAGIC "NP"

/*
 * Version actual del protocolo.
 */
#define NETPLAY_PROTOCOL_VERSION 5

/*
 * Longitud maxima del payload.
 */
#define NETPLAY_MAX_PAYLOAD 4096

/*
 * Longitudes de payloads de Fase 2/2.5.
 */
#define NETPLAY_APP_VERSION_MAX 16
#define NETPLAY_FINGERPRINT_HASH_SIZE 16
#define NETPLAY_FINGERPRINT_PAYLOAD_SIZE 84
#define NETPLAY_HASH_PAYLOAD_SIZE 8
#define NETPLAY_INPUT_PAYLOAD_SIZE 8
#define NETPLAY_SYNC_START_PAYLOAD_SIZE 4
#define NETPLAY_SYNC_CHUNK_HEADER_SIZE 6
#define NETPLAY_SYNC_CHUNK_DATA_MAX 1024
#define NETPLAY_SYNC_CHUNK_PAYLOAD_SIZE \
    (NETPLAY_SYNC_CHUNK_HEADER_SIZE + NETPLAY_SYNC_CHUNK_DATA_MAX)
#define NETPLAY_SYNC_END_PAYLOAD_SIZE 4
#define NETPLAY_CONTROLS_PAYLOAD_SIZE 4
#define NETPLAY_DELAY_PAYLOAD_SIZE 2
#define NETPLAY_KICK_PAYLOAD_SIZE 1
#define NETPLAY_JOIN_PAYLOAD_SIZE 4
#define NETPLAY_SLOT_STATE_START_PAYLOAD_SIZE 6
#define NETPLAY_SLOT_STATE_ACK_PAYLOAD_SIZE 2
#define NETPLAY_SLOT_STATE_ACTION_SAVE 0
#define NETPLAY_SLOT_STATE_ACTION_LOAD 1
#define NETPLAY_PROFILE_PREFIX_SIZE NETPLAY_FINGERPRINT_HASH_SIZE
#define NETPLAY_PROFILE_MAX 3072
#define NETPLAY_PROFILE_PAYLOAD_MAX \
    (NETPLAY_PROFILE_PREFIX_SIZE + NETPLAY_PROFILE_MAX)
#define NETPLAY_AUTH_PAYLOAD_SIZE 32
#ifndef NETPLAY_USERNAME_MAX
#define NETPLAY_USERNAME_MAX 24
#endif
#define NETPLAY_USERNAME_PAYLOAD_SIZE 32
#define NETPLAY_REJECT_PAYLOAD_SIZE 128
#define NETPLAY_REJECT_TEXT_MAX 126

/*
 * Codigos de rechazo (NETPLAY_MSG_REJECT).
 */
typedef enum {
    NETPLAY_REJECT_NONE = 0,
    NETPLAY_REJECT_PROTOCOL = 1,
    NETPLAY_REJECT_APP = 2,
    NETPLAY_REJECT_CORE = 3,
    NETPLAY_REJECT_ROM = 4,
    NETPLAY_REJECT_BIOS = 5,
    NETPLAY_REJECT_PROFILE = 6,
    NETPLAY_REJECT_PASSWORD = 7,
    NETPLAY_REJECT_STATE = 8,
    NETPLAY_REJECT_OTHER = 9
} netplay_reject_code;

/*
 * Huella de conexion estructurada (se escribe byte a byte en little-endian).
 * app es una cadena UTF-8/ASCII con terminador nulo dentro de 16 bytes.
 */
typedef struct {
    uint16_t protocol;
    uint16_t flags;
    char app[NETPLAY_APP_VERSION_MAX];
    uint8_t core[NETPLAY_FINGERPRINT_HASH_SIZE];
    uint8_t content[NETPLAY_FINGERPRINT_HASH_SIZE];
    uint8_t bios[NETPLAY_FINGERPRINT_HASH_SIZE];
    uint8_t profile[NETPLAY_FINGERPRINT_HASH_SIZE];
} netplay_fingerprint;

/*
 * Estructura de encabezado del mensaje.
 *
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
 * Longitud total maxima del mensaje (header + payload).
 */
#define NETPLAY_MAX_MESSAGE (NETPLAY_HEADER_SIZE + NETPLAY_MAX_PAYLOAD)

/*
 * Tipos de mensaje.
 */
typedef enum {
    NETPLAY_MSG_NONE = 0,

    /* Fase 1 */
    NETPLAY_MSG_INPUT,
    NETPLAY_MSG_STATE_HASH,
    NETPLAY_MSG_READY,
    NETPLAY_MSG_START,
    NETPLAY_MSG_PAUSE,
    NETPLAY_MSG_RESUME,
    NETPLAY_MSG_KICK,
    NETPLAY_MSG_CLOSE,
    NETPLAY_MSG_PING,
    NETPLAY_MSG_PONG,

    /* Fase 2: handshake y fingerprint */
    NETPLAY_MSG_HANDSHAKE,
    NETPLAY_MSG_FINGERPRINT,

    /* Fase 2: savestate en trozos */
    NETPLAY_MSG_SYNC_START,
    NETPLAY_MSG_SYNC_CHUNK,
    NETPLAY_MSG_SYNC_END,

    /* Fase 2: controles y retardo */
    NETPLAY_MSG_CONTROLS,
    NETPLAY_MSG_DELAY,

    /* Fase 2: union en caliente */
    NETPLAY_MSG_JOIN,

    /* Fase 2.5/4: perfil, autenticacion y rechazo con motivo */
    NETPLAY_MSG_PROFILE,
    NETPLAY_MSG_AUTH,
    NETPLAY_MSG_REJECT,

    /* Fase 4: nombre local del usuario */
    NETPLAY_MSG_USERNAME,

    /* Fase 4: sincronizacion de savestates (slots) host -> guest */
    NETPLAY_MSG_SLOT_STATE_START,
    NETPLAY_MSG_SLOT_STATE_CHUNK,
    NETPLAY_MSG_SLOT_STATE_END,
    NETPLAY_MSG_SLOT_STATE_ACK,

    NETPLAY_MSG_COUNT
} netplay_msg_type;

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

/*
 * Fase 2.5: fingerprint estructurado y helpers.
 */
void netplay_fingerprint_reset(netplay_fingerprint *fingerprint);
size_t netplay_fingerprint_payload_write(uint8_t *out,
    const netplay_fingerprint *fingerprint);
bool netplay_fingerprint_payload_read(const uint8_t *payload, size_t len,
    netplay_fingerprint *fingerprint);

/* Fase 2.5: hash de contrasena de 32 bytes. */
size_t netplay_auth_payload_write(uint8_t *out,
    const uint8_t hash[NETPLAY_AUTH_PAYLOAD_SIZE]);
bool netplay_auth_payload_read(const uint8_t *payload, size_t len,
    uint8_t hash[NETPLAY_AUTH_PAYLOAD_SIZE]);

/* Fase 4: rechazo con codigo y motivo legible. */
size_t netplay_reject_payload_write(uint8_t *out, uint8_t code,
    const char *text);
bool netplay_reject_payload_read(const uint8_t *payload, size_t len,
    uint8_t *code, char text[NETPLAY_REJECT_TEXT_MAX + 1]);

/* Fase 4: nombre local del usuario (ASCII/UTF-8, hasta 24 bytes). */
size_t netplay_username_payload_write(uint8_t *out, const char *name);
bool netplay_username_payload_read(const uint8_t *payload, size_t len,
    char name[NETPLAY_USERNAME_MAX + 1]);

/*
 * Fase 2: inicio de sincronizacion (tamanio del estado en bytes).
 */
size_t netplay_sync_start_payload_write(uint8_t *out, uint32_t state_size);
bool netplay_sync_start_payload_read(const uint8_t *payload, size_t len,
    uint32_t *state_size);

/*
 * Fase 2: trozo de sincronizacion
 * (offset u32, tamanio del trozo u16, datos hasta NETPLAY_SYNC_CHUNK_DATA_MAX).
 */
size_t netplay_sync_chunk_payload_write(uint8_t *out, uint32_t offset,
    uint16_t chunk_size, const uint8_t *data);
bool netplay_sync_chunk_payload_read(const uint8_t *payload, size_t len,
    uint32_t *offset, uint16_t *chunk_size, const uint8_t **data);

/*
 * Fase 2: fin de sincronizacion (tamanio total verificado u32).
 */
size_t netplay_sync_end_payload_write(uint8_t *out, uint32_t total_size);
bool netplay_sync_end_payload_read(const uint8_t *payload, size_t len,
    uint32_t *total_size);

/*
 * Fase 2: anuncio de controles (numero de puertos u8, numero de mandos u8,
 * flags u16).
 */
size_t netplay_controls_payload_write(uint8_t *out, uint8_t ports,
    uint8_t gamepads, uint16_t flags);
bool netplay_controls_payload_read(const uint8_t *payload, size_t len,
    uint8_t *ports, uint8_t *gamepads, uint16_t *flags);

/*
 * Fase 2: retardo automatico (delay u8, flags u8).
 */
size_t netplay_delay_payload_write(uint8_t *out, uint8_t delay, uint8_t forced);
bool netplay_delay_payload_read(const uint8_t *payload, size_t len,
    uint8_t *delay, uint8_t *forced);

/*
 * Fase 2: expulsion (id del par u8).
 */
size_t netplay_kick_payload_write(uint8_t *out, uint8_t peer_id);
bool netplay_kick_payload_read(const uint8_t *payload, size_t len,
    uint8_t *peer_id);

/*
 * Fase 2: union en caliente (tamanio del savestate u32).
 */
size_t netplay_join_payload_write(uint8_t *out, uint32_t state_size);
bool netplay_join_payload_read(const uint8_t *payload, size_t len,
    uint32_t *state_size);

#endif /* RETROU_NETPLAY_FORMAT_HPP */
