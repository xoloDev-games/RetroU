/*
 * netplay_desync_test.cpp - Fase 1.8 pruebas de deteccion de desync
 *
 * Valida la deteccion de desync con casos de hashes
 * iguales, diferentes y estados nulos.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src
 *       native\tests\netplay_desync_test.cpp
 *       native\src\netplay_desync.cpp
 *
 * Salida: netplay_desync_test.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* netplay headers */
#include "netplay_desync.hpp"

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
 * Test 1: sin desync (hashes iguales).
 */
static bool test_no_desync(void)
{
    return !netplay_desync_check(0x12345678u, 0x12345678u);
}

/*
 * Test 2: con desync (hashes diferentes).
 */
static bool test_with_desync(void)
{
    return netplay_desync_check(0x12345678u, 0x87654321u);
}

/*
 * Test 3: hash cero igual (sin desync).
 */
static bool test_hash_zero_equal(void)
{
    return !netplay_desync_check(0u, 0u);
}

/*
 * Test 4: hash cero diferente (con desync).
 */
static bool test_hash_zero_different(void)
{
    return netplay_desync_check(0u, 0x12345678u);
}

/*
 * Test 5: hash maximo igual (sin desync).
 */
static bool test_hash_max_equal(void)
{
    return !netplay_desync_check(0xFFFFFFFFu, 0xFFFFFFFFu);
}

/*
 * Test 6: hash maximo diferente (con desync).
 */
static bool test_hash_max_different(void)
{
    return netplay_desync_check(0xFFFFFFFFu, 0x00000000u);
}

/*
 * Test 7: input hash con un jugador.
 */
static bool test_input_hash_single(void)
{
    uint8_t inputs[4] = {0x01, 0x02, 0x03, 0x04};
    uint32_t hash = netplay_desync_input_hash(inputs, 1);
    return hash != 0;
}

/*
 * Test 8: input hash con multiples jugadores.
 */
static bool test_input_hash_multiple(void)
{
    uint8_t inputs[16] = {0x01, 0x02, 0x03, 0x04,
                          0x05, 0x06, 0x07, 0x08,
                          0x09, 0x0A, 0x0B, 0x0C,
                          0x0D, 0x0E, 0x0F, 0x10};
    uint32_t hash = netplay_desync_input_hash(inputs, 4);
    return hash != 0;
}

/*
 * Test 9: input hash con datos vacios.
 */
static bool test_input_hash_empty(void)
{
    uint32_t hash = netplay_desync_input_hash(NULL, 0);
    return hash == 0;
}

/*
 * Test 10: registrar estado.
 */
static bool test_register_state(void)
{
    netplay_desync_state state;
    state.state_hash = 0x12345678u;
    state.input_hash = 0x87654321u;
    state.frame_count = 100;

    netplay_desync_register_state(&state);

    const netplay_desync_state *last = netplay_desync_get_last_state();
    return last != NULL && last->state_hash == 0x12345678u;
}

/*
 * Test 11: obtener estado sin registrar.
 */
static bool test_get_state_no_register(void)
{
    netplay_desync_cleanup();
    const netplay_desync_state *last = netplay_desync_get_last_state();
    return last == NULL;
}

/*
 * Funcion principal.
 */
int main(void)
{
    printf("Fase 1.7 - Pruebas de deteccion de desync\n");
    printf("==========================================\n\n");

    RUN_TEST("sin desync (hashes iguales)", test_no_desync);
    RUN_TEST("con desync (hashes diferentes)", test_with_desync);
    RUN_TEST("hash cero igual (sin desync)", test_hash_zero_equal);
    RUN_TEST("hash cero diferente (con desync)", test_hash_zero_different);
    RUN_TEST("hash maximo igual (sin desync)", test_hash_max_equal);
    RUN_TEST("hash maximo diferente (con desync)", test_hash_max_different);
    RUN_TEST("input hash con un jugador", test_input_hash_single);
    RUN_TEST("input hash con multiples jugadores", test_input_hash_multiple);
    RUN_TEST("input hash con datos vacios", test_input_hash_empty);
    RUN_TEST("registrar estado", test_register_state);
    RUN_TEST("obtener estado sin registrar", test_get_state_no_register);

    printf("\n");
    printf("Resultados: %d/%d pruebas pasadas\n", tests_passed, tests_run);

    if (tests_failed > 0) {
        printf("Fallaron %d pruebas.\n", tests_failed);
        return 1;
    }

    printf("Todas las pruebas pasaron.\n");
    return 0;
}
