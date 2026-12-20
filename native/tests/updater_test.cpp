// UPDATE-STABLE host suite: parseRelease, newer, install/recover against
// synthetic ZIPs, mid-install failure, progress cancellation and the async
// Service with an injected fake transport. Fixtures come from
// prepare_updater_tests.py; updater_http.cpp is compiled against the curl stub.
#include "updater.hpp"
#include "updater_fixtures.h"
#include "rom_settings.hpp"
#include <curl/curl.h>
#include <cassert>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

using namespace retrou;
namespace fs = std::filesystem;

namespace {

std::string readAll(const fs::path &path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

void writeAll(const fs::path &path, const std::string &data)
{
    if (path.has_parent_path()) fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << data;
}

std::string assetJson(const std::string &tag, const std::string &url,
                      const std::string &digest, const std::string &size,
                      const std::string &flags = "\"draft\": false, \"prerelease\": false")
{
    // Empty url/digest/size omit the key, which exercises missing-field errors.
    return std::string("{") + flags + ", \"tag_name\": \"" + tag +
           "\", \"assets\": [{\"name\": \"RetroU-" + tag + ".zip\"" +
           (url.empty() ? "" : ", \"browser_download_url\": \"" + url + "\"") +
           (digest.empty() ? "" : ", \"digest\": \"" + digest + "\"") +
           (size.empty() ? "" : ", \"size\": " + size) + "}]}";
}

} // namespace

int main(int argc, char **argv)
{
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
#endif
    assert(argc == 2);
    const fs::path fixtures("native/build/updater-test-deps/fixtures");
    assert(fs::exists(fixtures / "good.zip"));
    const std::string wuhbData = readAll(fixtures / "wuhb.bin");
    const std::string rpxData = readAll(fixtures / "rpx.bin");
    const std::string licenseData = readAll(fixtures / "license.bin");
    const std::string newData = readAll(fixtures / "new.bin");
    const std::string oldData = readAll(fixtures / "old.bin");
    assert(!wuhbData.empty() && !rpxData.empty() && !licenseData.empty());
    const fs::path base = fs::path(argv[1]) /
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    fs::create_directories(base);
    auto scenario = [&](const char *name) {
        const auto path = base / name;
        fs::create_directories(path);
        return path;
    };
    const fs::path nesW = "wiiu/apps/RetroNESU/RetroNESU.wuhb";
    const fs::path nesR = "wiiu/apps/RetroNESU/RetroNESU.rpx";
    auto nesRoot = [&](const fs::path &root) {
        writeAll(root / nesW, oldData);
        writeAll(root / nesR, oldData);
    };
    auto noLeftovers = [&](const fs::path &root) {
        for (const auto &entry : fs::recursive_directory_iterator(root)) {
            const std::string name = entry.path().filename().string();
            assert(name.find(".retrou-") == std::string::npos);
        }
        assert(!fs::exists(root / "retrou/updates/transaction.conf"));
        assert(!fs::exists(root / "retrou/updates/transaction.conf.bak"));
    };

    // ---------------------------------------------------------------- newer()
    assert(update::newer("v0.9.0", "0.8.0"));
    assert(update::newer("1.0.0", "0.99.99"));
    assert(!update::newer("v0.8.0", "0.8.0"));
    assert(!update::newer("0.8.0", "v0.9.0"));
    assert(!update::newer("abc", "0.8.0"));
    assert(!update::newer("v0.9.0", "x.y.z"));

    // --------------------------------------------------------- parseRelease()
    {
        update::Release release;
        std::string error;
        const std::string tag = "v9.9.9";
        const std::string sha(64, 'a');
        const std::string url = "https://github.com/xoloDev-games/RetroU/releases/download/" +
                                tag + "/RetroU-" + tag + ".zip";
        const std::string ok = assetJson(tag, url, "sha256:" + sha, "123456");
        assert(update::parseRelease(ok, release, error) && error.empty());
        assert(release.version == tag && release.url == url &&
               release.sha256 == sha && release.bytes == 123456);
        // Sin prefijo v también vale; draft/prerelease se ignoran siempre.
        assert(update::parseRelease(assetJson("0.9.0",
                "https://github.com/xoloDev-games/RetroU/releases/download/0.9.0/RetroU-0.9.0.zip",
                "sha256:" + sha, "22"), release, error));
        assert(!update::parseRelease(assetJson(tag, url, "sha256:" + sha, "123456",
                "\"draft\": true, \"prerelease\": false"), release, error));
        assert(!update::parseRelease(assetJson(tag, url, "sha256:" + sha, "123456",
                "\"draft\": false, \"prerelease\": true"), release, error));
        // URL ajena al origen fijado.
        assert(!update::parseRelease(assetJson(tag, "https://evil.example/RetroU-" + tag + ".zip",
                "sha256:" + sha, "123456"), release, error));
        assert(!update::parseRelease(assetJson(tag, url + ".extra", "sha256:" + sha, "123456"),
                release, error));
        // Digest ausente o mal formado.
        assert(!update::parseRelease(assetJson(tag, url, "", "123456"), release, error));
        assert(!update::parseRelease(assetJson(tag, url, "md5:" + sha, "123456"), release, error));
        assert(!update::parseRelease(assetJson(tag, url, "sha256:" + sha.substr(0, 63), "123456"),
                release, error));
        std::string upper = "sha256:" + sha;
        for (auto &c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        assert(!update::parseRelease(assetJson(tag, url, upper, "123456"), release, error));
        // Tamaño fuera de rango o inválido.
        assert(!update::parseRelease(assetJson(tag, url, "sha256:" + sha, "21"), release, error));
        assert(!update::parseRelease(assetJson(tag, url, "sha256:" + sha, "536870913"), release, error));
        assert(!update::parseRelease(assetJson(tag, url, "sha256:" + sha, "12345x"), release, error));
        assert(!update::parseRelease(assetJson(tag, url, "sha256:" + sha, ""), release, error));
        // Asset ausente, duplicado, versión inválida y entrada que no es JSON.
        assert(!update::parseRelease(assetJson("v8.8.8", url, "sha256:" + sha, "123456"),
                release, error));
        const std::string dup = std::string("{\"draft\": false, \"prerelease\": false, \"tag_name\": \"") +
                tag + "\", \"assets\": [{\"name\": \"RetroU-" + tag + ".zip\", \"browser_download_url\": \"" +
                url + "\", \"digest\": \"sha256:" + sha + "\", \"size\": 123456}, " +
                "{\"name\": \"RetroU-" + tag + ".zip\", \"browser_download_url\": \"" + url +
                "\", \"digest\": \"sha256:" + sha + "\", \"size\": 123456}]}";
        assert(!update::parseRelease(dup, release, error));
        assert(!update::parseRelease(assetJson("v0.9", url, "sha256:" + sha, "123456"),
                release, error));
        assert(!update::parseRelease("esto no es json", release, error));
        assert(!update::parseRelease("", release, error));
    }

    // -------------------------------------------------------- installedApps()
    {
        const fs::path root = scenario("scan");
        writeAll(root / nesW, oldData);
        writeAll(root / "wiiu/apps/RetroGBAU/RetroGBAU.rpx", oldData);
        const auto found = update::installedApps(root.generic_string());
        assert(found.size() == 2);
        assert(found[0].app == 0 && found[0].wuhb && !found[0].rpx);
        assert(found[1].app == 2 && !found[1].wuhb && found[1].rpx);
        assert(update::installedApps(scenario("scan-empty").generic_string()).empty());
    }

    // -------------------------------------------------------------- install()
    auto makeRelease = [&](const char *sha, uintmax_t bytes) {
        update::Release release;
        release.version = "v9.9.9";
        release.url = "https://fixture/RetroU-v9.9.9.zip";
        release.sha256 = sha;
        release.bytes = bytes;
        return release;
    };
    {
        const fs::path root = scenario("install-ok");
        nesRoot(root);
        const fs::path zip = fixtures / "good.zip";
        std::string error;
        assert(update::install(root.generic_string(), zip.generic_string(),
                               makeRelease(kGoodSha256, fs::file_size(zip)),
                               update::installedApps(root.generic_string()), {}, error));
        assert(readAll(root / nesW) == wuhbData);
        assert(readAll(root / nesR) == rpxData);
        // La licencia faltante se instala; docs del paquete y apps no pedidas no.
        assert(readAll(root / "licenses/Fixture.txt") == licenseData);
        assert(!fs::exists(root / "docs/ignored.md"));
        assert(!fs::exists(root / "wiiu/apps/RetroSNESU/RetroSNESU.wuhb"));
        noLeftovers(root);
        RomSettings versions;
        assert(versions.load((root / "retrou/config/installed-versions.conf").generic_string()));
        assert(versions.get("nes") == "v9.9.9");
        std::string idle;
        assert(update::recover(root.generic_string(), idle)); // sin journal: gratis
    }
    {
        // Un archivo existente del usuario nunca se reemplaza por la lista
        // opcional; solo wuhb/rpx requeridos se actualizan.
        const fs::path root = scenario("install-preserve");
        nesRoot(root);
        writeAll(root / "licenses/Fixture.txt", "user copy");
        const fs::path zip = fixtures / "good.zip";
        std::string error;
        assert(update::install(root.generic_string(), zip.generic_string(),
                               makeRelease(kGoodSha256, fs::file_size(zip)),
                               update::installedApps(root.generic_string()), {}, error));
        assert(readAll(root / "licenses/Fixture.txt") == "user copy");
        noLeftovers(root);
    }
    auto expectRejected = [&](const char *fixture, const char *sha) {
        const fs::path root = scenario(fixture);
        nesRoot(root);
        const fs::path zip = fixtures / fixture;
        std::string error;
        assert(!update::install(root.generic_string(), zip.generic_string(),
                                makeRelease(sha, fs::file_size(zip)),
                                update::installedApps(root.generic_string()), {}, error));
        assert(!error.empty());
        assert(readAll(root / nesW) == oldData);
        assert(readAll(root / nesR) == oldData);
        noLeftovers(root);
    };
    expectRejected("traversal.zip", kTraversalSha256);   // ruta con ..
    expectRejected("duplicate.zip", kDuplicateSha256);   // entradas repetidas
    expectRejected("method.zip", kMethodSha256);         // bzip2 no soportado
    expectRejected("badcrc.zip", kBadCrcSha256);         // CRC malo, 1.er archivo
    expectRejected("corrupt-mid.zip", kCorruptMidSha256); // falla a mitad: recovery
    {
        // SHA-256 de la descarga no coincide: ni siquiera abre el ZIP.
        const fs::path root = scenario("install-sha");
        nesRoot(root);
        const fs::path zip = fixtures / "good.zip";
        std::string error;
        assert(!update::install(root.generic_string(), zip.generic_string(),
                                makeRelease(kTraversalSha256, fs::file_size(zip)),
                                update::installedApps(root.generic_string()), {}, error));
        assert(error.find("SHA-256") != std::string::npos);
        noLeftovers(root);
    }
    {
        // Sin aplicaciones instaladas no hay nada que hacer.
        const fs::path root = scenario("install-empty");
        const fs::path zip = fixtures / "good.zip";
        std::string error;
        assert(!update::install(root.generic_string(), zip.generic_string(),
                                makeRelease(kGoodSha256, fs::file_size(zip)), {}, {}, error));
        assert(error.find("instaladas") != std::string::npos);
    }
    {
        // Cancelación por Progress durante la extracción del segundo archivo.
        const fs::path root = scenario("install-cancel");
        nesRoot(root);
        const fs::path zip = fixtures / "good.zip";
        int calls = 0;
        update::Progress cancelSoon = [&](uint64_t, uint64_t) { return ++calls < 2; };
        std::string error;
        assert(!update::install(root.generic_string(), zip.generic_string(),
                                makeRelease(kGoodSha256, fs::file_size(zip)),
                                update::installedApps(root.generic_string()), cancelSoon, error));
        assert(error.find("cancelada") != std::string::npos);
        assert(readAll(root / nesW) == oldData);
        assert(readAll(root / nesR) == oldData);
        noLeftovers(root);
    }

    // -------------------------------------------------------------- recover()
    const std::string zeroSha(64, '0');
    auto journalTo = [&](const fs::path &root, const std::string &state,
                         const std::string &path, const std::string &original,
                         const std::string &sha) {
        RomSettings journal;
        journal.set("state", state);
        journal.set("count", "1");
        journal.set("0.path", path);
        journal.set("0.original", original);
        journal.set("0.sha256", sha);
        std::string error;
        assert(journal.save((root / "retrou/updates/transaction.conf").generic_string(), &error));
        assert(error.empty());
    };
    {
        // prepared: limpia lo extraído y conserva el destino intacto.
        const fs::path root = scenario("recover-prepared");
        nesRoot(root);
        writeAll(root / (nesW.string() + ".retrou-new"), newData);
        journalTo(root, "prepared", nesW.generic_string(), "1", zeroSha);
        std::string error;
        assert(update::recover(root.generic_string(), error) && error.empty());
        assert(readAll(root / nesW) == oldData);
        noLeftovers(root);
    }
    {
        // committing con respaldo: restaura el archivo original.
        const fs::path root = scenario("recover-committing");
        writeAll(root / nesW, newData);
        writeAll(root / (nesW.string() + ".retrou-old"), oldData);
        writeAll(root / (nesW.string() + ".retrou-new"), "partial staged");
        journalTo(root, "committing", nesW.generic_string(), "1", zeroSha);
        std::string error;
        assert(update::recover(root.generic_string(), error) && error.empty());
        assert(readAll(root / nesW) == oldData);
        noLeftovers(root);
    }
    {
        // committing sin archivo original: el destino nuevo se retira solo si
        // su hash coincide con el registrado.
        const fs::path root = scenario("recover-new-file");
        writeAll(root / nesR, newData);
        journalTo(root, "committing", nesR.generic_string(), "0", kNewSha256);
        std::string error;
        assert(update::recover(root.generic_string(), error) && error.empty());
        assert(!fs::exists(root / nesR));
        noLeftovers(root);
    }
    {
        // committed: la instalación llegó al final; solo quedan respaldos.
        const fs::path root = scenario("recover-committed");
        writeAll(root / nesW, newData);
        writeAll(root / (nesW.string() + ".retrou-old"), oldData);
        journalTo(root, "committed", nesW.generic_string(), "1", zeroSha);
        std::string error;
        assert(update::recover(root.generic_string(), error) && error.empty());
        assert(readAll(root / nesW) == newData);
        noLeftovers(root);
    }
    {
        // Journal con ruta fuera de la lista blanca o SHA roto: no toca nada.
        for (const char *variant : {"recover-bad-path", "recover-bad-sha", "recover-bad-state"}) {
            const fs::path root = scenario(variant);
            nesRoot(root);
            writeAll(root / (nesW.string() + ".retrou-new"), newData);
            const std::string tag = variant;
            journalTo(root,
                      tag == "recover-bad-state" ? "bogus" : "prepared",
                      tag == "recover-bad-path" ? "../evil.wuhb" : nesW.generic_string(),
                      "1",
                      tag == "recover-bad-sha" ? "xyz" : zeroSha);
            std::string error;
            assert(!update::recover(root.generic_string(), error));
            assert(!error.empty());
            assert(readAll(root / nesW) == oldData);
            assert(fs::exists(root / (nesW.string() + ".retrou-new")));
            assert(fs::exists(root / "retrou/updates/transaction.conf"));
        }
    }

    // ------------------------------ UPDATE-PKG-1: bloque deflate en el limite
    {
        // Un bloque que llena justo la salida al consumir la entrada devolvia
        // Z_BUF_ERROR y se tomaba por ZIP corrupto: fallaba con el ZIP real.
        const fs::path root = scenario("install-boundary");
        const fs::path zip = fixtures / "boundary.zip";
        update::Release release;
        release.version = "v9.9.9";
        release.sha256 = kBoundarySha256;
        release.bytes = fs::file_size(zip);
        std::string error;
        assert(update::install(root.generic_string(), zip.generic_string(), release,
                               {{0, true, false}}, {}, error));
        assert(readAll(root / nesW) == readAll(fixtures / "boundary.bin"));
        noLeftovers(root);
    }

    // ------------------------------- UPDATE-ASSETS: assets WUHB/RPX individuales
    {
        update::Release release;
        std::string error;
        const std::string tag = "v9.9.9";
        const std::string prefix = "https://github.com/xoloDev-games/RetroU/releases/download/" + tag + "/";
        const std::string zipAsset = "{\"name\": \"RetroU-" + tag + ".zip\", \"browser_download_url\": \"" + prefix +
            "RetroU-" + tag + ".zip\", \"digest\": \"sha256:" + std::string(64, 'a') + "\", \"size\": 123456}";
        auto wuhb = [&](const std::string &url, const std::string &digest, const std::string &size) {
            return std::string("{\"name\": \"RetroNESU.wuhb\", \"browser_download_url\": \"") + url +
                   "\", \"digest\": \"" + digest + "\", \"size\": " + size + "}";
        };
        const std::string rpx = "{\"name\": \"RetroNESU.rpx\", \"browser_download_url\": \"" + prefix +
            "RetroNESU.rpx\", \"digest\": \"sha256:" + std::string(64, 'c') + "\", \"size\": 4321}";
        auto releaseJson = [&](const std::string &extra) {
            return std::string("{\"draft\": false, \"prerelease\": false, \"tag_name\": \"") + tag +
                   "\", \"assets\": [" + zipAsset + extra + "]}";
        };
        const std::string goodWuhb = wuhb(prefix + "RetroNESU.wuhb", "sha256:" + std::string(64, 'b'), "5555");
        assert(update::parseRelease(releaseJson(", " + goodWuhb + ", " + rpx), release, error) && error.empty());
        assert(release.apps.size() == update::apps().size());
        assert(release.apps[0].wuhb.present && release.apps[0].wuhb.name == "RetroNESU.wuhb" &&
               release.apps[0].wuhb.sha256 == std::string(64, 'b') && release.apps[0].wuhb.bytes == 5555);
        assert(release.apps[0].rpx.present && release.apps[0].rpx.bytes == 4321);
        assert(!release.apps[1].wuhb.present && !release.apps[1].rpx.present);
        // Un release anterior sin archivos individuales sigue siendo valido.
        assert(update::parseRelease(releaseJson(""), release, error) && error.empty());
        assert(!release.apps[0].wuhb.present && !release.apps[0].rpx.present);
        // Origen, digest, tamano o nombre invalidos en un archivo individual.
        assert(!update::parseRelease(releaseJson(", " + wuhb("https://evil.example/RetroNESU.wuhb",
                "sha256:" + std::string(64, 'b'), "5555")), release, error));
        assert(!update::parseRelease(releaseJson(", " + wuhb(prefix + "RetroNESU.wuhb", "md5:abc", "5555")), release, error));
        assert(!update::parseRelease(releaseJson(", " + wuhb(prefix + "RetroNESU.wuhb",
                "sha256:" + std::string(64, 'b'), "1")), release, error));
        assert(!update::parseRelease(releaseJson(", " + goodWuhb + ", " + goodWuhb), release, error));
    }

    // ------------------------------- UPDATE-ASSETS: installFile() transaccional
    {
        const fs::path root = scenario("install-file");
        nesRoot(root);
        std::string error;
        const fs::path wuhbSrc = fixtures / "wuhb.bin";
        const fs::path rpxSrc = fixtures / "rpx.bin";
        assert(update::installFile(root.generic_string(), wuhbSrc.generic_string(), 0, true,
                                   kWuhbSha256, "v9.9.9", {}, error));
        assert(readAll(root / nesW) == wuhbData);
        assert(readAll(root / nesR) == oldData); // el otro formato no se toca
        noLeftovers(root);
        {
            RomSettings versions;
            assert(versions.load((root / "retrou/config/installed-versions.conf").generic_string()));
            assert(versions.get("nes") == "v9.9.9");
        }
        // SHA-256 incorrecto: no se toca el archivo instalado.
        assert(!update::installFile(root.generic_string(), rpxSrc.generic_string(), 0, false,
                                    kWuhbSha256, "v9.9.9", {}, error));
        assert(readAll(root / nesR) == oldData);
        assert(update::installFile(root.generic_string(), rpxSrc.generic_string(), 0, false,
                                   kRpxSha256, "v9.9.9", {}, error));
        assert(readAll(root / nesR) == rpxData);
        noLeftovers(root);
        // Aplicacion no instalada: crea la carpeta y copia el archivo.
        const fs::path snesNew = root / "wiiu/apps/RetroSNESU/RetroSNESU.wuhb";
        assert(!fs::exists(snesNew));
        assert(update::installFile(root.generic_string(), wuhbSrc.generic_string(), 1, true,
                                   kWuhbSha256, "v9.9.9", {}, error));
        assert(readAll(snesNew) == wuhbData);
        noLeftovers(root);
        // Cancelacion durante la copia: no deja restos.
        assert(!update::installFile(root.generic_string(), wuhbSrc.generic_string(), 0, true,
                                    kWuhbSha256, "v9.9.9",
                                    [](uint64_t, uint64_t) { return false; }, error));
        assert(!error.empty());
        noLeftovers(root);
    }

    // --------------------------------------------------------------- Service
    const std::string tag = "v9.9.9";
    const fs::path goodZip = fixtures / "good.zip";
    const std::string latestJson = assetJson(tag,
        "https://github.com/xoloDev-games/RetroU/releases/download/" + tag + "/RetroU-" + tag + ".zip",
        std::string("sha256:") + kGoodSha256, std::to_string(fs::file_size(goodZip)));
    update::Download fakeOk = [&](const std::string &url, const std::string &path, uint64_t,
                                  update::Progress progress, std::string &error) {
        if (url.find("/releases/latest") != std::string::npos) {
            writeAll(path, latestJson);
            if (progress && !progress(1, 1)) { error = "cancelada"; return false; }
            return true;
        }
        fs::copy_file(goodZip, path, fs::copy_options::overwrite_existing);
        const uint64_t bytes = fs::file_size(goodZip);
        if (progress && !progress(bytes / 2, bytes)) { error = "cancelada"; return false; }
        if (progress && !progress(bytes, bytes)) { error = "cancelada"; return false; }
        return true;
    };
    auto waitDone = [&](update::Service &service) {
        for (int i = 0; i < 2000; ++i) {
            const auto state = service.status().state;
            if (state != update::State::Checking && state != update::State::Downloading &&
                state != update::State::Installing)
                return state;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return service.status().state;
    };
    {
        const fs::path root = scenario("service-check");
        update::Service service(root.generic_string(), "nes", fakeOk);
        service.check();
        assert(waitDone(service) == update::State::Available);
        assert(service.status().release.version == tag);
        assert(service.status().release.sha256 == kGoodSha256);
    }
    {
        update::Download offline = [](const std::string &, const std::string &, uint64_t,
                                      update::Progress, std::string &error) {
            error = "sin red";
            return false;
        };
        const fs::path root = scenario("service-offline");
        update::Service service(root.generic_string(), "nes", offline);
        service.check();
        assert(waitDone(service) == update::State::Failed);
        assert(service.status().message.find("sin red") != std::string::npos);
    }
    {
        // Release anterior al build: check() dice Current y apply() lo rechaza.
        const std::string oldTag = "v0.7.0";
        const std::string oldJson = assetJson(oldTag,
            "https://github.com/xoloDev-games/RetroU/releases/download/" + oldTag + "/RetroU-" + oldTag + ".zip",
            std::string("sha256:") + kGoodSha256, "123456");
        update::Download oldRelease = [&](const std::string &, const std::string &path, uint64_t,
                                          update::Progress, std::string &) {
            writeAll(path, oldJson);
            return true;
        };
        const fs::path root = scenario("service-downgrade");
        nesRoot(root);
        update::Service service(root.generic_string(), "nes", oldRelease);
        service.check();
        assert(waitDone(service) == update::State::Current);
        service.apply();
        assert(waitDone(service) == update::State::Failed);
        assert(service.status().message.find("anterior") != std::string::npos);
    }
    {
        const fs::path root = scenario("service-apply");
        nesRoot(root);
        // "snes" es la app en ejecucion (no instalada aqui): no se omite nada.
        update::Service service(root.generic_string(), "snes", fakeOk);
        service.apply();
        assert(waitDone(service) == update::State::Complete);
        assert(readAll(root / nesW) == wuhbData);
        assert(readAll(root / nesR) == rpxData);
        assert(service.status().message.find("Cierra") != std::string::npos);
        noLeftovers(root);
        service.dismiss();
        assert(service.status().state == update::State::Idle);
    }
    {
        // UPDATE-ASSETS: actualizar solo unas apps bajando sus archivos.
        const std::string prefix = "https://github.com/xoloDev-games/RetroU/releases/download/" + tag + "/";
        auto appAsset = [&](const std::string &name, const std::string &sha, uint64_t bytes) {
            return "{\"name\": \"" + name + "\", \"browser_download_url\": \"" + prefix + name +
                   "\", \"digest\": \"sha256:" + sha + "\", \"size\": " + std::to_string(bytes) + "}";
        };
        const std::string appJson = "{\"draft\": false, \"prerelease\": false, \"tag_name\": \"" + tag +
            "\", \"assets\": [" +
            appAsset("RetroU-" + tag + ".zip", kGoodSha256, fs::file_size(goodZip)) + ", " +
            appAsset("RetroNESU.wuhb", kWuhbSha256, fs::file_size(fixtures / "wuhb.bin")) + ", " +
            appAsset("RetroNESU.rpx", kRpxSha256, fs::file_size(fixtures / "rpx.bin")) + ", " +
            appAsset("RetroSNESU.wuhb", kWuhbSha256, fs::file_size(fixtures / "wuhb.bin")) + "]}";
        update::Download fakeApps = [&](const std::string &url, const std::string &path, uint64_t,
                                        update::Progress progress, std::string &error) {
            if (url.find("/releases/latest") != std::string::npos) { writeAll(path, appJson); return true; }
            const fs::path src = url.size() >= 5 && url.compare(url.size() - 5, 5, ".wuhb") == 0 ? fixtures / "wuhb.bin" :
                                 url.size() >= 4 && url.compare(url.size() - 4, 4, ".rpx") == 0 ? fixtures / "rpx.bin" : goodZip;
            fs::copy_file(src, path, fs::copy_options::overwrite_existing);
            const uint64_t bytes = fs::file_size(src);
            if (progress && !progress(bytes / 2, bytes)) { error = "cancelada"; return false; }
            return !progress || progress(bytes, bytes);
        };
        const fs::path root = scenario("service-apply-apps");
        nesRoot(root);
        update::Service service(root.generic_string(), "gba", fakeApps);
        service.check();
        assert(waitDone(service) == update::State::Available);
        // NES actualiza WUHB+RPX; SNES (no instalada) solo recibe el WUHB.
        service.applyApps({{0, true, true}, {1, true, false}});
        assert(waitDone(service) == update::State::Complete);
        assert(readAll(root / nesW) == wuhbData);
        assert(readAll(root / nesR) == rpxData);
        assert(readAll(root / "wiiu/apps/RetroSNESU/RetroSNESU.wuhb") == wuhbData);
        assert(!fs::exists(root / "wiiu/apps/RetroSNESU/RetroSNESU.rpx"));
        noLeftovers(root);
        // El release sin assets individuales explica el motivo.
        update::Service oldService(root.generic_string(), "gba", fakeOk);
        oldService.applyApps({{0, true, true}});
        assert(waitDone(oldService) == update::State::Failed);
        assert(oldService.status().message.find("no publica") != std::string::npos);
        // UPDATE-SELF-1: la app en uso se omite; el resto se instala igual.
        const fs::path skipRoot = scenario("service-apply-apps-skip");
        nesRoot(skipRoot);
        update::Service skipService(skipRoot.generic_string(), "nes", fakeApps);
        skipService.applyApps({{0, true, true}, {1, true, false}});
        assert(waitDone(skipService) == update::State::Complete);
        assert(readAll(skipRoot / nesW) == oldData);
        assert(readAll(skipRoot / nesR) == oldData);
        assert(readAll(skipRoot / "wiiu/apps/RetroSNESU/RetroSNESU.wuhb") == wuhbData);
        assert(skipService.status().message.find("en uso") != std::string::npos);
        noLeftovers(skipRoot);
    }
    {
        // UPDATE-SELF-1: el ZIP omite la app en uso y actualiza las demas.
        const fs::path root = scenario("service-skip-running");
        nesRoot(root); // NES (en uso) con wuhb+rpx
        writeAll(root / "wiiu/apps/RetroSNESU/RetroSNESU.wuhb", oldData);
        update::Service service(root.generic_string(), "nes", fakeOk);
        service.apply();
        assert(waitDone(service) == update::State::Complete);
        assert(readAll(root / nesW) == oldData);
        assert(readAll(root / nesR) == oldData);
        assert(readAll(root / "wiiu/apps/RetroSNESU/RetroSNESU.wuhb") == "snes wuhb not requested\n");
        assert(service.status().message.find("en uso") != std::string::npos);
        noLeftovers(root);
        // Si solo esta la app en uso, lo explica y no intenta reemplazarla.
        const fs::path solo = scenario("service-skip-only");
        nesRoot(solo);
        update::Service only(solo.generic_string(), "nes", fakeOk);
        only.apply();
        assert(waitDone(only) == update::State::Failed);
        assert(only.status().message.find("otra app") != std::string::npos);
        assert(readAll(solo / nesW) == oldData);
    }
    {
        // Cancelación real con el hilo en marcha; el servicio queda reutilizable.
        update::Download slow = [&](const std::string &url, const std::string &path, uint64_t,
                                    update::Progress progress, std::string &error) {
            if (url.find("/releases/latest") != std::string::npos) {
                writeAll(path, latestJson);
                return true;
            }
            for (uint64_t i = 0; i < 400; ++i) {
                if (progress && !progress(i, 400)) { error = "cancelada"; return false; }
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            return true;
        };
        const fs::path root = scenario("service-cancel");
        nesRoot(root);
        update::Service service(root.generic_string(), "snes", slow);
        service.apply();
        for (int i = 0; i < 1000; ++i) {
            if (service.status().state == update::State::Downloading) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        assert(service.status().state == update::State::Downloading);
        service.stop();
        assert(service.status().state == update::State::Failed);
        noLeftovers(root);
        service.check();
        assert(waitDone(service) == update::State::Available);
    }

    // Transporte updater_http.cpp compilado contra el stub curl: la llamada
    // real de download() escribe el archivo y registra la URL pedida.
    {
        const fs::path root = scenario("http-smoke");
        const std::string out = (root / "latest.json").generic_string();
        std::string error;
        fakecurl::requests.clear();
        assert(update::download("https://api.github.com/repos/xoloDev-games/RetroU/releases/latest",
                                out, 1024 * 1024, {}, error));
        assert(!readAll(out).empty());
        assert(fakecurl::requests.size() == 1 &&
               fakecurl::requests[0].find("api.github.com") != std::string::npos);
    }

    std::cout << "OK: updater parseRelease/newer, synthetic ZIP install (stored+deflate, traversal, "
                 "duplicate, method, CRC, mid-failure), recover states, cancellation and Service\n";
}
