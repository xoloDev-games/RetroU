/*
 * Netplay module - Fase 1 modulo aislado de netplay
 *
 * Interfaz minima de transporte: send, recv, peer.
 * El netcode no sabe si hay TCP o UDP debajo.
 * Implementacion TCP real con prefijo de longitud de 4 bytes (big-endian)
 * para conservar los limites de mensaje sobre el flujo TCP.
 *
 * Compilacion (Wii U, toolchain):
 *   powerpc-eabi-gcc -c -O2 -mrvx -mabi=elf -I src
 *       -I /opt/devkitpro/portlibs/ppc/include
 *       src/netplay.cpp -o netplay.o
 */

#include "netplay.hpp"
#include <atomic>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#pragma comment(lib, "ws2_32.lib")
typedef SOCKET netplay_socket;
typedef int netplay_ssize_t;
#define NETPLAY_INVALID_SOCKET INVALID_SOCKET
#define NETPLAY_close_socket closesocket
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#ifdef __WUT__
#include <nsysnet/_socket.h>
#include <coreinit/time.h>
#include <coreinit/thread.h>
#endif
typedef int netplay_socket;
typedef ssize_t netplay_ssize_t;
#define NETPLAY_INVALID_SOCKET (-1)
#define NETPLAY_close_socket close
#endif

#include "netplay_socket_lib.hpp"
#ifdef RETROU_RETRONET
#include "netplay_retronet.hpp"
#include <memory>
#include <mutex>
#include <stdio.h>
#include <string>
#include <thread>
#include <vector>
#endif

#ifdef __WUT__
namespace retrou {
namespace netplay_socket_lib {

namespace {
std::atomic<int> g_socketLibRefs{0};
}

void acquire()
{
    if (g_socketLibRefs.fetch_add(1) == 0) {
        socket_lib_init();
    }
}

void release()
{
    const int previous = g_socketLibRefs.fetch_sub(1);
    if (previous <= 0) {
        g_socketLibRefs.store(0);
        return;
    }
    if (previous == 1) {
        socket_lib_finish();
    }
}

} /* namespace netplay_socket_lib */
} /* namespace retrou */
#endif

/*
 * Limites del transporte.
 */
#define NETPLAY_TX_BUFFER_SIZE 65536
#define NETPLAY_RX_MESSAGE_SIZE 8192
#define NETPLAY_HOST_IP_MAX 64
#define NETPLAY_RETRY_UPDATES 60

/*
 * Conexion TCP con un par remoto.
 */
typedef struct {
    netplay_socket fd;
    bool connecting;          /* connect() no bloqueante en curso */
    bool rx_have_message;     /* mensaje completo pendiente de entregar */
    uint8_t rx_header[4];
    size_t rx_header_len;
    size_t rx_expected;
    uint8_t rx_message[NETPLAY_RX_MESSAGE_SIZE];
    size_t rx_message_len;
    size_t rx_message_pos;
    uint8_t tx_buffer[NETPLAY_TX_BUFFER_SIZE];
    size_t tx_len;
    size_t tx_pos;
} netplay_connection;

/*
 * Estado interno del modulo.
 */
static struct {
    bool initialized;
    bool platform_ready;
    bool connected;           /* conexion TCP establecida con el par remoto */
    bool retronet;            /* transporte RetroNet activo (si RETROU_RETRONET) */
    int retry_updates;        /* espera antes de reintentar listen/connect */
    netplay_config config;
    char host_ip[NETPLAY_HOST_IP_MAX];
    netplay_state state;
    int input_delay;
    netplay_socket listen_fd;
    netplay_connection conn;
} netplay;

static netplay_log_fn g_netplay_logger = nullptr;

static bool g_retronet_external_active = false;
static char g_retronet_external_room[32] = {};
static char g_retronet_external_path[16] = "none";
static char g_retronet_external_error[160] = {};
static char g_retronet_external_status[160] = {};

void netplay_retronet_publish_external(bool active, const char *room, const char *path,
                                       const char *error, const char *status)
{
    g_retronet_external_active = active;
    snprintf(g_retronet_external_room, sizeof(g_retronet_external_room), "%s",
             room && room[0] ? room : "");
    snprintf(g_retronet_external_path, sizeof(g_retronet_external_path), "%s",
             path && path[0] ? path : "none");
    snprintf(g_retronet_external_error, sizeof(g_retronet_external_error), "%s",
             error ? error : "");
    snprintf(g_retronet_external_status, sizeof(g_retronet_external_status), "%s",
             status ? status : "");
}

#ifdef RETROU_RETRONET
static bool g_retronet_is_host = true;
static std::unique_ptr<retrou::netplay_retronet::Bridge> retronet_bridge;
static std::vector<uint8_t> retronet_rx_message;
static size_t retronet_rx_pos = 0;

struct RetronetQuickSearch {
    std::thread thread;
    std::atomic<bool> running{false};
    std::atomic<bool> finished{false};
    bool ok = false;
    int count = 0;
    netplay_room_info rooms[32];
    char error[200] = {};
    std::mutex mutex;
    ~RetronetQuickSearch() {
        if (thread.joinable()) thread.join();
    }
};
static RetronetQuickSearch retronet_search;

static const char *retronet_cstr(const std::string &value) {
    /* Sin thread_local (WUT/elf2rpl); solo se consulta desde el hilo de UI. */
    static char buffer[256];
    snprintf(buffer, sizeof(buffer), "%s", value.c_str());
    return buffer;
}

/* Mantiene socket_lib_init activo mientras una consulta HTTP/STUN de RetroNet
 * corre fuera de netplay_init (p. ej. Partida rapida en la biblioteca o el
 * preflight). Sin esto, tras netplay_cleanup() (socket_lib_finish en Cemu)
 * curl falla al instante con "Couldn't connect to server ... after 0 ms". */
struct RetronetSocketGuard {
    RetronetSocketGuard() { retrou::netplay_socket_lib::acquire(); }
    ~RetronetSocketGuard() { retrou::netplay_socket_lib::release(); }
};

static void retronet_log_cb(const char *message) {
    if (!g_netplay_logger || !message) return;
    char line[400];
    snprintf(line, sizeof(line), "%s %s", g_retronet_is_host ? "H" : "G", message);
    g_netplay_logger(line);
}
#endif

static void (*g_retronet_role_hook)(bool host) = nullptr;

void netplay_retronet_set_role_hook(void (*hook)(bool host))
{
    g_retronet_role_hook = hook;
}

void netplay_retronet_set_role(bool host)
{
#ifdef RETROU_RETRONET
    g_retronet_is_host = host;
#else
    (void)host;
#endif
    if (g_retronet_role_hook) g_retronet_role_hook(host);
}

void netplay_retronet_log_line(const char *message)
{
#ifdef RETROU_RETRONET
    retronet_log_cb(message);
#else
    (void)message;
#endif
}

void netplay_set_logger(netplay_log_fn logger)
{
    g_netplay_logger = logger;
}

static bool socket_is_valid(netplay_socket fd)
{
    return fd != NETPLAY_INVALID_SOCKET;
}

static void connection_reset(netplay_connection *conn)
{
    if (!conn) {
        return;
    }
    memset(conn, 0, sizeof(*conn));
    conn->fd = NETPLAY_INVALID_SOCKET;
}

static void connection_close(netplay_connection *conn)
{
    if (!conn) {
        return;
    }
    if (socket_is_valid(conn->fd)) {
        NETPLAY_close_socket(conn->fd);
    }
    connection_reset(conn);
}

static bool platform_socket_init(void)
{
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return false;
    }
#elif defined(__WUT__)
    retrou::netplay_socket_lib::acquire();
#endif
    return true;
}

static void platform_socket_cleanup(void)
{
#ifdef _WIN32
    WSACleanup();
#elif defined(__WUT__)
    retrou::netplay_socket_lib::release();
#endif
}

static void socket_set_nonblocking(netplay_socket fd)
{
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(fd, FIONBIO, &mode);
#elif defined(__WUT__)
    int mode = 1;
    setsockopt(fd, SOL_SOCKET, SO_NBIO, &mode, sizeof(mode));
#else
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) {
        fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    }
#endif
}

static void socket_set_nodelay(netplay_socket fd)
{
    int flag = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (const char *)&flag, sizeof(flag));
}

static netplay_ssize_t socket_send(netplay_socket fd, const void *data, size_t len)
{
#ifdef _WIN32
    return send(fd, (const char *)data, static_cast<int>(len), 0);
#else
    return send(fd, data, len, 0);
#endif
}

static netplay_ssize_t socket_recv(netplay_socket fd, void *data, size_t len)
{
#ifdef _WIN32
    return recv(fd, (char *)data, static_cast<int>(len), 0);
#else
    return recv(fd, data, len, 0);
#endif
}

static bool socket_error_would_block(void)
{
#ifdef _WIN32
    int error = WSAGetLastError();
    return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS || error == WSAEALREADY;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK;
#endif
}

static bool socket_error_connect_pending(void)
{
#ifdef _WIN32
    int error = WSAGetLastError();
    return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS ||
           error == WSAEALREADY || error == WSAEINVAL;
#else
    return errno == EINPROGRESS || errno == EWOULDBLOCK || errno == EAGAIN;
#endif
}

#ifndef __WUT__
static int socket_get_so_error(netplay_socket fd)
{
#ifdef _WIN32
    int error = 0;
    int optlen = sizeof(error);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, (char *)&error, &optlen) != 0) {
        return WSAGetLastError();
    }
    return error;
#else
    int error = 0;
    socklen_t optlen = sizeof(error);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &optlen) != 0) {
        return errno;
    }
    return error;
#endif
}
#endif

static bool socket_peer_ready(netplay_socket fd)
{
    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
#ifdef _WIN32
    int addrlen = sizeof(address);
#else
    socklen_t addrlen = sizeof(address);
#endif
    if (getpeername(fd, (struct sockaddr *)&address, &addrlen) != 0) {
        return false;
    }
#if defined(__WUT__) || defined(_WIN32)
    /* En Windows (y en Cemu, que hereda su semantica) getpeername() puede
     * devolver exito con la direccion remota aunque el connect() no bloqueante
     * siga pendiente o haya sido rechazado. Un send() de 0 bytes solo devuelve
     * 0 si el socket esta realmente conectado; asi no llamamos a
     * setsockopt(TCP_NODELAY) antes de tiempo (Cemu hace assert_dbg si el host
     * setsockopt falla). */
    if (socket_send(fd, "", 0) != 0) {
        return false;
    }
#endif
    return true;
}

static void platform_sleep_ms(int ms)
{
    if (ms <= 0) {
        return;
    }
#ifdef _WIN32
    Sleep((DWORD)ms);
#elif defined(__WUT__)
    OSSleepTicks(OSMillisecondsToTicks((uint32_t)ms));
#else
    usleep((useconds_t)ms * 1000u);
#endif
}

/*
 * Identificador del par remoto segun el rol local.
 */
static netplay_peer_id remote_peer_id(void)
{
    if (!netplay.initialized) {
        return NETPLAY_PEER_NONE;
    }
    return netplay.config.peer_id == NETPLAY_PEER_HOST ? NETPLAY_PEER_GUEST : NETPLAY_PEER_HOST;
}

static void connection_lost(void)
{
    connection_close(&netplay.conn);
    netplay.connected = false;
    netplay.retry_updates = NETPLAY_RETRY_UPDATES;
}

/*
 * Enviar los bytes pendientes del buffer de salida.
 */
static void flush_tx(void)
{
    if (!netplay.connected || !socket_is_valid(netplay.conn.fd)) {
        return;
    }

    while (netplay.conn.tx_pos < netplay.conn.tx_len) {
        size_t remaining = netplay.conn.tx_len - netplay.conn.tx_pos;
        netplay_ssize_t sent = socket_send(netplay.conn.fd,
                                           netplay.conn.tx_buffer + netplay.conn.tx_pos,
                                           remaining);
        if (sent > 0) {
            netplay.conn.tx_pos += static_cast<size_t>(sent);
            continue;
        }
        if (sent == 0) {
            break;
        }
        if (socket_error_would_block()) {
            break;
        }
        connection_lost();
        return;
    }

    if (netplay.conn.tx_pos >= netplay.conn.tx_len) {
        netplay.conn.tx_pos = 0;
        netplay.conn.tx_len = 0;
    } else if (netplay.conn.tx_pos > 0) {
        size_t remaining = netplay.conn.tx_len - netplay.conn.tx_pos;
        memmove(netplay.conn.tx_buffer,
                netplay.conn.tx_buffer + netplay.conn.tx_pos,
                remaining);
        netplay.conn.tx_len = remaining;
        netplay.conn.tx_pos = 0;
    }
}

/*
 * Leer del socket hasta completar un mensaje enmarcado.
 */
static void pump_rx(void)
{
    if (!netplay.connected || !socket_is_valid(netplay.conn.fd)) {
        return;
    }

    while (!netplay.conn.rx_have_message) {
        if (netplay.conn.rx_header_len < sizeof(netplay.conn.rx_header)) {
            size_t wanted = sizeof(netplay.conn.rx_header) - netplay.conn.rx_header_len;
            netplay_ssize_t received = socket_recv(netplay.conn.fd,
                                                   netplay.conn.rx_header + netplay.conn.rx_header_len,
                                                   wanted);
            if (received > 0) {
                netplay.conn.rx_header_len += static_cast<size_t>(received);
            } else if (received == 0) {
                connection_lost();
                return;
            } else if (socket_error_would_block()) {
                return;
            } else {
                connection_lost();
                return;
            }
        }

        if (netplay.conn.rx_header_len < sizeof(netplay.conn.rx_header)) {
            continue;
        }

        if (netplay.conn.rx_expected == 0) {
            uint32_t length = (static_cast<uint32_t>(netplay.conn.rx_header[0]) << 24) |
                              (static_cast<uint32_t>(netplay.conn.rx_header[1]) << 16) |
                              (static_cast<uint32_t>(netplay.conn.rx_header[2]) << 8) |
                              static_cast<uint32_t>(netplay.conn.rx_header[3]);
            if (length == 0 || length > NETPLAY_RX_MESSAGE_SIZE) {
                connection_lost();
                return;
            }
            netplay.conn.rx_expected = static_cast<size_t>(length);
            netplay.conn.rx_message_len = 0;
        }

        if (netplay.conn.rx_message_len < netplay.conn.rx_expected) {
            size_t wanted = netplay.conn.rx_expected - netplay.conn.rx_message_len;
            netplay_ssize_t received = socket_recv(netplay.conn.fd,
                                                   netplay.conn.rx_message +
                                                       netplay.conn.rx_message_len,
                                                   wanted);
            if (received > 0) {
                netplay.conn.rx_message_len += static_cast<size_t>(received);
                if (netplay.conn.rx_message_len >= netplay.conn.rx_expected) {
                    netplay.conn.rx_have_message = true;
                    netplay.conn.rx_message_pos = 0;
                    return;
                }
            } else if (received == 0) {
                connection_lost();
                return;
            } else if (socket_error_would_block()) {
                return;
            } else {
                connection_lost();
                return;
            }
        }
    }
}

static void mark_connected(void)
{
    netplay.conn.connecting = false;
    netplay.connected = true;
    netplay.retry_updates = 0;
    socket_set_nodelay(netplay.conn.fd);
}

static bool start_guest_connect(void)
{
    if (netplay.host_ip[0] == '\0' || netplay.config.host_port <= 0 ||
        netplay.config.host_port > 65535) {
        return false;
    }

    netplay_socket fd = socket(AF_INET, SOCK_STREAM, 0);
    if (!socket_is_valid(fd)) {
        return false;
    }

    socket_set_nonblocking(fd);

    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<uint16_t>(netplay.config.host_port));
    address.sin_addr.s_addr = inet_addr(netplay.host_ip);
    if (address.sin_addr.s_addr == INADDR_NONE) {
        NETPLAY_close_socket(fd);
        return false;
    }

    int result = connect(fd, (struct sockaddr *)&address, sizeof(address));
    if (result == 0) {
        connection_reset(&netplay.conn);
        netplay.conn.fd = fd;
        mark_connected();
        return true;
    }

    if (socket_error_connect_pending()) {
        connection_reset(&netplay.conn);
        netplay.conn.fd = fd;
        netplay.conn.connecting = true;
        return true;
    }

    NETPLAY_close_socket(fd);
    return false;
}

static bool start_host_listener(void)
{
    if (netplay.config.host_port <= 0 || netplay.config.host_port > 65535) {
        return false;
    }

    netplay_socket fd = socket(AF_INET, SOCK_STREAM, 0);
    if (!socket_is_valid(fd)) {
        return false;
    }

    int reuse = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&reuse, sizeof(reuse));
    socket_set_nonblocking(fd);

    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(static_cast<uint16_t>(netplay.config.host_port));

    if (bind(fd, (struct sockaddr *)&address, sizeof(address)) != 0 ||
        listen(fd, 1) != 0) {
        NETPLAY_close_socket(fd);
        return false;
    }

    netplay.listen_fd = fd;
    return true;
}

static void update_guest_connection(void)
{
    if (netplay.connected) {
        return;
    }

    if (netplay.conn.connecting) {
#ifdef __WUT__
        /* En Wii U/Cemu no usar getsockopt(SO_ERROR): Cemu aborta con un
         * SO_ERROR distinto de cero. getpeername distingue conectado de
         * pendiente/rechazado; si no conecta, el timeout de la sesion cierra
         * la espera a los 5 s. */
        if (socket_peer_ready(netplay.conn.fd)) {
            mark_connected();
        }
#else
        int error = socket_get_so_error(netplay.conn.fd);
        if (error != 0) {
            connection_lost();
            return;
        }
        if (socket_peer_ready(netplay.conn.fd)) {
            mark_connected();
        }
#endif
        return;
    }

    if (netplay.retry_updates > 0) {
        netplay.retry_updates--;
        return;
    }

    if (!start_guest_connect()) {
        netplay.retry_updates = NETPLAY_RETRY_UPDATES;
    }
}

static void update_host_connection(void)
{
    if (netplay.connected) {
        return;
    }

    if (!socket_is_valid(netplay.listen_fd)) {
        if (netplay.retry_updates > 0) {
            netplay.retry_updates--;
            return;
        }
        if (!start_host_listener()) {
            netplay.retry_updates = NETPLAY_RETRY_UPDATES;
        }
        return;
    }

    struct sockaddr_in peer_address;
    memset(&peer_address, 0, sizeof(peer_address));
#ifdef _WIN32
    int peer_length = sizeof(peer_address);
#else
    socklen_t peer_length = sizeof(peer_address);
#endif
    netplay_socket accepted = accept(netplay.listen_fd,
                                     (struct sockaddr *)&peer_address,
                                     &peer_length);
    if (socket_is_valid(accepted)) {
        connection_reset(&netplay.conn);
        netplay.conn.fd = accepted;
        socket_set_nonblocking(accepted);
        mark_connected();
    }
}

/*
 * Avanzar conexion, lectura y escritura sin bloquear.
 */
static void netplay_pump(void)
{
    if (!netplay.initialized) {
        return;
    }
#ifdef RETROU_RETRONET
    if (netplay.retronet) {
        return; /* el Bridge tiene su propio hilo de red */
    }
#endif

    if (netplay.config.peer_id == NETPLAY_PEER_HOST) {
        update_host_connection();
    } else {
        update_guest_connection();
    }

    if (netplay.connected) {
        flush_tx();
    }
    if (netplay.connected) {
        pump_rx();
    }
}

/*
 * Inicializar el modulo de netplay.
 */
bool netplay_init(const netplay_config *config)
{
    if (!config) {
        return false;
    }

    if (config->peer_id != NETPLAY_PEER_HOST && config->peer_id != NETPLAY_PEER_GUEST) {
        return false;
    }

    if (netplay.initialized || netplay.platform_ready) {
        netplay_cleanup();
    }

    memset(&netplay, 0, sizeof(netplay));
    netplay.listen_fd = NETPLAY_INVALID_SOCKET;
    netplay.conn.fd = NETPLAY_INVALID_SOCKET;

    memcpy(&netplay.config, config, sizeof(netplay_config));
    netplay.host_ip[0] = '\0';
    if (config->host_ip) {
        size_t length = strlen(config->host_ip);
        if (length >= sizeof(netplay.host_ip)) {
            length = sizeof(netplay.host_ip) - 1;
        }
        memcpy(netplay.host_ip, config->host_ip, length);
        netplay.host_ip[length] = '\0';
    }
    netplay.config.host_ip = netplay.host_ip;

    netplay.input_delay = config->input_delay;
    netplay.state = NETPLAY_STATE_OFF;

    if (!platform_socket_init()) {
        return false;
    }
    netplay.platform_ready = true;
    netplay.initialized = true;

#ifdef RETROU_RETRONET
    if (netplay.config.retronet && netplay.config.retronet_lobby[0] != '\0') {
        netplay_retronet_set_role(netplay.config.peer_id == NETPLAY_PEER_HOST);
        retrou::netplay_retronet::Config rcfg;
        rcfg.host = netplay.config.peer_id == NETPLAY_PEER_HOST;
        rcfg.lobbyUrl = netplay.config.retronet_lobby;
        rcfg.roomCode = netplay.config.retronet_room;
        rcfg.password = netplay.config.retronet_password;
        rcfg.username = netplay.config.username;
        rcfg.game = netplay.config.retronet_game;
        rcfg.system = netplay.config.retronet_system;
        rcfg.fingerprint = netplay.config.retronet_hash;
        rcfg.listed = netplay.config.retronet_listed;
        rcfg.forceRelay = netplay.config.retronet_force_relay;
        rcfg.log = &retronet_log_cb;
        rcfg.connectTimeoutMs = 4500;
        retronet_rx_message.clear();
        retronet_rx_pos = 0;
        retronet_bridge.reset(new retrou::netplay_retronet::Bridge());
        if (!retronet_bridge->start(rcfg, nullptr)) {
            retronet_bridge.reset();
            platform_socket_cleanup();
            netplay.platform_ready = false;
            netplay.initialized = false;
            return false;
        }
        netplay.retronet = true;
        netplay.connected = false;
        return true;
    }
#endif

    if (netplay.config.peer_id == NETPLAY_PEER_HOST) {
        if (!start_host_listener()) {
            netplay.retry_updates = NETPLAY_RETRY_UPDATES;
        }
    } else {
        if (!start_guest_connect()) {
            netplay.retry_updates = NETPLAY_RETRY_UPDATES;
        }
    }

    return true;
}

/*
 * Limpiar el modulo de netplay.
 */
void netplay_cleanup(void)
{
#ifdef RETROU_RETRONET
    netplay_retronet_search_cancel();
    if (retronet_bridge) {
        retronet_bridge->stop();
        retronet_bridge.reset();
    }
    retronet_rx_message.clear();
    retronet_rx_pos = 0;
#endif
    if (!netplay.initialized && !netplay.platform_ready) {
        netplay.listen_fd = NETPLAY_INVALID_SOCKET;
        netplay.conn.fd = NETPLAY_INVALID_SOCKET;
        return;
    }

    connection_close(&netplay.conn);
    if (socket_is_valid(netplay.listen_fd)) {
        NETPLAY_close_socket(netplay.listen_fd);
    }
    if (netplay.platform_ready) {
        platform_socket_cleanup();
    }

    memset(&netplay, 0, sizeof(netplay));
    netplay.listen_fd = NETPLAY_INVALID_SOCKET;
    netplay.conn.fd = NETPLAY_INVALID_SOCKET;
}

void netplay_drop_connection(void)
{
    if (!netplay.initialized) {
        return;
    }
    if (netplay.connected) {
        flush_tx();
    }
    connection_close(&netplay.conn);
    netplay.connected = false;
    netplay.retry_updates = 0;
}

bool netplay_probe_room(const char *host_ip, int host_port, int timeout_ms)
{
    if (!host_ip || host_ip[0] == '\0' || host_port <= 0 || host_port > 65535) {
        return false;
    }
    const bool ownPlatform = !netplay.platform_ready;
    if (ownPlatform && !platform_socket_init()) {
        return false;
    }

    bool ok = false;
    netplay_socket fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_is_valid(fd)) {
        socket_set_nonblocking(fd);
        struct sockaddr_in address;
        memset(&address, 0, sizeof(address));
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<uint16_t>(host_port));
        address.sin_addr.s_addr = inet_addr(host_ip);
        if (address.sin_addr.s_addr != INADDR_NONE) {
            int result = connect(fd, (struct sockaddr *)&address, sizeof(address));
            if (result == 0) {
                ok = true;
            } else if (socket_error_connect_pending()) {
                const int attempts = timeout_ms > 0 ? (timeout_ms + 19) / 20 : 1;
                for (int i = 0; i < attempts; ++i) {
                    if (socket_peer_ready(fd)) {
                        ok = true;
                        break;
                    }
                    if (i + 1 < attempts) {
                        platform_sleep_ms(20);
                    }
                }
            }
        }
        NETPLAY_close_socket(fd);
    }

    if (ownPlatform) {
        platform_socket_cleanup();
    }
    return ok;
}

/*
 * Avanzar el transporte sin bloquear.
 */
void netplay_update(void)
{
    netplay_pump();
}

bool netplay_local_ip(char *out, size_t out_cap)
{
    if (!out || out_cap < 8) {
        return false;
    }
    out[0] = '\0';
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return false;
    }
#elif defined(__WUT__)
    retrou::netplay_socket_lib::acquire();
#endif
    bool ok = false;
    netplay_socket fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (socket_is_valid(fd)) {
        struct sockaddr_in target;
        memset(&target, 0, sizeof(target));
        target.sin_family = AF_INET;
        target.sin_port = htons(53);
        target.sin_addr.s_addr = inet_addr("8.8.8.8");
        if (connect(fd, (struct sockaddr *)&target, sizeof(target)) == 0) {
            struct sockaddr_in local;
            memset(&local, 0, sizeof(local));
#ifdef _WIN32
            int local_len = sizeof(local);
#else
            socklen_t local_len = sizeof(local);
#endif
            if (getsockname(fd, (struct sockaddr *)&local, &local_len) == 0) {
                const char *ip = inet_ntoa(local.sin_addr);
                if (ip && ip[0] && strcmp(ip, "0.0.0.0") != 0 &&
                    strlen(ip) < out_cap) {
                    strcpy(out, ip);
                    ok = true;
                }
            }
        }
        NETPLAY_close_socket(fd);
    }
#ifdef _WIN32
    WSACleanup();
#elif defined(__WUT__)
    retrou::netplay_socket_lib::release();
#endif
    return ok;
}

/*
 * Enviar datos a un par.
 */
bool netplay_send(netplay_peer_id peer, const uint8_t *data, size_t len)
{
    if (!netplay.initialized || !data || len == 0 || len > NETPLAY_RX_MESSAGE_SIZE) {
        return false;
    }

#ifdef RETROU_RETRONET
    if (netplay.retronet) {
        if (!retronet_bridge || !retronet_bridge->connected()) {
            return false;
        }
        if (peer != NETPLAY_PEER_NONE && peer != remote_peer_id()) {
            return false;
        }
        return retronet_bridge->send(data, len);
    }
#endif

    netplay_pump();
    if (!netplay.connected) {
        return false;
    }

    if (peer != NETPLAY_PEER_NONE && peer != remote_peer_id()) {
        return false;
    }

    flush_tx();
    if (!netplay.connected) {
        return false;
    }

    if (netplay.conn.tx_pos > 0) {
        size_t remaining = netplay.conn.tx_len - netplay.conn.tx_pos;
        memmove(netplay.conn.tx_buffer,
                netplay.conn.tx_buffer + netplay.conn.tx_pos,
                remaining);
        netplay.conn.tx_len = remaining;
        netplay.conn.tx_pos = 0;
    }

    size_t frame_len = 4 + len;
    if (netplay.conn.tx_len + frame_len > NETPLAY_TX_BUFFER_SIZE) {
        return false;
    }

    size_t offset = netplay.conn.tx_len;
    netplay.conn.tx_buffer[offset] = static_cast<uint8_t>((len >> 24) & 0xFF);
    netplay.conn.tx_buffer[offset + 1] = static_cast<uint8_t>((len >> 16) & 0xFF);
    netplay.conn.tx_buffer[offset + 2] = static_cast<uint8_t>((len >> 8) & 0xFF);
    netplay.conn.tx_buffer[offset + 3] = static_cast<uint8_t>(len & 0xFF);
    memcpy(netplay.conn.tx_buffer + offset + 4, data, len);
    netplay.conn.tx_len += frame_len;

    flush_tx();
    return netplay.connected;
}

/*
 * Recibir datos de un par.
 */
size_t netplay_recv(netplay_peer_id *peer, uint8_t *buffer, size_t max_len)
{
    if (!netplay.initialized || !buffer || max_len == 0) {
        return 0;
    }

#ifdef RETROU_RETRONET
    if (netplay.retronet) {
        if (!retronet_bridge) {
            return 0;
        }
        if (retronet_rx_pos >= retronet_rx_message.size()) {
            retronet_rx_message.clear();
            retronet_rx_pos = 0;
            std::vector<uint8_t> message;
            if (!retronet_bridge->recv(message) || message.empty()) {
                return 0;
            }
            retronet_rx_message = std::move(message);
        }
        const size_t remaining = retronet_rx_message.size() - retronet_rx_pos;
        const size_t take = remaining < max_len ? remaining : max_len;
        memcpy(buffer, retronet_rx_message.data() + retronet_rx_pos, take);
        retronet_rx_pos += take;
        if (peer) {
            *peer = remote_peer_id();
        }
        if (retronet_rx_pos >= retronet_rx_message.size()) {
            retronet_rx_message.clear();
            retronet_rx_pos = 0;
        }
        return take;
    }
#endif

    netplay_pump();
    if (!netplay.connected || !netplay.conn.rx_have_message) {
        return 0;
    }

    size_t remaining = netplay.conn.rx_message_len - netplay.conn.rx_message_pos;
    size_t take = remaining < max_len ? remaining : max_len;
    memcpy(buffer, netplay.conn.rx_message + netplay.conn.rx_message_pos, take);
    netplay.conn.rx_message_pos += take;

    if (peer) {
        *peer = remote_peer_id();
    }

    if (netplay.conn.rx_message_pos >= netplay.conn.rx_message_len) {
        netplay.conn.rx_have_message = false;
        netplay.conn.rx_message_pos = 0;
        netplay.conn.rx_message_len = 0;
        netplay.conn.rx_expected = 0;
        netplay.conn.rx_header_len = 0;
    }

    return take;
}

/*
 * Obtener el estado de la sesion.
 */
netplay_state netplay_get_state(void)
{
    if (!netplay.initialized) {
        return NETPLAY_STATE_OFF;
    }

    return netplay.state;
}

/*
 * Establecer el estado de la sesion.
 */
void netplay_set_state(netplay_state state)
{
    if (!netplay.initialized) {
        return;
    }

    netplay.state = state;
}

/*
 * Obtener el identificador del par local.
 */
netplay_peer_id netplay_get_local_peer_id(void)
{
    if (!netplay.initialized) {
        return NETPLAY_PEER_NONE;
    }

    return netplay.config.peer_id;
}

/*
 * Comprobar si hay datos pendientes de recibir.
 */
bool netplay_has_data(void)
{
    if (!netplay.initialized) {
        return false;
    }

#ifdef RETROU_RETRONET
    if (netplay.retronet) {
        if (retronet_rx_pos < retronet_rx_message.size()) {
            return true;
        }
        return retronet_bridge && retronet_bridge->hasIncoming();
    }
#endif

    netplay_pump();
    return netplay.connected && netplay.conn.rx_have_message;
}

/*
 * Obtener el numero de pares conectados.
 */
int netplay_get_peer_count(void)
{
    if (!netplay.initialized) {
        return 0;
    }

#ifdef RETROU_RETRONET
    if (netplay.retronet) {
        return (retronet_bridge && retronet_bridge->connected()) ? 1 : 0;
    }
#endif

    netplay_pump();
    return netplay.connected ? 1 : 0;
}

/*
 * Comprobar si un par esta conectado.
 */
bool netplay_peer_is_connected(netplay_peer_id peer)
{
    if (!netplay.initialized) {
        return false;
    }

#ifdef RETROU_RETRONET
    if (netplay.retronet) {
        return peer == remote_peer_id() && retronet_bridge && retronet_bridge->connected();
    }
#endif

    netplay_pump();
    return netplay.connected && peer == remote_peer_id();
}

/*
 * Obtener el retraso de entrada actual en frames.
 */
int netplay_get_input_delay(void)
{
    if (!netplay.initialized) {
        return 0;
    }

    return netplay.input_delay;
}

/*
 * Establecer el retraso de entrada actual en frames.
 */
void netplay_set_input_delay(int delay)
{
    if (!netplay.initialized) {
        return;
    }

    if (delay < 0) {
        delay = 0;
    }
    if (delay > 10) {
        delay = 10;
    }

    netplay.input_delay = delay;
}

bool netplay_retronet_is_active(void)
{
#ifdef RETROU_RETRONET
    if (g_retronet_external_active) return true;
    return netplay.initialized && netplay.retronet && retronet_bridge != nullptr;
#else
    return g_retronet_external_active;
#endif
}

const char *netplay_retronet_room_code(void)
{
#ifdef RETROU_RETRONET
    if (g_retronet_external_active) return g_retronet_external_room;
    if (retronet_bridge) {
        return retronet_cstr(retronet_bridge->roomCode());
    }
#endif
    return g_retronet_external_active ? g_retronet_external_room : "";
}

const char *netplay_retronet_path(void)
{
#ifdef RETROU_RETRONET
    if (g_retronet_external_active) return g_retronet_external_path;
    if (retronet_bridge) {
        return retronet_cstr(retronet_bridge->pathKind());
    }
#endif
    return g_retronet_external_active ? g_retronet_external_path : "none";
}

const char *netplay_retronet_error(void)
{
#ifdef RETROU_RETRONET
    if (g_retronet_external_active) return g_retronet_external_error;
    if (retronet_bridge) {
        return retronet_cstr(retronet_bridge->lastError());
    }
#endif
    return g_retronet_external_active ? g_retronet_external_error : "";
}

const char *netplay_retronet_status(void)
{
#ifdef RETROU_RETRONET
    if (g_retronet_external_active) return g_retronet_external_status;
    if (retronet_bridge) {
        return retronet_cstr(retronet_bridge->status());
    }
#endif
    return g_retronet_external_active ? g_retronet_external_status : "";
}

#ifdef RETROU_RETRONET
static void fill_room_info(const retrou::retronet::RoomSummary &summary,
                           netplay_room_info *info)
{
    if (!info) {
        return;
    }
    memset(info, 0, sizeof(*info));
    snprintf(info->room_id, sizeof(info->room_id), "%s", summary.roomId.c_str());
    snprintf(info->system, sizeof(info->system), "%s", summary.system.c_str());
    snprintf(info->fingerprint, sizeof(info->fingerprint), "%s", summary.fingerprint.c_str());
    snprintf(info->game, sizeof(info->game), "%s", summary.game.c_str());
    snprintf(info->host_name, sizeof(info->host_name), "%s", summary.hostName.c_str());
    info->players = summary.players;
    info->max_players = summary.maxPlayers;
    info->password_required = summary.passwordRequired;
    info->listed = summary.listed;
}
#endif

bool netplay_retronet_probe_room(const char *lobby_url, const char *room_code,
                                 netplay_room_info *info,
                                 char *reason, size_t reason_cap)
{
    if (info) memset(info, 0, sizeof(*info));
    if (reason && reason_cap > 0) reason[0] = '\0';
#ifdef RETROU_RETRONET
    RetronetSocketGuard socketGuard;
    std::string error;
    retrou::retronet::RoomSummary summary;
    if (!retrou::netplay_retronet::probeRoom(lobby_url ? lobby_url : "",
                                             room_code ? room_code : "",
                                             &error, &summary, nullptr)) {
        if (reason && reason_cap > 0) {
            snprintf(reason, reason_cap, "%s", error.c_str());
        }
        return false;
    }
    fill_room_info(summary, info);
    return true;
#else
    (void)lobby_url;
    (void)room_code;
    if (reason && reason_cap > 0) {
        snprintf(reason, reason_cap, "%s", "RetroNet no disponible en este build");
    }
    return false;
#endif
}

int netplay_retronet_list_rooms(const char *lobby_url, const char *system,
                                const char *content_hash,
                                netplay_room_info *out, int max_rooms,
                                char *reason, size_t reason_cap)
{
    if (reason && reason_cap > 0) reason[0] = '\0';
#ifdef RETROU_RETRONET
    if (!out || max_rooms <= 0) return 0;
    RetronetSocketGuard socketGuard;
    std::string error;
    std::vector<retrou::retronet::RoomSummary> rooms;
    if (!retrou::netplay_retronet::listRooms(lobby_url ? lobby_url : "",
                                             system ? system : "",
                                             content_hash ? content_hash : "",
                                             &rooms, &error, nullptr)) {
        if (reason && reason_cap > 0) {
            snprintf(reason, reason_cap, "%s", error.c_str());
        }
        return -1;
    }
    int count = 0;
    for (const retrou::retronet::RoomSummary &summary : rooms) {
        if (count >= max_rooms) break;
        fill_room_info(summary, &out[count]);
        ++count;
    }
    return count;
#else
    (void)lobby_url;
    (void)system;
    (void)content_hash;
    (void)out;
    (void)max_rooms;
    if (reason && reason_cap > 0) {
        snprintf(reason, reason_cap, "%s", "RetroNet no disponible en este build");
    }
    return -1;
#endif
}

bool netplay_retronet_search_start(const char *lobby_url, const char *system,
                                   const char *content_hash)
{
#ifdef RETROU_RETRONET
    if (retronet_search.thread.joinable()) {
        retronet_search.thread.join();
    }
    {
        std::lock_guard<std::mutex> lock(retronet_search.mutex);
        retronet_search.ok = false;
        retronet_search.count = 0;
        retronet_search.error[0] = '\0';
    }
    retronet_search.running = true;
    retronet_search.finished = false;
    const std::string lobby = lobby_url ? lobby_url : "";
    const std::string sys = system ? system : "";
    const std::string hash = content_hash ? content_hash : "";
    try {
        retronet_search.thread = std::thread([lobby, sys, hash]() {
            netplay_room_info rooms[32];
            char reason[200] = {};
            const int count = netplay_retronet_list_rooms(
                lobby.c_str(), sys.c_str(), hash.c_str(), rooms, 32,
                reason, sizeof(reason));
            std::lock_guard<std::mutex> lock(retronet_search.mutex);
            if (count < 0) {
                retronet_search.ok = false;
                retronet_search.count = 0;
                snprintf(retronet_search.error, sizeof(retronet_search.error),
                         "%s", reason[0] ? reason : "No se pudo consultar el lobby");
            } else {
                retronet_search.ok = true;
                retronet_search.count = count > 32 ? 32 : count;
                if (retronet_search.count > 0) {
                    memcpy(retronet_search.rooms, rooms,
                           sizeof(netplay_room_info) * size_t(retronet_search.count));
                }
            }
            retronet_search.running = false;
            retronet_search.finished = true;
        });
    } catch (...) {
        retronet_search.running = false;
        retronet_search.finished = true;
        return false;
    }
    return true;
#else
    (void)lobby_url;
    (void)system;
    (void)content_hash;
    return false;
#endif
}

bool netplay_retronet_search_pending(void)
{
#ifdef RETROU_RETRONET
    return retronet_search.running.load();
#else
    return false;
#endif
}

int netplay_retronet_search_finish(netplay_room_info *out, int max_rooms,
                                   char *reason, size_t reason_cap)
{
    if (reason && reason_cap > 0) reason[0] = '\0';
#ifdef RETROU_RETRONET
    if (retronet_search.thread.joinable()) {
        retronet_search.thread.join();
    }
    std::lock_guard<std::mutex> lock(retronet_search.mutex);
    if (!retronet_search.ok) {
        if (reason && reason_cap > 0) {
            snprintf(reason, reason_cap, "%s",
                     retronet_search.error[0] ? retronet_search.error
                                              : "No se pudo consultar el lobby");
        }
        return -1;
    }
    if (!out || max_rooms <= 0) return 0;
    int count = retronet_search.count;
    if (count > max_rooms) count = max_rooms;
    if (count > 0) {
        memcpy(out, retronet_search.rooms, sizeof(netplay_room_info) * size_t(count));
    }
    return count;
#else
    (void)out;
    (void)max_rooms;
    return -1;
#endif
}

void netplay_retronet_search_cancel(void)
{
#ifdef RETROU_RETRONET
    if (retronet_search.thread.joinable()) {
        retronet_search.thread.join();
    }
    std::lock_guard<std::mutex> lock(retronet_search.mutex);
    retronet_search.running = false;
    retronet_search.finished = false;
    retronet_search.ok = false;
    retronet_search.count = 0;
    retronet_search.error[0] = '\0';
#endif
}
