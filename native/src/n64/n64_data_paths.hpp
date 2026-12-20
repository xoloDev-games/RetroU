#pragma once

#include "retrou_paths.hpp"

struct N64DataPaths {
    std::string mount, config, saves, states, shaders, logs;
};

inline bool prepareN64Paths(const std::string &mount, N64DataPaths &paths)
{
    using namespace retrou;
    const std::string root = mount + "/retrou";
    const std::string legacy = root + "/n64";
    struct stat info{};
    const bool hasLegacy = stat(legacy.c_str(), &info) == 0;
    if (hasLegacy ? !isDataDirectory(info) : errno != ENOENT) return false;
    if (!ensureLogDirectory(mount, "n64")) return false;

    // Keep existing installations on their old game-data paths until the
    // verified migrator can retire the old tree as a unit.
    if (hasLegacy) {
        paths = {mount, legacy, legacy + "/saves", legacy + "/states", legacy + "/shaders",
                 logDirectory(mount, "n64")};
    } else {
        if (!ensureDataDirectory(root + "/config") || !ensureDataDirectory(root + "/saves") ||
            !ensureDataDirectory(root + "/saves/n64") || !ensureDataDirectory(root + "/snap") ||
            !ensureDataDirectory(root + "/shaders")) return false;
        paths = {mount, root + "/config/n64", root + "/saves/n64/save", root + "/snap/n64",
                 root + "/shaders/n64", logDirectory(mount, "n64")};
    }
    return ensureDataDirectory(paths.config) && ensureDataDirectory(paths.saves) &&
           ensureDataDirectory(paths.states) && ensureDataDirectory(paths.shaders);
}
