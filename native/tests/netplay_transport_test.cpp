/*
 * netplay_transport_test.cpp - Fase 1.10 prueba de transporte TCP real
 *
 * Lanza dos procesos hijos (host y guest) que usan el modulo de netplay
 * sobre 127.0.0.1 y valida:
 *   - listen/accept y connect sin bloqueo
 *   - envio y recepcion de mensajes en ambos sentidos
 *   - mensaje mayor que el buffer de recepcion entregado en fragmentos
 *   - desconexion y limpieza sin bloquear
 *
 * Compilacion (MSVC, host):
 *   cl /O2 /std:c++17 /EHsc /W4 /I native\src
 *       native\tests\netplay_transport_test.cpp
 *       native\src\netplay.cpp
 *       /Fo:native\build\ /Fe:native\build\netplay-transport-test.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "netplay.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <process.h>
#else
#include <unistd.h>
#endif

static const unsigned long kTimeoutMs = 8000;

static unsigned long now_ms(void)
{
#ifdef _WIN32
    return GetTickCount();
#else
    return 0;
#endif
}

static void sleep_ms(unsigned long ms)
{
#ifdef _WIN32
    Sleep(ms);
#else
    (void)ms;
#endif
}

static bool wait_connected(netplay_peer_id remote, unsigned long start)
{
    while (now_ms() - start < kTimeoutMs) {
        netplay_update();
        if (netplay_peer_is_connected(remote)) {
            return true;
        }
        sleep_ms(2);
    }
    return false;
}

static bool send_message(netplay_peer_id peer, const uint8_t *data, size_t len)
{
    unsigned long start = now_ms();
    while (now_ms() - start < kTimeoutMs) {
        if (netplay_send(peer, data, len)) {
            return true;
        }
        if (!netplay_peer_is_connected(peer)) {
            sleep_ms(2);
        }
    }
    return false;
}

static bool recv_exact(netplay_peer_id expected_peer, uint8_t *buffer,
                       size_t len, size_t chunk)
{
    unsigned long start = now_ms();
    size_t got = 0;
    while (got < len && now_ms() - start < kTimeoutMs) {
        netplay_peer_id peer = NETPLAY_PEER_NONE;
        size_t want = len - got;
        if (chunk > 0 && want > chunk) {
            want = chunk;
        }
        size_t received = netplay_recv(&peer, buffer + got, want);
        if (received > 0) {
            if (peer != expected_peer) {
                fprintf(stderr, "peer inesperado: %u\n", (unsigned)peer);
                return false;
            }
            got += received;
        } else {
            sleep_ms(2);
        }
    }
    return got == len;
}

static int run_host(int port)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_HOST;
    config.host_ip = "127.0.0.1";
    config.host_port = port;
    config.input_delay = 2;

    if (!netplay_init(&config)) {
        fprintf(stderr, "host: netplay_init fallo\n");
        return 1;
    }
    if (netplay_get_local_peer_id() != NETPLAY_PEER_HOST) {
        fprintf(stderr, "host: peer id incorrecto\n");
        netplay_cleanup();
        return 1;
    }

    unsigned long start = now_ms();
    if (!wait_connected(NETPLAY_PEER_GUEST, start)) {
        fprintf(stderr, "host: timeout esperando guest\n");
        netplay_cleanup();
        return 1;
    }
    if (netplay_get_peer_count() != 1 ||
        !netplay_peer_is_connected(NETPLAY_PEER_GUEST) ||
        netplay_peer_is_connected(NETPLAY_PEER_HOST)) {
        fprintf(stderr, "host: estado de pares incorrecto\n");
        netplay_cleanup();
        return 1;
    }

    const char *hello = "HOLA-DESDE-GUEST";
    uint8_t buffer[128];
    if (!recv_exact(NETPLAY_PEER_GUEST, buffer, strlen(hello), 0) ||
        memcmp(buffer, hello, strlen(hello)) != 0) {
        fprintf(stderr, "host: no recibio saludo de guest\n");
        netplay_cleanup();
        return 1;
    }

    const char *response = "HOLA-DESDE-HOST-0123456789";
    if (!send_message(NETPLAY_PEER_GUEST, (const uint8_t *)response, strlen(response))) {
        fprintf(stderr, "host: no pudo enviar respuesta\n");
        netplay_cleanup();
        return 1;
    }

    uint8_t large[5000];
    for (size_t i = 0; i < sizeof(large); i++) {
        large[i] = (uint8_t)((i * 37u + 11u) & 0xFFu);
    }
    if (!send_message(NETPLAY_PEER_GUEST, large, sizeof(large))) {
        fprintf(stderr, "host: no pudo enviar mensaje grande\n");
        netplay_cleanup();
        return 1;
    }

    const char *bye = "BYE";
    if (!recv_exact(NETPLAY_PEER_GUEST, buffer, strlen(bye), 0) ||
        memcmp(buffer, bye, strlen(bye)) != 0) {
        fprintf(stderr, "host: no recibio despedida\n");
        netplay_cleanup();
        return 1;
    }

    netplay_cleanup();
    printf("  host: OK\n");
    return 0;
}

static int run_guest(int port)
{
    netplay_config config;
    memset(&config, 0, sizeof(config));
    config.peer_id = NETPLAY_PEER_GUEST;
    config.host_ip = "127.0.0.1";
    config.host_port = port;
    config.input_delay = 1;

    if (!netplay_init(&config)) {
        fprintf(stderr, "guest: netplay_init fallo\n");
        return 1;
    }
    if (netplay_get_local_peer_id() != NETPLAY_PEER_GUEST) {
        fprintf(stderr, "guest: peer id incorrecto\n");
        netplay_cleanup();
        return 1;
    }

    unsigned long start = now_ms();
    if (!wait_connected(NETPLAY_PEER_HOST, start)) {
        fprintf(stderr, "guest: timeout conectando con host\n");
        netplay_cleanup();
        return 1;
    }
    if (netplay_get_peer_count() != 1 ||
        !netplay_peer_is_connected(NETPLAY_PEER_HOST) ||
        netplay_peer_is_connected(NETPLAY_PEER_GUEST)) {
        fprintf(stderr, "guest: estado de pares incorrecto\n");
        netplay_cleanup();
        return 1;
    }

    const char *hello = "HOLA-DESDE-GUEST";
    if (!send_message(NETPLAY_PEER_HOST, (const uint8_t *)hello, strlen(hello))) {
        fprintf(stderr, "guest: no pudo enviar saludo\n");
        netplay_cleanup();
        return 1;
    }

    const char *response = "HOLA-DESDE-HOST-0123456789";
    uint8_t buffer[128];
    if (!recv_exact(NETPLAY_PEER_HOST, buffer, strlen(response), 0) ||
        memcmp(buffer, response, strlen(response)) != 0) {
        fprintf(stderr, "guest: no recibio respuesta\n");
        netplay_cleanup();
        return 1;
    }

    uint8_t large[5000];
    for (size_t i = 0; i < sizeof(large); i++) {
        large[i] = (uint8_t)((i * 37u + 11u) & 0xFFu);
    }
    uint8_t received[5000];
    if (!recv_exact(NETPLAY_PEER_HOST, received, sizeof(received), 256) ||
        memcmp(received, large, sizeof(large)) != 0) {
        fprintf(stderr, "guest: mensaje grande incorrecto o incompleto\n");
        netplay_cleanup();
        return 1;
    }

    const char *bye = "BYE";
    if (!send_message(NETPLAY_PEER_HOST, (const uint8_t *)bye, strlen(bye))) {
        fprintf(stderr, "guest: no pudo enviar despedida\n");
        netplay_cleanup();
        return 1;
    }
    sleep_ms(50);

    netplay_cleanup();
    printf("  guest: OK\n");
    return 0;
}

#ifdef _WIN32
static int wait_child(intptr_t handle)
{
    int status = -1;
    if (_cwait(&status, handle, 0) == -1) {
        return -1;
    }
    return status;
}
#endif

int main(int argc, char **argv)
{
    if (argc >= 3 && strcmp(argv[1], "host") == 0) {
        return run_host(atoi(argv[2]));
    }
    if (argc >= 3 && strcmp(argv[1], "guest") == 0) {
        return run_guest(atoi(argv[2]));
    }

    printf("Fase 1.10 - Prueba de transporte TCP real (loopback)\n");
    printf("===================================================\n\n");

#ifdef _WIN32
    char self[MAX_PATH];
    DWORD self_len = GetModuleFileNameA(NULL, self, MAX_PATH);
    if (self_len == 0 || self_len >= MAX_PATH) {
        fprintf(stderr, "No se pudo obtener la ruta del ejecutable\n");
        return 1;
    }

    int port = 45000 + (int)(GetTickCount() % 10000u);
    char port_text[16];
    snprintf(port_text, sizeof(port_text), "%d", port);

    intptr_t host = _spawnl(_P_NOWAIT, self, self, "host", port_text, (char *)NULL);
    if (host == -1) {
        fprintf(stderr, "No se pudo lanzar el proceso host\n");
        return 1;
    }
    sleep_ms(200);

    intptr_t guest = _spawnl(_P_NOWAIT, self, self, "guest", port_text, (char *)NULL);
    if (guest == -1) {
        fprintf(stderr, "No se pudo lanzar el proceso guest\n");
        return 1;
    }

    int guest_status = wait_child(guest);
    int host_status = wait_child(host);

    printf("\n");
    if (guest_status == 0 && host_status == 0) {
        printf("Resultados: host y guest OK\n");
        printf("Todas las pruebas pasaron.\n");
        return 0;
    }
    printf("Fallo: host=%d guest=%d\n", host_status, guest_status);
    return 1;
#else
    printf("Esta prueba de loopback requiere Windows (spawn de procesos).\n");
    return 0;
#endif
}
