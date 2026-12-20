// GBA-GB-1: clasificacion GB/GBC por extension, raices gb/gbc, assets y
// identidad de datos sin colision. Se compila SIN RETROU_FBNEO para reflejar
// el target retrou_gba_gx2.
#include "gx2/retrou_data.hpp"
#include "retrou_assets.hpp"
#include "rom_settings.hpp"
#include <curl/curl.h>
#include <algorithm>
#include <atomic>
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
    assert(argc == 2); const std::string root = argv[1];
    auto file = [&](const std::string &name, const std::string &body = "fixture") {
        const auto path = root + "/retrou/roms/" + name;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path());
        std::ofstream(path) << body;
    };
    // Raices nuevas gb/gbc mas compatibilidad de .gb/.gbc dentro de roms/gba.
    file("gba/Zelda.gba"); file("gba/Tetris.gba");
    file("gba/Tetris.gb");              // .gb heredado dentro de roms/gba
    file("gba/sub/Nested.gb");          // subcarpeta heredada
    file("gba/notes.txt");              // no es ROM: se ignora
    file("gba/handheld.sgb");           // .sgb no esta admitido en esta app
    file("gb/Mario.gb");
    file("gbc/Zelda.gbc");
    Library library; library.sd_root = root; scanRoms(library, "gba");
    assert(library.roms.size() == 6 && library.omitted == 0);
    auto get = [&](const std::string &pathPart) -> const RomEntry & {
        for (const auto &rom : library.roms)
            if (rom.path.find(pathPart) != std::string::npos) return rom;
        std::abort();
    };
    // Clasificacion por extension, no por carpeta (roms/gba hereda .gb/.gbc).
    assert(get("gba/Zelda.gba").platform == "gba");
    assert(get("gba/Tetris.gba").platform == "gba");
    assert(get("gba/Tetris.gb").platform == "gb");
    assert(get("gba/sub/Nested.gb").platform == "gb");
    assert(get("gb/Mario.gb").platform == "gb");
    assert(get("gbc/Zelda.gbc").platform == "gbc");
    for (const auto &rom : library.roms) assert(rom.system == "gba");
    // Etiquetas visibles y titulos de assets con prefijo de plataforma.
    assert(std::string(platformLabel("gb")) == "Game Boy");
    assert(std::string(platformLabel("gbc")) == "Game Boy Color");
    assert(std::string(platformLabel("gba")) == "GBA");
    assert(romAssetTitle(get("gba/Zelda.gba")) == "Zelda");
    assert(romAssetTitle(get("gba/Tetris.gb")) == "gb|Tetris");
    assert(romAssetTitle(get("gbc/Zelda.gbc")) == "gbc|Zelda");
    assert(coverPath(root, "gba", romAssetTitle(get("gba/Zelda.gba"))).find("thumbnails/gba/") != std::string::npos);
    assert(coverPath(root, "gba", romAssetTitle(get("gba/Tetris.gb"))).find("thumbnails/gb/") != std::string::npos);
    assert(coverPath(root, "gba", romAssetTitle(get("gbc/Zelda.gbc"))).find("thumbnails/gbc/") != std::string::npos);
    // Reescaneo estable y raiz de compatibilidad en mayusculas.
    scanRoms(library, "gba"); assert(library.roms.size() == 6);
    Library upper; upper.sd_root = root + "/uppercase";
    const std::string upperRoms = upper.sd_root + "/retrou/roms/";
    std::filesystem::create_directories(upperRoms + "GBC");
    std::ofstream(upperRoms + "GBC/Pokemon.GBC") << "fixture";
    scanRoms(upper, "gba"); assert(upper.roms.size() == 1 && upper.roms[0].platform == "gbc");
    // Mapas de descarga oficiales Libretro.
    assert(assets::libretroSystemFolder("gb") == "Nintendo - Game Boy");
    assert(assets::libretroSystemFolder("gbc") == "Nintendo - Game Boy Color");
    assert(assets::libretroSystemFolder("gba") == "Nintendo - Game Boy Advance");
    // Identidad de datos sin colision: mismo stem en .gba y .gb.
    // Espejo del layout del frontend (snapPath/prepareRomOptions de
    // gx2_core_test_main.cpp): gba conserva stem; gb/gbc usan hash FNV-1a.
    auto identity = [&](const RomEntry &rom) {
        const std::string options = romOptionsPath(root, "gba", rom.path);
        return options.substr(options.find_last_of('/') + 1, 16);
    };
    auto snapName = [&](const RomEntry &rom) {
        return rom.platform == "gba" ? rom.title + "-1.state"
                                     : rom.platform + "-" + identity(rom) + "-1.state";
    };
    auto sramPath = [&](const RomEntry &rom) {
        return rom.platform == "gba" ? "saves/gba/save/" + rom.title + ".srm"
                                     : "saves/gba/save/" + rom.platform + "/" + identity(rom) +
                                       "/" + rom.title + ".srm";
    };
    const RomEntry &tetrisGba = get("gba/Tetris.gba");
    const RomEntry &tetrisGb = get("gba/Tetris.gb");
    assert(snapName(tetrisGba) == "Tetris-1.state");
    assert(snapName(tetrisGb) != snapName(tetrisGba));
    assert(sramPath(tetrisGba) == "saves/gba/save/Tetris.srm");
    assert(sramPath(tetrisGb) != sramPath(tetrisGba));
    assert(sramPath(tetrisGb) != sramPath(get("gb/Mario.gb")));
    assert(identity(tetrisGb) == identity(tetrisGb));           // determinista
    assert(identity(tetrisGb) != identity(get("gb/Mario.gb"))); // rutas distintas
    assert(identity(tetrisGba) != identity(get("gba/Zelda.gba")));
    // Favoritos por ruta completa: conviven .gba y .gb con el mismo stem.
    std::filesystem::create_directories(root + "/retrou/config/gba");
    library.roms[0].favorite = true; const auto favorite = library.roms[0].path;
    saveFavorites(library, "gba"); scanRoms(library, "gba"); loadFavorites(library, "gba");
    assert(library.roms.size() == 6 && library.roms[0].favorite && library.roms[0].path == favorite);
    // Descarga agrupada por plataforma con fuentes GitHub (transporte falso).
    std::atomic<int> progress{0}, failed{0};
    fakecurl::requests.clear();
    const std::string mixed = root + "/asset-fixtures";
    std::filesystem::create_directories(mixed + "/retrou");
    assert(assets::downloadAll(mixed, "gba", {"Test (USA)", "gb|Test (USA)", "gbc|Test (USA)"},
                               true, true, true, &progress, &failed) == 3);
    assert(progress == 6 && failed == 0);
    auto requested = [&](const char *needle) {
        return std::any_of(fakecurl::requests.begin(), fakecurl::requests.end(),
            [&](const std::string &url) { return url.find(needle) != std::string::npos; });
    };
    assert(requested("Nintendo_-_Game_Boy_Advance/master/Named_Boxarts/"));
    assert(requested("Nintendo_-_Game_Boy/master/Named_Boxarts/"));
    assert(requested("Nintendo_-_Game_Boy_Color/master/Named_Boxarts/"));
    assert(requested("metadat/releaseyear/Nintendo%20-%20Game%20Boy.dat"));
    assert(requested("metadat/releaseyear/Nintendo%20-%20Game%20Boy%20Color.dat"));
    assert(std::filesystem::exists(mixed + "/retrou/thumbnails/gba/Test (USA).png"));
    assert(std::filesystem::exists(mixed + "/retrou/thumbnails/gb/Test (USA).png"));
    assert(std::filesystem::exists(mixed + "/retrou/thumbnails/gbc/Test (USA).png"));
    std::cout << "OK: extension classification, gb/gbc roots, cover/catalog routing and collision-free gb/gbc data identity\n";
    return 0;
}
