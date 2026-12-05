#include "atari_family.hpp"
#include "retrou_data.hpp"
#include "asset_names.hpp"

#include <whb/sdcard.h>

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <sstream>
#include <iomanip>
#include <cstdio>
#ifdef RETROU_FBNEO
#include "fbneo_catalog.inc"
#include "fbneo_content.hpp"
#endif

namespace retrou {

namespace {

std::string joinPath(const std::string &base, const std::string &name)
{
    if (base.empty()) {
        return name;
    }
    if (base.back() == '/' || base.back() == ':') {
        return base + name;
    }
    return base + "/" + name;
}

bool endsWithNoCase(const std::string &value, const std::string &suffix)
{
    if (value.size() < suffix.size()) {
        return false;
    }
    std::string tail = value.substr(value.size() - suffix.size());
    for (char &c : tail) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return tail == suffix;
}

bool isRomExtension(const std::string &name, const std::string &system)
{
    if (isAtariSystem(system)) return atariExtension(name, system);
    if (system == "msx") {
        for (const char *ext : {".rom", ".ri", ".mx1", ".mx2", ".dsk", ".cas", ".m3u"})
            if (endsWithNoCase(name, ext)) return true;
        return false;
    }
    if (system == "fbneo") {
        for (const char *ext : {".zip", ".7z", ".cue", ".ccd", ".chd", ".m3u"})
            if (endsWithNoCase(name, ext)) return true;
        return false;
    }
    static const char *extensions[] = {
        ".nes", ".fds", ".unf", ".sfc", ".smc", ".fig", ".n64", ".z64",
        ".v64", ".md", ".gen", ".smd", ".32x", ".gba", ".gb", ".gbc",
    };
    for (const char *extension : extensions) {
        if (endsWithNoCase(name, extension)) {
            return true;
        }
    }
    return false;
}

std::string normalizedPath(const std::string &path)
{
    std::vector<std::string> parts; std::istringstream input(path); std::string part;
    while (std::getline(input, part, '/')) {
        if (part.empty() || part == ".") continue;
        if (part == ".." && !parts.empty()) parts.pop_back();
        else if (part != "..") parts.push_back(part);
    }
    std::string result = !path.empty() && path[0] == '/' ? "/" : "";
    for (const auto &p : parts) { if (!result.empty() && result.back() != '/') result += '/'; result += p; }
    return result;
}

std::string stripExtension(const std::string &name);

void scanTrace(const Library &library, const std::string &system, const std::string &stage)
{
#if defined(__wiiu__)
    const std::string path = library.sd_root + "/retrou/retrou_" + system + ".log";
    if (FILE *out = std::fopen(path.c_str(), "a")) {
        std::fprintf(out, "rom_scan %s count=%u\n", stage.c_str(), static_cast<unsigned>(library.roms.size()));
        std::fclose(out);
    }
#else
    (void)library; (void)system; (void)stage;
#endif
}

void recordScanOmission(Library &library, const std::string &system,
                        const std::string &path, const std::string &reason,
                        const std::string &issue)
{
    ++library.omitted;
    if (library.scan_issues.size() < 32) library.scan_issues.push_back(issue);
    // Log every omission even after the bounded in-memory summary fills up.
    scanTrace(library, system, "omitted path=\"" + path + "\" reason=" + reason + " detail=" + issue);
}

void scanDirectory(Library &library, const std::string &root, const std::string &system,
                   const std::string &platform, unsigned depth)
{
    if (depth > 8) return;
    scanTrace(library, system, "directory_begin " + root);
    DIR *dir = opendir(root.c_str()); if (!dir) return;
    while (auto *entry = readdir(dir)) {
        const std::string name = entry->d_name;
        if (name.empty() || name[0] == '.') continue;
        const std::string path = joinPath(root, name); struct stat info{};
#ifdef _DIRENT_HAVE_D_STAT
        // WUT already obtains this metadata in readdir; avoid another FSA round trip.
        info = entry->d_stat;
        if (!info.st_mode && stat(path.c_str(), &info)) continue;
#else
        if (stat(path.c_str(), &info)) continue;
#endif
        if (S_ISDIR(info.st_mode)) { scanDirectory(library, path, system, platform, depth + 1); continue; }
        if (!S_ISREG(info.st_mode) || !isRomExtension(name, system == "atari" ? platform : system)) continue;
        if (system == "atari" && !atariContentFile(path, platform, info.st_size)) continue;
        const std::string stem = stripExtension(name);
        std::string driver = stem; std::transform(driver.begin(), driver.end(), driver.begin(), [](unsigned char c) { return std::tolower(c); });
        if (system == "fbneo" && (driver == "neogeo" || driver == "aes" || driver == "neocdz" || driver == "neocd" || driver == "ngp" || driver == "ngp_ngp")) continue;
        RomEntry rom; rom.title = displayUtf8(stem); rom.path = path;
        rom.system = system; rom.platform = platform; rom.driver = driver;
        if (system == "msx" && endsWithNoCase(name, ".mx2")) rom.platform = "msx2";
        if (system == "fbneo") {
            rom.players = platform == "pocket" ? 1 : 2;
            const bool disc = endsWithNoCase(name, ".cue") || endsWithNoCase(name, ".ccd") ||
                              endsWithNoCase(name, ".chd") || endsWithNoCase(name, ".m3u");
            if (disc) {
                if (platform != "neogeo") {
                    recordScanOmission(library, system, path, "wrong_media",
                        name + ": disco Neo Geo CD en carpeta " + platform + "; usa roms/neogeo");
                    continue;
                }
                rom.platform = "neocd";
            } else {
#ifdef RETROU_FBNEO
                const auto lookup = [](const std::string &key) -> const FbnCatalogEntry * {
                    const auto found = std::lower_bound(std::begin(kFbnCatalog), std::end(kFbnCatalog), key,
                        [](const FbnCatalogEntry &a, const std::string &b) { return a.name < b; });
                    return found != std::end(kFbnCatalog) && key == found->name ? found : nullptr;
                };
                // Pocket names such as pacman collide with arcade names now
                // that both are compiled. Its explicit root selects NGP first.
                const auto *found = platform == "pocket" && driver.compare(0, 4, "ngp_") != 0
                    ? lookup("ngp_" + driver) : lookup(driver);
                if (!found) found = lookup(driver);
                if (!found && platform == "pocket" && endsWithNoCase(name, ".zip")) {
                    std::vector<ZipFingerprint> members;
                    if (zipFingerprints(path, members)) {
                        std::string matched;
                        bool ambiguous = false;
                        for (const auto &member : members) for (const auto &cart : kFbnPocketRoms) {
                            if (member.size != cart.size || member.crc != cart.crc) continue;
                            if (!matched.empty() && matched != cart.driver) ambiguous = true;
                            matched = cart.driver;
                        }
                        if (!ambiguous && !matched.empty()) found = lookup(matched);
                    }
                }
                if (!found) {
                    std::string issue = name + ": nombre no registrado o revision no compatible";
                    std::string reason = "unknown_driver_or_revision";
                    if (endsWithNoCase(name, ".zip")) {
                        std::vector<ZipFingerprint> members;
                        if (zipFingerprints(path, members)) {
                            unsigned count = 0; const auto signature = zipMetadataSignature(members, count);
                            std::string suggestion; bool ambiguous = false;
                            for (const auto &candidate : kFbnSetIdentities) {
                                if (candidate.signature != signature || candidate.count != count) continue;
                                const auto *identity = lookup(candidate.driver);
                                if (!identity || (platform == "cps" && identity->platform[0] != 'c') ||
                                    (platform == "pocket" && std::string(identity->platform).compare(0, 6, "pocket") != 0) ||
                                    (platform == "neogeo" && std::string(identity->platform) != "neogeo" && std::string(identity->platform) != "arcade")) continue;
                                if (!suggestion.empty() && suggestion != candidate.driver) ambiguous = true;
                                suggestion = candidate.driver;
                            }
                            if (!ambiguous && !suggestion.empty()) {
                                issue = name + ": el contenido corresponde a " + suggestion + ".zip; comprueba ese nombre";
                                reason = "noncanonical_name";
                            }
                        } else {
                            issue = name + ": no se pudo leer el ZIP o su formato no esta admitido";
                            reason = "unreadable_zip";
                        }
                    }
                    recordScanOmission(library, system, path, reason, issue);
                    continue;
                }
                const std::string detected = found->platform;
                const bool sameFamily =
                    (platform == "neogeo" && (detected == "neogeo" || detected == "arcade")) ||
                    (platform == "pocket" && (detected == "pocket" || detected == "pocketcolor")) ||
                    (platform == "cps" && (detected == "cps1" || detected == "cps2" || detected == "cps3"));
                if (!sameFamily) {
                    recordScanOmission(library, system, path, "wrong_family",
                        name + ": sistema " + detected + ", carpeta " + platform + " incorrecta");
                    continue;
                }
                rom.title = displayUtf8(found->title); rom.platform = detected; rom.players = found->players;
                rom.content_driver = found->name;
#endif
            }
        }
        library.roms.push_back(std::move(rom));
        if (library.roms.size() % 64 == 0) scanTrace(library, system, "progress " + path);
    }
    closedir(dir);
    scanTrace(library, system, "directory_done " + root);
}

std::string stripExtension(const std::string &name)
{
    const size_t dot = name.find_last_of('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

} // namespace

std::string mountSd()
{
    if (WHBMountSdCard()) {
        char *path = WHBGetSdCardMountPath();
        if (path && *path) {
            return path;
        }
    }
    if (DIR *dir = opendir("/vol/external01/retrou")) {
        closedir(dir);
        return "/vol/external01";
    }
    return "sd:";
}

void scanRoms(Library &library, const std::string &system)
{
    library.omitted = 0; library.scan_issues.clear();
    library.roms.clear();
    const std::string base = joinPath(joinPath(library.sd_root, "retrou"), "roms");
    auto scan = [&](const std::string &folder, const std::string &platform) {
        std::string root = joinPath(base, folder); struct stat info{};
        if (stat(root.c_str(), &info)) { std::string upper = folder; for (char &c : upper) c = std::toupper(static_cast<unsigned char>(c)); root = joinPath(base, upper); }
        scanDirectory(library, root, system, platform, 0);
    };
    if (system == "atari") { scan("atari2600", "atari2600"); scan("atari5200", "atari5200"); scan("atari7800", "atari7800"); }
    else if (system == "fbneo") { scan("neogeo", "neogeo"); scan("pocket", "pocket"); scan("cps", "cps"); }
    else scan(system, system);
    std::set<std::string> subordinate;
    for (const auto &rom : library.roms) {
        const bool playlist = endsWithNoCase(rom.path, ".m3u");
        const bool cue = endsWithNoCase(rom.path, ".cue");
        if (!playlist && !cue) continue;
        std::ifstream input(rom.path); std::string line;
        while (std::getline(input, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#' || line.size() > 4096) continue;
            if (cue) { std::istringstream row(line); std::string command; row >> command;
                if (command != "FILE") continue;
                row >> std::quoted(line); }
            if (line.empty()) continue;
            const std::string parent = rom.path.substr(0, rom.path.find_last_of('/'));
            subordinate.insert(normalizedPath(joinPath(parent, line)));
        }
    }
    if (!subordinate.empty()) library.roms.erase(std::remove_if(library.roms.begin(), library.roms.end(), [&](const RomEntry &rom) {
        return subordinate.count(normalizedPath(rom.path)) != 0;
    }), library.roms.end());

    std::sort(library.roms.begin(), library.roms.end(),
              [](const RomEntry &a, const RomEntry &b) {
                  return a.title < b.title;
              });
}

const char *platformLabel(const std::string &platform)
{
    if (platform == "atari2600") return "Atari 2600";
    if (platform == "atari5200") return "Atari 5200";
    if (platform == "atari7800") return "Atari 7800";
    if (platform == "cps1") return "CPS-1";
    if (platform == "cps2") return "CPS-2";
    if (platform == "cps3") return "CPS-3";
    if (platform == "cps") return "CPS";
    if (platform == "neocd") return "Neo Geo CD";
    if (platform == "pocketcolor") return "Pocket Color";
    if (platform == "pocket") return "Pocket";
    if (platform == "neogeo") return "Neo Geo";
    if (platform == "arcade") return "Arcade";
    if (platform == "msx2") return "MSX2";
    return "MSX";
}

std::string romAssetTitle(const RomEntry &rom)
{
    return rom.system == "fbneo" || rom.system == "msx" || (rom.system == "atari" && rom.platform != "atari2600") ? rom.platform + "|" + rom.title : rom.title;
}

std::string coverPath(const std::string &sdRoot, const std::string &system,
                      const std::string &title)
{
    if (sdRoot.empty()) {
        return {};
    }
    std::string resource = system, actual = title;
    const size_t split = title.find('|');
    if (system == "fbneo" && split != std::string::npos) { resource = "fb-" + title.substr(0, split); actual = title.substr(split + 1); }
    if (system == "atari2600" && split != std::string::npos) { resource = title.substr(0, split); actual = title.substr(split + 1); }
    if (system == "msx" && split != std::string::npos) { resource = title.substr(0, split); actual = title.substr(split + 1); }
    const std::string safe = assetFileStem(actual);
    return joinPath(joinPath(joinPath(sdRoot, "retrou"), "thumbnails"), resource) + "/" + safe + ".png";
}

std::string favoritesPath(const std::string &sdRoot, const std::string &system)
{
    return joinPath(joinPath(joinPath(sdRoot, "retrou"), "config"), system) +
           "/favorites.conf";
}

void loadFavorites(Library &library, const std::string &system)
{
    std::ifstream in(favoritesPath(library.sd_root, system));
    std::string path;
    while (std::getline(in, path)) {
        for (RomEntry &rom : library.roms) {
            if (rom.path == path) {
                rom.favorite = true;
            }
        }
    }
}

void saveFavorites(const Library &library, const std::string &system)
{
    std::ofstream out(favoritesPath(library.sd_root, system), std::ios::trunc);
    if (!out) {
        return;
    }
    for (const RomEntry &rom : library.roms) {
        if (rom.favorite) {
            out << rom.path << "\n";
        }
    }
}

} // namespace retrou
