/*
 * netplay_identity.hpp - Fase 2 huella de conexion y cache de hashes
 *
 * Construye los 32 bytes que se intercambian en FINGERPRINT a partir de la
 * version de la app, la version del protocolo, el core, el contenido de la
 * ROM (con cache por ruta/tamanio/fecha), la BIOS en uso y el perfil de
 * configuracion (opciones de core y trucos).
 */

#ifndef RETROU_NETPLAY_IDENTITY_HPP
#define RETROU_NETPLAY_IDENTITY_HPP

#include <stdint.h>
#include <stddef.h>
#include <map>
#include <string>

namespace retrou {
namespace netplay_identity {

struct FingerprintInput {
    std::string appVersion;
    std::string protocolVersion;
    std::string system;
    std::string coreName;
    std::string coreVersion;
    std::string contentHash;      /* SHA-256 hexadecimal de la ROM */
    std::string biosId;           /* "none" si el core no usa BIOS externa */
    std::map<std::string, std::string> profile; /* opciones de core/trucos */
};

std::string hex(const uint8_t *data, size_t size);

/* SHA-256 de un archivo; devuelve false y motivo si no se puede leer. */
bool sha256File(const std::string &path, std::string &hash, std::string &error);

/*
 * Hash de contenido con cache por ruta, tamanio y fecha de modificacion.
 * cachePath apunta al archivo de cache (se crea si hace falta).
 */
bool cachedContentHash(const std::string &cachePath, const std::string &romPath,
                       std::string &hash, std::string &error);

/* Hash estable del perfil (claves ordenadas). Devuelve 64 hex o vacio. */
std::string profileHash(const std::map<std::string, std::string> &profile);

/* Construye la huella final de 32 bytes. */
bool buildFingerprint(const FingerprintInput &input,
                      uint8_t out[32]);

} /* namespace netplay_identity */
} /* namespace retrou */

#endif /* RETROU_NETPLAY_IDENTITY_HPP */
