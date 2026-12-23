/*
 * netplay_nat.cpp - Fase 5: cliente minimo UPnP IGD y NAT-PMP.
 */

#include "netplay_nat.hpp"
#include "netplay_socket_lib.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef _WINSOCK_DEPRECATED_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET nat_socket;
#define NAT_INVALID_SOCKET INVALID_SOCKET
#define NAT_CLOSE closesocket
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#ifdef __WUT__
#include <nsysnet/_socket.h>
#include <coreinit/time.h>
#include <coreinit/thread.h>
#endif
typedef int nat_socket;
#define NAT_INVALID_SOCKET (-1)
#define NAT_CLOSE close
#endif

namespace retrou {
namespace netplay_nat {

namespace {

typedef signed int nat_ssize;

uint64_t now_ms()
{
#ifdef _WIN32
    return GetTickCount64();
#elif defined(__WUT__)
    return OSTicksToMilliseconds(OSGetSystemTime());
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return static_cast<uint64_t>(ts.tv_sec) * 1000ull +
           static_cast<uint64_t>(ts.tv_nsec / 1000000u);
#endif
}

void sleep_ms(int ms)
{
    if (ms <= 0) {
        return;
    }
#ifdef _WIN32
    Sleep(static_cast<DWORD>(ms));
#elif defined(__WUT__)
    OSTime ticks = OSMillisecondsToTicks(static_cast<uint32_t>(ms));
    OSSleepTicks(ticks > 0 ? ticks : 1);
#else
    usleep(static_cast<useconds_t>(ms) * 1000u);
#endif
}

bool socket_error_would_block()
{
#ifdef _WIN32
    int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS || e == WSAEALREADY;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK ||
           errno == EINPROGRESS;
#endif
}

int last_socket_error()
{
#ifdef _WIN32
    return WSAGetLastError();
#else
    return errno;
#endif
}

bool platform_socket_init()
{
#ifdef _WIN32
    WSADATA wsa;
    return WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
#elif defined(__WUT__)
    /* Comparte la referencia con netplay_init()/netplay_local_ip() para que
     * un finish intermedio no desactive los sockets globales en Cemu. */
    retrou::netplay_socket_lib::acquire();
    return true;
#else
    return true;
#endif
}

void platform_socket_cleanup()
{
#ifdef _WIN32
    WSACleanup();
#elif defined(__WUT__)
    retrou::netplay_socket_lib::release();
#endif
}

void socket_set_nonblocking(nat_socket fd)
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

nat_ssize net_send(nat_socket fd, const void *data, size_t len)
{
#ifdef _WIN32
    return send(fd, static_cast<const char *>(data),
                static_cast<int>(len), 0);
#else
    return send(fd, data, len, 0);
#endif
}

nat_ssize net_recv(nat_socket fd, void *data, size_t len)
{
#ifdef _WIN32
    return recv(fd, static_cast<char *>(data), static_cast<int>(len), 0);
#else
    return recv(fd, data, len, 0);
#endif
}

nat_ssize net_sendto(nat_socket fd, const void *data, size_t len,
                     const struct sockaddr_in *to)
{
#ifdef _WIN32
    return sendto(fd, static_cast<const char *>(data),
                  static_cast<int>(len), 0,
                  reinterpret_cast<const struct sockaddr *>(to),
                  sizeof(*to));
#else
    return sendto(fd, data, len, 0,
                  reinterpret_cast<const struct sockaddr *>(to), sizeof(*to));
#endif
}

nat_ssize net_recvfrom(nat_socket fd, void *data, size_t len,
                       struct sockaddr_in *from)
{
#ifdef _WIN32
    int from_len = sizeof(*from);
    return recvfrom(fd, static_cast<char *>(data), static_cast<int>(len), 0,
                    reinterpret_cast<struct sockaddr *>(from), &from_len);
#else
    socklen_t from_len = sizeof(*from);
    return recvfrom(fd, data, len, 0,
                    reinterpret_cast<struct sockaddr *>(from), &from_len);
#endif
}

bool cancelled(const std::atomic<bool> *cancel)
{
    return cancel && cancel->load();
}

bool socket_peer_connected(nat_socket fd)
{
#ifdef _WIN32
    fd_set write_fds;
    fd_set except_fds;
    FD_ZERO(&write_fds);
    FD_ZERO(&except_fds);
    FD_SET(fd, &write_fds);
    FD_SET(fd, &except_fds);
    struct timeval tv;
    tv.tv_sec = 0;
    tv.tv_usec = 0;
    int ready = select(0, nullptr, &write_fds, &except_fds, &tv);
    if (ready <= 0 || FD_ISSET(fd, &except_fds)) {
        return false;
    }
    int error = 0;
    int optlen = sizeof(error);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR,
                   reinterpret_cast<char *>(&error), &optlen) != 0) {
        return false;
    }
    if (error != 0) {
        return false;
    }
#elif defined(__WUT__)
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    socklen_t len = sizeof(addr);
    if (getpeername(fd, reinterpret_cast<struct sockaddr *>(&addr), &len) != 0) {
        return false;
    }
    /* Cemu puede devolver exito en getpeername con connect pendiente; un
     * send de 0 bytes solo devuelve 0 con conexion real. */
    if (send(fd, "", 0, 0) != 0) {
        return false;
    }
#else
    int error = 0;
    socklen_t optlen = sizeof(error);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &optlen) != 0) {
        return false;
    }
    if (error != 0) {
        return false;
    }
#endif
    return true;
}

bool connect_with_timeout(nat_socket fd, const struct sockaddr_in &addr,
                          uint64_t deadline, const std::atomic<bool> *cancel)
{
    int result = connect(fd,
                         reinterpret_cast<const struct sockaddr *>(&addr),
                         sizeof(addr));
    if (result == 0) {
        return true;
    }
    if (!socket_error_would_block()) {
        return false;
    }
    while (now_ms() < deadline) {
        if (cancelled(cancel)) {
            return false;
        }
        if (socket_peer_connected(fd)) {
            return true;
        }
        sleep_ms(5);
    }
    return false;
}

bool send_all(nat_socket fd, const char *data, size_t len,
              uint64_t deadline, const std::atomic<bool> *cancel)
{
    size_t sent = 0;
    while (sent < len) {
        if (cancelled(cancel) || now_ms() >= deadline) {
            return false;
        }
        nat_ssize n = net_send(fd, data + sent, len - sent);
        if (n > 0) {
            sent += static_cast<size_t>(n);
            continue;
        }
        if (n == 0) {
            return false;
        }
        if (!socket_error_would_block()) {
            return false;
        }
        sleep_ms(5);
    }
    return true;
}

std::string lower_copy(const std::string &in)
{
    std::string out = in;
    for (char &c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

std::string trim_copy(const std::string &in)
{
    size_t a = 0;
    size_t b = in.size();
    while (a < b && std::isspace(static_cast<unsigned char>(in[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(in[b - 1]))) --b;
    return in.substr(a, b - a);
}

bool starts_with_ci(const std::string &text, size_t pos, const char *needle)
{
    size_t n = strlen(needle);
    if (pos + n > text.size()) {
        return false;
    }
    for (size_t i = 0; i < n; ++i) {
        if (std::tolower(static_cast<unsigned char>(text[pos + i])) !=
            std::tolower(static_cast<unsigned char>(needle[i]))) {
            return false;
        }
    }
    return true;
}

size_t find_ci(const std::string &text, const std::string &needle,
               size_t start = 0)
{
    if (needle.empty()) {
        return start <= text.size() ? start : std::string::npos;
    }
    for (size_t i = start; i + needle.size() <= text.size(); ++i) {
        if (starts_with_ci(text, i, needle.c_str())) {
            return i;
        }
    }
    return std::string::npos;
}

std::string decode_xml_entities(const std::string &in)
{
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size();) {
        if (in[i] == '&') {
            size_t semi = in.find(';', i + 1);
            if (semi != std::string::npos && semi - i <= 10) {
                std::string ent = in.substr(i + 1, semi - i - 1);
                if (ent == "amp") out += '&';
                else if (ent == "lt") out += '<';
                else if (ent == "gt") out += '>';
                else if (ent == "quot") out += '"';
                else if (ent == "apos") out += '\'';
                else {
                    out.append(in, i, semi - i + 1);
                }
                i = semi + 1;
                continue;
            }
        }
        out += in[i++];
    }
    return out;
}

std::string xml_escape(const std::string &in)
{
    std::string out;
    out.reserve(in.size());
    for (char c : in) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&apos;"; break;
        default: out += c; break;
        }
    }
    return out;
}

bool find_tag_ci(const std::string &xml, const std::string &tag,
                 std::string *value, size_t start = 0)
{
    if (!value) {
        return false;
    }
    std::string open = "<" + tag;
    size_t pos = start;
    while ((pos = find_ci(xml, open, pos)) != std::string::npos) {
        size_t after = pos + open.size();
        if (after >= xml.size()) {
            return false;
        }
        char c = xml[after];
        if (c != '>' && c != '/' && !std::isspace(static_cast<unsigned char>(c))) {
            pos = after;
            continue;
        }
        size_t close_bracket = xml.find('>', after);
        if (close_bracket == std::string::npos) {
            return false;
        }
        std::string close = "</" + tag;
        size_t end = find_ci(xml, close, close_bracket + 1);
        if (end == std::string::npos) {
            return false;
        }
        *value = decode_xml_entities(trim_copy(
            xml.substr(close_bracket + 1, end - close_bracket - 1)));
        return true;
    }
    return false;
}

struct Url {
    std::string host;
    int port = 80;
    std::string path = "/";
    bool valid = false;
};

Url parse_http_url(const std::string &url)
{
    Url out;
    std::string lower = lower_copy(url);
    if (lower.compare(0, 7, "http://") != 0) {
        return out;
    }
    size_t auth_start = 7;
    size_t slash = url.find('/', auth_start);
    std::string authority = slash == std::string::npos
                                ? url.substr(auth_start)
                                : url.substr(auth_start, slash - auth_start);
    if (authority.empty()) {
        return out;
    }
    size_t colon = authority.rfind(':');
    std::string host = authority;
    int port = 80;
    if (colon != std::string::npos && authority.find(':') == colon) {
        host = authority.substr(0, colon);
        int parsed = atoi(authority.substr(colon + 1).c_str());
        if (parsed <= 0 || parsed > 65535) {
            return out;
        }
        port = parsed;
    }
    if (host.empty() || host.find_first_of(" /\\") != std::string::npos) {
        return out;
    }
    // Remove brackets on IPv6 just in case; UPnP normally uses IPv4.
    if (host.size() >= 2 && host.front() == '[' && host.back() == ']') {
        host = host.substr(1, host.size() - 2);
    }
    out.host = host;
    out.port = port;
    out.path = slash == std::string::npos ? std::string("/")
                                          : url.substr(slash);
    if (out.path.empty()) {
        out.path = "/";
    }
    out.valid = true;
    return out;
}

std::string url_origin(const Url &url)
{
    std::string out = "http://" + url.host;
    if (url.port != 80) {
        out += ":" + std::to_string(url.port);
    }
    return out;
}

std::string resolve_relative_url(const std::string &base,
                                 const std::string &relative)
{
    std::string rel = trim_copy(relative);
    if (rel.empty()) {
        return std::string();
    }
    if (lower_copy(rel).compare(0, 7, "http://") == 0) {
        return rel;
    }
    Url base_url = parse_http_url(base);
    if (!base_url.valid) {
        return std::string();
    }
    std::string origin = url_origin(base_url);
    if (rel[0] == '/') {
        return origin + rel;
    }
    std::string base_path = base_url.path;
    size_t slash = base_path.find_last_of('/');
    std::string dir = slash == std::string::npos
                          ? std::string("/")
                          : base_path.substr(0, slash + 1);
    return origin + dir + rel;
}

bool resolve_ipv4(const std::string &host, struct in_addr *out)
{
    if (!out || host.empty()) {
        return false;
    }
    unsigned long addr = inet_addr(host.c_str());
    if (addr != INADDR_NONE) {
        out->s_addr = addr;
        return true;
    }
    struct hostent *he = gethostbyname(host.c_str());
    if (!he || he->h_addrtype != AF_INET || he->h_length < 4 ||
        !he->h_addr_list || !he->h_addr_list[0]) {
        return false;
    }
    memcpy(&out->s_addr, he->h_addr_list[0], 4);
    return true;
}

bool http_request(const std::string &url, bool post, const std::string &soap_action,
                  const std::string &body, std::string *response,
                  const std::atomic<bool> *cancel, uint64_t start_ms,
                  int timeout_ms)
{
    if (!response) {
        return false;
    }
    response->clear();
    Url parsed = parse_http_url(url);
    if (!parsed.valid) {
        return false;
    }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(parsed.port));
    if (!resolve_ipv4(parsed.host, &addr.sin_addr)) {
        return false;
    }
    nat_socket fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == NAT_INVALID_SOCKET) {
        return false;
    }
    socket_set_nonblocking(fd);
    uint64_t deadline = start_ms + static_cast<uint64_t>(timeout_ms);
    bool ok = connect_with_timeout(fd, addr, deadline, cancel);
    if (ok) {
        std::string request;
        if (post) {
            request = "POST " + parsed.path + " HTTP/1.1\r\n"
                      "Host: " + parsed.host + ":" + std::to_string(parsed.port) + "\r\n"
                      "Connection: close\r\n"
                      "Content-Type: text/xml; charset=\"utf-8\"\r\n"
                      "SOAPAction: \"" + soap_action + "\"\r\n"
                      "Content-Length: " + std::to_string(body.size()) + "\r\n"
                      "\r\n" + body;
        } else {
            request = "GET " + parsed.path + " HTTP/1.1\r\n"
                      "Host: " + parsed.host + ":" + std::to_string(parsed.port) + "\r\n"
                      "Connection: close\r\n"
                      "\r\n";
        }
        ok = send_all(fd, request.data(), request.size(), deadline, cancel);
        if (ok) {
            char buf[2048];
            while (now_ms() < deadline && !cancelled(cancel)) {
                nat_ssize n = net_recv(fd, buf, sizeof(buf));
                if (n > 0) {
                    response->append(buf, static_cast<size_t>(n));
                    if (response->size() > 65536) {
                        break;
                    }
                    continue;
                }
                if (n == 0) {
                    break;
                }
                if (!socket_error_would_block()) {
                    /* Algunos routers cierran con RST tras enviar la respuesta;
                     * se conserva lo recibido y se valida al final. */
                    break;
                }
                sleep_ms(5);
            }
            if (response->empty()) {
                ok = false;
            }
        }
    }
    NAT_CLOSE(fd);
    return ok;
}

bool discover_ssdp_location(int timeout_ms, const std::atomic<bool> *cancel,
                            const std::vector<std::string> &unicast_gateways,
                            std::string *location, std::string *server,
                            std::string *detail)
{
    if (!location) {
        return false;
    }
    location->clear();
    if (server) server->clear();
    if (detail) detail->clear();
    nat_socket fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd == NAT_INVALID_SOCKET) {
        if (detail) {
            *detail = "socket_err=" + std::to_string(last_socket_error());
        }
        return false;
    }
    socket_set_nonblocking(fd);
    struct sockaddr_in local;
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = 0;
    const int bind_rc = bind(fd, reinterpret_cast<struct sockaddr *>(&local),
                             sizeof(local));
    const int bind_err = bind_rc == 0 ? 0 : last_socket_error();

    struct sockaddr_in target;
    memset(&target, 0, sizeof(target));
    target.sin_family = AF_INET;
    target.sin_port = htons(1900);
    target.sin_addr.s_addr = inet_addr("239.255.255.250");

    static const char *kSearchIgd =
        "M-SEARCH * HTTP/1.1\r\n"
        "HOST: 239.255.255.250:1900\r\n"
        "MAN: \"ssdp:discover\"\r\n"
        "MX: 1\r\n"
        "ST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n"
        "\r\n";
    static const char *kSearchRoot =
        "M-SEARCH * HTTP/1.1\r\n"
        "HOST: 239.255.255.250:1900\r\n"
        "MAN: \"ssdp:discover\"\r\n"
        "MX: 1\r\n"
        "ST: upnp:rootdevice\r\n"
        "\r\n";

    int sent_ok = 0;
    int sent_fail = 0;
    int last_send_err = 0;
    auto send_search = [&](const struct sockaddr_in &to, const char *msg) {
        const nat_ssize r = net_sendto(fd, msg, strlen(msg), &to);
        if (r >= 0) {
            ++sent_ok;
        } else {
            ++sent_fail;
            last_send_err = last_socket_error();
        }
    };
    auto send_all = [&]() {
        send_search(target, kSearchIgd);
        send_search(target, kSearchRoot);
        for (const std::string &gw : unicast_gateways) {
            struct sockaddr_in ut;
            memset(&ut, 0, sizeof(ut));
            ut.sin_family = AF_INET;
            ut.sin_port = htons(1900);
            if (resolve_ipv4(gw, &ut.sin_addr)) {
                send_search(ut, kSearchIgd);
                send_search(ut, kSearchRoot);
            }
        }
    };
    send_all();

    uint64_t start = now_ms();
    uint64_t deadline = start + static_cast<uint64_t>(timeout_ms);
    uint64_t next_resend = start + 500u;
    char buf[2048];
    bool found = false;
    int recv_other = 0;
    int recv_err = 0;
    while (now_ms() < deadline && !cancelled(cancel)) {
        const uint64_t t = now_ms();
        if (t >= next_resend) {
            /* Reenviar por si se perdio el primer datagrama UDP. */
            send_all();
            next_resend = t + 500u;
        }
        struct sockaddr_in from;
        memset(&from, 0, sizeof(from));
        nat_ssize n = net_recvfrom(fd, buf, sizeof(buf) - 1, &from);
        if (n > 0) {
            buf[n] = '\0';
            std::string loc;
            std::string srv;
            if (parse_ssdp_location(buf, static_cast<size_t>(n), &loc, &srv)) {
                *location = loc;
                if (server) *server = srv;
                found = true;
                break;
            }
            ++recv_other;
            continue;
        }
        if (n < 0 && !socket_error_would_block()) {
            recv_err = last_socket_error();
            break;
        }
        sleep_ms(10);
    }
    NAT_CLOSE(fd);
    if (!found && detail) {
        *detail = "bind=" + std::to_string(bind_rc) +
                  (bind_rc != 0 ? "(" + std::to_string(bind_err) + ")" : "") +
                  " send=" + std::to_string(sent_ok) + "/" +
                  std::to_string(sent_fail) +
                  (sent_fail > 0 ? "(" + std::to_string(last_send_err) + ")" : "") +
                  " recv_other=" + std::to_string(recv_other) +
                  (recv_err != 0 ? " recv_err=" + std::to_string(recv_err) : "");
    }
    return found;
}

bool http_soap_request(const std::string &control_url, const std::string &service_type,
                       const std::string &action, const std::string &body,
                       std::string *response, const std::atomic<bool> *cancel,
                       uint64_t start_ms, int timeout_ms)
{
    std::string soap_action = service_type + "#" + action;
    return http_request(control_url, true, soap_action, body, response,
                        cancel, start_ms, timeout_ms);
}

std::string build_soap_envelope(const std::string &service_type,
                                const std::string &action,
                                const std::string &arguments)
{
    return "<?xml version=\"1.0\"?>\r\n"
           "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
           "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
           "<s:Body><u:" + action + " xmlns:u=\"" + service_type + "\">" +
           arguments + "</u:" + action + "></s:Body></s:Envelope>";
}

bool upnp_add_mapping(const std::string &control_url,
                      const std::string &service_type,
                      const std::string &internal_ip, int internal_port,
                      int external_port, int lease_seconds,
                      const std::string &description,
                      const std::atomic<bool> *cancel,
                      uint64_t start_ms, int timeout_ms,
                      std::string *error_out)
{
    std::string body = build_upnp_add_mapping(
        service_type, internal_ip, internal_port, external_port,
        lease_seconds, description);
    std::string response;
    if (!http_soap_request(control_url, service_type, "AddPortMapping", body,
                           &response, cancel, start_ms, timeout_ms)) {
        if (error_out) *error_out = "sin respuesta HTTP";
        return false;
    }
    int status = 0;
    std::string payload;
    std::string err;
    if (!parse_http_response(response, &status, &payload, &err)) {
        if (error_out) *error_out = "respuesta HTTP invalida";
        return false;
    }
    int code = 0;
    std::string desc;
    bool has_error = parse_upnp_error(payload, &code, &desc);
    if (status == 200 && !has_error) {
        return true;
    }
    if (error_out) {
        if (has_error) {
            *error_out = "UPnP error " + std::to_string(code);
            if (!desc.empty()) *error_out += ": " + desc;
        } else {
            *error_out = "HTTP " + std::to_string(status);
        }
    }
    return false;
}

bool upnp_delete_mapping(const std::string &control_url,
                         const std::string &service_type,
                         int external_port,
                         const std::atomic<bool> *cancel,
                         uint64_t start_ms, int timeout_ms)
{
    std::string body = build_upnp_delete_mapping(service_type, external_port);
    std::string response;
    if (!http_soap_request(control_url, service_type, "DeletePortMapping", body,
                           &response, cancel, start_ms, timeout_ms)) {
        return false;
    }
    int status = 0;
    std::string payload;
    std::string err;
    if (!parse_http_response(response, &status, &payload, &err)) {
        return false;
    }
    int code = 0;
    std::string desc;
    bool has_error = parse_upnp_error(payload, &code, &desc);
    return status == 200 && !has_error;
}

bool upnp_get_external_ip(const std::string &control_url,
                          const std::string &service_type,
                          std::string *external_ip,
                          const std::atomic<bool> *cancel,
                          uint64_t start_ms, int timeout_ms)
{
    if (!external_ip) {
        return false;
    }
    std::string body = build_upnp_get_external_ip(service_type);
    std::string response;
    if (!http_soap_request(control_url, service_type, "GetExternalIPAddress",
                           body, &response, cancel, start_ms, timeout_ms)) {
        return false;
    }
    int status = 0;
    std::string payload;
    std::string err;
    if (!parse_http_response(response, &status, &payload, &err) ||
        status != 200) {
        return false;
    }
    return parse_upnp_external_ip(payload, external_ip);
}

bool natpmp_exchange(const std::string &gateway_ip, int port,
                     const std::vector<uint8_t> &request,
                     std::vector<uint8_t> *response,
                     int timeout_ms, const std::atomic<bool> *cancel,
                     std::string *detail = nullptr)
{
    if (!response) {
        return false;
    }
    response->clear();
    if (detail) detail->clear();
    struct sockaddr_in target;
    memset(&target, 0, sizeof(target));
    target.sin_family = AF_INET;
    target.sin_port = htons(static_cast<uint16_t>(port));
    if (!resolve_ipv4(gateway_ip, &target.sin_addr)) {
        if (detail) *detail = "resolve_err";
        return false;
    }
    nat_socket fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd == NAT_INVALID_SOCKET) {
        if (detail) {
            *detail = "socket_err=" + std::to_string(last_socket_error());
        }
        return false;
    }
    socket_set_nonblocking(fd);
    struct sockaddr_in local;
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = 0;
    const int bind_rc = bind(fd, reinterpret_cast<struct sockaddr *>(&local),
                             sizeof(local));
    const int bind_err = bind_rc == 0 ? 0 : last_socket_error();
    uint64_t start = now_ms();
    uint64_t deadline = start + static_cast<uint64_t>(timeout_ms);
    uint64_t next_resend = start;
    uint8_t buf[512];
    bool found = false;
    int sent_ok = 0;
    int sent_fail = 0;
    int last_send_err = 0;
    int recv_err = 0;
    while (now_ms() < deadline && !cancelled(cancel)) {
        uint64_t t = now_ms();
        if (t >= next_resend) {
            const nat_ssize r = net_sendto(fd, request.data(), request.size(),
                                           &target);
            if (r >= 0) {
                ++sent_ok;
            } else {
                ++sent_fail;
                last_send_err = last_socket_error();
            }
            next_resend = t + 300u;
        }
        struct sockaddr_in from;
        memset(&from, 0, sizeof(from));
        nat_ssize n = net_recvfrom(fd, buf, sizeof(buf), &from);
        if (n > 0) {
            response->assign(buf, buf + n);
            found = true;
            break;
        }
        if (n < 0 && !socket_error_would_block()) {
            recv_err = last_socket_error();
            break;
        }
        sleep_ms(10);
    }
    NAT_CLOSE(fd);
    if (!found && detail) {
        *detail = "bind=" + std::to_string(bind_rc) +
                  (bind_rc != 0 ? "(" + std::to_string(bind_err) + ")" : "") +
                  " send=" + std::to_string(sent_ok) + "/" +
                  std::to_string(sent_fail) +
                  (sent_fail > 0 ? "(" + std::to_string(last_send_err) + ")" : "") +
                  (recv_err != 0 ? " recv_err=" + std::to_string(recv_err) : "");
    }
    return found;
}

std::string derive_gateway_from_local(const std::string &local_ip, int variant)
{
    int a = 0, b = 0, c = 0, d = 0;
    if (sscanf(local_ip.c_str(), "%d.%d.%d.%d", &a, &b, &c, &d) != 4) {
        return std::string();
    }
    if (a == 127 || a == 0 || a > 255 || b < 0 || b > 255 || c < 0 || c > 255) {
        return std::string();
    }
    int host = variant == 0 ? 1 : 254;
    char out[32];
    snprintf(out, sizeof(out), "%d.%d.%d.%d", a, b, c, host);
    return std::string(out);
}

void set_status(Service *service, std::mutex *mutex, Status *status,
                State state, Method method, const std::string &message,
                const std::string &router, const std::string &internal_ip,
                int internal_port, const std::string &external_ip,
                int external_port, int lease_seconds, uint64_t start_ms)
{
    (void)service;
    std::lock_guard<std::mutex> lock(*mutex);
    status->state = state;
    status->method = method;
    status->message = message;
    status->router = router;
    status->internal_ip = internal_ip;
    status->internal_port = internal_port;
    status->external_ip = external_ip;
    status->external_port = external_port;
    status->lease_seconds = lease_seconds;
    status->elapsed_ms = static_cast<uint32_t>(
        now_ms() >= start_ms ? now_ms() - start_ms : 0);
}

void wait_renewable(const std::atomic<bool> *stop, int lease_seconds)
{
    int wait_ms = lease_seconds > 0
                      ? std::max(30000, std::min(1800, lease_seconds / 2) * 1000)
                      : 600000;
    for (int waited = 0; waited < wait_ms && !stop->load(); waited += 100) {
        sleep_ms(100);
    }
}

} /* namespace */

const char *stateLabel(State state)
{
    switch (state) {
    case State::Idle: return "Inactivo";
    case State::Searching: return "Buscando router";
    case State::Mapping: return "Solicitando puerto";
    case State::Mapped: return "Puerto abierto";
    case State::Failed: return "No disponible";
    case State::Disabled: return "Desactivado";
    }
    return "Desconocido";
}

const char *methodLabel(Method method)
{
    switch (method) {
    case Method::None: return "ninguno";
    case Method::Upnp: return "UPnP";
    case Method::NatPmp: return "NAT-PMP";
    }
    return "desconocido";
}

bool parse_ssdp_location(const char *response, size_t len,
                         std::string *location, std::string *server)
{
    if (!response || len == 0 || !location) {
        return false;
    }
    std::string text(response, len);
    std::string lower = lower_copy(text);
    size_t pos = lower.find("location:");
    if (pos == std::string::npos) {
        return false;
    }
    size_t start = pos + 9;
    while (start < text.size() && (text[start] == ' ' || text[start] == '\t')) {
        ++start;
    }
    size_t end = text.find_first_of("\r\n", start);
    if (end == std::string::npos) {
        end = text.size();
    }
    std::string loc = trim_copy(text.substr(start, end - start));
    if (loc.empty()) {
        return false;
    }
    *location = loc;
    if (server) {
        server->clear();
        size_t spos = lower.find("server:");
        if (spos != std::string::npos) {
            size_t sstart = spos + 7;
            while (sstart < text.size() &&
                   (text[sstart] == ' ' || text[sstart] == '\t')) {
                ++sstart;
            }
            size_t send = text.find_first_of("\r\n", sstart);
            if (send == std::string::npos) send = text.size();
            *server = trim_copy(text.substr(sstart, send - sstart));
        }
    }
    return true;
}

bool parse_upnp_description(const std::string &xml,
                            const std::string &base_url,
                            UpnpDescription *out)
{
    if (!out) {
        return false;
    }
    out->control_url.clear();
    out->service_type.clear();
    out->router_name.clear();

    std::string base = base_url;
    std::string url_base;
    if (find_tag_ci(xml, "URLBase", &url_base) && !url_base.empty()) {
        base = url_base;
    }
    std::string value;
    if (find_tag_ci(xml, "friendlyName", &value) && !value.empty()) {
        out->router_name = value;
    } else if (find_tag_ci(xml, "modelName", &value) && !value.empty()) {
        out->router_name = value;
    } else if (find_tag_ci(xml, "manufacturer", &value) && !value.empty()) {
        out->router_name = value;
    }

    std::string preferred_type;
    std::string preferred_control;
    size_t pos = 0;
    while (true) {
        size_t service_start = find_ci(xml, "<service", pos);
        if (service_start == std::string::npos) {
            break;
        }
        size_t service_end = find_ci(xml, "</service>", service_start);
        if (service_end == std::string::npos) {
            break;
        }
        std::string block = xml.substr(service_start,
                                       service_end - service_start);
        std::string service_type;
        std::string control;
        if (find_tag_ci(block, "serviceType", &service_type) &&
            find_tag_ci(block, "controlURL", &control) &&
            !service_type.empty() && !control.empty()) {
            bool is_wan = service_type.find("WANIPConnection") != std::string::npos ||
                          service_type.find("WANPPPConnection") != std::string::npos;
            if (is_wan) {
                std::string resolved = resolve_relative_url(base, control);
                if (!resolved.empty()) {
                    if (service_type.find("WANIPConnection") != std::string::npos &&
                        preferred_control.empty()) {
                        preferred_type = service_type;
                        preferred_control = resolved;
                    }
                    if (out->control_url.empty()) {
                        out->service_type = service_type;
                        out->control_url = resolved;
                    }
                }
            }
        }
        pos = service_end + 10;
    }
    if (!preferred_control.empty()) {
        out->service_type = preferred_type;
        out->control_url = preferred_control;
    }
    if (out->control_url.empty()) {
        return false;
    }
    if (out->router_name.empty()) {
        Url parsed = parse_http_url(base);
        if (parsed.valid) out->router_name = parsed.host;
    }
    return true;
}

bool parse_upnp_external_ip(const std::string &xml, std::string *ip)
{
    if (!ip) {
        return false;
    }
    std::string value;
    if (!find_tag_ci(xml, "NewExternalIPAddress", &value) || value.empty()) {
        return false;
    }
    *ip = value;
    return true;
}

bool parse_upnp_error(const std::string &xml, int *code,
                      std::string *description)
{
    std::string value;
    if (!find_tag_ci(xml, "errorCode", &value) || value.empty()) {
        if (!find_tag_ci(xml, "UPnPError", &value)) {
            return false;
        }
    }
    int parsed = atoi(value.c_str());
    if (code) *code = parsed;
    if (description) {
        description->clear();
        std::string desc;
        if (find_tag_ci(xml, "errorDescription", &desc)) {
            *description = desc;
        }
    }
    return parsed != 0 || value.find_first_of("0123456789") != std::string::npos;
}

namespace {

std::string decode_chunked_body(const std::string &in)
{
    std::string out;
    size_t pos = 0;
    while (pos < in.size()) {
        size_t line_end = in.find("\r\n", pos);
        if (line_end == std::string::npos) {
            break;
        }
        std::string size_line = in.substr(pos, line_end - pos);
        size_t semi = size_line.find(';');
        if (semi != std::string::npos) {
            size_line = size_line.substr(0, semi);
        }
        size_line = trim_copy(size_line);
        if (size_line.empty()) {
            break;
        }
        char *endptr = nullptr;
        unsigned long chunk = strtoul(size_line.c_str(), &endptr, 16);
        if (endptr == size_line.c_str()) {
            break;
        }
        pos = line_end + 2;
        if (chunk == 0) {
            break;
        }
        if (pos + chunk > in.size()) {
            out.append(in, pos, in.size() - pos);
            break;
        }
        out.append(in, pos, static_cast<size_t>(chunk));
        pos += static_cast<size_t>(chunk);
        if (pos + 2 <= in.size() && in.compare(pos, 2, "\r\n") == 0) {
            pos += 2;
        }
    }
    return out;
}

} /* namespace */

bool parse_http_response(const std::string &raw, int *status_code,
                         std::string *body, std::string *error)
{
    if (status_code) *status_code = 0;
    if (body) body->clear();
    if (error) error->clear();
    size_t header_end = raw.find("\r\n\r\n");
    size_t sep_len = 4;
    if (header_end == std::string::npos) {
        header_end = raw.find("\n\n");
        sep_len = 2;
    }
    if (header_end == std::string::npos) {
        if (error) *error = "cabeceras HTTP incompletas";
        return false;
    }
    std::string headers = raw.substr(0, header_end);
    size_t line_end = headers.find_first_of("\r\n");
    std::string first = line_end == std::string::npos
                            ? headers
                            : headers.substr(0, line_end);
    if (first.compare(0, 5, "HTTP/") != 0) {
        if (error) *error = "linea de estado HTTP invalida";
        return false;
    }
    size_t sp = first.find(' ');
    if (sp == std::string::npos) {
        if (error) *error = "estado HTTP invalido";
        return false;
    }
    int code = atoi(first.c_str() + sp + 1);
    if (code < 100 || code > 599) {
        if (error) *error = "codigo HTTP invalido";
        return false;
    }
    if (status_code) *status_code = code;
    std::string payload = raw.substr(header_end + sep_len);
    size_t te_pos = find_ci(headers, "transfer-encoding:");
    if (te_pos != std::string::npos) {
        size_t te_end = headers.find_first_of("\r\n", te_pos);
        std::string te_line = lower_copy(headers.substr(
            te_pos, te_end == std::string::npos ? std::string::npos
                                                : te_end - te_pos));
        if (te_line.find("chunked") != std::string::npos) {
            payload = decode_chunked_body(payload);
        }
    }
    if (body) *body = payload;
    return true;
}

std::string build_upnp_add_mapping(const std::string &service_type,
                                   const std::string &internal_ip,
                                   int internal_port, int external_port,
                                   int lease_seconds,
                                   const std::string &description)
{
    std::string args =
        "<NewRemoteHost></NewRemoteHost>"
        "<NewExternalPort>" + std::to_string(external_port) + "</NewExternalPort>"
        "<NewProtocol>TCP</NewProtocol>"
        "<NewInternalPort>" + std::to_string(internal_port) + "</NewInternalPort>"
        "<NewInternalClient>" + xml_escape(internal_ip) + "</NewInternalClient>"
        "<NewEnabled>1</NewEnabled>"
        "<NewPortMappingDescription>" + xml_escape(description) +
        "</NewPortMappingDescription>"
        "<NewLeaseDuration>" + std::to_string(lease_seconds) +
        "</NewLeaseDuration>";
    return build_soap_envelope(service_type, "AddPortMapping", args);
}

std::string build_upnp_delete_mapping(const std::string &service_type,
                                      int external_port)
{
    std::string args =
        "<NewRemoteHost></NewRemoteHost>"
        "<NewExternalPort>" + std::to_string(external_port) + "</NewExternalPort>"
        "<NewProtocol>TCP</NewProtocol>";
    return build_soap_envelope(service_type, "DeletePortMapping", args);
}

std::string build_upnp_get_external_ip(const std::string &service_type)
{
    return build_soap_envelope(service_type, "GetExternalIPAddress", "");
}

std::vector<uint8_t> natpmp_build_external_address_request()
{
    return std::vector<uint8_t>{0, 0};
}

std::vector<uint8_t> natpmp_build_mapping_request(uint8_t opcode,
                                                  uint16_t internal_port,
                                                  uint16_t external_port,
                                                  uint32_t lifetime)
{
    std::vector<uint8_t> out(12, 0);
    out[0] = 0;
    out[1] = opcode;
    out[4] = static_cast<uint8_t>((internal_port >> 8) & 0xFF);
    out[5] = static_cast<uint8_t>(internal_port & 0xFF);
    out[6] = static_cast<uint8_t>((external_port >> 8) & 0xFF);
    out[7] = static_cast<uint8_t>(external_port & 0xFF);
    out[8] = static_cast<uint8_t>((lifetime >> 24) & 0xFF);
    out[9] = static_cast<uint8_t>((lifetime >> 16) & 0xFF);
    out[10] = static_cast<uint8_t>((lifetime >> 8) & 0xFF);
    out[11] = static_cast<uint8_t>(lifetime & 0xFF);
    return out;
}

bool natpmp_parse_external_address(const uint8_t *data, size_t len,
                                   uint16_t *result, std::string *external_ip,
                                   uint32_t *epoch)
{
    if (!data || len < 12 || data[0] != 0 || data[1] != 0x80) {
        return false;
    }
    uint16_t res = static_cast<uint16_t>((data[2] << 8) | data[3]);
    if (result) *result = res;
    if (epoch) {
        *epoch = (static_cast<uint32_t>(data[4]) << 24) |
                 (static_cast<uint32_t>(data[5]) << 16) |
                 (static_cast<uint32_t>(data[6]) << 8) |
                 static_cast<uint32_t>(data[7]);
    }
    if (external_ip) {
        char ip[32];
        snprintf(ip, sizeof(ip), "%u.%u.%u.%u", data[8], data[9], data[10],
                 data[11]);
        *external_ip = ip;
    }
    return true;
}

bool natpmp_parse_mapping_response(const uint8_t *data, size_t len,
                                   uint8_t expected_opcode, uint16_t *result,
                                   uint16_t *internal_port,
                                   uint16_t *external_port,
                                   uint32_t *lifetime, uint32_t *epoch)
{
    if (!data || len < 16 || data[0] != 0 ||
        data[1] != static_cast<uint8_t>(expected_opcode | 0x80u)) {
        return false;
    }
    if (result) {
        *result = static_cast<uint16_t>((data[2] << 8) | data[3]);
    }
    if (epoch) {
        *epoch = (static_cast<uint32_t>(data[4]) << 24) |
                 (static_cast<uint32_t>(data[5]) << 16) |
                 (static_cast<uint32_t>(data[6]) << 8) |
                 static_cast<uint32_t>(data[7]);
    }
    if (internal_port) {
        *internal_port = static_cast<uint16_t>((data[8] << 8) | data[9]);
    }
    if (external_port) {
        *external_port = static_cast<uint16_t>((data[10] << 8) | data[11]);
    }
    if (lifetime) {
        *lifetime = (static_cast<uint32_t>(data[12]) << 24) |
                    (static_cast<uint32_t>(data[13]) << 16) |
                    (static_cast<uint32_t>(data[14]) << 8) |
                    static_cast<uint32_t>(data[15]);
    }
    return true;
}

Service::Service() = default;

Service::~Service()
{
    stop();
}

bool Service::active() const
{
    return active_.load();
}

Status Service::status() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

void Service::start(const Config &config)
{
    stop();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_ = Status{};
        status_.internal_ip = config.local_ip;
        status_.internal_port = config.internal_port;
        status_.state = config.enabled ? State::Searching : State::Disabled;
        status_.method = Method::None;
        status_.message = config.enabled
                              ? "Iniciando UPnP/NAT-PMP..."
                              : "UPnP/NAT-PMP desactivado";
    }
    if (!config.enabled) {
        active_.store(false);
        return;
    }
    stop_.store(false);
    active_.store(true);
    if (worker_.joinable()) {
        worker_.join();
    }
    worker_ = std::thread(&Service::worker, this, config);
}

void Service::stop()
{
    stop_.store(true);
    if (worker_.joinable()) {
        worker_.join();
    }
    active_.store(false);
    std::lock_guard<std::mutex> lock(mutex_);
    if (status_.state != State::Disabled) {
        status_.state = State::Idle;
        status_.method = Method::None;
        status_.message = "Detenido";
        status_.external_ip.clear();
        status_.external_port = 0;
        status_.lease_seconds = 0;
    }
}

void Service::worker(Config config)
{
    uint64_t start_ms = now_ms();
    if (!platform_socket_init()) {
        set_status(this, &mutex_, &status_, State::Failed, Method::None,
                   "No se pudo iniciar la red", "", config.local_ip,
                   config.internal_port, "", 0, 0, start_ms);
        active_.store(false);
        return;
    }

    std::string internal_ip = config.local_ip;
    std::vector<std::string> gateways;
    if (!config.gateway_ip.empty()) {
        gateways.push_back(config.gateway_ip);
    } else {
        const std::string g1 = derive_gateway_from_local(internal_ip, 0);
        const std::string g2 = derive_gateway_from_local(internal_ip, 1);
        if (!g1.empty()) gateways.push_back(g1);
        if (!g2.empty() && g2 != g1) gateways.push_back(g2);
    }
    std::string upnp_error;
    std::string upnp_router;
    std::string upnp_control;
    std::string upnp_service;
    std::string upnp_external_ip;
    bool upnp_ok = false;

    // ---- UPnP IGD ----
    set_status(this, &mutex_, &status_, State::Searching, Method::None,
               "Buscando router UPnP...", "", internal_ip,
               config.internal_port, "", 0, 0, start_ms);
    std::string location = config.upnp_location;
    if (location.empty()) {
        std::string ssdp_detail;
        if (!discover_ssdp_location(config.timeout_ms, &stop_, gateways,
                                    &location, nullptr, &ssdp_detail)) {
            upnp_error = "Sin respuesta SSDP";
            if (!ssdp_detail.empty()) {
                upnp_error += " [" + ssdp_detail + "]";
            }
        }
    }
    if (!location.empty() && !cancelled(&stop_)) {
        set_status(this, &mutex_, &status_, State::Mapping, Method::Upnp,
                   "Consultando router UPnP...", "", internal_ip,
                   config.internal_port, "", 0, 0, start_ms);
        uint64_t http_start = now_ms();
        std::string desc_response;
        if (!http_request(location, false, "", "", &desc_response, &stop_,
                          http_start, config.timeout_ms)) {
            upnp_error = "No se pudo leer la descripcion UPnP";
        } else {
            int status_code = 0;
            std::string desc_body;
            std::string parse_err;
            UpnpDescription desc;
            if (!parse_http_response(desc_response, &status_code, &desc_body,
                                     &parse_err) ||
                status_code != 200) {
                upnp_error = "Descripcion UPnP invalida";
            } else if (!parse_upnp_description(desc_body, location, &desc)) {
                upnp_error = "Router sin WANIPConnection/WANPPPConnection";
            } else {
                upnp_control = desc.control_url;
                upnp_service = desc.service_type;
                upnp_router = desc.router_name.empty() ? location : desc.router_name;
                std::string map_err;
                uint64_t soap_start = now_ms();
                int lease = std::max(0, config.lease_seconds);
                if (!upnp_add_mapping(upnp_control, upnp_service, internal_ip,
                                      config.internal_port, config.internal_port,
                                      lease, config.mapping_description, &stop_,
                                      soap_start, config.timeout_ms, &map_err)) {
                    // Algunos routers solo aceptan leases permanentes (725) o
                    // tienen un mapeo previo del mismo puerto (718).
                    bool retried = false;
                    if (map_err.find("725") != std::string::npos) {
                        retried = upnp_add_mapping(
                            upnp_control, upnp_service, internal_ip,
                            config.internal_port, config.internal_port, 0,
                            config.mapping_description, &stop_, now_ms(),
                            config.timeout_ms, &map_err);
                        if (retried) lease = 0;
                    }
                    if (!retried && map_err.find("718") != std::string::npos) {
                        upnp_delete_mapping(upnp_control, upnp_service,
                                            config.internal_port, &stop_,
                                            now_ms(), 500);
                        retried = upnp_add_mapping(
                            upnp_control, upnp_service, internal_ip,
                            config.internal_port, config.internal_port, lease,
                            config.mapping_description, &stop_, now_ms(),
                            config.timeout_ms, &map_err);
                    }
                    if (!retried) {
                        upnp_error = map_err.empty() ? "AddPortMapping fallo"
                                                     : map_err;
                    } else {
                        upnp_ok = true;
                    }
                } else {
                    upnp_ok = true;
                }
                if (upnp_ok) {
                    config.lease_seconds = lease;
                    upnp_get_external_ip(upnp_control, upnp_service,
                                         &upnp_external_ip, &stop_, now_ms(),
                                         std::min(1000, config.timeout_ms));
                    if (upnp_external_ip == "0.0.0.0") {
                        upnp_external_ip.clear();
                    }
                }
            }
        }
    } else if (upnp_error.empty() && !cancelled(&stop_)) {
        upnp_error = "Busqueda UPnP cancelada";
    }

    if (stop_.load()) {
        if (upnp_ok) {
            upnp_delete_mapping(upnp_control, upnp_service, config.internal_port,
                                nullptr, now_ms(), 500);
        }
        platform_socket_cleanup();
        active_.store(false);
        return;
    }

    if (upnp_ok) {
        set_status(this, &mutex_, &status_, State::Mapped, Method::Upnp,
                   "Puerto abierto con UPnP", upnp_router, internal_ip,
                   config.internal_port, upnp_external_ip, config.internal_port,
                   config.lease_seconds, start_ms);
        wait_renewable(&stop_, config.lease_seconds);
        while (!stop_.load()) {
            // Renovacion periodica; si falla, se conserva el estado hasta
            // que el router lo caduque y se informa en el mensaje.
            uint64_t renew_start = now_ms();
            std::string err;
            bool renewed = upnp_add_mapping(
                upnp_control, upnp_service, internal_ip, config.internal_port,
                config.internal_port, config.lease_seconds,
                config.mapping_description, &stop_, renew_start,
                config.timeout_ms, &err);
            if (renewed) {
                upnp_get_external_ip(upnp_control, upnp_service,
                                     &upnp_external_ip, &stop_, now_ms(), 800);
                set_status(this, &mutex_, &status_, State::Mapped, Method::Upnp,
                           "Puerto abierto con UPnP (renovado)", upnp_router,
                           internal_ip, config.internal_port, upnp_external_ip,
                           config.internal_port, config.lease_seconds, start_ms);
            } else {
                set_status(this, &mutex_, &status_, State::Mapped, Method::Upnp,
                           "Renovacion UPnP fallida: " + err, upnp_router,
                           internal_ip, config.internal_port, upnp_external_ip,
                           config.internal_port, config.lease_seconds, start_ms);
            }
            wait_renewable(&stop_, config.lease_seconds);
        }
        uint64_t del_start = now_ms();
        upnp_delete_mapping(upnp_control, upnp_service, config.internal_port,
                            nullptr, del_start, 500);
        platform_socket_cleanup();
        active_.store(false);
        return;
    }

    // ---- NAT-PMP ----
    std::string natpmp_error;
    if (!stop_.load()) {
        set_status(this, &mutex_, &status_, State::Mapping, Method::NatPmp,
                   "UPnP no disponible; probando NAT-PMP...", "", internal_ip,
                   config.internal_port, "", 0, 0, start_ms);
        if (gateways.empty()) {
            natpmp_error = "Gateway no detectado";
        }
        for (const std::string &gateway : gateways) {
            if (stop_.load()) break;
            std::vector<uint8_t> ext_resp;
            std::string nat_detail;
            if (!natpmp_exchange(gateway, config.natpmp_port,
                                 natpmp_build_external_address_request(),
                                 &ext_resp, config.timeout_ms, &stop_,
                                 &nat_detail)) {
                natpmp_error = "Sin respuesta NAT-PMP en " + gateway;
                if (!nat_detail.empty()) {
                    natpmp_error += " [" + nat_detail + "]";
                }
                continue;
            }
            uint16_t ext_result = 0;
            std::string external_ip;
            uint32_t epoch = 0;
            if (!natpmp_parse_external_address(ext_resp.data(), ext_resp.size(),
                                               &ext_result, &external_ip,
                                               &epoch)) {
                natpmp_error = "Respuesta NAT-PMP invalida";
                continue;
            }
            if (ext_result != 0) {
                natpmp_error = "NAT-PMP error " + std::to_string(ext_result) +
                               " al pedir IP externa";
                continue;
            }
            if (external_ip == "0.0.0.0") external_ip.clear();
            uint16_t mapped_port = static_cast<uint16_t>(config.internal_port);
            uint32_t lifetime = static_cast<uint32_t>(
                std::max(0, config.lease_seconds));
            std::vector<uint8_t> map_resp;
            std::string map_detail;
            if (!natpmp_exchange(gateway, config.natpmp_port,
                                 natpmp_build_mapping_request(
                                     2, static_cast<uint16_t>(config.internal_port),
                                     static_cast<uint16_t>(config.internal_port),
                                     lifetime),
                                 &map_resp, config.timeout_ms, &stop_,
                                 &map_detail)) {
                natpmp_error = "Sin respuesta NAT-PMP al mapear";
                if (!map_detail.empty()) {
                    natpmp_error += " [" + map_detail + "]";
                }
                continue;
            }
            uint16_t map_result = 0;
            uint16_t in_port = 0;
            uint16_t out_port = 0;
            uint32_t resp_lifetime = 0;
            uint32_t map_epoch = 0;
            if (!natpmp_parse_mapping_response(
                    map_resp.data(), map_resp.size(), 2, &map_result, &in_port,
                    &out_port, &resp_lifetime, &map_epoch)) {
                natpmp_error = "Respuesta NAT-PMP invalida al mapear";
                continue;
            }
            if (map_result != 0) {
                natpmp_error = "NAT-PMP error " + std::to_string(map_result) +
                               " al mapear";
                continue;
            }
            mapped_port = out_port;
            lifetime = resp_lifetime > 0
                           ? resp_lifetime
                           : static_cast<uint32_t>(std::max(1, config.lease_seconds));
            config.lease_seconds = static_cast<int>(lifetime);
            set_status(this, &mutex_, &status_, State::Mapped, Method::NatPmp,
                       "Puerto abierto con NAT-PMP", gateway, internal_ip,
                       config.internal_port, external_ip, mapped_port,
                       config.lease_seconds, start_ms);
            wait_renewable(&stop_, config.lease_seconds);
            while (!stop_.load()) {
                std::vector<uint8_t> renew_resp;
                bool renewed = natpmp_exchange(
                    gateway, config.natpmp_port,
                    natpmp_build_mapping_request(
                        2, static_cast<uint16_t>(config.internal_port),
                        mapped_port, lifetime),
                    &renew_resp, config.timeout_ms, &stop_);
                if (renewed) {
                    uint16_t r_result = 0, r_in = 0, r_out = 0;
                    uint32_t r_lifetime = 0, r_epoch = 0;
                    if (natpmp_parse_mapping_response(
                            renew_resp.data(), renew_resp.size(), 2, &r_result,
                            &r_in, &r_out, &r_lifetime, &r_epoch) &&
                        r_result == 0) {
                        if (r_out != 0) mapped_port = r_out;
                        if (r_lifetime > 0) {
                            lifetime = r_lifetime;
                            config.lease_seconds = static_cast<int>(lifetime);
                        }
                    } else {
                        renewed = false;
                    }
                }
                if (renewed) {
                    set_status(this, &mutex_, &status_, State::Mapped,
                               Method::NatPmp, "Puerto abierto con NAT-PMP (renovado)",
                               gateway, internal_ip, config.internal_port,
                               external_ip, mapped_port, config.lease_seconds,
                               start_ms);
                } else {
                    set_status(this, &mutex_, &status_, State::Mapped,
                               Method::NatPmp,
                               "Renovacion NAT-PMP fallida", gateway,
                               internal_ip, config.internal_port, external_ip,
                               mapped_port, config.lease_seconds, start_ms);
                }
                wait_renewable(&stop_, config.lease_seconds);
            }
            // Eliminar mapeo (lifetime 0).
            std::vector<uint8_t> del_resp;
            natpmp_exchange(gateway, config.natpmp_port,
                            natpmp_build_mapping_request(
                                2, static_cast<uint16_t>(config.internal_port),
                                mapped_port, 0),
                            &del_resp, 500, nullptr);
            platform_socket_cleanup();
            active_.store(false);
            return;
        }
    }

    std::string message = "UPnP: " +
                          (upnp_error.empty() ? std::string("sin respuesta")
                                              : upnp_error) +
                          "; NAT-PMP: " +
                          (natpmp_error.empty() ? std::string("sin router")
                                                : natpmp_error);
    set_status(this, &mutex_, &status_, stop_.load() ? State::Idle : State::Failed,
               Method::None, message, upnp_router, internal_ip,
               config.internal_port, "", 0, 0, start_ms);
    platform_socket_cleanup();
    active_.store(false);
}

} /* namespace netplay_nat */
} /* namespace retrou */
