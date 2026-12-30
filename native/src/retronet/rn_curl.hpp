/*
 * rn_curl.hpp - Transporte HTTP(S) y WebSocket(S) con libcurl (Wii U/WUT).
 * Requiere compilar con -DRETRONET_ENABLE_CURL=1 y enlazar curl + mbedtls
 * (ya presentes en RetroU). Usa el CA bundle del actualizador.
 */

#ifndef RETROU_RETRONET_CURL_HPP
#define RETROU_RETRONET_CURL_HPP

#ifdef RETRONET_ENABLE_CURL

#include <memory>
#include <string>

#include "rn_rendezvous.hpp"
#include "rn_ws.hpp"

namespace retrou {
namespace retronet {

class CurlHttpTransport : public HttpTransport {
public:
    CurlHttpTransport();
    HttpResponse request(const HttpRequest &request) override;

private:
    bool initialized_ = false;
    std::string initError_;
};

std::unique_ptr<WebSocketTransport> createCurlWebSocketTransport();

/* Logger opcional de diagnostico del WebSocket (se reenvia al log de RetroU). */
void setCurlWsLogger(void (*logger)(const char *message));

} /* namespace retronet */
} /* namespace retrou */

#endif /* RETRONET_ENABLE_CURL */

#endif /* RETROU_RETRONET_CURL_HPP */
