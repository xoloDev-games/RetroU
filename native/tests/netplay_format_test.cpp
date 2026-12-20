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

/* libretro header */
#include "libretro.h"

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

    printf("\n");
    printf("Resultados: %d/%d pruebas pasadas\n", tests_passed, tests_run);

    if (tests_failed > 0) {
        printf("Fallaron %d pruebas.\n", tests_failed);
        return 1;
    }

    printf("Todas las pruebas pasaron.\n");
    return 0;
}
