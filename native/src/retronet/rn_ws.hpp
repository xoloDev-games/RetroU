/*
 * rn_ws.hpp - Interfaz del relay WebSocket (wss://.../v1/relay).
 * Implementacion real en Wii U: CurlWebSocketTransport (rn_curl.hpp).
 * En pruebas host se inyecta un transporte simulado.
 */

#ifndef RETROU_RETRONET_WS_HPP
#define RETROU_RETRONET_WS_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace retrou {
namespace retronet {

class WebSocketTransport {
public:
    using MessageHandler = std::function<void(const uint8_t *data, size_t len)>;
    using EventHandler = std::function<void()>;
    virtual ~WebSocketTransport() = default;

    virtual void setHandlers(MessageHandler onMessage, EventHandler onOpen, EventHandler onClose) = 0;
    virtual bool connect(const std::string &url, const std::string &token) = 0;
    virtual bool send(const uint8_t *data, size_t len) = 0;
    virtual void update() = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    virtual bool isClosed() const = 0;
    virtual std::string lastError() const = 0;
};

using WebSocketFactory = std::function<std::unique_ptr<WebSocketTransport>()>;

} /* namespace retronet */
} /* namespace retrou */

#endif /* RETROU_RETRONET_WS_HPP */
