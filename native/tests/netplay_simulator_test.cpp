/*
 * netplay_simulator_test.cpp - Fase 1.9 pruebas del simulador de red
 *
 * Valida el simulador de red con casos de latencia cero,
 * pérdida de paquetes y configuraciones extremas.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src
 *       native\tests\netplay_simulator_test.cpp
 *       native\src\netplay_simulator.cpp
 *
 * Uso:  netplay_simulator_test.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* netplay headers */
#include "netplay_simulator.hpp"

/*
 * Contador de pruebas.
 */
static int tests_passed = 0;
static int tests_failed = 0;

/*
 * Macro para ejecutar una prueba.
 */
#define RUN_TEST(name, func) \
    do { \
        printf("  [%d] %s... ", tests_passed + tests_failed + 1, name); \
        if (func()) { \
            tests_passed++; \
            printf("OK\n"); \
        } else { \
            tests_failed++; \
            printf("FAIL\n"); \
        } \
    } while (0)

/*
 * Test 1: sin pérdida de paquetes (0%).
 */
static bool test_no_packet_loss(void)
{
    netplay_simulator_config config;
    memset(&config, 0, sizeof(config));
    config.packet_loss_pct = 0;

    netplay_simulator_init(&config);

    uint8_t data[4] = {0x01, 0x02, 0x03, 0x04};
    bool sent = netplay_simulator_send(data, 4);
    size_t recv_len = netplay_simulator_recv(data, 4);

    netplay_simulator_cleanup();

    return sent && recv_len == 4;
}

/*
 * Test 2: pérdida total (100%).
 */
static bool test_total_packet_loss(void)
{
    netplay_simulator_config config;
    memset(&config, 0, sizeof(config));
    config.packet_loss_pct = 100;

    netplay_simulator_init(&config);

    uint8_t data[4] = {0x01, 0x02, 0x03, 0x04};
    bool sent = netplay_simulator_send(data, 4);

    netplay_simulator_cleanup();

    return !sent;
}

/*
 * Test 3: latencia cero.
 */
static bool test_zero_latency(void)
{
    netplay_simulator_config config;
    memset(&config, 0, sizeof(config));
    config.latency_ms = 0;

    netplay_simulator_init(&config);

    int latency = netplay_simulator_get_latency();

    netplay_simulator_cleanup();

    return latency == 0;
}

/*
 * Test 4: latencia máxima (500 ms).
 */
static bool test_max_latency(void)
{
    netplay_simulator_config config;
    memset(&config, 0, sizeof(config));
    config.latency_ms = 500;

    netplay_simulator_init(&config);

    int latency = netplay_simulator_get_latency();

    netplay_simulator_cleanup();

    return latency == 500;
}

/*
 * Test 5: establecer latencia.
 */
static bool test_set_latency(void)
{
    netplay_simulator_config config;
    memset(&config, 0, sizeof(config));

    netplay_simulator_init(&config);

    netplay_simulator_set_latency(100);
    int latency = netplay_simulator_get_latency();

    netplay_simulator_cleanup();

    return latency == 100;
}

/*
 * Test 6: establecer latencia negativa (debe corregir a 0).
 */
static bool test_set_latency_negative(void)
{
    netplay_simulator_config config;
    memset(&config, 0, sizeof(config));

    netplay_simulator_init(&config);

    netplay_simulator_set_latency(-10);
    int latency = netplay_simulator_get_latency();

    netplay_simulator_cleanup();

    return latency == 0;
}

/*
 * Test 7: establecer latencia excesiva (debe corregir a 500).
 */
static bool test_set_latency_excessive(void)
{
    netplay_simulator_config config;
    memset(&config, 0, sizeof(config));

    netplay_simulator_init(&config);

    netplay_simulator_set_latency(1000);
    int latency = netplay_simulator_get_latency();

    netplay_simulator_cleanup();

    return latency == 500;
}

/*
 * Test 8: pérdida de paquetes.
 */
static bool test_packet_loss(void)
{
    netplay_simulator_config config;
    memset(&config, 0, sizeof(config));
    config.packet_loss_pct = 100;

    netplay_simulator_init(&config);

    int i;
    for (i = 0; i < 10; i++) {
        uint8_t data[4] = {0x01, 0x02, 0x03, 0x04};
        bool sent = netplay_simulator_send(data, 4);
        if (sent) {
            netplay_simulator_cleanup();
            return false;
        }
    }

    netplay_simulator_cleanup();
    return true;
}

/*
 * Función principal.
 */
int main(void)
{
    printf("Fase 1.8 - Pruebas del simulador de red\n");
    printf("=======================================\n\n");

    RUN_TEST("simulador sin pérdida (0%)", test_no_packet_loss);
    RUN_TEST("simulador con pérdida total (100%)", test_total_packet_loss);
    RUN_TEST("latencia cero", test_zero_latency);
    RUN_TEST("latencia máxima (500 ms)", test_max_latency);
    RUN_TEST("establecer latencia", test_set_latency);
    RUN_TEST("establecer latencia negativa", test_set_latency_negative);
    RUN_TEST("establecer latencia excesiva", test_set_latency_excessive);
    RUN_TEST("pérdida de paquetes", test_packet_loss);

    printf("\n");
    printf("Resultados: %d/%d pruebas pasadas\n", tests_passed, tests_passed + tests_failed);

    if (tests_failed > 0) {
        printf("Fallaron %d pruebas.\n", tests_failed);
        return 1;
    }

    printf("Todas las pruebas pasaron.\n");
    return 0;
}
