/*
 * netplay_delay_test.cpp - Fase 1.7 pruebas del retardo configurable
 *
 * Valida el retardo de entrada con casos de valor por defecto,
 * valores minimos, maximos y fuera de rango.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src
 *       native\tests\netplay_delay_test.cpp
 *       native\src\netplay_delay.cpp
 *
 * Uso:  netplay_delay_test.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* netplay headers */
#include "netplay_delay.hpp"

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
 * Test 1: retardo por defecto.
 */
static bool test_delay_default(void)
{
    return netplay_delay_get_input_delay() == NETPLAY_DEFAULT_DELAY;
}

/*
 * Test 2: establecer retardo minimo.
 */
static bool test_delay_min(void)
{
    netplay_delay_set_input_delay(NETPLAY_MIN_DELAY);
    return netplay_delay_get_input_delay() == NETPLAY_MIN_DELAY;
}

/*
 * Test 3: establecer retardo maximo.
 */
static bool test_delay_max(void)
{
    netplay_delay_set_input_delay(NETPLAY_MAX_DELAY);
    return netplay_delay_get_input_delay() == NETPLAY_MAX_DELAY;
}

/*
 * Test 4: retardo fuera de rango (debe corregir a minimo).
 */
static bool test_delay_negative(void)
{
    netplay_delay_set_input_delay(-1);
    return netplay_delay_get_input_delay() == NETPLAY_MIN_DELAY;
}

/*
 * Test 5: retardo fuera de rango (debe corregir a maximo).
 */
static bool test_delay_excessive(void)
{
    netplay_delay_set_input_delay(11);
    return netplay_delay_get_input_delay() == NETPLAY_MAX_DELAY;
}

/*
 * Test 6: retardo valido (2 frames).
 */
static bool test_delay_valid(void)
{
    netplay_delay_set_input_delay(2);
    return netplay_delay_get_input_delay() == 2;
}

/*
 * Test 7: retardo valido (5 frames).
 */
static bool test_delay_mid(void)
{
    netplay_delay_set_input_delay(5);
    return netplay_delay_get_input_delay() == 5;
}

/*
 * Funcion principal.
 */
int main(void)
{
    printf("Fase 1.6 - Pruebas del retardo configurable de netplay\n");
    printf("======================================================\n\n");

    RUN_TEST("retardo por defecto", test_delay_default);
    RUN_TEST("establecer retardo minimo", test_delay_min);
    RUN_TEST("establecer retardo maximo", test_delay_max);
    RUN_TEST("retardo fuera de rango (minimo)", test_delay_negative);
    RUN_TEST("retardo fuera de rango (maximo)", test_delay_excessive);
    RUN_TEST("retardo valido (2 frames)", test_delay_valid);
    RUN_TEST("retardo valido (5 frames)", test_delay_mid);

    printf("\n");
    printf("Resultados: %d/%d pruebas pasadas\n", tests_passed, tests_run);

    if (tests_failed > 0) {
        printf("Fallaron %d pruebas.\n", tests_failed);
        return 1;
    }

    printf("Todas las pruebas pasaron.\n");
    return 0;
}
