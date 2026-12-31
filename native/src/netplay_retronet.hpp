/*
 * netplay_retronet.hpp - Puente entre el netplay v6 (netplay.cpp) y el cliente
 * RetroNet C++ (retronet/rn_session.*).
 *
 * Un Bridge arranca un hilo de red propio que ejecuta HostSession o
 * GuestSession (HTTP/STUN/WebSocket bloqueantes fuera del hilo de juego) y
 * expone colas de mensajes fiables compatibles con netplay_send/netplay_recv.
 */

#ifndef RETROU_NETPLAY_RETRONET_HPP
#define RETROU_NETPLAY_RETRONET_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "retronet/rn_rendezvous.hpp"
#include "retronet/rn_ws.hpp"

namespace retrou {
namespace netplay_retronet {

struct Config {
    bool host = true;
    std::string lobbyUrl;
    std::string roomCode; /* guest: obligatorio; host: opcional (vacio = automatico) */
    std::string password;
    std::string username;
    std::string hostName;
    std::string game;
    std::string system;
    std::string fingerprint; /* hash de contenido de la ROM para filtrar salas */
    bool listed = true;      /* false = sala personalizada (oculta del listado) */
    int maxPlayers = 2;      /* peers totales en el lobby (host incluido) */
    bool forceRelay = false;
    int connectTimeoutMs = 4500;
    int pollIntervalMs = 0;
    int reliableMtu = 1200;
    void (*log)(const char *message) = nullptr;
};

/* Dependencias inyectables para pruebas host (sin libcurl). En produccion se
 * omiten y el Bridge crea CurlHttpTransport + WebSocket libcurl. */
struct Deps {
    retronet::HttpTransport *http = nullptr;
    retronet::WebSocketFactory wsFactory;
};

/* Consulta rapida al lobby (GET /v1/rooms/:id) para el preflight del guest.
 * Bloqueante (HTTP); devuelve false con *error legible si no hay sala. */
bool probeRoom(const std::string &lobbyUrl, const std::string &roomCode,
               std::string *error, retronet::RoomSummary *summary = nullptr,
               const Deps *deps = nullptr);

/* Lista salas abiertas del lobby para un sistema y (si se indica) un hash de
 * ROM. Filtra tambien en cliente: nunca devuelve salas ocultas, con contrasena,
 * de otro sistema, de otro hash o llenas. */
bool listRooms(const std::string &lobbyUrl, const std::string &system,
               const std::string &fingerprint,
               std::vector<retronet::RoomSummary> *out, std::string *error,
               const Deps *deps = nullptr);

class Bridge {
public:
    Bridge();
    ~Bridge();
    Bridge(const Bridge &) = delete;
    Bridge &operator=(const Bridge &) = delete;

    bool start(const Config &config, const Deps *deps = nullptr);
    void stop();

    bool running() const;
    bool connected() const;
    bool send(const uint8_t *data, size_t len);
    bool hasIncoming() const;
    bool recv(std::vector<uint8_t> &out);

    std::string roomCode() const;
    std::string pathKind() const; /* direct | relay | none */
    std::string lastError() const;
    std::string status() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

/* Puente multi-peer para FBNeo (hasta 5 invitados): traduce entre los ids
 * logicos 1..5 de netplay_multi y los peerId de 32 bits de RetroNet. */
class MultiBridge {
public:
    MultiBridge();
    ~MultiBridge();
    MultiBridge(const MultiBridge &) = delete;
    MultiBridge &operator=(const MultiBridge &) = delete;

    bool start(const Config &config, const Deps *deps = nullptr);
    void stop();

    bool running() const;
    bool connected() const; /* host: algun invitado conectado; guest: conectado al host */
    int connectedGuests() const;
    bool sendTo(uint8_t logicalPeer, const uint8_t *data, size_t len);
    bool broadcast(const uint8_t *data, size_t len);
    bool popMessage(uint8_t *logicalPeer, std::vector<uint8_t> &out);
    bool popDisconnected(uint8_t *logicalPeer);

    std::string roomCode() const;
    std::string pathKind() const;
    std::string lastError() const;
    std::string status() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} /* namespace netplay_retronet */
} /* namespace retrou */

#endif /* RETROU_NETPLAY_RETRONET_HPP */
