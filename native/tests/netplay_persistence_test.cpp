/*
 * netplay_persistence_test.cpp - Fases 2.5/3 perfil y persistencia online
 *
 * Pruebas host de serializacion/validacion de perfil, capa de configuracion,
 * rutas online, escritura atomica, respaldo rotativo de 3 copias, copia segura
 * y escritor asincrono de SRAM.
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "netplay_identity.hpp"
#include "netplay_persistence.hpp"
#include "netplay_profile.hpp"
#include "rom_settings.hpp"

static int g_failures = 0;

#define CHECK(cond, label) \
    do { \
        if (!(cond)) { \
            std::fprintf(stderr, "FALLO: %s\n", label); \
            ++g_failures; \
        } \
    } while (0)

static std::string readAll(const std::string &path)
{
    std::string out;
    retrou::netplay_persistence::readFile(path, out);
    return out;
}

static void writeText(const std::string &path, const std::string &text)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

int main(int argc, char **argv)
{
    using namespace retrou::netplay_profile;
    using namespace retrou::netplay_persistence;

    const std::string root = argc > 1 ? argv[1]
        : std::string("native/build/netplay-persistence-fixtures");
    retrou::makeDataDirectory(root);
    std::remove((root + "/atomic.bin").c_str());
    for (int i = 1; i <= 3; ++i) {
        std::remove((root + "/atomic.bin.bak." + std::to_string(i)).c_str());
    }

    std::map<std::string, std::string> profile;
    profile["fceumm_ramstate"] = "fill $ff";
    profile["fceumm_overscan_v"] = "disabled";
    const std::string serialized = serialize(profile);
    CHECK(!serialized.empty() &&
          serialized.find("fceumm_overscan_v=disabled\n") <
              serialized.find("fceumm_ramstate=fill $ff\n"),
          "serialize ordena claves de forma canonica");
    std::map<std::string, std::string> parsed;
    CHECK(parse(reinterpret_cast<const uint8_t *>(serialized.data()),
                serialized.size(), parsed) &&
          parsed == profile,
          "parse recupera el perfil serializado");

    std::map<std::string, std::string> emptyProfile;
    CHECK(serialize(emptyProfile).empty() &&
          parse(nullptr, 0, parsed) && parsed.empty(),
          "perfil vacio es valido");
    CHECK(!parse(reinterpret_cast<const uint8_t *>("sin_igual\n"), 10, parsed),
          "parse rechaza linea sin '='");
    CHECK(!parse(reinterpret_cast<const uint8_t *>("=valor\n"), 7, parsed),
          "parse rechaza clave vacia");
    CHECK(!parse(reinterpret_cast<const uint8_t *>("clave\n"), 6, parsed),
          "parse rechaza linea incompleta");
    std::string huge(kMaxSerializedSize + 10, 'a');
    huge += "=1\n";
    CHECK(!parse(reinterpret_cast<const uint8_t *>(huge.data()), huge.size(),
                 parsed),
          "parse rechaza perfil demasiado grande");

    std::map<std::string, std::string> local;
    local["fceumm_ramstate"] = "fill $00";
    local["local_only"] = "si";
    std::map<std::string, std::string> layered = mergeLayer(local, profile);
    CHECK(layered["fceumm_ramstate"] == "fill $ff" &&
          layered["fceumm_overscan_v"] == "disabled" &&
          layered["local_only"] == "si" &&
          local["fceumm_ramstate"] == "fill $00",
          "mergeLayer sobrescribe solo el perfil del host sin tocar local");

    CHECK(retrou::netplay_identity::profileHash(profile).size() == 64 &&
          retrou::netplay_identity::profileHash(profile) ==
              hash(reinterpret_cast<const uint8_t *>(serialized.data()),
                   serialized.size()),
          "profileHash coincide con el hash del perfil serializado");

    const std::string contentHash =
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    CHECK(gameKey(contentHash) == "0123456789abcdef",
          "gameKey usa 16 hex del hash de contenido");
    CHECK(onlineSaveDirectory("/sd", "nes", contentHash) ==
              "/sd/retrou/saves/nes/online/0123456789abcdef",
          "directorio online de SRAM separado");
    CHECK(onlineConfigDirectory("/sd", "nes", contentHash) ==
              "/sd/retrou/config/nes/online/0123456789abcdef",
          "directorio online de configuracion separado");
    CHECK(sramFileName("/vol/roms/Super Mario Bros. 3.nes") ==
              "Super Mario Bros. 3.srm",
          "nombre SRAM derivado de la ROM");

    const std::string atomic = root + "/atomic.bin";
    for (int i = 1; i <= 5; ++i) {
        const std::string text = "version-" + std::to_string(i);
        CHECK(writeFileAtomic(atomic,
                              reinterpret_cast<const uint8_t *>(text.data()),
                              text.size(), true),
              "writeFileAtomic con rotacion");
    }
    CHECK(readAll(atomic) == "version-5",
          "destino atomico contiene la ultima version");
    std::string unused;
    CHECK(readAll(atomic + ".bak.1") == "version-4" &&
          readAll(atomic + ".bak.2") == "version-3" &&
          readAll(atomic + ".bak.3") == "version-2" &&
          !retrou::netplay_persistence::readFile(atomic + ".bak.4", unused),
          "rotacion conserva exactamente las 3 copias anteriores");

    std::string error;
    const std::string profilePath = onlineProfilePath(root, "nes", contentHash);
    CHECK(saveOnline(profilePath, serialized, &error),
          "saveOnline escribe el perfil online");
    std::map<std::string, std::string> loaded;
    CHECK(loadOnline(profilePath, loaded) && loaded == profile,
          "loadOnline recupera el perfil guardado");

    const std::string source = root + "/source.srm";
    const std::string dest = root + "/dest.srm";
    writeText(source, "sram-original");
    writeText(dest, "sram-local");
    CHECK(copyFileAtomic(source, dest, true, &error),
          "copyFileAtomic reemplaza el destino");
    CHECK(readAll(dest) == "sram-original" &&
          readAll(dest + ".bak.1") == "sram-local",
          "copyFileAtomic respalda la SRAM local antes de reemplazarla");

    const std::string asyncPath = root + "/async.srm";
    std::remove(asyncPath.c_str());
    std::string asyncError;
    AsyncSramWriter writer;
    writer.start(asyncPath);
    const char first[] = "checkpoint-1";
    writer.submit(first, sizeof(first) - 1);
    CHECK(writer.flush() && readAll(asyncPath) == "checkpoint-1",
          "AsyncSramWriter escribe el primer checkpoint con flush");
    const char second[] = "checkpoint-2";
    const char third[] = "checkpoint-3";
    writer.submit(second, sizeof(second) - 1);
    writer.submit(third, sizeof(third) - 1);
    writer.stop();
    CHECK(readAll(asyncPath) == "checkpoint-3" && writer.lastOk(),
          "AsyncSramWriter conserva la ultima SRAM al detener");

    if (g_failures > 0) {
        std::fprintf(stderr, "Fallaron %d comprobaciones\n", g_failures);
        return 1;
    }
    std::printf("netplay_persistence_test: todas las comprobaciones pasaron\n");
    return 0;
}
