/*
 * netplay_format.cpp - Fase 2 implementacion del formato de mensajes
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
 * Obtener el tipo de mensaje desde un encabezado.
 */
netplay_msg_type netplay_header_get_type(const netplay_header *header)
{
    if (!netplay_header_is_valid(header)) {
        return NETPLAY_MSG_NONE;
    }
    return static_cast<netplay_msg_type>(header->type);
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
    if (!data || !header || len < NETPLAY_HEADER_SIZE) {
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
    data[4] = header->length & 0xFFu; /* little-endian */
    data[5] = (header->length >> 8) & 0xFFu;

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

/* ---- input payload ---- */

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

size_t netplay_input_payload_size(void)
{
    return NETPLAY_INPUT_PAYLOAD_SIZE;
}

/* ---- hash payload ---- */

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

/* ---- fingerprint payload ---- */

void netplay_fingerprint_reset(netplay_fingerprint *fingerprint)
{
    if (fingerprint) {
        memset(fingerprint, 0, sizeof(*fingerprint));
    }
}

size_t netplay_fingerprint_payload_write(uint8_t *out,
    const netplay_fingerprint *fingerprint)
{
    if (!out || !fingerprint) {
        return 0;
    }
    out[0] = static_cast<uint8_t>(fingerprint->protocol & 0xFFu);
    out[1] = static_cast<uint8_t>((fingerprint->protocol >> 8) & 0xFFu);
    out[2] = static_cast<uint8_t>(fingerprint->flags & 0xFFu);
    out[3] = static_cast<uint8_t>((fingerprint->flags >> 8) & 0xFFu);
    memcpy(out + 4, fingerprint->app, NETPLAY_APP_VERSION_MAX);
    memcpy(out + 20, fingerprint->core, NETPLAY_FINGERPRINT_HASH_SIZE);
    memcpy(out + 36, fingerprint->content, NETPLAY_FINGERPRINT_HASH_SIZE);
    memcpy(out + 52, fingerprint->bios, NETPLAY_FINGERPRINT_HASH_SIZE);
    memcpy(out + 68, fingerprint->profile, NETPLAY_FINGERPRINT_HASH_SIZE);
    return NETPLAY_FINGERPRINT_PAYLOAD_SIZE;
}

bool netplay_fingerprint_payload_read(const uint8_t *payload, size_t len,
    netplay_fingerprint *fingerprint)
{
    if (!payload || !fingerprint || len != NETPLAY_FINGERPRINT_PAYLOAD_SIZE) {
        return false;
    }
    memset(fingerprint, 0, sizeof(*fingerprint));
    fingerprint->protocol = static_cast<uint16_t>(payload[0]) |
                            static_cast<uint16_t>(
                                static_cast<uint16_t>(payload[1]) << 8);
    fingerprint->flags = static_cast<uint16_t>(payload[2]) |
                         static_cast<uint16_t>(
                             static_cast<uint16_t>(payload[3]) << 8);
    memcpy(fingerprint->app, payload + 4, NETPLAY_APP_VERSION_MAX);
    fingerprint->app[NETPLAY_APP_VERSION_MAX - 1] = '\0';
    memcpy(fingerprint->core, payload + 20, NETPLAY_FINGERPRINT_HASH_SIZE);
    memcpy(fingerprint->content, payload + 36, NETPLAY_FINGERPRINT_HASH_SIZE);
    memcpy(fingerprint->bios, payload + 52, NETPLAY_FINGERPRINT_HASH_SIZE);
    memcpy(fingerprint->profile, payload + 68, NETPLAY_FINGERPRINT_HASH_SIZE);
    return true;
}

/* ---- auth payload ---- */

size_t netplay_auth_payload_write(uint8_t *out,
    const uint8_t hash[NETPLAY_AUTH_PAYLOAD_SIZE])
{
    if (!out || !hash) {
        return 0;
    }
    memcpy(out, hash, NETPLAY_AUTH_PAYLOAD_SIZE);
    return NETPLAY_AUTH_PAYLOAD_SIZE;
}

bool netplay_auth_payload_read(const uint8_t *payload, size_t len,
    uint8_t hash[NETPLAY_AUTH_PAYLOAD_SIZE])
{
    if (!payload || !hash || len != NETPLAY_AUTH_PAYLOAD_SIZE) {
        return false;
    }
    memcpy(hash, payload, NETPLAY_AUTH_PAYLOAD_SIZE);
    return true;
}

/* ---- reject payload ---- */

size_t netplay_reject_payload_write(uint8_t *out, uint8_t code,
    const char *text)
{
    if (!out) {
        return 0;
    }
    memset(out, 0, NETPLAY_REJECT_PAYLOAD_SIZE);
    out[0] = code;
    out[1] = 0;
    if (text) {
        size_t length = strlen(text);
        if (length > NETPLAY_REJECT_TEXT_MAX) {
            length = NETPLAY_REJECT_TEXT_MAX;
        }
        memcpy(out + 2, text, length);
    }
    return NETPLAY_REJECT_PAYLOAD_SIZE;
}

bool netplay_reject_payload_read(const uint8_t *payload, size_t len,
    uint8_t *code, char text[NETPLAY_REJECT_TEXT_MAX + 1])
{
    if (!payload || !code || !text || len != NETPLAY_REJECT_PAYLOAD_SIZE) {
        return false;
    }
    *code = payload[0];
    memcpy(text, payload + 2, NETPLAY_REJECT_TEXT_MAX);
    text[NETPLAY_REJECT_TEXT_MAX] = '\0';
    return true;
}

/* ---- username payload ---- */

size_t netplay_username_payload_write(uint8_t *out, const char *name)
{
    if (!out) {
        return 0;
    }
    memset(out, 0, NETPLAY_USERNAME_PAYLOAD_SIZE);
    if (name) {
        size_t length = strlen(name);
        if (length > NETPLAY_USERNAME_MAX) {
            length = NETPLAY_USERNAME_MAX;
        }
        memcpy(out, name, length);
    }
    return NETPLAY_USERNAME_PAYLOAD_SIZE;
}

bool netplay_username_payload_read(const uint8_t *payload, size_t len,
    char name[NETPLAY_USERNAME_MAX + 1])
{
    if (!payload || !name || len != NETPLAY_USERNAME_PAYLOAD_SIZE) {
        return false;
    }
    size_t length = 0;
    while (length < NETPLAY_USERNAME_MAX && payload[length] != '\0') {
        length++;
    }
    memcpy(name, payload, length);
    name[length] = '\0';
    return true;
}

/* ---- sync chunk payload ---- */

size_t netplay_sync_chunk_payload_write(uint8_t *out, uint32_t offset,
    uint16_t chunk_size, const uint8_t *data)
{
    if (!out || chunk_size == 0 || chunk_size > NETPLAY_SYNC_CHUNK_DATA_MAX ||
        !data) {
        return 0;
    }
    out[0] = static_cast<uint8_t>(offset & 0xFFu);
    out[1] = static_cast<uint8_t>((offset >> 8) & 0xFFu);
    out[2] = static_cast<uint8_t>((offset >> 16) & 0xFFu);
    out[3] = static_cast<uint8_t>((offset >> 24) & 0xFFu);
    out[4] = static_cast<uint8_t>(chunk_size & 0xFFu);
    out[5] = static_cast<uint8_t>((chunk_size >> 8) & 0xFFu);
    if (chunk_size > 0) {
        memcpy(out + NETPLAY_SYNC_CHUNK_HEADER_SIZE, data, chunk_size);
    }
    return static_cast<size_t>(NETPLAY_SYNC_CHUNK_HEADER_SIZE + chunk_size);
}

bool netplay_sync_chunk_payload_read(const uint8_t *payload, size_t len,
    uint32_t *offset, uint16_t *chunk_size, const uint8_t **data)
{
    if (!payload || !offset || !chunk_size ||
        len < NETPLAY_SYNC_CHUNK_HEADER_SIZE) {
        return false;
    }
    *offset = static_cast<uint32_t>(payload[0]) |
              (static_cast<uint32_t>(payload[1]) << 8) |
              (static_cast<uint32_t>(payload[2]) << 16) |
              (static_cast<uint32_t>(payload[3]) << 24);
    const uint16_t size = static_cast<uint16_t>(payload[4]) |
                          static_cast<uint16_t>(
                              static_cast<uint16_t>(payload[5]) << 8);
    if (size == 0 || size > NETPLAY_SYNC_CHUNK_DATA_MAX ||
        len != NETPLAY_SYNC_CHUNK_HEADER_SIZE + static_cast<size_t>(size)) {
        return false;
    }
    *chunk_size = size;
    if (data) {
        *data = payload + NETPLAY_SYNC_CHUNK_HEADER_SIZE;
    }
    return true;
}

/* ---- sync end payload ---- */

size_t netplay_sync_end_payload_write(uint8_t *out, uint32_t total_size)
{
    if (!out) {
        return 0;
    }
    out[0] = static_cast<uint8_t>(total_size & 0xFFu);
    out[1] = static_cast<uint8_t>((total_size >> 8) & 0xFFu);
    out[2] = static_cast<uint8_t>((total_size >> 16) & 0xFFu);
    out[3] = static_cast<uint8_t>((total_size >> 24) & 0xFFu);
    return NETPLAY_SYNC_END_PAYLOAD_SIZE;
}

bool netplay_sync_end_payload_read(const uint8_t *payload, size_t len,
    uint32_t *total_size)
{
    if (!payload || !total_size || len < NETPLAY_SYNC_END_PAYLOAD_SIZE) {
        return false;
    }
    *total_size = static_cast<uint32_t>(payload[0]) |
                  (static_cast<uint32_t>(payload[1]) << 8) |
                  (static_cast<uint32_t>(payload[2]) << 16) |
                  (static_cast<uint32_t>(payload[3]) << 24);
    return true;
}

/* ---- sync start payload ---- */

size_t netplay_sync_start_payload_write(uint8_t *out, uint32_t state_size)
{
    if (!out) {
        return 0;
    }
    out[0] = static_cast<uint8_t>(state_size & 0xFFu);
    out[1] = static_cast<uint8_t>((state_size >> 8) & 0xFFu);
    out[2] = static_cast<uint8_t>((state_size >> 16) & 0xFFu);
    out[3] = static_cast<uint8_t>((state_size >> 24) & 0xFFu);
    return NETPLAY_SYNC_START_PAYLOAD_SIZE;
}

bool netplay_sync_start_payload_read(const uint8_t *payload, size_t len,
    uint32_t *state_size)
{
    if (!payload || !state_size || len < NETPLAY_SYNC_START_PAYLOAD_SIZE) {
        return false;
    }
    *state_size = static_cast<uint32_t>(payload[0]) |
                  (static_cast<uint32_t>(payload[1]) << 8) |
                  (static_cast<uint32_t>(payload[2]) << 16) |
                  (static_cast<uint32_t>(payload[3]) << 24);
    return true;
}

/* ---- controls ---- */

size_t netplay_controls_payload_write(uint8_t *out, uint8_t ports,
    uint8_t gamepads, uint16_t flags)
{
    if (!out) {
        return 0;
    }
    out[0] = ports;
    out[1] = gamepads;
    out[2] = static_cast<uint8_t>(flags & 0xFFu);
    out[3] = static_cast<uint8_t>((flags >> 8) & 0xFFu);
    return NETPLAY_CONTROLS_PAYLOAD_SIZE;
}

bool netplay_controls_payload_read(const uint8_t *payload, size_t len,
    uint8_t *ports, uint8_t *gamepads, uint16_t *flags)
{
    if (!payload || len < NETPLAY_CONTROLS_PAYLOAD_SIZE || !ports || !gamepads || !flags) {
        return false;
    }
    *ports = payload[0];
    *gamepads = payload[1];
    *flags = static_cast<uint16_t>(payload[2]) |
             static_cast<uint16_t>(static_cast<uint16_t>(payload[3]) << 8);
    return true;
}

/* ---- delay ---- */

size_t netplay_delay_payload_write(uint8_t *out, uint8_t delay, uint8_t forced)
{
    if (!out) {
        return 0;
    }
    out[0] = delay;
    out[1] = forced;
    return NETPLAY_DELAY_PAYLOAD_SIZE;
}

bool netplay_delay_payload_read(const uint8_t *payload, size_t len,
    uint8_t *delay, uint8_t *forced)
{
    if (!payload || len < NETPLAY_DELAY_PAYLOAD_SIZE || !delay || !forced) {
        return false;
    }
    *delay = payload[0];
    *forced = payload[1];
    return true;
}

/* ---- kick ---- */

size_t netplay_kick_payload_write(uint8_t *out, uint8_t peer_id)
{
    if (!out) {
        return 0;
    }
    out[0] = peer_id;
    return NETPLAY_KICK_PAYLOAD_SIZE;
}

bool netplay_kick_payload_read(const uint8_t *payload, size_t len,
    uint8_t *peer_id)
{
    if (!payload || !peer_id || len < NETPLAY_KICK_PAYLOAD_SIZE) {
        return false;
    }
    *peer_id = payload[0];
    return true;
}

/* ---- join ---- */

size_t netplay_join_payload_write(uint8_t *out, uint32_t state_size)
{
    if (!out) {
        return 0;
    }
    out[0] = static_cast<uint8_t>(state_size & 0xFFu);
    out[1] = static_cast<uint8_t>((state_size >> 8) & 0xFFu);
    out[2] = static_cast<uint8_t>((state_size >> 16) & 0xFFu);
    out[3] = static_cast<uint8_t>((state_size >> 24) & 0xFFu);
    return NETPLAY_JOIN_PAYLOAD_SIZE;
}

bool netplay_join_payload_read(const uint8_t *payload, size_t len,
    uint32_t *state_size)
{
    if (!payload || !state_size || len < NETPLAY_JOIN_PAYLOAD_SIZE) {
        return false;
    }
    *state_size = static_cast<uint32_t>(payload[0]) |
                  (static_cast<uint32_t>(payload[1]) << 8) |
                  (static_cast<uint32_t>(payload[2]) << 16) |
                  (static_cast<uint32_t>(payload[3]) << 24);
    return true;
}