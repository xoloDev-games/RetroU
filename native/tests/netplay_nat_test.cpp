/*
 * netplay_nat_test.cpp - Fase 5: parsers y servicio UPnP/NAT-PMP con
 * servidores simulados en loopback.
 */

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "netplay_nat.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET test_socket;
#define TEST_INVALID INVALID_SOCKET
#define TEST_CLOSE closesocket
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
typedef int test_socket;
#define TEST_INVALID (-1)
#define TEST_CLOSE close
#endif

using namespace retrou::netplay_nat;

static void sleep_test_ms(int ms)
{
#ifdef _WIN32
    Sleep(static_cast<DWORD>(ms));
#else
    usleep(static_cast<useconds_t>(ms) * 1000u);
#endif
}

static uint64_t test_now_ms()
{
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

static bool wait_state(Service &service, State expected, int timeout_ms)
{
    uint64_t start = test_now_ms();
    while (test_now_ms() - start < static_cast<uint64_t>(timeout_ms)) {
        Status s = service.status();
        if (s.state == expected) {
            return true;
        }
        if (expected != State::Failed && s.state == State::Failed) {
            return false;
        }
        sleep_test_ms(20);
    }
    return false;
}

static void nonblocking(test_socket fd)
{
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(fd, FIONBIO, &mode);
#else
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
#endif
}

struct MockHttp {
    test_socket listen_fd = TEST_INVALID;
    std::thread thread;
    std::atomic<bool> stop{false};
    int port = 0;
    std::mutex mutex;
    int delete_count = 0;
    int add_count = 0;
    int external_ip_count = 0;
    std::string last_add_body;
    bool fail_add = false;

    bool start()
    {
#ifdef _WIN32
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
        listen_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (listen_fd == TEST_INVALID) return false;
        int one = 1;
        setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char *>(&one), sizeof(one));
        struct sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0;
        if (bind(listen_fd, reinterpret_cast<struct sockaddr *>(&addr),
                 sizeof(addr)) != 0 ||
            listen(listen_fd, 4) != 0) {
            TEST_CLOSE(listen_fd);
            listen_fd = TEST_INVALID;
            return false;
        }
#ifdef _WIN32
        int len = sizeof(addr);
#else
        socklen_t len = sizeof(addr);
#endif
        getsockname(listen_fd, reinterpret_cast<struct sockaddr *>(&addr), &len);
        port = ntohs(addr.sin_port);
        nonblocking(listen_fd);
        thread = std::thread([this] { run(); });
        return true;
    }

    void finish()
    {
        stop.store(true);
        if (thread.joinable()) thread.join();
        if (listen_fd != TEST_INVALID) {
            TEST_CLOSE(listen_fd);
            listen_fd = TEST_INVALID;
        }
    }

    static void send_response(test_socket fd, const std::string &body)
    {
        std::string resp = "HTTP/1.1 200 OK\r\n"
                           "Content-Type: text/xml; charset=\"utf-8\"\r\n"
                           "Content-Length: " + std::to_string(body.size()) + "\r\n"
                           "Connection: close\r\n\r\n" + body;
        send(fd, resp.data(), static_cast<int>(resp.size()), 0);
    }

    void handle(test_socket fd)
    {
        std::string request;
        char buf[1024];
        size_t header_end = std::string::npos;
        size_t content_length = 0;
        uint64_t start = test_now_ms();
        while (test_now_ms() - start < 1000) {
            int n = recv(fd, buf, sizeof(buf), 0);
            if (n > 0) {
                request.append(buf, static_cast<size_t>(n));
                if (header_end == std::string::npos) {
                    header_end = request.find("\r\n\r\n");
                    if (header_end != std::string::npos) {
                        std::string headers = request.substr(0, header_end);
                        size_t pos = headers.find("Content-Length:");
                        if (pos == std::string::npos) {
                            pos = headers.find("content-length:");
                        }
                        if (pos != std::string::npos) {
                            content_length = static_cast<size_t>(
                                atoi(headers.c_str() + pos + 15));
                        }
                    }
                }
                if (header_end != std::string::npos &&
                    request.size() >= header_end + 4 + content_length) {
                    break;
                }
            } else {
                break;
            }
        }
        std::string first_line = request.substr(0, request.find("\r\n"));
        bool is_get = first_line.compare(0, 3, "GET") == 0;
        std::string body = header_end == std::string::npos
                               ? std::string()
                               : request.substr(header_end + 4);
        if (is_get) {
            std::string xml =
                "<?xml version=\"1.0\"?>\n"
                "<root><URLBase>http://127.0.0.1:" + std::to_string(port) + "/</URLBase>"
                "<device><friendlyName>MockRouter</friendlyName><serviceList>"
                "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType>"
                "<controlURL>/ctl</controlURL></service>"
                "</serviceList></device></root>";
            send_response(fd, xml);
        } else if (body.find("AddPortMapping") != std::string::npos) {
            {
                std::lock_guard<std::mutex> lock(mutex);
                ++add_count;
                last_add_body = body;
            }
            if (fail_add) {
                send_response(fd,
                    "<s:Envelope><s:Body><s:Fault><detail><UPnPError>"
                    "<errorCode>501</errorCode><errorDescription>Action Failed</errorDescription>"
                    "</UPnPError></detail></s:Fault></s:Body></s:Envelope>");
            } else {
                send_response(fd,
                    "<s:Envelope><s:Body><u:AddPortMappingResponse/>"
                    "</s:Body></s:Envelope>");
            }
        } else if (body.find("DeletePortMapping") != std::string::npos) {
            {
                std::lock_guard<std::mutex> lock(mutex);
                ++delete_count;
            }
            send_response(fd,
                "<s:Envelope><s:Body><u:DeletePortMappingResponse/>"
                "</s:Body></s:Envelope>");
        } else if (body.find("GetExternalIPAddress") != std::string::npos) {
            {
                std::lock_guard<std::mutex> lock(mutex);
                ++external_ip_count;
            }
            send_response(fd,
                "<s:Envelope><s:Body><u:GetExternalIPAddressResponse>"
                "<NewExternalIPAddress>203.0.113.7</NewExternalIPAddress>"
                "</u:GetExternalIPAddressResponse></s:Body></s:Envelope>");
        } else {
            send_response(fd, "<ok/>");
        }
    }

    void run()
    {
        while (!stop.load()) {
            test_socket fd = accept(listen_fd, nullptr, nullptr);
            if (fd == TEST_INVALID) {
                sleep_test_ms(10);
                continue;
            }
#ifdef _WIN32
            {
                u_long blocking = 0;
                ioctlsocket(fd, FIONBIO, &blocking);
            }
#endif
            handle(fd);
            TEST_CLOSE(fd);
        }
    }
};

struct MockNatPmp {
    test_socket fd = TEST_INVALID;
    std::thread thread;
    std::atomic<bool> stop{false};
    int port = 0;
    std::mutex mutex;
    int delete_count = 0;
    int map_count = 0;

    bool start()
    {
#ifdef _WIN32
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
        fd = socket(AF_INET, SOCK_DGRAM, 0);
        if (fd == TEST_INVALID) return false;
        struct sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0;
        if (bind(fd, reinterpret_cast<struct sockaddr *>(&addr),
                 sizeof(addr)) != 0) {
            TEST_CLOSE(fd);
            fd = TEST_INVALID;
            return false;
        }
#ifdef _WIN32
        int len = sizeof(addr);
#else
        socklen_t len = sizeof(addr);
#endif
        getsockname(fd, reinterpret_cast<struct sockaddr *>(&addr), &len);
        port = ntohs(addr.sin_port);
        nonblocking(fd);
        thread = std::thread([this] { run(); });
        return true;
    }

    void finish()
    {
        stop.store(true);
        if (thread.joinable()) thread.join();
        if (fd != TEST_INVALID) {
            TEST_CLOSE(fd);
            fd = TEST_INVALID;
        }
    }

    void run()
    {
        uint8_t buf[256];
        while (!stop.load()) {
            struct sockaddr_in from;
#ifdef _WIN32
            int flen = sizeof(from);
#else
            socklen_t flen = sizeof(from);
#endif
            int n = recvfrom(fd, reinterpret_cast<char *>(buf), sizeof(buf), 0,
                             reinterpret_cast<struct sockaddr *>(&from), &flen);
            if (n < 2) {
                sleep_test_ms(10);
                continue;
            }
            uint8_t op = buf[1];
            uint8_t resp[32] = {};
            int rlen = 0;
            resp[0] = 0;
            resp[1] = static_cast<uint8_t>(op | 0x80);
            // result = 0; epoch = 0x11223344
            resp[4] = 0x11; resp[5] = 0x22; resp[6] = 0x33; resp[7] = 0x44;
            if (op == 0) {
                resp[8] = 198; resp[9] = 51; resp[10] = 100; resp[11] = 9;
                rlen = 12;
            } else if (op == 2 && n >= 12) {
                uint16_t in_port = static_cast<uint16_t>((buf[4] << 8) | buf[5]);
                uint32_t lifetime = (static_cast<uint32_t>(buf[8]) << 24) |
                                    (static_cast<uint32_t>(buf[9]) << 16) |
                                    (static_cast<uint32_t>(buf[10]) << 8) |
                                    static_cast<uint32_t>(buf[11]);
                if (lifetime == 0) {
                    std::lock_guard<std::mutex> lock(mutex);
                    ++delete_count;
                    resp[8] = static_cast<uint8_t>(in_port >> 8);
                    resp[9] = static_cast<uint8_t>(in_port & 0xFF);
                    resp[10] = resp[8];
                    resp[11] = resp[9];
                    rlen = 16;
                } else {
                    std::lock_guard<std::mutex> lock(mutex);
                    ++map_count;
                    uint16_t out_port = static_cast<uint16_t>(in_port + 1000);
                    resp[8] = static_cast<uint8_t>(in_port >> 8);
                    resp[9] = static_cast<uint8_t>(in_port & 0xFF);
                    resp[10] = static_cast<uint8_t>(out_port >> 8);
                    resp[11] = static_cast<uint8_t>(out_port & 0xFF);
                    resp[12] = 0; resp[13] = 0; resp[14] = 0x0E; resp[15] = 0x10; // 3600
                    rlen = 16;
                }
            } else {
                resp[2] = 0; resp[3] = 5; // unsupported opcode
                rlen = 8;
            }
            sendto(fd, reinterpret_cast<const char *>(resp), rlen, 0,
                   reinterpret_cast<const struct sockaddr *>(&from), sizeof(from));
        }
    }
};

static bool parser_checks()
{
    std::string loc, srv;
    const char *ssdp =
        "HTTP/1.1 200 OK\r\n"
        "SERVER: Linux/1.0 UPnP/1.0 Mock/1.0\r\n"
        "location: http://192.168.1.1:1900/igd.xml\r\n\r\n";
    if (!parse_ssdp_location(ssdp, strlen(ssdp), &loc, &srv) ||
        loc != "http://192.168.1.1:1900/igd.xml" ||
        srv.find("Mock") == std::string::npos) {
        fprintf(stderr, "parse_ssdp_location fallo\n");
        return false;
    }

    const char *xml =
        "<root><device><friendlyName>Router &amp; Casa</friendlyName><serviceList>"
        "<service><serviceType>urn:schemas-upnp-org:service:WANPPPConnection:1</serviceType>"
        "<controlURL>/upnp/control/ppp</controlURL></service>"
        "</serviceList></device></root>";
    UpnpDescription desc;
    if (!parse_upnp_description(xml, "http://10.0.0.1:5000/desc.xml", &desc) ||
        desc.control_url != "http://10.0.0.1:5000/upnp/control/ppp" ||
        desc.service_type.find("WANPPPConnection") == std::string::npos ||
        desc.router_name != "Router & Casa") {
        fprintf(stderr, "parse_upnp_description fallo: %s %s\n",
                desc.control_url.c_str(), desc.router_name.c_str());
        return false;
    }

    std::string soap = build_upnp_add_mapping(
        "urn:schemas-upnp-org:service:WANIPConnection:1", "192.168.1.50",
        54321, 54321, 3600, "RetroU Netplay");
    if (soap.find("AddPortMapping") == std::string::npos ||
        soap.find("<NewInternalPort>54321</NewInternalPort>") == std::string::npos ||
        soap.find("<NewInternalClient>192.168.1.50</NewInternalClient>") == std::string::npos ||
        soap.find("<NewProtocol>TCP</NewProtocol>") == std::string::npos) {
        fprintf(stderr, "build_upnp_add_mapping fallo\n");
        return false;
    }
    std::string del = build_upnp_delete_mapping(
        "urn:schemas-upnp-org:service:WANIPConnection:1", 54321);
    if (del.find("DeletePortMapping") == std::string::npos ||
        del.find("<NewExternalPort>54321</NewExternalPort>") == std::string::npos) {
        fprintf(stderr, "build_upnp_delete_mapping fallo\n");
        return false;
    }

    std::string ip;
    if (!parse_upnp_external_ip(
            "<NewExternalIPAddress>198.51.100.4</NewExternalIPAddress>", &ip) ||
        ip != "198.51.100.4") {
        fprintf(stderr, "parse_upnp_external_ip fallo\n");
        return false;
    }
    int errcode = 0;
    std::string errdesc;
    if (!parse_upnp_error(
            "<UPnPError><errorCode>718</errorCode><errorDescription>Conflict</errorDescription></UPnPError>",
            &errcode, &errdesc) ||
        errcode != 718 || errdesc != "Conflict") {
        fprintf(stderr, "parse_upnp_error fallo\n");
        return false;
    }
    int status = 0;
    std::string body, err;
    if (!parse_http_response(
            "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello", &status,
            &body, &err) ||
        status != 200 || body != "hello") {
        fprintf(stderr, "parse_http_response fallo\n");
        return false;
    }
    if (!parse_http_response(
            "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
            "4\r\n<ok>\r\n3\r\nabc\r\n0\r\n\r\n",
            &status, &body, &err) ||
        status != 200 || body != "<ok>abc") {
        fprintf(stderr, "parse_http_response chunked fallo: '%s'\n",
                body.c_str());
        return false;
    }

    std::vector<uint8_t> req = natpmp_build_mapping_request(2, 54321, 54321, 3600);
    if (req.size() != 12 || req[0] != 0 || req[1] != 2 || req[4] != 0xD4 ||
        req[5] != 0x31 || req[8] != 0 || req[10] != 0x0E || req[11] != 0x10) {
        fprintf(stderr, "natpmp_build_mapping_request fallo\n");
        return false;
    }
    uint16_t result = 0, in_port = 0, out_port = 0;
    uint32_t epoch = 0, lifetime = 0;
    uint8_t ext_resp[12] = {0, 0x80, 0, 0, 0x11, 0x22, 0x33, 0x44,
                            198, 51, 100, 9};
    if (!natpmp_parse_external_address(ext_resp, sizeof(ext_resp), &result,
                                       &ip, &epoch) ||
        result != 0 || ip != "198.51.100.9" || epoch != 0x11223344u) {
        fprintf(stderr, "natpmp_parse_external_address fallo\n");
        return false;
    }
    uint8_t map_resp[16] = {0, 0x82, 0, 0, 0, 0, 0, 1,
                            0xD4, 0x31, 0xD8, 0x19, 0, 0, 0x0E, 0x10};
    if (!natpmp_parse_mapping_response(map_resp, sizeof(map_resp), 2,
                                       &result, &in_port, &out_port, &lifetime,
                                       &epoch) ||
        result != 0 || in_port != 54321 || out_port != 55321 ||
        lifetime != 3600) {
        fprintf(stderr, "natpmp_parse_mapping_response fallo\n");
        return false;
    }
    if (!parse_upnp_description(
            "<root><device><serviceList><service>"
            "<serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType>"
            "<controlURL>ctl</controlURL></service></serviceList></device></root>",
            "http://192.168.1.1:1900/upnp/desc.xml", &desc) ||
        desc.control_url != "http://192.168.1.1:1900/upnp/ctl") {
        fprintf(stderr, "controlURL relativo fallo: %s\n", desc.control_url.c_str());
        return false;
    }
    return true;
}

static bool upnp_service_test()
{
    MockHttp mock;
    if (!mock.start()) {
        fprintf(stderr, "no se pudo iniciar mock HTTP\n");
        return false;
    }
    Config cfg;
    cfg.enabled = true;
    cfg.local_ip = "192.168.1.50";
    cfg.internal_port = 54321;
    cfg.timeout_ms = 1000;
    cfg.upnp_location = "http://127.0.0.1:" + std::to_string(mock.port) + "/desc.xml";
    Service service;
    service.start(cfg);
    bool ok = wait_state(service, State::Mapped, 3000);
    Status s = service.status();
    if (!ok || s.method != Method::Upnp || s.external_ip != "203.0.113.7" ||
        s.external_port != 54321 || s.internal_port != 54321 ||
        s.router != "MockRouter" || s.state != State::Mapped) {
        fprintf(stderr, "UPnP mapeo fallo: state=%s method=%s ip=%s port=%d router=%s msg=%s\n",
                stateLabel(s.state), methodLabel(s.method), s.external_ip.c_str(),
                s.external_port, s.router.c_str(), s.message.c_str());
        ok = false;
    }
    service.stop();
    {
        std::lock_guard<std::mutex> lock(mock.mutex);
        if (mock.add_count < 1 || mock.external_ip_count < 1 ||
            mock.delete_count < 1) {
            fprintf(stderr, "UPnP peticiones incompletas add=%d ext=%d del=%d\n",
                    mock.add_count, mock.external_ip_count, mock.delete_count);
            ok = false;
        }
    }
    if (service.status().state != State::Idle || service.active()) {
        fprintf(stderr, "servicio UPnP no quedo detenido\n");
        ok = false;
    }
    mock.finish();
    return ok;
}

static bool natpmp_fallback_test()
{
    MockNatPmp mock;
    if (!mock.start()) {
        fprintf(stderr, "no se pudo iniciar mock NAT-PMP\n");
        return false;
    }
    Config cfg;
    cfg.enabled = true;
    cfg.local_ip = "192.168.1.50";
    cfg.internal_port = 54321;
    cfg.timeout_ms = 250;
    cfg.upnp_location = "http://127.0.0.1:1/none";
    cfg.gateway_ip = "127.0.0.1";
    cfg.natpmp_port = mock.port;
    Service service;
    service.start(cfg);
    bool ok = wait_state(service, State::Mapped, 4000);
    Status s = service.status();
    if (!ok || s.method != Method::NatPmp || s.external_ip != "198.51.100.9" ||
        s.external_port != 55321 || s.internal_port != 54321 ||
        s.router != "127.0.0.1") {
        fprintf(stderr, "NAT-PMP fallback fallo: state=%s method=%s ip=%s ext=%d msg=%s\n",
                stateLabel(s.state), methodLabel(s.method), s.external_ip.c_str(),
                s.external_port, s.message.c_str());
        ok = false;
    }
    service.stop();
    {
        std::lock_guard<std::mutex> lock(mock.mutex);
        if (mock.map_count < 1 || mock.delete_count < 1) {
            fprintf(stderr, "NAT-PMP peticiones incompletas map=%d del=%d\n",
                    mock.map_count, mock.delete_count);
            ok = false;
        }
    }
    mock.finish();
    return ok;
}

static bool failure_and_disabled_test()
{
    Config cfg;
    cfg.enabled = true;
    cfg.local_ip = "192.168.1.50";
    cfg.internal_port = 54321;
    cfg.timeout_ms = 150;
    cfg.upnp_location = "http://127.0.0.1:1/none";
    cfg.gateway_ip = "127.0.0.1";
    cfg.natpmp_port = 9;
    Service service;
    service.start(cfg);
    bool ok = wait_state(service, State::Failed, 4000);
    Status s = service.status();
    if (!ok || s.state != State::Failed || s.message.find("UPnP") == std::string::npos ||
        s.message.find("NAT-PMP") == std::string::npos) {
        fprintf(stderr, "fallo esperado incorrecto: state=%s msg=%s\n",
                stateLabel(s.state), s.message.c_str());
        ok = false;
    }
    service.stop();

    Config disabled;
    disabled.enabled = false;
    disabled.internal_port = 12345;
    service.start(disabled);
    s = service.status();
    if (s.state != State::Disabled || s.internal_port != 12345 || service.active()) {
        fprintf(stderr, "estado desactivado incorrecto\n");
        ok = false;
    }
    service.stop();
    s = service.status();
    if (s.state != State::Disabled) {
        fprintf(stderr, "estado desactivado se perdio al parar\n");
        ok = false;
    }
    return ok;
}

int main()
{
    printf("Fase 5 - Pruebas UPnP/NAT-PMP\n");
    bool ok = true;
    if (!parser_checks()) {
        fprintf(stderr, "Fallaron los parsers\n");
        ok = false;
    }
    if (ok && !upnp_service_test()) {
        fprintf(stderr, "Fallo el servicio UPnP\n");
        ok = false;
    }
    if (ok && !natpmp_fallback_test()) {
        fprintf(stderr, "Fallo el fallback NAT-PMP\n");
        ok = false;
    }
    if (ok && !failure_and_disabled_test()) {
        fprintf(stderr, "Fallo el escenario de error/desactivado\n");
        ok = false;
    }
#ifdef _WIN32
    WSACleanup();
#endif
    if (!ok) {
        return 1;
    }
    printf("netplay_nat_test: todas las comprobaciones pasaron\n");
    return 0;
}
