#include "gx2/retrou_data.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace retrou;
int main(int argc, char **argv) {
    if (argc == 3) {
        Library library; library.sd_root = argv[1]; scanRoms(library, argv[2]);
        std::cout << "Read-only scan: " << library.roms.size() << " ROMs in " << argv[2] << "\n";
        return library.roms.empty() ? 1 : 0;
    }
    assert(argc == 2); const std::string root = argv[1];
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
    assert(coverPath(root, "fbneo", romAssetTitle(get("sf2"))).find("fb-cps1/") != std::string::npos);
    std::filesystem::create_directories(root + "/retrou/config/fbneo");
    library.roms[0].favorite = true; const auto favorite = library.roms[0].path;
    saveFavorites(library, "fbneo"); scanRoms(library, "fbneo"); loadFavorites(library, "fbneo");
    assert(library.roms[0].favorite && library.roms[0].path == favorite);
    scanRoms(library, "msx"); assert(library.roms.size() == 2);
    assert(get("cart").platform == "msx2");
    std::cout << "OK: catalogs, CPS boards, Pocket, BIOS exclusion, playlists, assets and favorites\n";
}
