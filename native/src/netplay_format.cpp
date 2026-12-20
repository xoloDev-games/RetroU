/*
 * netplay_format.cpp - Fase 1.2 implementacion del formato de mensajes
 *
 * Encabezado con identificador fijo, version de protocolo, tipo y longitud.
 * Todos los enteros en little-endian, escritos y leidos byte a byte.
 * Nunca se volcan estructuras en memoria, porque la Wii U es big-endian.
 *
 * Compilacion (Wii U, toolchain):
 *   powerpc-eabi-gcc -c -O2 -mrvx -mabi=elf -I src
 *       -I /opt/devkitpro/portlibs/ppc/include
 *       src/netplay_format.cpp -o netplay_format.o
 */

#include "netplay_format.hpp"
#include <string.h>

/*
 * Verificar si un mensaje tiene un encabezado valido.
 */
bool netplay_header_is_valid(const netplay_header *header)
{
    if (!header) {
        return false;
    }

    if (header->magic[0] != 'N' || header->magic[1] != 'P') {
        return false;
    }

    if (header->version != NETPLAY_PROTOCOL_VERSION) {
        return false;
    }

    if (!netplay_type_is_valid((netplay_msg_type)header->type)) {
        return false;
    }

    if (header->length > NETPLAY_MAX_PAYLOAD) {
        return false;
    }

    return true;
}

/*
 * Verificar si un tipo de mensaje es valido.
 */
bool netplay_type_is_valid(netplay_msg_type type)
{
    if (type <= NETPLAY_MSG_NONE || type >= NETPLAY_MSG_COUNT) {
        return false;
    }

    return true;
}

/*
 * Leer un encabezado desde un buffer de datos.
 */
bool netplay_header_read(const uint8_t *data, size_t len, netplay_header *header)
{
    if (!data || !header) {
        return false;
    }

    if (len < NETPLAY_HEADER_SIZE) {
        return false;
    }

    /* Leer byte a byte para evitar problemas de alineacion */
    header->magic[0] = data[0];
    header->magic[1] = data[1];
    header->version = data[2];
    header->type = data[3];
    header->length = data[4] | (data[5] << 8); /* little-endian */

    return true;
}

/*
 * Escribir un encabezado a un buffer de datos.
 */
size_t netplay_header_write(uint8_t *data, const netplay_header *header)
{
    if (!data || !header) {
        return 0;
    }

    /* Escribir byte a byte para evitar problemas de alineacion */
    data[0] = header->magic[0];
    data[1] = header->magic[1];
    data[2] = header->version;
    data[3] = header->type;
    data[4] = header->length & 0xFF; /* little-endian */
    data[5] = (header->length >> 8) & 0xFF;

    return NETPLAY_HEADER_SIZE;
}

/*
 * Leer un payload desde un buffer de datos.
 */
size_t netplay_payload_read(const uint8_t *data, size_t len, uint8_t *payload, size_t max_payload)
{
    if (!data || !payload) {
        return 0;
    }

    if (len < NETPLAY_HEADER_SIZE) {
        return 0;
    }

    netplay_header header;
    if (!netplay_header_read(data, len, &header)) {
        return 0;
    }

    size_t payload_len = header.length;
    if (payload_len > max_payload) {
        return 0;
    }

    size_t total_len = NETPLAY_HEADER_SIZE + payload_len;
    if (len < total_len) {
        return 0;
    }

    memcpy(payload, data + NETPLAY_HEADER_SIZE, payload_len);

    return payload_len;
}

/*
 * Escribir un payload a un buffer de datos.
 */
size_t netplay_payload_write(uint8_t *data, const netplay_header *header, const uint8_t *payload, size_t payload_len)
{
    if (!data || !header || !payload) {
        return 0;
    }

    if (payload_len > NETPLAY_MAX_PAYLOAD) {
        return 0;
    }

    /* Escribir encabezado */
    size_t header_len = netplay_header_write(data, header);
    if (header_len == 0) {
        return 0;
    }

    /* Escribir payload */
    memcpy(data + header_len, payload, payload_len);

    return header_len + payload_len;
}

size_t netplay_message_write(uint8_t *out, size_t out_cap, netplay_msg_type type,
                             const uint8_t *payload, size_t payload_len)
{
    if (!out || !netplay_type_is_valid(type) || payload_len > NETPLAY_MAX_PAYLOAD ||
        out_cap < NETPLAY_HEADER_SIZE + payload_len) {
        return 0;
    }
    if (payload_len > 0 && !payload) {
        return 0;
    }

    netplay_header header;
    header.magic[0] = 'N';
    header.magic[1] = 'P';
    header.version = NETPLAY_PROTOCOL_VERSION;
    header.type = static_cast<uint8_t>(type);
    header.length = static_cast<uint16_t>(payload_len);

    if (netplay_header_write(out, &header) != NETPLAY_HEADER_SIZE) {
        return 0;
    }
    if (payload_len > 0) {
        memcpy(out + NETPLAY_HEADER_SIZE, payload, payload_len);
    }
    return NETPLAY_HEADER_SIZE + payload_len;
}

bool netplay_message_read(const uint8_t *data, size_t len, netplay_header *header,
                          const uint8_t **payload, size_t *payload_len)
{
    if (!data || !header) {
        return false;
    }
    if (!netplay_header_read(data, len, header)) {
        return false;
    }
    if (!netplay_header_is_valid(header)) {
        return false;
    }
    const size_t total = NETPLAY_HEADER_SIZE + static_cast<size_t>(header->length);
    if (len < total) {
        return false;
    }
    if (payload) {
        *payload = header->length ? data + NETPLAY_HEADER_SIZE : NULL;
    }
    if (payload_len) {
        *payload_len = header->length;
    }
    return true;
}

size_t netplay_input_payload_write(uint8_t *out, uint32_t frame, uint8_t port,
                                   uint8_t device, uint16_t buttons)
{
    if (!out) {
        return 0;
    }
    out[0] = static_cast<uint8_t>(frame & 0xFFu);
    out[1] = static_cast<uint8_t>((frame >> 8) & 0xFFu);
    out[2] = static_cast<uint8_t>((frame >> 16) & 0xFFu);
    out[3] = static_cast<uint8_t>((frame >> 24) & 0xFFu);
    out[4] = port;
    out[5] = device;
    out[6] = static_cast<uint8_t>(buttons & 0xFFu);
    out[7] = static_cast<uint8_t>((buttons >> 8) & 0xFFu);
    return NETPLAY_INPUT_PAYLOAD_SIZE;
}

bool netplay_input_payload_read(const uint8_t *payload, size_t len, uint32_t *frame,
                                uint8_t *port, uint8_t *device, uint16_t *buttons)
{
    if (!payload || len < NETPLAY_INPUT_PAYLOAD_SIZE || !frame || !port || !device || !buttons) {
        return false;
    }
    *frame = static_cast<uint32_t>(payload[0]) |
             (static_cast<uint32_t>(payload[1]) << 8) |
             (static_cast<uint32_t>(payload[2]) << 16) |
             (static_cast<uint32_t>(payload[3]) << 24);
    *port = payload[4];
    *device = payload[5];
    *buttons = static_cast<uint16_t>(payload[6]) |
               static_cast<uint16_t>(static_cast<uint16_t>(payload[7]) << 8);
    return true;
}

size_t netplay_hash_payload_write(uint8_t *out, uint32_t frame, uint32_t hash)
{
    if (!out) {
        return 0;
    }
    out[0] = static_cast<uint8_t>(frame & 0xFFu);
    out[1] = static_cast<uint8_t>((frame >> 8) & 0xFFu);
    out[2] = static_cast<uint8_t>((frame >> 16) & 0xFFu);
    out[3] = static_cast<uint8_t>((frame >> 24) & 0xFFu);
    out[4] = static_cast<uint8_t>(hash & 0xFFu);
    out[5] = static_cast<uint8_t>((hash >> 8) & 0xFFu);
    out[6] = static_cast<uint8_t>((hash >> 16) & 0xFFu);
    out[7] = static_cast<uint8_t>((hash >> 24) & 0xFFu);
    return NETPLAY_HASH_PAYLOAD_SIZE;
}

bool netplay_hash_payload_read(const uint8_t *payload, size_t len,
                               uint32_t *frame, uint32_t *hash)
{
    if (!payload || len < NETPLAY_HASH_PAYLOAD_SIZE || !frame || !hash) {
        return false;
    }
    *frame = static_cast<uint32_t>(payload[0]) |
             (static_cast<uint32_t>(payload[1]) << 8) |
             (static_cast<uint32_t>(payload[2]) << 16) |
             (static_cast<uint32_t>(payload[3]) << 24);
    *hash = static_cast<uint32_t>(payload[4]) |
            (static_cast<uint32_t>(payload[5]) << 8) |
            (static_cast<uint32_t>(payload[6]) << 16) |
            (static_cast<uint32_t>(payload[7]) << 24);
    return true;
}
