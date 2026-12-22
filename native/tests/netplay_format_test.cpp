/*
 * netplay_format_test.cpp - Fase 1.3 pruebas unitarias del formato
 *
 * Valida el formato de mensajes con casos validos, truncados,
 * con longitudes absurdas y con tipos desconocidos.
 * Salida: el parser rechaza todo lo invalido sin fallar.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src
 *       native\tests\netplay_format_test.cpp
 *       native\src\netplay_format.cpp
 *       native\src\netplay.cpp
 *
 * Uso:  netplay_format_test.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* netplay headers */
#include "netplay.hpp"
#include "netplay_format.hpp"

/*
 * Contador de pruebas.
 */
static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

/*
 * Macro para ejecutar una prueba.
 */
#define RUN_TEST(name, func) \
    do { \
        tests_run++; \
        printf("  [%d] %s... ", tests_run, name); \
        if (func()) { \
            tests_passed++; \
            printf("OK\n"); \
        } else { \
            tests_failed++; \
            printf("FAIL\n"); \
        } \
    } while (0)

/*
 * Test 1: encabezado valido.
 */
static bool test_header_valid(void)
{
    netplay_header header;
    memset(&header, 0, sizeof(header));
    header.magic[0] = 'N';
    header.magic[1] = 'P';
    header.version = NETPLAY_PROTOCOL_VERSION;
    header.type = NETPLAY_MSG_INPUT;
    header.length = 4;

    return netplay_header_is_valid(&header);
}

/*
 * Test 2: encabezado con magic invalido.
 */
static bool test_header_invalid_magic(void)
{
    netplay_header header;
    memset(&header, 0, sizeof(header));
    header.magic[0] = 'X';
    header.magic[1] = 'Y';
    header.version = NETPLAY_PROTOCOL_VERSION;
    header.type = NETPLAY_MSG_INPUT;
    header.length = 4;

    return !netplay_header_is_valid(&header);
}

/*
 * Test 2: version invalida.
 */
static bool test_header_invalid_version(void)
{
    netplay_header header;
    memset(&header, 0, sizeof(header));
    header.magic[0] = 'N';
    header.magic[1] = 'P';
    header.version = 99;
    header.type = NETPLAY_MSG_INPUT;
    header.length = 4;

    return !netplay_header_is_valid(&header);
}

/*
 * Test 2: tipo de mensaje valido.
 */
static bool test_type_valid(void)
{
    return netplay_type_is_valid(NETPLAY_MSG_INPUT);
}

/*
 * Test 3: tipo de mensaje invalido.
 */
static bool test_type_invalid(void)
{
    return !netplay_type_is_valid((netplay_msg_type)99);
}

/*
 * Test 4: tipo de mensaje NONE.
 */
static bool test_type_none(void)
{
    return !netplay_type_is_valid(NETPLAY_MSG_NONE);
}

/*
 * Test 4: longitud maxima.
 */
static bool test_length_max(void)
{
    netplay_header header;
    memset(&header, 0, sizeof(header));
    header.magic[0] = 'N';
    header.magic[1] = 'P';
    header.version = NETPLAY_PROTOCOL_VERSION;
    header.type = NETPLAY_MSG_INPUT;
    header.length = NETPLAY_MAX_PAYLOAD;

    return netplay_header_is_valid(&header);
}

/*
 * Test 5: longitud excesiva.
 */
static bool test_length_excessive(void)
{
    netplay_header header;
    memset(&header, 0, sizeof(header));
    header.magic[0] = 'N';
    header.magic[1] = 'P';
    header.version = NETPLAY_PROTOCOL_VERSION;
    header.type = NETPLAY_MSG_INPUT;
    header.length = NETPLAY_MAX_PAYLOAD + 1;

    return !netplay_header_is_valid(&header);
}

/*
 * Test 6: leer encabezado desde buffer.
 */
static bool test_header_read_valid(void)
{
    uint8_t data[64];
    netplay_header header;
    memset(&header, 0, sizeof(header));
    header.magic[0] = 'N';
    header.magic[1] = 'P';
    header.version = NETPLAY_PROTOCOL_VERSION;
    header.type = NETPLAY_MSG_INPUT;
    header.length = 4;

    size_t written = netplay_header_write(data, &header);
    if (written == 0) {
        return false;
    }

    netplay_header read_header;
    if (!netplay_header_read(data, written, &read_header)) {
        return false;
    }

    return read_header.magic[0] == 'N' &&
           read_header.magic[1] == 'P' &&
           read_header.version == NETPLAY_PROTOCOL_VERSION &&
           read_header.type == NETPLAY_MSG_INPUT &&
           read_header.length == 4;
}

/*
 * Test 7: leer encabezado truncado (debe fallar).
 */
static bool test_header_read_truncated(void)
{
    uint8_t data[4];
    netplay_header header;
    memset(&header, 0, sizeof(header));
    header.magic[0] = 'N';
    header.magic[1] = 'P';
    header.version = NETPLAY_PROTOCOL_VERSION;
    header.type = NETPLAY_MSG_INPUT;
    header.length = 4;

    size_t written = netplay_header_write(data, &header);
    if (written == 0) {
        return false;
    }

    netplay_header read_header;
    /* Intentar leer con menos bytes de los necesarios */
    return !netplay_header_read(data, 4, &read_header);
}

/*
 * Test 8: payload valido.
 */
static bool test_payload_read_valid(void)
{
    uint8_t data[64];
    uint8_t payload[16];
    netplay_header header;
    memset(&header, 0, sizeof(header));
    header.magic[0] = 'N';
    header.magic[1] = 'P';
    header.version = NETPLAY_PROTOCOL_VERSION;
    header.type = NETPLAY_MSG_INPUT;
    header.length = 4;

    /* Escribir payload de prueba */
    uint8_t test_payload[4] = {0x01, 0x02, 0x03, 0x04};
    size_t written = netplay_payload_write(data, &header, test_payload, 4);
    if (written == 0) {
        return false;
    }

    size_t read_len = netplay_payload_read(data, written, payload, sizeof(payload));
    if (read_len != 4) {
        return false;
    }

    return payload[0] == 0x01 && payload[1] == 0x02 &&
           payload[2] == 0x03 && payload[3] == 0x04;
}

/*
 * Test 8: payload truncado (debe fallar).
 */
static bool test_payload_read_truncated(void)
{
    uint8_t data[64];
    uint8_t payload[16];
    netplay_header header;
    memset(&header, 0, sizeof(header));
    header.magic[0] = 'N';
    header.magic[1] = 'P';
    header.version = NETPLAY_PROTOCOL_VERSION;
    header.type = NETPLAY_MSG_INPUT;
    header.length = 4;

    /* Escribir payload de prueba */
    uint8_t test_payload[4] = {0x01, 0x02, 0x03, 0x04};
    size_t written = netplay_payload_write(data, &header, test_payload, 4);
    if (written == 0) {
        return false;
    }

    /* Intentar leer con menos bytes de los necesarios */
    size_t read_len = netplay_payload_read(data, 4, payload, sizeof(payload));
    return read_len == 0;
}

/*
 * Fase 2.5: fingerprint estructurado ida y vuelta.
 */
static bool test_fingerprint_payload(void)
{
    netplay_fingerprint input;
    netplay_fingerprint_reset(&input);
    input.protocol = NETPLAY_PROTOCOL_VERSION;
    input.flags = 0x1234;
    strcpy(input.app, "0.10.1");
    for (int i = 0; i < NETPLAY_FINGERPRINT_HASH_SIZE; ++i) {
        input.core[i] = (uint8_t)(0x10 + i);
        input.content[i] = (uint8_t)(0x20 + i);
        input.bios[i] = (uint8_t)(0x30 + i);
        input.profile[i] = (uint8_t)(0x40 + i);
    }
    uint8_t payload[NETPLAY_FINGERPRINT_PAYLOAD_SIZE];
    netplay_fingerprint output;
    if (netplay_fingerprint_payload_write(payload, &input) !=
        NETPLAY_FINGERPRINT_PAYLOAD_SIZE) {
        return false;
    }
    if (!netplay_fingerprint_payload_read(payload, sizeof(payload), &output)) {
        return false;
    }
    if (output.protocol != input.protocol || output.flags != input.flags ||
        strcmp(output.app, input.app) != 0 ||
        memcmp(output.core, input.core, NETPLAY_FINGERPRINT_HASH_SIZE) != 0 ||
        memcmp(output.content, input.content, NETPLAY_FINGERPRINT_HASH_SIZE) != 0 ||
        memcmp(output.bios, input.bios, NETPLAY_FINGERPRINT_HASH_SIZE) != 0 ||
        memcmp(output.profile, input.profile, NETPLAY_FINGERPRINT_HASH_SIZE) != 0) {
        return false;
    }
    return !netplay_fingerprint_payload_read(
        payload, NETPLAY_FINGERPRINT_PAYLOAD_SIZE - 1, &output);
}

/*
 * Fase 2.5/4: auth y reject con motivo.
 */
static bool test_auth_reject_payloads(void)
{
    uint8_t hash[NETPLAY_AUTH_PAYLOAD_SIZE];
    uint8_t payload[NETPLAY_REJECT_PAYLOAD_SIZE];
    for (int i = 0; i < NETPLAY_AUTH_PAYLOAD_SIZE; ++i) {
        hash[i] = (uint8_t)(i * 3 + 1);
    }
    uint8_t outHash[NETPLAY_AUTH_PAYLOAD_SIZE];
    if (netplay_auth_payload_write(payload, hash) != NETPLAY_AUTH_PAYLOAD_SIZE ||
        !netplay_auth_payload_read(payload, NETPLAY_AUTH_PAYLOAD_SIZE, outHash) ||
        memcmp(hash, outHash, sizeof(hash)) != 0) {
        return false;
    }
    if (netplay_reject_payload_write(payload, NETPLAY_REJECT_ROM,
                                     "ROM distinta") !=
        NETPLAY_REJECT_PAYLOAD_SIZE) {
        return false;
    }
    uint8_t code = 0;
    char text[NETPLAY_REJECT_TEXT_MAX + 1];
    if (!netplay_reject_payload_read(payload, NETPLAY_REJECT_PAYLOAD_SIZE,
                                     &code, text) ||
        code != NETPLAY_REJECT_ROM || strcmp(text, "ROM distinta") != 0) {
        return false;
    }
    return true;
}

/*
 * Fase 4: username acotado y con terminador.
 */
static bool test_username_payload(void)
{
    uint8_t payload[NETPLAY_USERNAME_PAYLOAD_SIZE];
    char name[NETPLAY_USERNAME_MAX + 1];
    if (netplay_username_payload_write(payload, "Jugador123") !=
        NETPLAY_USERNAME_PAYLOAD_SIZE) {
        return false;
    }
    if (!netplay_username_payload_read(payload, sizeof(payload), name) ||
        strcmp(name, "Jugador123") != 0) {
        return false;
    }
    char longName[128];
    memset(longName, 'A', sizeof(longName));
    longName[sizeof(longName) - 1] = '\0';
    if (netplay_username_payload_write(payload, longName) !=
        NETPLAY_USERNAME_PAYLOAD_SIZE) {
        return false;
    }
    if (!netplay_username_payload_read(payload, sizeof(payload), name) ||
        strlen(name) != NETPLAY_USERNAME_MAX) {
        return false;
    }
    return !netplay_username_payload_read(payload,
                                          NETPLAY_USERNAME_PAYLOAD_SIZE - 1,
                                          name);
}

/*
 * Fase 2: sync start/end y tamanio little-endian.
 */
static bool test_sync_start_end_payloads(void)
{
    uint8_t payload[16];
    uint32_t value = 0;
    if (netplay_sync_start_payload_write(payload, 0x12345678u) !=
        NETPLAY_SYNC_START_PAYLOAD_SIZE) {
        return false;
    }
    if (payload[0] != 0x78 || payload[1] != 0x56 ||
        payload[2] != 0x34 || payload[3] != 0x12) {
        return false;
    }
    if (!netplay_sync_start_payload_read(payload,
                                         NETPLAY_SYNC_START_PAYLOAD_SIZE,
                                         &value) ||
        value != 0x12345678u) {
        return false;
    }
    if (netplay_sync_end_payload_write(payload, 0xCAFEBABEu) !=
        NETPLAY_SYNC_END_PAYLOAD_SIZE) {
        return false;
    }
    value = 0;
    return netplay_sync_end_payload_read(payload, NETPLAY_SYNC_END_PAYLOAD_SIZE,
                                         &value) &&
           value == 0xCAFEBABEu;
}

/*
 * Fase 2: trozo de savestate con datos y rechazo de truncados/excesivos.
 */
static bool test_sync_chunk_payload(void)
{
    uint8_t data[NETPLAY_SYNC_CHUNK_DATA_MAX];
    uint8_t payload[NETPLAY_SYNC_CHUNK_PAYLOAD_SIZE];
    for (int i = 0; i < NETPLAY_SYNC_CHUNK_DATA_MAX; ++i) {
        data[i] = (uint8_t)(i * 7 + 3);
    }
    const uint16_t chunk = 260;
    const size_t written = netplay_sync_chunk_payload_write(
        payload, 0x00001234u, chunk, data);
    if (written != NETPLAY_SYNC_CHUNK_HEADER_SIZE + chunk) {
        return false;
    }
    if (payload[4] != (uint8_t)(chunk & 0xFFu) ||
        payload[5] != (uint8_t)(chunk >> 8)) {
        return false;
    }
    uint32_t offset = 0;
    uint16_t size = 0;
    const uint8_t *out = NULL;
    if (!netplay_sync_chunk_payload_read(payload, written, &offset, &size, &out) ||
        offset != 0x00001234u || size != chunk || out == NULL ||
        memcmp(out, data, chunk) != 0) {
        return false;
    }
    if (netplay_sync_chunk_payload_read(payload, written - 1,
                                        &offset, &size, &out)) {
        return false;
    }
    if (netplay_sync_chunk_payload_write(payload, 0, 0, data) != 0) {
        return false;
    }
    if (netplay_sync_chunk_payload_write(payload, 0,
                                         NETPLAY_SYNC_CHUNK_DATA_MAX + 1,
                                         data) != 0) {
        return false;
    }
    return true;
}

/*
 * Fase 2: controles, retardo, expulsion y union.
 */
static bool test_phase2_control_payloads(void)
{
    uint8_t payload[16];
    uint8_t ports = 0, gamepads = 0, delay = 0, forced = 0, peer = 0;
    uint16_t flags = 0;
    uint32_t join_size = 0;

    if (netplay_controls_payload_write(payload, 2, 1, 0x0201u) !=
        NETPLAY_CONTROLS_PAYLOAD_SIZE ||
        !netplay_controls_payload_read(payload, NETPLAY_CONTROLS_PAYLOAD_SIZE,
                                       &ports, &gamepads, &flags) ||
        ports != 2 || gamepads != 1 || flags != 0x0201u) {
        return false;
    }
    if (netplay_delay_payload_write(payload, 4, 1) !=
        NETPLAY_DELAY_PAYLOAD_SIZE ||
        !netplay_delay_payload_read(payload, NETPLAY_DELAY_PAYLOAD_SIZE,
                                    &delay, &forced) ||
        delay != 4 || forced != 1) {
        return false;
    }
    if (netplay_kick_payload_write(payload, 2) != NETPLAY_KICK_PAYLOAD_SIZE ||
        !netplay_kick_payload_read(payload, NETPLAY_KICK_PAYLOAD_SIZE, &peer) ||
        peer != 2) {
        return false;
    }
    if (netplay_join_payload_write(payload, 0x11223344u) !=
        NETPLAY_JOIN_PAYLOAD_SIZE ||
        !netplay_join_payload_read(payload, NETPLAY_JOIN_PAYLOAD_SIZE,
                                   &join_size) ||
        join_size != 0x11223344u) {
        return false;
    }
    return true;
}

/*
 * Fase 2: mensaje completo rechaza magic/version invalidos.
 */
static bool test_message_invalid_header(void)
{
    uint8_t message[NETPLAY_HEADER_SIZE + 4];
    uint8_t payload[4] = {1, 2, 3, 4};
    const size_t total = netplay_message_write(message, sizeof(message),
                                               NETPLAY_MSG_SYNC_START,
                                               payload, sizeof(payload));
    if (total == 0) {
        return false;
    }
    netplay_header header;
    const uint8_t *out = NULL;
    size_t out_len = 0;
    if (!netplay_message_read(message, total, &header, &out, &out_len)) {
        return false;
    }
    if (netplay_header_get_type(&header) != NETPLAY_MSG_SYNC_START) {
        return false;
    }
    message[0] = 'X';
    if (netplay_message_read(message, total, &header, &out, &out_len)) {
        return false;
    }
    message[0] = 'N';
    message[2] = 99;
    if (netplay_message_read(message, total, &header, &out, &out_len)) {
        return false;
    }
    return true;
}

/*
 * Funcion principal.
 */
int main(void)
{
    printf("Fase 1.1 - Pruebas unitarias del formato de mensajes\n");
    printf("====================================================\n\n");

    RUN_TEST("encabezado valido", test_header_valid);
    RUN_TEST("encabezado con magic invalido", test_header_invalid_magic);
    RUN_TEST("encabezado con version invalida", test_header_invalid_version);
    RUN_TEST("tipo de mensaje valido", test_type_valid);
    RUN_TEST("tipo de mensaje invalido", test_type_invalid);
    RUN_TEST("tipo NONE invalido", test_type_none);
    RUN_TEST("longitud maxima", test_length_max);
    RUN_TEST("longitud excesiva", test_length_excessive);
    RUN_TEST("payload valido", test_payload_read_valid);
    RUN_TEST("payload truncado", test_payload_read_truncated);
    RUN_TEST("fingerprint Fase 2", test_fingerprint_payload);
    RUN_TEST("auth/reject Fase 2.5", test_auth_reject_payloads);
    RUN_TEST("username Fase 4", test_username_payload);
    RUN_TEST("sync start/end Fase 2", test_sync_start_end_payloads);
    RUN_TEST("sync chunk Fase 2", test_sync_chunk_payload);
    RUN_TEST("controles/retardo/union Fase 2", test_phase2_control_payloads);
    RUN_TEST("mensaje con cabecera invalida", test_message_invalid_header);

    printf("\n");
    printf("Resultados: %d/%d pruebas pasadas\n", tests_passed, tests_run);

    if (tests_failed > 0) {
        printf("Fallaron %d pruebas.\n", tests_failed);
        return 1;
    }

    printf("Todas las pruebas pasaron.\n");
    return 0;
}
