/*
 * netplay_buffer_test.cpp - Fase 1.4 pruebas del buffer circular
 *
 * Valida el buffer circular con casos de insercion, extraccion,
 * rollback y marcas de confirmacion.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src
 *       native\tests\netplay_buffer_test.cpp
 *       native\src\netplay_buffer.cpp
 *       native\src\netplay.cpp
 *
 * Uso:  netplay_buffer_test.exe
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
#include "netplay_buffer.hpp"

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
 * Test 1: inicializacion del buffer.
 */
static bool test_buffer_init(void)
{
    netplay_buffer buf;
    return netplay_buffer_init(&buf) == NETPLAY_BUF_OK;
}

/*
 * Test 2: buffer vacio despues de inicializacion.
 */
static bool test_buffer_empty(void)
{
    netplay_buffer buf;
    netplay_buffer_init(&buf);
    return netplay_buffer_is_empty(&buf);
}

/*
 * Test 3: insercion de entrada.
 */
static bool test_buffer_push(void)
{
    netplay_buffer buf;
    netplay_buffer_init(&buf);

    netplay_input input;
    memset(&input, 0, sizeof(input));
    input.port = 0;
    input.device = 1;
    input.buttons = 0x01;

    uint8_t state[16] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                         0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10};

    return netplay_buffer_push(&buf, &input, state, sizeof(state)) == NETPLAY_BUF_OK;
}

/*
 * Test 3: buffer lleno.
 */
static bool test_buffer_full(void)
{
    netplay_buffer buf;
    netplay_buffer_init(&buf);

    netplay_input input;
    memset(&input, 0, sizeof(input));
    input.port = 0;
    input.device = 1;
    input.buttons = 0x01;

    uint8_t state[16] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                         0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10};

    /* Llenar el buffer */
    for (int i = 0; i < NETPLAY_BUFFER_SIZE; i++) {
        if (netplay_buffer_push(&buf, &input, state, sizeof(state)) != NETPLAY_BUF_OK) {
            return false;
        }
    }

    /* Intentar agregar otro elemento */
    return netplay_buffer_push(&buf, &input, state, sizeof(state)) == NETPLAY_BUF_FULL;
}

/*
 * Test 4: obtener entrada del buffer.
 */
static bool test_buffer_get_input(void)
{
    netplay_buffer buf;
    netplay_buffer_init(&buf);

    netplay_input input;
    memset(&input, 0, sizeof(input));
    input.port = 0;
    input.device = 1;
    input.buttons = 0x01;

    uint8_t state[16] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                         0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10};

    netplay_buffer_push(&buf, &input, state, sizeof(state));

    netplay_input retrieved = netplay_buffer_get_input(&buf, 0);
    return retrieved.port == 0 && retrieved.device == 1 && retrieved.buttons == 0x01;
}

/*
 * Test 5: obtener estado del buffer.
 */
static bool test_buffer_get_state(void)
{
    netplay_buffer buf;
    netplay_buffer_init(&buf);

    netplay_input input;
    memset(&input, 0, sizeof(input));
    input.port = 0;
    input.device = 1;
    input.buttons = 0x01;

    uint8_t state[16] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                         0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10};

    netplay_buffer_push(&buf, &input, state, sizeof(state));

    uint8_t retrieved[16];
    size_t size = netplay_buffer_get_state(&buf, 0, retrieved, sizeof(retrieved));
    return size == sizeof(state) &&
           retrieved[0] == 0x01 && retrieved[1] == 0x02 &&
           retrieved[15] == 0x10;
}

/*
 * Funcion principal.
 */
int main(void)
{
    printf("Fase 1.3 - Pruebas del buffer circular de netplay\n");
    printf("==================================================\n\n");

    RUN_TEST("inicializacion del buffer", test_buffer_init);
    RUN_TEST("buffer vacio despues de inicializacion", test_buffer_empty);
    RUN_TEST("agregar elemento al buffer", test_buffer_push);
    RUN_TEST("buffer lleno", test_buffer_full);
    RUN_TEST("obtener entrada del buffer", test_buffer_get_input);
    RUN_TEST("obtener estado del buffer", test_buffer_get_state);

    printf("\n");
    printf("Resultados: %d/%d pruebas pasadas\n", tests_passed, tests_run);

    if (tests_failed > 0) {
        printf("Fallaron %d pruebas.\n", tests_failed);
        return 1;
    }

    printf("Todas las pruebas pasaron.\n");
    return 0;
}
