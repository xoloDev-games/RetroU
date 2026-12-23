/*
 * netplay_nat.hpp - Fase 5: UPnP IGD / NAT-PMP y diagnostico de red.
 *
 * Abre el puerto TCP del host en el router en segundo plano y expone el
 * estado para la UI. En __WUT__ asume que netplay_init() ya inicializo la
 * libreria de sockets; el servicio se detiene antes de netplay_cleanup().
 */

#ifndef RETROU_NETPLAY_NAT_HPP
#define RETROU_NETPLAY_NAT_HPP

#include <atomic>
#include <stdint.h>
#include <stddef.h>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace retrou {
namespace netplay_nat {

enum class State {
    Idle,
    Searching,
    Mapping,
    Mapped,
    Failed,
    Disabled
};

enum class Method {
    None,
    Upnp,
    NatPmp
};

struct Config {
    bool enabled = true;
    std::string local_ip;
    int internal_port = 54321;
    int timeout_ms = 1500;
    /* Overrides para pruebas host; en consola quedan vacios. */
    std::string upnp_location;
    std::string gateway_ip;
    int natpmp_port = 5351;
    int lease_seconds = 3600;
    std::string mapping_description = "RetroU Netplay";
};

struct Status {
    State state = State::Idle;
    Method method = Method::None;
    std::string router;
    std::string internal_ip;
    int internal_port = 0;
    std::string external_ip;
    int external_port = 0;
    int lease_seconds = 0;
    std::string message;
    uint32_t elapsed_ms = 0;
};

const char *stateLabel(State state);
const char *methodLabel(Method method);

class Service {
public:
    Service();
    ~Service();
    Service(const Service &) = delete;
    Service &operator=(const Service &) = delete;

    void start(const Config &config);
    void stop();
    bool active() const;
    Status status() const;

private:
    void worker(Config config);

    mutable std::mutex mutex_;
    std::thread worker_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> active_{false};
    Status status_;
};

/* ---- Funciones puras para pruebas y parsers ---- */

struct UpnpDescription {
    std::string control_url;
    std::string service_type;
    std::string router_name;
};

bool parse_ssdp_location(const char *response, size_t len,
                         std::string *location, std::string *server);
bool parse_upnp_description(const std::string &xml,
                            const std::string &base_url,
                            UpnpDescription *out);
bool parse_upnp_external_ip(const std::string &xml, std::string *ip);
bool parse_upnp_error(const std::string &xml, int *code,
                      std::string *description);
bool parse_http_response(const std::string &raw, int *status_code,
                         std::string *body, std::string *error);

std::string build_upnp_add_mapping(const std::string &service_type,
                                   const std::string &internal_ip,
                                   int internal_port, int external_port,
                                   int lease_seconds,
                                   const std::string &description);
std::string build_upnp_delete_mapping(const std::string &service_type,
                                      int external_port);
std::string build_upnp_get_external_ip(const std::string &service_type);

std::vector<uint8_t> natpmp_build_external_address_request();
std::vector<uint8_t> natpmp_build_mapping_request(uint8_t opcode,
                                                  uint16_t internal_port,
                                                  uint16_t external_port,
                                                  uint32_t lifetime);
bool natpmp_parse_external_address(const uint8_t *data, size_t len,
                                   uint16_t *result, std::string *external_ip,
                                   uint32_t *epoch);
bool natpmp_parse_mapping_response(const uint8_t *data, size_t len,
                                   uint8_t expected_opcode, uint16_t *result,
                                   uint16_t *internal_port,
                                   uint16_t *external_port,
                                   uint32_t *lifetime, uint32_t *epoch);

} /* namespace netplay_nat */
} /* namespace retrou */

#endif /* RETROU_NETPLAY_NAT_HPP */
