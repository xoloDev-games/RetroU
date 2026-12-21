/*
 * netplay_identity_test.cpp - Fase 2 huella de conexion y cache de hashes
 *
 * Compilacion host (requiere mbedtls sha256):
 *   cl /nologo /std:c++17 /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS
 *       /DMBEDTLS_CONFIG_FILE=\"bios_mbedtls_config.h\"
 *       /I native\src /I native\build\bios-test-deps
 *       /I native\build\bios-test-deps\include
 *       native\tests\netplay_identity_test.cpp
 *       native\src\netplay_identity.cpp native\src\rom_settings.cpp
 *       native\build\bios-test-deps\library\sha256.c
 *       native\build\bios-test-deps\library\platform_util.c
 *       /Fo:native\build\ /Fe:native\build\netplay-identity-test.exe
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

#include "netplay_identity.hpp"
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
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)),
                       std::istreambuf_iterator<char>());
}

int main(int argc, char **argv)
{
    const std::string root = argc > 1 ? argv[1]
                                      : std::string("native/build/netplay-identity-fixtures");
    retrou::makeDataDirectory(root);
    const std::string abcPath = root + "/abc.bin";
    {
        std::ofstream out(abcPath, std::ios::binary);
        out << "abc";
    }

    using namespace retrou::netplay_identity;

    std::string hash, error;
    CHECK(sha256File(abcPath, hash, error),
          "sha256File devuelve true para archivo valido");
    CHECK(hash == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "sha256File coincide con NIST abc");

    const std::string cachePath = root + "/cache.conf";
    std::remove(cachePath.c_str());
    std::string cached, cachedAgain, cacheError;
    CHECK(cachedContentHash(cachePath, abcPath, cached, cacheError),
          "cachedContentHash primera llamada");
    CHECK(cached == hash, "hash cacheado coincide con SHA-256");
    CHECK(cachedContentHash(cachePath, abcPath, cachedAgain, cacheError) &&
          cachedAgain == cached,
          "cachedContentHash segunda llamada usa cache");
    CHECK(readAll(cachePath).find(cached) != std::string::npos,
          "cache contiene el hash calculado");

    {
        std::ofstream out(abcPath, std::ios::binary | std::ios::trunc);
        out << "abcd";
    }
    std::string changed;
    CHECK(cachedContentHash(cachePath, abcPath, changed, cacheError) &&
          changed != cached,
          "cache invalida si cambia la ROM");
    CHECK(cachedContentHash(root + "/nested/cache.conf", abcPath, changed,
                            cacheError) &&
          !changed.empty(),
          "ruta de cache en subdirectorio se crea sin romper el calculo");

    std::map<std::string, std::string> profileA;
    profileA["fceumm_ramstate"] = "fill $ff";
    profileA["fceumm_overscan_v"] = "disabled";
    std::map<std::string, std::string> profileB;
    profileB["fceumm_overscan_v"] = "disabled";
    profileB["fceumm_ramstate"] = "fill $ff";
    const std::string profileHashA = profileHash(profileA);
    CHECK(profileHashA.size() == 64 && profileHashA == profileHash(profileB),
          "profileHash es estable e independiente del orden");
    profileB["fceumm_ramstate"] = "fill $00";
    CHECK(profileHashA != profileHash(profileB),
          "profileHash cambia si cambia el perfil");

    FingerprintInput input;
    input.appVersion = "0.10.1";
    input.protocolVersion = "2";
    input.system = "nes";
    input.coreName = "FCEUmm";
    input.coreVersion = "1.0";
    input.contentHash = cached;
    input.biosId = "none";
    input.profile = profileA;
    netplay_fingerprint fp1, fp2, fp3;
    CHECK(buildFingerprint(input, &fp1), "buildFingerprint correcto");
    CHECK(fp1.protocol == 2 && std::strcmp(fp1.app, "0.10.1") == 0,
          "fingerprint incluye protocolo y version de app");
    CHECK(buildFingerprint(input, &fp2) &&
          std::memcmp(&fp1, &fp2, sizeof(fp1)) == 0,
          "buildFingerprint determinista");
    FingerprintInput other = input;
    other.protocolVersion = "3";
    CHECK(buildFingerprint(other, &fp3) && fp1.protocol != fp3.protocol,
          "la version del protocolo forma parte de la huella");
    other = input;
    other.contentHash = changed;
    CHECK(buildFingerprint(other, &fp3) &&
          std::memcmp(fp1.content, fp3.content,
                      NETPLAY_FINGERPRINT_HASH_SIZE) != 0,
          "el hash del contenido forma parte de la huella");
    other = input;
    other.profile["fceumm_ramstate"] = "fill $00";
    CHECK(buildFingerprint(other, &fp3) &&
          std::memcmp(fp1.profile, fp3.profile,
                      NETPLAY_FINGERPRINT_HASH_SIZE) != 0,
          "el perfil forma parte de la huella");
    other = input;
    other.biosId = "other";
    CHECK(buildFingerprint(other, &fp3) &&
          std::memcmp(fp1.bios, fp3.bios,
                      NETPLAY_FINGERPRINT_HASH_SIZE) != 0,
          "la BIOS forma parte de la huella");
    other = input;
    other.coreVersion = "2.0";
    CHECK(buildFingerprint(other, &fp3) &&
          std::memcmp(fp1.core, fp3.core,
                      NETPLAY_FINGERPRINT_HASH_SIZE) != 0,
          "la compilacion del core forma parte de la huella");

    if (g_failures > 0) {
        std::fprintf(stderr, "Fallaron %d comprobaciones\n", g_failures);
        return 1;
    }
    std::printf("netplay_identity_test: todas las comprobaciones pasaron\n");
    return 0;
}
