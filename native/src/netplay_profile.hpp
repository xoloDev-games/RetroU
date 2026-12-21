/*
 * netplay_profile.hpp - Fase 2.5 perfil de configuracion por sala
 *
 * Serializa de forma canonica las opciones de core y trucos por juego que el
 * host envia al cliente. El cliente guarda el perfil en el directorio online
 * y lo aplica como capa sobre su configuracion local.
 */

#ifndef RETROU_NETPLAY_PROFILE_HPP
#define RETROU_NETPLAY_PROFILE_HPP

#include <stddef.h>
#include <stdint.h>
#include <map>
#include <string>

namespace retrou {
namespace netplay_profile {

/* Tamano maximo del perfil serializado en un mensaje PROFILE. */
constexpr size_t kMaxSerializedSize = 2048;
constexpr size_t kMaxKeyLength = 128;
constexpr size_t kMaxValueLength = 1024;

/*
 * Serializa un mapa clave/valor de forma canonica (claves ordenadas, lineas
 * clave=valor). Devuelve vacio si el perfil no cumple los limites.
 */
std::string serialize(const std::map<std::string, std::string> &values);

/*
 * Parsea y valida un perfil serializado. Rechaza datos truncados, claves o
 * valores vacios/invalidos, lineas sin '=' y tamanios fuera de limite.
 */
bool parse(const uint8_t *data, size_t len,
           std::map<std::string, std::string> &out);

/* SHA-256 hexadecimal de los bytes de un perfil serializado (64 hex). */
std::string hash(const uint8_t *data, size_t len);

/*
 * Aplica el perfil del host como capa sobre la configuracion local:
 * devuelve una copia de local con las claves de layer sobrescritas.
 */
std::map<std::string, std::string> mergeLayer(
    const std::map<std::string, std::string> &local,
    const std::map<std::string, std::string> &layer);

/* Guarda/carga el perfil online en perfiles.conf dentro del directorio online. */
bool saveOnline(const std::string &path, const std::string &serialized,
                std::string *error);
bool loadOnline(const std::string &path,
                std::map<std::string, std::string> &out);

} /* namespace netplay_profile */
} /* namespace retrou */

#endif /* RETROU_NETPLAY_PROFILE_HPP */
