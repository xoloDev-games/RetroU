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
