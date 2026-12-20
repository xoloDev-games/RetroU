/*
 * netplay_module_test.cpp - Fase 1.1 prueba del modulo aislado
 *
 * Valida que el modulo de netplay se inicializa, limpia y
 * proporciona la interfaz minima de transporte.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src
 *       native\tests\netplay_module_test.cpp
 *       native\src\netplay.cpp
 *
 * Uso:  netplay_module_test.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* netplay header */
#include "netplay.hpp"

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
 * Test 1: inicializacion con config valida.
 */
static bool test_init_valid(void)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 0;

    return netplay_init(&config);
}

/*
 * Test 2: inicializacion con config NULL.
 */
static bool test_init_null(void)
{
    return !netplay_init(NULL);
}

/*
 * Test 2: limpieza despues de inicializacion.
 */
static bool test_cleanup(void)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 0;

    netplay_init(&config);
    netplay_cleanup();

    return netplay_get_state() == NETPLAY_STATE_OFF;
}

/*
 * Test 3: estado inicial despues de inicializacion.
 */
static bool test_state_initial(void)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 0;

    netplay_init(&config);
    return netplay_get_state() == NETPLAY_STATE_OFF;
}

/*
 * Test 4: cambio de estado.
 */
static bool test_state_change(void)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 0;

    netplay_init(&config);
    netplay_set_state(NETPLAY_STATE_PLAYING);
    return netplay_get_state() == NETPLAY_STATE_PLAYING;
}

/*
 * Test 5: identificador del par local.
 */
static bool test_peer_id(void)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 0;

    netplay_init(&config);
    return netplay_get_local_peer_id() == NETPLAY_PEER_HOST;
}

/*
 * Test 6: identificador del par local sin inicializacion.
 */
static bool test_peer_id_no_init(void)
{
    netplay_cleanup();
    return netplay_get_local_peer_id() == NETPLAY_PEER_NONE;
}

/*
 * Test 7: retraso de entrada por defecto.
 */
static bool test_input_delay_default(void)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 0;

    netplay_init(&config);
    return netplay_get_input_delay() == 0;
}

/*
 * Test 8: retraso de entrada configurable.
 */
static bool test_input_delay_set(void)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 0;

    netplay_init(&config);
    netplay_set_input_delay(3);
    return netplay_get_input_delay() == 3;
}

/*
 * Test 9: retraso de entrada minimo (0).
 */
static bool test_input_delay_min(void)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 0;

    netplay_init(&config);
    netplay_set_input_delay(-1);
    return netplay_get_input_delay() == 0;
}

/*
 * Test 10: retraso de entrada maximo (10).
 */
static bool test_input_delay_max(void)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 0;

    netplay_init(&config);
    netplay_set_input_delay(15);
    return netplay_get_input_delay() == 10;
}

/*
 * Test 11: numero de pares conectados (0).
 */
static bool test_peer_count_zero(void)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 0;

    netplay_init(&config);
    return netplay_get_peer_count() == 0;
}

/*
 * Test 12: pares conectados despues de inicializacion.
 */
static bool test_peer_connected(void)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = 54321;
    config.input_delay = 0;

    netplay_init(&config);
    return !netplay_peer_is_connected(NETPLAY_PEER_HOST);
}

/*
 * Test 13: inicializacion multiple (debe limpiar la anterior).
 */
static bool test_init_multiple(void)
{
    netplay_config config1, config2;
    memset(&config1, 0, sizeof(config1));
    config1.peer_id = NETPLAY_PEER_HOST;
    config1.host_ip = "127.0.0.1";
    config1.host_port = 54321;
    config1.input_delay = 0;

    memset(&config2, 0, sizeof(config2));
    config2.peer_id = NETPLAY_PEER_GUEST;
    config2.host_ip = "127.0.0.1";
    config2.host_port = 54321;
    config2.input_delay = 0;

    netplay_init(&config1);
    netplay_init(&config2);

    return netplay_get_local_peer_id() == NETPLAY_PEER_GUEST;
}

/*
 * Test 14: envio de datos sin conexion (debe fallar).
 */
static bool test_send_no_connection(void)
{
    netplay_cleanup();
    uint8_t data[4] = {0x01, 0x02, 0x03, 0x04};
    return !netplay_send(NETPLAY_PEER_HOST, data, 4);
}

/*
 * Test 15: recepcion de datos sin conexion (debe devolver 0).
 */
static bool test_recv_no_connection(void)
{
    netplay_cleanup();
    uint8_t buffer[64];
    netplay_peer_id peer;
    return netplay_recv(&peer, buffer, 64) == 0;
}

/*
 * Funcion principal.
 */
int main(void)
{
    printf("Fase 1.1 - Prueba del modulo aislado de netplay\n");
    printf("===============================================\n\n");

    RUN_TEST("inicializacion con config valida", test_init_valid);
    RUN_TEST("inicializacion con config nula", test_init_null);
    RUN_TEST("limpieza despues de inicializacion", test_cleanup);
    RUN_TEST("estado inicial despues de inicializacion", test_state_initial);
    RUN_TEST("cambio de estado", test_state_change);
    RUN_TEST("identificador del par local", test_peer_id);
    RUN_TEST("identificador del par local sin inicializacion", test_peer_id_no_init);
    RUN_TEST("retraso de entrada por defecto", test_input_delay_default);
    RUN_TEST("retraso de entrada configurable", test_input_delay_set);
    RUN_TEST("retraso de entrada minimo (0)", test_input_delay_min);
    RUN_TEST("retraso de entrada maximo (10)", test_input_delay_max);
    RUN_TEST("numero de pares conectados (0)", test_peer_count_zero);
    RUN_TEST("pares conectados sin conexion", test_peer_connected);
    RUN_TEST("inicializacion multiple", test_init_multiple);
    RUN_TEST("envio de datos sin conexion", test_send_no_connection);
    RUN_TEST("recepcion de datos sin conexion", test_recv_no_connection);

    printf("\n");
    printf("Resultados: %d/%d pruebas pasadas\n", tests_passed, tests_run);

    if (tests_failed > 0) {
        printf("Fallaron %d pruebas.\n", tests_failed);
        return 1;
    }

    printf("Todas las pruebas pasaron.\n");
    return 0;
}
