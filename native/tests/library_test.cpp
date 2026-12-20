#include "gx2/retrou_data.hpp"
#include "zip_fixture.hpp"
#include "pocket_fixture.hpp"
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace retrou;
int main(int argc, char **argv) {
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
#endif
    if (argc == 3) {
        Library library; library.sd_root = argv[1]; scanRoms(library, argv[2]);
        std::cout << "Read-only scan: " << library.roms.size() << " ROMs in " << argv[2] << "\n";
        std::cout << "Omitted: " << library.omitted << "\n";
        for (const auto &issue : library.scan_issues) std::cout << issue << "\n";
        return library.roms.empty() ? 1 : 0;
    }
    assert(argc == 2); const std::string root = argv[1];
    for (const char *name : {"goldnaxe.zip", "ikari.zip", "tmnt.zip", "md_sonic.zip"})
        std::filesystem::remove(root + "/retrou/roms/neogeo/" + name);
    auto file = [&](const std::string &name, const std::string &body = "fixture") {
        const auto path = root + "/retrou/roms/" + name;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path());
        std::ofstream(path) << body;
    };
    file("neogeo/mslug.zip"); file("neogeo/neogeo.zip");
    file("pocket/kofr1.zip"); file("pocket/unsupported.ngc");
    file("cps/sf2.zip"); file("cps/ssf2.zip"); file("cps/sfiii.zip");
    file("neogeo/disc/game.cue", "FILE \"track01.bin\" BINARY\n");
    file("neogeo/disc/track01.bin");
    file("msx/cart.mx2"); file("msx/disks/game.m3u", "disk1.dsk\ndisk2.dsk\n");
    file("msx/disks/disk1.dsk"); file("msx/disks/disk2.dsk");
    Library library; library.sd_root = root; scanRoms(library, "fbneo");
    assert(library.roms.size() == 6);
    auto get = [&](const std::string &driver) -> const RomEntry & { for (const auto &rom : library.roms) if (rom.driver == driver) return rom; std::abort(); };
    assert(get("sf2").platform == "cps1" && get("ssf2").platform == "cps2" && get("sfiii").platform == "cps3");
    assert(get("kofr1").players == 1 && get("kofr1").platform == "pocket");
    assert(get("game").platform == "neocd" && get("mslug").title != "mslug");
    file("neogeo/goldnaxe.zip"); file("neogeo/ikari.zip"); file("neogeo/tmnt.zip");
    file("neogeo/md_sonic.zip"); // Domestic consoles stay outside this arcade app.
    scanRoms(library, "fbneo");
    assert(library.roms.size() == 9 && library.omitted >= 1);
    assert(get("goldnaxe").platform == "arcade" && get("ikari").platform == "arcade" && get("tmnt").platform == "arcade");
    assert(std::string(platformLabel("arcade")) == "Arcade");
    assert(coverPath(root, "fbneo", romAssetTitle(get("ikari"))).find("fb-arcade/") != std::string::npos);
    assert(coverPath(root, "fbneo", romAssetTitle(get("sf2"))).find("fb-cps1/") != std::string::npos);
    std::filesystem::create_directories(root + "/retrou/config/fbneo");
    library.roms[0].favorite = true; const auto favorite = library.roms[0].path;
    saveFavorites(library, "fbneo"); scanRoms(library, "fbneo"); loadFavorites(library, "fbneo");
    assert(library.roms[0].favorite && library.roms[0].path == favorite);
    scanRoms(library, "msx"); assert(library.roms.size() == 2);
    assert(get("cart").platform == "msx2");
    // The source family constrains catalog lookup, including the Pocket alias.
    Library families; families.sd_root = root + "/fbneo-family-checks";
    auto familyFile = [&](const std::string &name, const std::string &body = "fixture") {
        const auto path = families.sd_root + "/retrou/roms/" + name;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path());
        std::ofstream(path) << body;
    };
    // Remove only this test's generated CRC fixtures before repeating the base scan.
    for (const char *name : {"pocket/Nombre largo con espacios.zip", "pocket/CRC desconocido.zip",
             "pocket/ZIP truncado.zip", "neogeo/cartucho mal colocado.zip"})
        std::filesystem::remove(families.sd_root + "/retrou/roms/" + name);
    for (const char *name : {"neogeo/mslug.zip", "neogeo/sub/MSLUG2.7Z", "neogeo/pacman.zip",
             "pocket/kofr1.zip", "pocket/ngp_sonic.zip", "pocket/pacman.7z",
             "pocket/deep/MAZYM.ZIP", "cps/sf2.zip", "cps/ssf2.7z", "cps/sub/sfiii3.zip"})
        familyFile(name);
    familyFile("neogeo/disc/game.cue", "FILE \"track01.bin\" BINARY\n");
    familyFile("neogeo/disc/track01.bin");
    const std::vector<std::string> rejected = {
        "neogeo/kofr1.zip", "neogeo/ngp_kofr1.zip",
        "neogeo/mazym.7z", "neogeo/sf2.zip", "neogeo/unknown.zip",
        "pocket/mslug.zip", "pocket/sf2.zip", "pocket/disc.cue", "pocket/unknown.zip",
        "cps/mslug.zip", "cps/kofr1.zip", "cps/ngp_sonic.zip", "cps/game.chd",
        "cps/pacman.zip", "cps/unknown.zip", "neogeo/neogeo.zip", "pocket/ngp.zip"
    };
    for (const auto &name : rejected) familyFile(name);
    scanRoms(families, "fbneo");
    assert(families.roms.size() == 11);
    for (const auto &name : rejected) {
        const auto path = families.sd_root + "/retrou/roms/" + name;
        for (const auto &rom : families.roms) assert(rom.path != path);
        assert(std::filesystem::exists(path)); // Never move or delete rejected content.
    }
    for (const auto &rom : families.roms) {
        if (rom.path.find("/neogeo/") != std::string::npos)
            assert(rom.platform == "neogeo" || rom.platform == "neocd" || rom.platform == "arcade");
        else if (rom.path.find("/pocket/") != std::string::npos)
            assert((rom.platform == "pocket" || rom.platform == "pocketcolor") && rom.players == 1);
        else assert(rom.platform == "cps1" || rom.platform == "cps2" || rom.platform == "cps3");
    }
    for (const auto &rom : families.roms)
        if (rom.driver == "pacman" && rom.path.find("/pocket/") != std::string::npos) assert(rom.title == "Pac-Man (World)" && rom.platform == "pocketcolor");
    // A rescan is stable, including the uppercase root compatibility paths.
    scanRoms(families, "fbneo"); assert(families.roms.size() == 11);
    Library uppercase; uppercase.sd_root = families.sd_root + "/uppercase";
    const std::string upperRoms = uppercase.sd_root + "/retrou/roms/";
    for (const char *name : {"NEOGEO/mslug.zip", "POCKET/ngp_sonic.zip", "CPS/sf2.zip", "NEOGEO/pacman.zip"}) {
        const auto path = upperRoms + name;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path());
        std::ofstream(path) << "fixture";
    }
    scanRoms(uppercase, "fbneo"); assert(uppercase.roms.size() == 4);
    familyFile("pocket/Nombre largo con espacios.zip", zipMetadataFixture(524288, 0xf7180631));
    familyFile("pocket/CRC desconocido.zip", zipMetadataFixture(524288, 0x89410850));
    familyFile("pocket/ZIP truncado.zip", "PK\x03\x04");
    familyFile("neogeo/cartucho mal colocado.zip", zipMetadataFixture(524288, 0xf7180631));
    scanRoms(families, "fbneo"); assert(families.roms.size() == 12);
    bool identified = false;
    for (const auto &rom : families.roms) if (rom.driver == "nombre largo con espacios") {
        assert(rom.content_driver == "ngp_mazym" && rom.platform == "pocketcolor");
        assert(rom.path.find("Nombre largo con espacios.zip") != std::string::npos);
        identified = true;
    }
    assert(identified);
    // Raw Pocket must use its bytes even if the filename names a valid driver.
    Library rawPocket; rawPocket.sd_root = root + "/fbneo-raw-checks";
    const auto rawFile = [&](const std::string &name, const std::string &body) {
        const auto path = rawPocket.sd_root + "/retrou/roms/" + name;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path());
        std::ofstream out(path, std::ios::binary); out.write(body.data(), body.size());
    };
    const auto sonic = pocketFixture(2097152, 0x356f0849);
    rawFile("pocket/Sonic with spaces.NGC", sonic);
    rawFile("pocket/sub/Homebrew.ngp", pocketFixture(2097152, 0xdceb7e11));
    rawFile("pocket/ngp_sonic.ngc", std::string(2097152, 'X'));
    rawFile("pocket/sonic.NGP", "short"); rawFile("pocket/empty.ngc", "");
    rawFile("neogeo/sonic.ngc", sonic); rawFile("cps/sonic.ngp", sonic);
    rawFile("pocket/ngp_sonic.zip", zipMetadataFixture(2097152, 0x356f0849));
    rawFile("pocket/ngp.ngc", sonic); // A raw cartridge is not a BIOS archive, regardless of its name.
    scanRoms(rawPocket, "fbneo");
    assert(rawPocket.roms.size() == 4 && rawPocket.omitted == 5);
    bool rawColor = false, rawMono = false;
    for (const auto &rom : rawPocket.roms) {
        assert(rom.path.find("/pocket/") != std::string::npos);
        if (rom.path.find("Sonic with spaces.NGC") != std::string::npos) {
            assert(rom.content_driver == "ngp_sonic" && rom.platform == "pocketcolor"); rawColor = true;
        }
        if (rom.path.find("Homebrew.ngp") != std::string::npos) {
            assert(rom.content_driver == "ngp_kofr1" && rom.platform == "pocket"); rawMono = true;
        }
    }
    assert(rawColor && rawMono);
    std::filesystem::create_directories(rawPocket.sd_root + "/retrou/config/fbneo");
    rawPocket.roms[0].favorite = true; const auto rawFavorite = rawPocket.roms[0].path;
    saveFavorites(rawPocket, "fbneo"); scanRoms(rawPocket, "fbneo"); loadFavorites(rawPocket, "fbneo");
    assert(rawPocket.roms[0].favorite && rawPocket.roms[0].path == rawFavorite);
    std::ifstream originalRaw(rawPocket.sd_root + "/retrou/roms/pocket/Sonic with spaces.NGC", std::ios::binary);
    assert(std::string(std::istreambuf_iterator<char>(originalRaw), {}) == sonic);
    // Atari accepts raw cartridges only inside its own root, case-insensitively.
    file("atari2600/Adventure.a26"); file("atari2600/sub/PAL.BIN"); file("atari2600/homebrew.mvc");
    file("atari2600/archive.zip"); file("atari2600/other.a78"); file("atari2600/game.nes");
    Library atari; atari.sd_root = root; scanRoms(atari, "atari2600");
    assert(atari.roms.size() == 3);
    assert(std::string(platformLabel("atari2600")) == "Atari 2600");
    for (const auto &rom : atari.roms) {
        assert(rom.system == "atari2600" && rom.path.find("roms/atari2600/") != std::string::npos);
        assert(coverPath(root, "atari2600", rom.title).find("thumbnails/atari2600/") != std::string::npos);
    }
    Library multi; multi.sd_root = root + "/atari-family";
    auto multiFile = [&](const std::string &name, const std::string &body) {
        auto path = multi.sd_root + "/retrou/roms/" + name;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path());
        std::ofstream(path,std::ios::binary).write(body.data(),body.size());
    };
    std::string raw(8192,'R'), a78(128+4096,'Q');
    std::fill(a78.begin(),a78.begin()+128,0); a78.replace(1,9,"ATARI7800"); a78[51]=16;
    multiFile("atari2600/legacy.a26",raw); multiFile("atari5200/valid.A52",raw);
    multiFile("atari7800/valid.a78",a78); multiFile("atari7800/raw.bin",raw);
    multiFile("atari2600/wrong.bin",a78); multiFile("atari5200/wrong.bin",a78);
    multiFile("atari5200/wrong.a78",a78); multiFile("atari7800/truncated.a78",raw);
    multiFile("atari5200/5200.rom",raw); multiFile("atari7800/archive.zip",raw);
    multiFile("atari5200/garbage.bin","short");
    scanRoms(multi,"atari"); assert(multi.roms.size()==4);
    int a2600=0,a5200=0,a7800=0;
    for(const auto &rom:multi.roms) {
        a2600+=rom.platform=="atari2600";a5200+=rom.platform=="atari5200";a7800+=rom.platform=="atari7800";
        const auto path=coverPath(multi.sd_root,"atari2600",romAssetTitle(rom));
        assert(path.find("thumbnails/"+rom.platform+"/")!=std::string::npos);
    }
    assert(a2600==1 && a5200==1 && a7800==2);
    Library report; report.sd_root = root + "/omission-report";
    const auto reportRoms = report.sd_root + "/retrou/roms/cps";
    std::filesystem::create_directories(reportRoms);
    const auto reportLog = report.sd_root + "/retrou/retrou_fbneo.log";
    std::filesystem::remove(reportLog);
    for (int i = 0; i < 40; ++i)
        std::ofstream(reportRoms + "/unknown-toast-" + std::to_string(i) + ".zip") << "PK";
    scanRoms(report, "fbneo");
    assert(report.omitted == 40 && report.scan_issues.size() == 32);
#ifdef __wiiu__
    std::ifstream scanLog(reportLog); std::string logLine; unsigned logged = 0;
    while (std::getline(scanLog, logLine)) {
        if (logLine.find("omitted path=") == std::string::npos) continue;
        assert(logLine.find("unknown-toast-") != std::string::npos);
        assert(logLine.find("reason=unreadable_zip") != std::string::npos);
        assert(logLine.find("detail=") != std::string::npos);
        ++logged;
    }
    assert(logged == 40);
#endif
    std::cout << "OK: catalogs, CPS boards, Pocket, BIOS exclusion, playlists, assets, favorites and omission reporting\n";
}
