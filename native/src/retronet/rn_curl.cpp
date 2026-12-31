#include "rn_curl.hpp"

#ifdef RETRONET_ENABLE_CURL

#include <curl/curl.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/socket.h>
#endif

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <mutex>
#include <sys/stat.h>
#include <vector>

#include "../update_ca_bundle.hpp"

namespace retrou {
namespace retronet {
namespace {

constexpr size_t kMaxHttpBody = 2 * 1024 * 1024;
constexpr size_t kMaxWsMessage = 64 * 1024;
constexpr size_t kMaxWsRxFramesPerUpdate = 64;

void (*g_wsLogger)(const char *) = nullptr;

void wsLog(const std::string &message) {
    if (g_wsLogger && !message.empty()) g_wsLogger(message.c_str());
}

bool ensureCurl(std::string *error) {
    static std::once_flag once;
    static CURLcode status = CURLE_OK;
    std::call_once(once, []() { status = curl_global_init(CURL_GLOBAL_DEFAULT); });
    if (status != CURLE_OK) {
        if (error) *error = std::string("curl_global_init: ") + curl_easy_strerror(status);
        return false;
    }
    return true;
}

size_t httpWriteCallback(char *data, size_t size, size_t count, void *userdata) {
    if (size && count > SIZE_MAX / size) return 0;
    const size_t bytes = size * count;
    std::string *body = static_cast<std::string *>(userdata);
    if (body->size() + bytes > kMaxHttpBody) return 0;
    body->append(data, bytes);
    return bytes;
}

const char *ensureEmptyCaPath() {
    /* curl 8.7.1 con mbedTLS parsea CURLOPT_CAPATH aunque se haya pasado
     * CURLOPT_CAINFO_BLOB. El libcurl de WUT compila
     * --with-ca-path=/vol/storage_mlc01/sys/title/0005001b/10054000/content/scerts,
     * que en Cemu no existe y hace fallar TLS ("Problem with the SSL CA cert").
     * Apuntamos CAPATH a un directorio vacio de la SD; los certificados reales
     * siguen viniendo del blob CA del actualizador. */
    static std::once_flag once;
    static std::string path;
    std::call_once(once, []() {
        const char *root = "/vol/external01/retrou";
        const char *config = "/vol/external01/retrou/config";
        const char *empty = "/vol/external01/retrou/config/retronet-ca-empty";
        if (mkdir(root, 0777) != 0 && errno != EEXIST) {
            /* sin SD: dejar el path vacio para no anadir un CAPATH invalido */
        }
        if (mkdir(config, 0777) != 0 && errno != EEXIST) {
        }
        if (mkdir(empty, 0777) == 0 || errno == EEXIST) {
            path = empty;
        }
    });
    return path.empty() ? nullptr : path.c_str();
}

void applyTlsOptions(CURL *curl) {
    static curl_blob ca{
        const_cast<char *>(kUpdateCaBundle),
        static_cast<size_t>(sizeof(kUpdateCaBundle) - 1),
        CURL_BLOB_NOCOPY,
    };
    curl_easy_setopt(curl, CURLOPT_CAINFO_BLOB, &ca);
    const char *emptyCaPath = ensureEmptyCaPath();
    if (emptyCaPath) {
        curl_easy_setopt(curl, CURLOPT_CAPATH, emptyCaPath);
    }
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
}

class CurlWebSocketTransport : public WebSocketTransport {
public:
    CurlWebSocketTransport() = default;
    ~CurlWebSocketTransport() override { close(); }

    void setHandlers(MessageHandler onMessage, EventHandler onOpen, EventHandler onClose) override {
        onMessage_ = std::move(onMessage);
        onOpen_ = std::move(onOpen);
        onClose_ = std::move(onClose);
    }

    bool connect(const std::string &url, const std::string &token) override {
        releaseCurl();
        error_.clear();
        closed_ = false;
        if (!ensureCurl(&error_)) {
            closed_ = true;
            return false;
        }
        std::string fullUrl = url;
        fullUrl += (fullUrl.find('?') == std::string::npos) ? "?token=" : "&token=";
        fullUrl += urlEncode(token);

        CURL *curl = curl_easy_init();
        if (!curl) {
            error_ = "curl_easy_init fallo";
            closed_ = true;
            return false;
        }
        char errorBuffer[CURL_ERROR_SIZE] = {};
        applyTlsOptions(curl);
        curl_easy_setopt(curl, CURLOPT_URL, fullUrl.c_str());
        curl_easy_setopt(curl, CURLOPT_CONNECT_ONLY, 2L); /* handshake WebSocket y devolver control */
        curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https,ws,wss");
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
        /* Reconectar el WS ocurre dentro del bucle de red: acotar el tiempo
         * para no superar el timeout de peer (10 s) si el relay no responde. */
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 4000L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 6000L);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "RetroU-RetroNet/0.2");
        curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errorBuffer);

        const CURLcode result = curl_easy_perform(curl);
        if (result != CURLE_OK) {
            error_ = std::string("ws_connect: ") + curl_easy_strerror(result);
            if (errorBuffer[0]) error_ += std::string(" (") + errorBuffer + ")";
            curl_easy_cleanup(curl);
            closed_ = true;
            return false;
        }
        /* Tras el handshake, curl_ws_recv/curl_ws_send deben devolver
         * CURLE_AGAIN en vez de bloquear el hilo de red si el socket sigue en
         * modo bloqueante. */
        {
            curl_socket_t sock = CURL_SOCKET_BAD;
            if (curl_easy_getinfo(curl, CURLINFO_ACTIVESOCKET, &sock) == CURLE_OK &&
                sock != CURL_SOCKET_BAD) {
#ifdef _WIN32
                u_long mode = 1;
                ioctlsocket(sock, FIONBIO, &mode);
#else
                const int flags = fcntl(sock, F_GETFL, 0);
                if (flags >= 0) fcntl(sock, F_SETFL, flags | O_NONBLOCK);
#endif
            }
        }
        curl_ = curl;
        open_ = true;
        closed_ = false;
        tx_.clear();
        txOffset_ = 0;
        flushPending_ = false;
        txLogCount_ = 0;
        rxLogCount_ = 0;
        rxMessage_.clear();
        rxActive_ = false;
        wsLog("ws_connect_ok url=" + url);
        if (onOpen_) onOpen_();
        return true;
    }

    bool send(const uint8_t *data, size_t len) override {
        if (!open_ || !curl_ || !data || len == 0) return false;
        if (tx_.size() - txOffset_ + len > 256 * 1024) return false;
        tx_.insert(tx_.end(), data, data + len);
        flushTx();
        return true;
    }

    void update() override {
        if (!open_ || !curl_) return;
        flushTx();
        if (!open_ || !curl_) return;
        for (size_t i = 0; i < kMaxWsRxFramesPerUpdate && open_ && curl_; ++i) {
            uint8_t buffer[4096];
            size_t received = 0;
            const curl_ws_frame *meta = nullptr;
            const CURLcode rc = curl_ws_recv(curl_, buffer, sizeof(buffer), &received, &meta);
            if (rc == CURLE_AGAIN) break;
            if (rc == CURLE_GOT_NOTHING) {
                failClosed("ws_cerrado_por_servidor");
                break;
            }
            if (rc != CURLE_OK) {
                failClosed(std::string("ws_recv: ") + curl_easy_strerror(rc));
                break;
            }
            const unsigned flags = meta ? unsigned(meta->flags) : 0u;
            const curl_off_t left = meta ? meta->bytesleft : 0;
            if (rxLogCount_ < 12) {
                ++rxLogCount_;
                wsLog("ws_rx type=" + std::to_string(received >= 4 ? int(buffer[3]) : -1) +
                      " flags=" + std::to_string(flags) +
                      " bytes=" + std::to_string(received) +
                      " left=" + std::to_string((long long)left));
            }
            if (flags & CURLWS_CLOSE) {
                failClosed("ws_close_frame");
                break;
            }
            if (flags & (CURLWS_PING | CURLWS_PONG)) continue;
            if (flags & (CURLWS_TEXT | CURLWS_BINARY | CURLWS_CONT)) {
                if (!rxActive_) {
                    rxActive_ = true;
                    rxBinary_ = (flags & CURLWS_BINARY) != 0;
                    rxMessage_.clear();
                }
                if (rxMessage_.size() + received <= kMaxWsMessage) {
                    rxMessage_.insert(rxMessage_.end(), buffer, buffer + received);
                } else {
                    rxActive_ = false;
                    rxMessage_.clear();
                    continue;
                }
                if (left == 0 && !(flags & CURLWS_CONT)) {
                    if (rxBinary_ && !rxMessage_.empty() && onMessage_) {
                        onMessage_(rxMessage_.data(), rxMessage_.size());
                    }
                    rxActive_ = false;
                    rxMessage_.clear();
                }
            }
        }
    }

    void close() override {
        if (curl_) {
            if (open_) {
                size_t sent = 0;
                curl_ws_send(curl_, "", 0, &sent, 0, CURLWS_CLOSE);
            }
            curl_easy_cleanup(curl_);
            curl_ = nullptr;
        }
        open_ = false;
        closed_ = true;
        tx_.clear();
        txOffset_ = 0;
        flushPending_ = false;
        rxMessage_.clear();
        rxActive_ = false;
    }

    bool isOpen() const override { return open_; }
    bool isClosed() const override { return closed_; }
    std::string lastError() const override { return error_; }

private:
    void releaseCurl() {
        if (curl_) {
            curl_easy_cleanup(curl_);
            curl_ = nullptr;
        }
        open_ = false;
        flushPending_ = false;
    }

    void flushTx() {
        if (!open_ || !curl_) return;
        if (txOffset_ >= tx_.size()) {
            tx_.clear();
            txOffset_ = 0;
        }
        if (tx_.empty()) {
            if (!flushPending_) return;
            /* curl_ws_send pudo dejar bytes en su sendbuf interno tras
             * CURLE_AGAIN; un frame vacio fuerza ws_flush sin corromper el
             * mensaje pendiente (el relay ignora payloads vacios). */
            size_t sent = 0;
            uint8_t dummy = 0;
            const CURLcode rc = curl_ws_send(curl_, &dummy, 0, &sent, 0, CURLWS_BINARY);
            if (rc == CURLE_OK) {
                flushPending_ = false;
            } else if (rc != CURLE_AGAIN) {
                failClosed(std::string("ws_flush: ") + curl_easy_strerror(rc));
            }
            return;
        }
        while (txOffset_ < tx_.size()) {
            size_t sent = 0;
            const CURLcode rc = curl_ws_send(curl_, tx_.data() + txOffset_, tx_.size() - txOffset_,
                                             &sent, 0, CURLWS_BINARY);
            if (txLogCount_ < 12) {
                ++txLogCount_;
                const size_t remain = tx_.size() - txOffset_;
                wsLog("ws_tx type=" + std::to_string(remain >= 4 ? int(tx_[txOffset_ + 3]) : -1) +
                      " len=" + std::to_string(remain) +
                      " rc=" + std::to_string(int(rc)) +
                      " sent=" + std::to_string(sent));
            }
            /* libcurl puede devolver CURLE_AGAIN tras aceptar 'sent' bytes en
             * su sendbuf; hay que avanzar igualmente o se duplicaria el
             * payload en el siguiente intento. */
            if (sent > 0) txOffset_ += sent;
            if (rc == CURLE_OK) {
                flushPending_ = false;
                if (sent == 0) break;
                continue;
            }
            if (rc == CURLE_AGAIN) {
                flushPending_ = true;
                break;
            }
            failClosed(std::string("ws_send: ") + curl_easy_strerror(rc));
            break;
        }
        if (txOffset_ >= tx_.size()) {
            tx_.clear();
            txOffset_ = 0;
        }
    }

    void failClosed(const std::string &reason) {
        wsLog("ws_fail reason=" + reason);
        error_ = reason;
        releaseCurl();
        open_ = false;
        closed_ = true;
        tx_.clear();
        txOffset_ = 0;
        flushPending_ = false;
        rxMessage_.clear();
        rxActive_ = false;
        if (onClose_) onClose_();
    }

    CURL *curl_ = nullptr;
    bool open_ = false;
    bool closed_ = true;
    MessageHandler onMessage_;
    EventHandler onOpen_;
    EventHandler onClose_;
    std::string error_;
    std::vector<uint8_t> tx_;
    size_t txOffset_ = 0;
    bool flushPending_ = false;
    int txLogCount_ = 0;
    int rxLogCount_ = 0;
    std::vector<uint8_t> rxMessage_;
    bool rxActive_ = false;
    bool rxBinary_ = false;
};

} /* namespace */

CurlHttpTransport::CurlHttpTransport() {
    initialized_ = ensureCurl(&initError_);
}

HttpResponse CurlHttpTransport::request(const HttpRequest &request) {
    HttpResponse response;
    if (!initialized_) {
        response.error = initError_.empty() ? std::string("curl no inicializado") : initError_;
        return response;
    }
    CURL *curl = curl_easy_init();
    if (!curl) {
        response.error = "curl_easy_init fallo";
        return response;
    }
    char errorBuffer[CURL_ERROR_SIZE] = {};
    curl_slist *headers = nullptr;
    headers = curl_slist_append(headers, "Expect:"); /* sin 100-continue en POST */
    for (const auto &header : request.headers) {
        const std::string line = header.first + ": " + header.second;
        headers = curl_slist_append(headers, line.c_str());
    }

    const int timeout = request.timeoutMs > 0 ? request.timeoutMs : 8000;
    applyTlsOptions(curl);
    curl_easy_setopt(curl, CURLOPT_URL, request.url.c_str());
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "RetroU-RetroNet/0.2");
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, long(std::min(timeout, 5000)));
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, long(timeout));
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, httpWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errorBuffer);

    const std::string &method = request.method;
    if (method == "POST") {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request.body.data());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, curl_off_t(request.body.size()));
    } else if (method == "GET" || method.empty()) {
        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    } else {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.c_str());
        if (!request.body.empty()) {
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request.body.data());
            curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, curl_off_t(request.body.size()));
        }
    }

    const CURLcode result = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    if (result == CURLE_OK) {
        response.ok = true;
        response.status = status;
    } else {
        response.ok = false;
        response.status = status;
        response.error = std::string("HTTP: ") + curl_easy_strerror(result);
        if (errorBuffer[0]) response.error += std::string(" (") + errorBuffer + ")";
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return response;
}

std::unique_ptr<WebSocketTransport> createCurlWebSocketTransport() {
    return std::unique_ptr<WebSocketTransport>(new CurlWebSocketTransport());
}

void setCurlWsLogger(void (*logger)(const char *message)) {
    g_wsLogger = logger;
}

} /* namespace retronet */
} /* namespace retrou */

#endif /* RETRONET_ENABLE_CURL */
