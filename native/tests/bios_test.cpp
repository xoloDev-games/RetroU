#include "retrou_bios.hpp"
#include "rom_settings.hpp"
#include "msx_machine.hpp"
#include "bios_fixtures.h"
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace retrou::bios;
namespace fs = std::filesystem;
int main(int argc, char **argv) {
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
#endif
    if (argc == 4 && std::string(argv[1]) == "--check") {
        for (const auto &definition : fbneoCatalog()) if (definition.id == argv[2]) {
            std::string error; const bool ok = validArchive(argv[3], definition, error);
            std::cout << definition.id << ": " << (ok ? "valid" : error) << "\n"; return ok ? 0 : 1;
        }
        return 2;
    }
    assert(argc == 2);
    const fs::path fixtures("native/build/bios-test-deps/fixtures");
    const fs::path base = fs::path(argv[1]) / std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    fs::create_directories(base);
    auto scenario = [&](const char *name) { auto path = base / name; fs::create_directories(path); return path.generic_string(); };
    const Definition definition{"ngp", "Pocket", "ngp.zip", "https://fixture/bios", kGoodSha, 1024*1024,
        {{kMonoSize, kMonoCrc}, {kColorSize, kColorCrc}}};
    std::vector<Definition> catalog{definition}; std::atomic<int> progress{0}, total{0}, failed{0}; std::atomic<bool> cancel{false};
    int requests = 0; std::string last;
    const auto status = [&](const std::string &value) { last = value; };
    const auto install = [&](const std::string &root, const char *fixture) {
        const std::string path = root + "/retrou/config/fbneo/system/fbneo/ngp.zip";
        fs::create_directories(fs::path(path).parent_path()); fs::copy_file(fixtures / fixture, path, fs::copy_options::overwrite_existing); return path;
    };
    Fetch fetch = [&](const Definition &, const std::string &path, std::string &, const std::atomic<bool> *) {
        ++requests; fs::copy_file(fixtures / "complete.zip", path, fs::copy_options::overwrite_existing); return true;
    };
    auto run = [&](const std::string &root, const Fetch &request) {
        return ensure(root, {{"pocket", root + "/retrou/roms/pocket/long name.zip"}, {"pocketcolor", root + "/retrou/roms/pocket/other.zip"}},
            request, status, progress, total, failed, cancel, catalog);
    };
    std::string error;
    assert(validArchive((fixtures / "complete.zip").string(), definition, error));
    assert(validArchive((fixtures / "repacked.zip").string(), definition, error));
    assert(!validArchive((fixtures / "color-only.zip").string(), definition, error));
    assert(!validArchive((fixtures / "corrupt.zip").string(), definition, error) && error.find("CRC") != std::string::npos);
    auto sha = base / "sha.txt"; std::ofstream(sha, std::ios::binary) << "abc";
    assert(sha256File(sha.string(), 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    assert(sha256File(sha.string(), 2).empty());
    const auto fresh = scenario("fresh"); auto result = run(fresh, fetch);
    assert(result.checked == 1 && result.installed == 1 && !result.failed && requests == 1 && total == 1 && progress == 1);
    result = run(fresh, fetch); assert(!result.installed && requests == 1 && total == 0);
    const auto repacked = scenario("repacked"); const auto repath = install(repacked, "repacked.zip");
    const auto originalHash = sha256File(repath, definition.maxBytes);
    run(repacked, fetch); assert(requests == 1 && sha256File(repath, definition.maxBytes) == originalHash);
    const auto repair = scenario("repair"); auto repairPath = install(repair, "color-only.zip");
    const auto before = sha256File(repairPath, definition.maxBytes);
    std::ofstream(repairPath + ".bak.1") << "existing backup";
    result = run(repair, fetch); assert(result.installed == 1 && validArchive(repairPath, definition, error));
    assert(sha256File(repairPath + ".bak.2", definition.maxBytes) == before);
    assert(fs::file_size(repairPath + ".bak.1") == 15);
    const auto offline = scenario("offline"); auto old = install(offline, "color-only.zip");
    result = run(offline, [&](const Definition &, const std::string &path, std::string &message, const std::atomic<bool> *) {
        std::ofstream(path) << "partial"; message = "HTTP 503"; return false;
    });
    assert(result.failed == 1 && failed == 1 && sha256File(old, definition.maxBytes) == before && !fs::exists(old + ".download"));
    result = run(offline, [&](const Definition &, const std::string &path, std::string &, const std::atomic<bool> *) {
        std::ofstream(path) << "not the pinned SHA"; return true;
    }); assert(result.failed == 1 && sha256File(old, definition.maxBytes) == before);
    auto badCatalog = catalog; badCatalog[0].sha256 = kBadSha;
    result = ensure(offline, {{"pocket", offline + "/game.zip"}}, [&](const Definition &, const std::string &path, std::string &, const std::atomic<bool> *) {
        fs::copy_file(fixtures / "corrupt.zip", path, fs::copy_options::overwrite_existing); return true;
    }, status, progress, total, failed, cancel, badCatalog);
    assert(result.failed == 1 && sha256File(old, definition.maxBytes) == before);
    result = run(offline, [&](const Definition &d, const std::string &path, std::string &e, const std::atomic<bool> *c) {
        fetch(d, path, e, c); cancel = true; return true;
    }); assert(result.cancelled && !fs::exists(old + ".download") && sha256File(old, definition.maxBytes) == before);
    cancel = false; result = run(offline, fetch); assert(result.installed == 1);
    const auto adjacent = scenario("adjacent"); const auto rom = adjacent + "/retrou/roms/pocket/nested/game.zip";
    fs::create_directories(fs::path(rom).parent_path());fs::copy_file(fixtures / "complete.zip", fs::path(rom).parent_path() / "ngp.zip");
    const int previousRequests = requests;
    result = ensure(adjacent, {{"pocket", rom}}, fetch, status, progress, total, failed, cancel, catalog);
    assert(result.checked == 1 && !result.installed && requests == previousRequests);
    result = ensure(scenario("no-games"), {}, fetch, status, progress, total, failed, cancel, catalog);
    assert(!result.checked && !total && requests == previousRequests);
    result = ensure(scenario("cps"), {{"cps2", "avspu.zip"}}, fetch, status, progress, total, failed, cancel, catalog);
    assert(!result.checked && requests == previousRequests); // Never fetch CPS game keys as BIOS.
    const auto denied = scenario("blocked-path");fs::create_directories(denied + "/retrou/config/fbneo");
    std::ofstream(denied + "/retrou/config/fbneo/system") << "file blocks directory";
    result = run(denied, fetch); assert(result.failed == 1 && requests == previousRequests);
    const auto race = scenario("user-install"); auto racePath = install(race, "color-only.zip");
    result = run(race, [&](const Definition &d, const std::string &path, std::string &e, const std::atomic<bool> *c) {
        fetch(d, path, e, c); install(race, "repacked.zip"); return true;
    }); assert(!result.installed && !result.failed && sha256File(racePath, definition.maxBytes) == originalHash);
    const auto folder = scenario("folder-target"); fs::create_directories(folder + "/retrou/config/fbneo/system/fbneo/ngp.zip");
    result = run(folder, fetch); assert(result.failed == 1 && fs::is_directory(folder + "/retrou/config/fbneo/system/fbneo/ngp.zip"));
    const auto msx = scenario("msx-raw");
    const std::string abc = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    std::vector<Definition> raw{
        {"msx", "Synthetic ROM", "Machines/Shared Roms/test.rom", "https://fixture/msx", abc, 64, {}, true, {}},
        {"msx", "Free profile", "Machines/MSX/config.ini", "", "", 1024, {}, true,
            "[Slots]\n0 0 0 4 20 \"Machines/Shared Roms/test.rom\" \"\"\n"}};
    auto configTemp = base / "profile.txt"; std::ofstream(configTemp, std::ios::binary) << raw[1].embedded;
    raw[1].sha256 = sha256File(configTemp.generic_string(), 1024);
    Fetch rawFetch = [&](const Definition &, const std::string &path, std::string &, const std::atomic<bool> *) {
        std::ofstream(path, std::ios::binary) << "abc"; return true;
    };
    std::string missing;
    const auto system = msx + "/retrou/config/msx/system";
    assert(!retrou::msxMachineReady(system, "MSX", missing));
    result = ensure(msx, {}, rawFetch, status, progress, total, failed, cancel, raw, true);
    assert(result.installed == 2 && !result.failed && retrou::msxMachineReady(system, "MSX", missing));
    std::ofstream(system + "/Machines/MSX/config.ini") << "[custom machine]\n";
    result = ensure(msx, {}, rawFetch, status, progress, total, failed, cancel, raw, true);
    assert(!result.installed && !result.failed); // preserve a user machine config
    const auto incomplete = scenario("msx-offline");
    result = ensure(incomplete, {}, [&](const Definition &, const std::string &, std::string &, const std::atomic<bool> *) { return false; },
                    status, progress, total, failed, cancel, raw, true);
    assert(result.failed == 2 && !fs::exists(incomplete + "/retrou/config/msx/system/Machines/MSX/config.ini"));
    assert(msxCatalog().size() == 27);
    for (const auto &d : msxCatalog()) assert(d.raw && d.sha256.size() == 64 && d.file.find("..") == std::string::npos);
    assert(fbneoCatalog().size() == 3);
    for (const auto &d : fbneoCatalog()) assert(d.url.find("f51802ab31570675f8a5fd1d846b79d869538075") != std::string::npos && d.sha256.size() == 64);
    std::cout << "OK: BIOS required-family selection, SHA/ZIP/CRC, skip valid, atomic install/backups, failures, cancellation, retry and adjacent firmware\n";
}
