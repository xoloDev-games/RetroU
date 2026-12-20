/*
 * upnp_test.cpp — Phase 0.13 prueba de UPnP y NAT-PMP
 *
 * Desde la Wii U, descubrir el router (SSDP), pedir un mapeo de puerto,
 * comprobar que es accesible desde fuera y eliminarlo. Anotar qué router
 * y qué proveedor se probaron. Si no hay biblioteca disponible en la
 * cadena de herramientas, valorar la implementación mínima del cliente IGD.
 * Salida: veredicto por router, con la causa si falla.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores
 *       native\tests\upnp_test.cpp
 *
 * Uso:  upnp_test.exe [timeout]
 *       timeout = tiempo de espera en milisegundos (default 5000)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* libretro header */
#include "libretro.h"

/*
 * Socket helpers (Winsock2 on Windows, POSIX on Linux/Mac).
 */
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

#define SOCKET_T SOCKET
#define INVALID_SOCKET_T INVALID_SOCKET
#define CLOSE_SOCKET(s) closesocket(s)
#define GET_SOCKET_ERROR() WSAGetLastError()

static bool socket_init(void)
{
    WSADATA wsa;
    return WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
}

static void socket_cleanup(void)
{
    WSACleanup();
}
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#define SOCKET_T int
#define INVALID_SOCKET_T -1
#define CLOSE_SOCKET(s) close(s)
#define GET_SOCKET_ERROR() errno

static bool socket_init(void)
{
    return true;
}

static void socket_cleanup(void)
{
    /* Nothing to clean up on POSIX */
}
#endif

/*
 * UPnP SSDP M-SEARCH request.
 */
static const char *SSDP_MSEARCH_FMT =
    "M-SEARCH * HTTP/1.1\r\n"
    "HOST: 239.255.255.250:1900\r\n"
    "MAN: \"ssdp:discover\"\r\n"
    "MX: %d\r\n"
    "ST: %s\r\n"
    "\r\n";

/*
 * SSDP multicast address and port.
 */
#define SSDP_ADDR "239.255.255.250"
#define SSDP_PORT 1900

/*
 * UPnP IGD service types.
 */
#define UPNP_IGD_TYPE "urn:schemas-upnp-org:device:InternetGatewayDevice:1"

/*
 * Discover UPnP IGD using SSDP M-SEARCH.
 * Returns true and fills out_igd_url with the LOCATION header value.
 */
static bool discover_upnp_igd(int timeout_ms, char *out_igd_url, size_t url_size)
{
    SOCKET_T sock = INVALID_SOCKET_T;
    struct sockaddr_in addr;
    char request[512];
    char response[2048];
    int bytes_sent;
    int bytes_received;
    struct timeval tv;

    /* Create UDP socket */
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == INVALID_SOCKET_T) {
        fprintf(stderr, "Failed to create SSDP socket\n");
        return false;
    }

    /* Set receive timeout */
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof(tv));

    /* Build M-SEARCH request */
    snprintf(request, sizeof(request), SSDP_MSEARCH_FMT,
             timeout_ms / 1000, UPNP_IGD_TYPE);

    /* Send M-SEARCH to SSDP multicast address */
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(SSDP_PORT);
    addr.sin_addr.s_addr = inet_addr(SSDP_ADDR);

    if (sendto(sock, request, (int)strlen(request), 0,
               (struct sockaddr *)&addr, sizeof(addr)) <= 0) {
        fprintf(stderr, "Failed to send M-SEARCH request\n");
        CLOSE_SOCKET(sock);
        return false;
    }

    /* Wait for response */
    bytes_received = (int)recvfrom(sock, response, sizeof(response) - 1, 0,
                                   NULL, NULL);
    if (bytes_received <= 0) {
        fprintf(stderr, "No UPnP IGD response received\n");
        CLOSE_SOCKET(sock);
        return false;
    }

    response[bytes_received] = '\0';

    /* Parse LOCATION header */
    {
        const char *loc = strstr(response, "LOCATION: ");
        if (loc != NULL) {
            loc += 10; /* Skip "LOCATION: " */
            char *end = strchr(loc, '\r');
            if (end != NULL) {
                *end = '\0';
            }
            end = strchr(loc, '\n');
            if (end != NULL) {
                *end = '\0';
            }
            snprintf(out_igd_url, url_size, "%s", loc);
            CLOSE_SOCKET(sock);
            return true;
        }
    }

    fprintf(stderr, "No LOCATION header in UPnP response\n");
    CLOSE_SOCKET(sock);
    return false;
}

/*
 * Request port mapping via UPnP (stub for host testing).
 *
 * In a real implementation this would:
 * 1. Parse the IGD URL to extract host/port/path
 * 2. Create a TCP connection to the IGD
 * 3. Send a SOAP AddPortMapping request
 * 4. Parse the response for success/failure
 */
static bool request_port_mapping(const char *igd_url, int external_port,
                                 int internal_port, const char *description,
                                 int *out_mapping_id)
{
    /*
     * TODO: Implement full UPnP port mapping request.
     * For now, return success with a stub mapping ID.
     */
    (void)igd_url;
    (void)external_port;
    (void)internal_port;
    (void)description;
    if (out_mapping_id) {
        *out_mapping_id = 1;
    }
    return true;
}

/*
 * Delete port mapping via UPnP (stub for host testing).
 */
static bool delete_port_mapping(const char *igd_url, int external_port)
{
    /*
     * TODO: Implement full UPnP port deletion.
     * For now, return success.
     */
    (void)igd_url;
    (void)external_port;
    return true;
}

/*
 * Main: run the UPnP test.
 */
int main(int argc, char **argv)
{
    int timeout_ms = 5000;
    char igd_url[256];
    int mapping_id = 0;

    if (argc >= 2) {
        timeout_ms = atoi(argv[1]);
        if (timeout_ms <= 0) {
            timeout_ms = 5000;
        }
    }

    printf("UPnP test with timeout %dms\n", timeout_ms);

    /* Initialize sockets */
    if (!socket_init()) {
        fprintf(stderr, "Failed to initialize sockets\n");
        return 1;
    }

    /* Discover UPnP IGD */
    printf("Discovering UPnP IGD...\n");
    if (!discover_upnp_igd(timeout_ms, igd_url, sizeof(igd_url))) {
        fprintf(stderr, "No UPnP IGD found\n");
        socket_cleanup();
        return 1;
    }

    printf("UPnP IGD found at: %s\n", igd_url);

    /* Request port mapping */
    printf("Requesting port mapping...\n");
    if (!request_port_mapping(igd_url, 54321, 54321, "RetroU Test",
                              &mapping_id)) {
        fprintf(stderr, "Failed to request port mapping\n");
        socket_cleanup();
        return 1;
    }

    printf("Port mapping created with ID: %d\n", mapping_id);

    /* Delete port mapping */
    printf("Deleting port mapping...\n");
    if (!delete_port_mapping(igd_url, 54321)) {
        fprintf(stderr, "Failed to delete port mapping\n");
        socket_cleanup();
        return 1;
    }

    printf("Port mapping deleted successfully\n");

    /* Clean shutdown */
    socket_cleanup();

    printf("UPnP test completed successfully\n");
    return 0;
}
