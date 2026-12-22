#include "libretro_cheat_panel.hpp"

#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

namespace retrou::assets {
bool downloadToFile(const std::string &url, const std::string &path,
                    std::string *, const std::atomic<bool> *, size_t)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out || url.find("libretro-database") == std::string::npos) return false;
    out << "cheats = 2\n"
        << "cheat0_desc = \"Vidas infinitas\"\n"
        << "cheat0_code = \"05EE:09\"\n"
        << "cheat0_enable = false\n"
        << "cheat1_desc = \"Sin dano\"\n"
        << "cheat1_code = \"7F17:00\"\n"
        << "cheat1_enable = false\n";
    return true;
}
bool installDownloadedFile(const std::string &temporary, const std::string &destination)
{
    std::error_code ec;
    std::filesystem::rename(temporary, destination, ec);
    if (ec) {
        std::filesystem::copy_file(temporary, destination,
                                   std::filesystem::copy_options::overwrite_existing, ec);
        if (!ec) std::filesystem::remove(temporary, ec);
    }
    return !ec;
}
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    const std::filesystem::path root(argv[1]);
    std::filesystem::create_directories(root);

    std::vector<LibretroCheat> list;
    const auto sample = (root / "sample.cht").string();
    {
        std::ofstream out(sample, std::ios::binary | std::ios::trunc);
        out << "cheats = 3\n"
            << "cheat0_desc = \"Mario &amp; Luigi\"\n"
            << "cheat0_code = \"05EE:09+05EF:09\"\n"
            << "cheat0_enable = false\n"
            << "cheat1_desc = \"Sin codigo\"\n"
            << "cheat1_code = \"\"\n"
            << "cheat1_enable = false\n"
            << "cheat2_desc = \"Vidas\"\n"
            << "cheat2_code = \"SLXPLOVS\"\n"
            << "cheat2_enable = false\n";
    }
    assert(libretroParseCheatFile(sample, false, list));
    assert(list.size() == 2);
    assert(list[0].name == "Mario & Luigi");
    assert(list[0].code == "05EE:09+05EF:09");
    assert(list[1].name == "Vidas" && list[1].code == "SLXPLOVS");

    const auto msxSample = (root / "msx.cht").string();
    {
        std::ofstream out(msxSample, std::ios::binary | std::ios::trunc);
        out << "cheat0_desc = \"lives\"\n"
            << "cheat0_address = \"11567\"\n"
            << "cheat0_value = \"9\"\n"
            << "cheat0_enable = false\n"
            << "cheat1_desc = \"invalido\"\n"
            << "cheat1_address = \"70000\"\n"
            << "cheat1_value = \"1\"\n";
    }
    assert(libretroParseCheatFile(msxSample, true, list));
    assert(list.size() == 1);
    assert(list[0].name == "lives" && list[0].code == "0,11567,9");

    const std::string nesCache =
        (root / "retrou/config/nes/cheats/Super Mario Bros. 3 (USA).cht").string();
    std::filesystem::create_directories(std::filesystem::path(nesCache).parent_path());
    {
        std::ofstream out(nesCache, std::ios::binary | std::ios::trunc);
        out << "cheats = 2\n"
            << "cheat0_desc = \"Vidas infinitas\"\n"
            << "cheat0_code = \"05EE:09\"\n"
            << "cheat1_desc = \"Tiempo infinito\"\n"
            << "cheat1_code = \"05EF:09+05F0:09\"\n";
    }
    LibretroCheatPanel panel;
    panel.open(root.string(), "Super Mario Bros. 3 (USA)", "nes", "nes", false);
    assert(panel.count() == 5); // descargar, activar, 2 trucos, automatico
    panel.cursor = 2;
    panel.select(false, 0);
    panel.cursor = 1;
    panel.select(false, 0);
    panel.prepareLaunch(root.string(), "Super Mario Bros. 3 (USA)", "nes", "nes");
    std::vector<std::string> codes;
    panel.collectEnabled(codes);
    assert(codes.size() == 1 && codes[0] == "05EE:09");

    panel.open(root.string(), "Super Mario Bros. 3 (USA)", "nes", "nes", true);
    assert(panel.count() == 4); // activar, 2 trucos, automatico (sin descarga en juego)
    assert(panel.label(0) == "[X] Activar trucos");
    panel.cursor = 2;
    panel.select(true, 0);
    panel.collectEnabled(codes);
    assert(codes.size() == 2);

    panel.cursor = panel.count() - 1;
    panel.select(true, 0);
    LibretroCheatPanel reloaded;
    reloaded.prepareLaunch(root.string(), "Super Mario Bros. 3 (USA)", "nes", "nes");
    reloaded.collectEnabled(codes);
    assert(codes.size() == 2);

    // FBNeo no expone retro_cheat_set en su core Libretro.
    panel.open(root.string(), "avsp", "fbneo", "arcade", false);
    assert(panel.count() == 1);
    assert(panel.label(0) == "Trucos no disponibles");
    panel.select(false, 0);
    assert(panel.error && panel.notice.find("FBNeo") != std::string::npos);

    // Descarga simulada de un titulo con entrada en el catalogo.
    std::filesystem::remove(nesCache);
    panel.open(root.string(), "Super Mario Bros. 3 (USA)", "nes", "nes", false);
    panel.cursor = 0;
    panel.select(false, 0);
    bool downloaded = false;
    for (int i = 0; i < 200 && !downloaded; ++i) {
        if (panel.poll(i * 20)) {
            if (panel.count() == 5) downloaded = true;
            else break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    assert(downloaded);
    assert(std::filesystem::exists(nesCache));
    panel.cursor = 2;
    panel.select(false, 0);
    panel.cursor = 1;
    panel.select(false, 0);
    panel.prepareLaunch(root.string(), "Super Mario Bros. 3 (USA)", "nes", "nes");
    panel.collectEnabled(codes);
    assert(codes.size() == 1 && codes[0] == "05EE:09");
    panel.stopDownloads();

    std::cout << "OK: parseo cht NES/SNES/GBA/MSX, seleccion, automatico, catalogo, descarga simulada y no soportado FBNeo\n";
    return 0;
}
