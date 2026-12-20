#include "rom_settings.hpp"
#include <cassert>
#include <cerrno>
#include <direct.h>
#include <filesystem>
#include <iostream>
#include <string>
#include <sys/stat.h>

static std::string writable;
static bool touchedMountParent = false;
static int guardedMkdir(const char *path) {
    const std::string target(path);
    if (target.compare(0, writable.size(), writable) != 0) {
        touchedMountParent = true; errno = EACCES; return -1;
    }
    if (target.find("/denied") != std::string::npos) { errno = EACCES; return -1; }
    return _mkdir(path);
}
// Emulate an existing SD mount whose virtual ancestors reject mkdir.
#define _mkdir guardedMkdir
#include "../src/rom_settings.cpp"
#undef _mkdir

int main(int argc, char **argv) {
    assert(argc == 2);
    writable = std::filesystem::absolute(argv[1]).generic_string();
    std::filesystem::create_directories(writable);
    retrou::RomSettings settings, restored;
    settings.set("msx_preset", "MSX2");
    const auto path = retrou::romOptionsPath(writable, "msx", "roms/msx/test.rom");
    std::string error;
    assert(settings.save(path, &error) && error.empty() && !touchedMountParent);
    assert(restored.load(path) && restored.get("msx_preset") == "MSX2");
    settings.set("msx_preset", "MSX"); assert(settings.save(path, &error));
    assert(restored.load(path) && restored.get("msx_preset") == "MSX");
    assert(!settings.save(writable + "/denied/game.conf", &error));
    assert(error.find("directorio") != std::string::npos && error.find("errno=") != std::string::npos);
    assert(restored.load(path) && restored.get("msx_preset") == "MSX");
    std::cout << "OK: virtual mount parents untouched, nested save/reload, overwrite and denied write\n";
}
