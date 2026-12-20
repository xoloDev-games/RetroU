#include "retrou_assets.hpp"
#include "asset_names.hpp"
#include "retrou_paths.hpp"

#include <curl/curl.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sys/stat.h>

namespace retrou::assets {

namespace {

void ensureDir(const std::string &dir)
{
    mkdir(dir.c_str(), 0777);
}

void assetLog(const std::string &sdRoot, const std::string &message)
{
#ifdef RETROU_CORE_SYSTEM
    std::ofstream out(logDirectory(sdRoot, RETROU_CORE_SYSTEM) + "/retrou_rpx.log", std::ios::app);
#else
    if (!ensureLogDirectory(sdRoot, "legacy")) return;
    std::ofstream out(logDirectory(sdRoot, "legacy") + "/retrou_rpx.log", std::ios::app);
#endif
    if (out) out << "GX2 asset: " << message << "\n";
}

bool replaceDownloadedFile(const std::string &temporary, const std::string &destination)
{
    if (std::rename(temporary.c_str(), destination.c_str()) == 0) return true;
    struct stat existing{};
    if (stat(destination.c_str(), &existing) != 0) {
        std::remove(temporary.c_str());
        return false;
    }
    const std::string backup = destination + ".bak";
    struct stat priorBackup{};
    if (stat(backup.c_str(), &priorBackup) == 0) {
        std::remove(temporary.c_str());
        return false;
    }
    if (std::rename(destination.c_str(), backup.c_str()) != 0) {
        std::remove(temporary.c_str());
        return false;
    }
    if (std::rename(temporary.c_str(), destination.c_str()) == 0) {
        std::remove(backup.c_str());
        return true;
    }
    std::rename(backup.c_str(), destination.c_str());
    std::remove(temporary.c_str());
    return false;
}

std::string urlEncode(const std::string &value)
{
    std::string out;
    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else {
            char hex[4];
            std::snprintf(hex, sizeof(hex), "%%%02X", c);
            out += hex;
        }
    }
    return out;
}

std::string libretroName(std::string title)
{
    return assetFileStem(title);
}

std::string localAssetPath(const std::string &sdRoot, const std::string &system,
                           const std::string &title, const char *kind)
{
    return sdRoot + "/retrou/" + kind + "/" + system + "/" +
           libretroName(title) + ".png";
}

bool validPngFile(const std::string &path)
{
    struct stat info{};
    if (stat(path.c_str(), &info) != 0 || info.st_size < 33) return false;
    std::ifstream input(path, std::ios::binary);
    unsigned char header[33]{};
    input.read(reinterpret_cast<char *>(header), sizeof(header));
    static const unsigned char signature[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    return input.gcount() == sizeof(header) &&
           std::memcmp(header, signature, sizeof(signature)) == 0 &&
           header[8] == 0 && header[9] == 0 && header[10] == 0 &&
           header[11] == 13 && std::memcmp(header + 12, "IHDR", 4) == 0 &&
           (header[16] | header[17] | header[18] | header[19]) != 0 &&
           (header[20] | header[21] | header[22] | header[23]) != 0;
}

bool assetExists(const std::string &sdRoot, const std::string &system,
                 const std::string &title, const char *kind)
{
    return validPngFile(localAssetPath(sdRoot, system, title, kind));
}

std::string stripLegacyTags(std::string title)
{
    while (!title.empty()) {
        while (!title.empty() && title.back() == ' ') title.pop_back();
        if (title.empty() || title.back() != ']') break;
        const size_t open = title.find_last_of('[');
        if (open == std::string::npos || title.size() - open > 12) break;
        title.erase(open);
    }
    return title;
}

std::string matchKey(const std::string &name, bool catalog)
{
    std::string out;
    const size_t limit = catalog ? name.find(" (") : name.size();
    for (size_t i = 0; i < std::min(limit, name.size()); ++i) {
        unsigned char c = static_cast<unsigned char>(name[i]);
        if (c == 0xC3 && i + 1 < name.size()) {
            const unsigned char next = static_cast<unsigned char>(name[++i]);
            if ((next >= 0x80 && next <= 0x85) || (next >= 0xA0 && next <= 0xA5)) c = 'a';
            else if ((next >= 0x88 && next <= 0x8B) || (next >= 0xA8 && next <= 0xAB)) c = 'e';
            else if ((next >= 0x8C && next <= 0x8F) || (next >= 0xAC && next <= 0xAF)) c = 'i';
            else if ((next >= 0x92 && next <= 0x96) || (next >= 0xB2 && next <= 0xB6)) c = 'o';
            else if ((next >= 0x99 && next <= 0x9C) || (next >= 0xB9 && next <= 0xBC)) c = 'u';
            else if (next == 0x91 || next == 0xB1) c = 'n';
            else continue;
        }
        if (std::isalnum(c)) {
            out.push_back(static_cast<char>(std::tolower(c)));
        } else if (!out.empty() && out.back() != ' ') {
            out.push_back(' ');
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::string decodeHref(const std::string &href)
{
    std::string out;
    for (size_t i = 0; i < href.size(); ++i) {
        if (href[i] == '%' && i + 2 < href.size() &&
            std::isxdigit(static_cast<unsigned char>(href[i + 1])) &&
            std::isxdigit(static_cast<unsigned char>(href[i + 2]))) {
            unsigned value = 0;
            std::sscanf(href.c_str() + i + 1, "%2x", &value);
            out.push_back(static_cast<char>(value));
            i += 2;
        } else if (href.compare(i, 5, "&amp;") == 0) {
            out.push_back('&');
            i += 4;
        } else {
            out.push_back(href[i]);
        }
    }
    return out;
}

bool readJsonString(const std::string &json, size_t &pos, std::string &out)
{
    if (pos >= json.size() || json[pos++] != '"') return false;
    out.clear();
    while (pos < json.size()) {
        const char c = json[pos++];
        if (c == '"') return true;
        if (c != '\\') { out.push_back(c); continue; }
        if (pos >= json.size()) return false;
        const char escaped = json[pos++];
        if (escaped == 'u') {
            if (pos + 4 > json.size()) return false;
            unsigned codepoint = 0;
            for (int i = 0; i < 4; ++i) {
                const char hex = json[pos++];
                codepoint <<= 4;
                if (hex >= '0' && hex <= '9') codepoint |= hex - '0';
                else if (hex >= 'a' && hex <= 'f') codepoint |= hex - 'a' + 10;
                else if (hex >= 'A' && hex <= 'F') codepoint |= hex - 'A' + 10;
                else return false;
            }
            if (codepoint < 0x80) out.push_back(static_cast<char>(codepoint));
            else if (codepoint < 0x800) {
                out.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
                out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
            } else {
                out.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
                out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
            }
        } else {
            if (escaped == 'n') out.push_back('\n');
            else if (escaped == 'r') out.push_back('\r');
            else if (escaped == 't') out.push_back('\t');
            else out.push_back(escaped);
        }
    }
    return false;
}

struct CatalogEntry {
    std::string href;
    std::string name;
    std::string key;
};

bool fbneoCatalog(const std::string &system)
{
    return system == "fbneo" || system.compare(0, 3, "fb-") == 0;
}

bool githubCatalog(const std::string &system)
{
    return system == "atari2600" || system == "atari5200" || system == "atari7800" || system == "n64" || system == "msx" || system == "msx2" ||
           system == "gba" || system == "gb" || system == "gbc" || system == "snes" || fbneoCatalog(system);
}

std::string thumbnailRepository(const std::string &system)
{
    std::string repository = libretroSystemFolder(system);
    std::replace(repository.begin(), repository.end(), ' ', '_');
    return repository;
}

std::vector<CatalogEntry> loadCatalog(const std::string &sdRoot,
                                      const std::string &system, const char *type,
                                      const std::atomic<bool> *cancel, bool refresh)
{
    const std::string dir = sdRoot + "/retrou/metadata";
    ensureDir(dir);
    const bool github = githubCatalog(system);
    const bool subtree = fbneoCatalog(system);
    const std::string path = subtree ? dir + "/" + thumbnailRepository(system) + "-" + type + "-tree.json" :
        github ? dir + "/" + system + "-libretro-tree.json" :
        dir + "/" + system + "-" + type + "-index.html";
    const std::string temporary = path + ".tmp";
    // The full recursive arcade tree can fail upstream. GitHub accepts a
    // tree-ish path, giving one bounded, flat index per image category.
    const std::string url = subtree ?
        "https://api.github.com/repos/libretro-thumbnails/" + thumbnailRepository(system) +
            "/git/trees/master%3A" + type : github ?
        "https://api.github.com/repos/libretro-thumbnails/" + thumbnailRepository(system) + "/git/trees/master?recursive=1" :
        "https://thumbnails.libretro.com/" +
        urlEncode(libretroSystemFolder(system)) + "/" + type + "/";
    std::string error;
    if (refresh) {
        if (downloadToFile(url, temporary, &error, cancel)) {
            if (!replaceDownloadedFile(temporary, path))
                assetLog(sdRoot, "fallo guardar indice " + std::string(type));
        } else {
            assetLog(sdRoot, "fallo indice " + system + " / " + type + " " + url + " " + error);
        }
    }
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return {};
    const auto length = in.tellg();
    if (length <= 0 || length > 32 * 1024 * 1024) return {};
    std::string html(static_cast<size_t>(length), '\0');
    in.seekg(0); in.read(&html[0], html.size());
    if (!in) return {};
    std::vector<CatalogEntry> entries;
    if (github) {
        size_t truncated = html.find("\"truncated\":");
        if (truncated != std::string::npos) {
            truncated += 12;
            while (truncated < html.size() && std::isspace(static_cast<unsigned char>(html[truncated]))) ++truncated;
        }
        if (truncated != std::string::npos && html.compare(truncated, 4, "true") == 0) {
            assetLog(sdRoot, "indice GitHub incompleto");
            return {};
        }
        size_t pos = 0;
        while ((pos = html.find("\"path\":", pos)) != std::string::npos) {
            pos += 7;
            while (pos < html.size() && std::isspace(static_cast<unsigned char>(html[pos]))) ++pos;
            std::string entryPath;
            if (!readJsonString(html, pos, entryPath)) break;
            const std::string prefix = subtree ? "" : std::string(type) + "/";
            if (entryPath.compare(0, prefix.size(), prefix) != 0 ||
                entryPath.size() < prefix.size() + 5 ||
                entryPath.compare(entryPath.size() - 4, 4, ".png") != 0 ||
                entryPath.find('/', prefix.size()) != std::string::npos) continue;
            const std::string name = entryPath.substr(prefix.size(),
                                                       entryPath.size() - prefix.size() - 4);
            entries.push_back({urlEncode(name) + ".png", name, matchKey(name, true)});
        }
        assetLog(sdRoot, "indice " + std::string(type) + " entradas=" +
                         std::to_string(entries.size()));
        return entries;
    }
    size_t pos = 0;
    while ((pos = html.find("href=\"", pos)) != std::string::npos) {
        pos += 6;
        const size_t end = html.find('"', pos);
        if (end == std::string::npos) break;
        std::string href = html.substr(pos, end - pos);
        pos = end + 1;
        size_t entity = 0;
        while ((entity = href.find("&amp;", entity)) != std::string::npos)
            href.replace(entity, 5, "&");
        const std::string decoded = decodeHref(href);
        if (decoded.size() < 5 || decoded.compare(decoded.size() - 4, 4, ".png") != 0 ||
            decoded.find('/') != std::string::npos) continue;
        const std::string name = decoded.substr(0, decoded.size() - 4);
        entries.push_back({href, name, matchKey(name, true)});
    }
    assetLog(sdRoot, "indice " + std::string(type) + " entradas=" +
                     std::to_string(entries.size()));
    return entries;
}

std::vector<const CatalogEntry *> findCatalogMatches(const std::vector<CatalogEntry> &entries,
                                                      const std::string &title)
{
    std::string clean = stripLegacyTags(title);
    // The user's GoldenEye dump uses the cartridge's alternate title order.
    if (clean == "007 - GoldenEye") clean = "GoldenEye 007";
    const std::string key = matchKey(clean, true);
    if (key.size() < 4) return {};
    // ROM-NORM-1: la preferencia regional que nacio para N64 se extiende a
    // todas las apps: etiquetas en espanol/frances/aleman... cuentan como
    // Europa y los nombres de catalogo con "(USA, Europe)" tambien casan.
    auto hasTag = [&](const char *tag) { return title.find(tag) != std::string::npos; };
    const bool europe = hasTag("[E]") || hasTag("(E)") || hasTag("(Europe") || hasTag("(Spain")
        || hasTag("(France") || hasTag("(Germany") || hasTag("(Italy") || hasTag("(Netherlands")
        || hasTag("(Sweden") || hasTag("(Australia") || hasTag("(Denmark") || hasTag("(Norway");
    const bool usa = hasTag("[U]") || hasTag("(U)") || hasTag("(USA") || hasTag("(United States");
    const bool japan = hasTag("[J]") || hasTag("(J)") || hasTag("(Japan");
    auto regionInEntry = [](const std::string &name, const char *prefix) {
        return name.find(prefix) != std::string::npos;
    };
    std::vector<std::pair<int, const CatalogEntry *>> scored;
    for (const CatalogEntry &entry : entries) {
        int score = 0;
        if (entry.key == key) score = 1000;
        else if (key.size() >= 7 && entry.key.size() > key.size() &&
                 entry.key.compare(0, key.size(), key) == 0 &&
                 entry.key[key.size()] == ' ') score = 500;
        if (!score) continue;
        if (europe && (regionInEntry(entry.name, "(Europe") || regionInEntry(entry.name, "(Spain")
                       || regionInEntry(entry.name, "(France") || regionInEntry(entry.name, "(Germany")
                       || regionInEntry(entry.name, "(Italy") || regionInEntry(entry.name, "(Netherlands")))
            score += 100;
        if (usa && regionInEntry(entry.name, "(USA")) score += 100;
        if (japan && regionInEntry(entry.name, "(Japan")) score += 100;
        if (entry.name == clean) score += 500;
        if (entry.name.find("Virtual Console") != std::string::npos) score -= 100;
        for (const char *variant : {"(Beta", "(Proto", "(Demo", "(Rev", "(Sample"})
            if (entry.name.find(variant) != std::string::npos &&
                clean.find(variant) == std::string::npos) score -= 150;
        scored.push_back({score, &entry});
    }
    std::stable_sort(scored.begin(), scored.end(),
                     [](const auto &a, const auto &b) { return a.first > b.first; });
    std::vector<const CatalogEntry *> matches;
    for (const auto &candidate : scored) matches.push_back(candidate.second);
    return matches;
}

struct DownloadLimit { FILE *file; size_t maximum, written = 0; };
size_t curlWriteFile(void *ptr, size_t size, size_t nmemb, void *userdata)
{
    auto &limit = *static_cast<DownloadLimit *>(userdata);
    if (size && nmemb > SIZE_MAX / size) return 0;
    const size_t bytes = size * nmemb;
    if (limit.maximum && (limit.written > limit.maximum || bytes > limit.maximum - limit.written)) return 0;
    const size_t written = std::fwrite(ptr, 1, bytes, limit.file);
    limit.written += written; return written;
}

int curlCancelTransfer(void *userdata, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    return static_cast<const std::atomic<bool> *>(userdata)->load() ? 1 : 0;
}

} // namespace

void addMetadataAliases(const std::vector<std::string> &titles,
                        std::map<std::string, std::string> &values)
{
    std::map<std::string, std::string> normalized;
    std::set<std::string> ambiguous;
    for (const auto &entry : values) {
        const std::string key = matchKey(entry.first, true);
        if (key.size() < 4) continue;
        const auto found = normalized.emplace(key, entry.second);
        if (!found.second && found.first->second != entry.second) ambiguous.insert(key);
    }
    for (const auto &title : titles) {
        if (values.count(title)) continue;
        const std::string key = matchKey(title, true);
        const auto found = normalized.find(key);
        if (found != normalized.end() && !ambiguous.count(key)) values.emplace(title, found->second);
    }
}

std::string libretroSystemFolder(const std::string &system)
{
    if (system == "msx") return "Microsoft - MSX";
    if (system == "msx2") return "Microsoft - MSX2";
    if (system == "fb-neogeo") return "SNK - Neo Geo";
    if (system == "fb-neocd") return "SNK - Neo Geo CD";
    if (system == "fb-pocket") return "SNK - Neo Geo Pocket";
    if (system == "fb-pocketcolor") return "SNK - Neo Geo Pocket Color";
    if (system == "fbneo" || system == "fb-arcade" || system == "fb-cps" || system == "fb-cps1" || system == "fb-cps2" || system == "fb-cps3") return "FBNeo - Arcade Games";
    if (system == "atari2600") return "Atari - 2600";
    if (system == "atari5200") return "Atari - 5200";
    if (system == "atari7800") return "Atari - 7800";
    if (system == "nes") return "Nintendo - Nintendo Entertainment System";
    if (system == "snes") return "Nintendo - Super Nintendo Entertainment System";
    if (system == "gba") return "Nintendo - Game Boy Advance";
    if (system == "n64") return "Nintendo - Nintendo 64";
    if (system == "gb") return "Nintendo - Game Boy";
    if (system == "gbc") return "Nintendo - Game Boy Color";
    return "";
}

bool downloadToFile(const std::string &url, const std::string &path,
                    std::string *error, const std::atomic<bool> *cancel, size_t maxBytes)
{
    // Cover downloads and the N64 catalog can use curl concurrently.
    static const struct CurlRuntime {
        CURLcode status = curl_global_init(CURL_GLOBAL_DEFAULT);
        ~CurlRuntime() { if (status == CURLE_OK) curl_global_cleanup(); }
    } runtime;
    if (runtime.status != CURLE_OK) {
        if (error) *error = curl_easy_strerror(runtime.status);
        return false;
    }
    if (cancel && cancel->load()) {
        if (error) *error = "cancelado";
        return false;
    }
    FILE *fp = std::fopen(path.c_str(), "wb");
    if (!fp) {
        if (error) *error = std::strerror(errno);
        return false;
    }
    CURL *curl = curl_easy_init();
    DownloadLimit limit{fp, maxBytes};
    bool ok = false;
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "RetroU/1.0");
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 45L);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteFile);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &limit);
        if (cancel) {
            curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
            curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curlCancelTransfer);
            curl_easy_setopt(curl, CURLOPT_XFERINFODATA, cancel);
        }
        const CURLcode result = curl_easy_perform(curl);
        long http = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http);
        ok = result == CURLE_OK;
        if (!ok && error) {
            *error = std::string(curl_easy_strerror(result)) +
                     " http=" + std::to_string(http);
        }
        curl_easy_cleanup(curl);
    } else if (error) {
        *error = "curl_easy_init";
    }
    if (std::fclose(fp) != 0) { ok = false; if (error) *error = "no se pudo completar el archivo"; }
    if (!ok) {
        std::remove(path.c_str());
    }
    return ok;
}

static bool downloadWithCatalog(const std::string &sdRoot, const std::string &system,
                                const std::string &title, const char *kind, bool force,
                                const std::vector<CatalogEntry> *catalog,
                                const std::atomic<bool> *cancel)
{
    if (cancel && cancel->load()) return false;
    const std::string folder = libretroSystemFolder(system);
    if (folder.empty()) {
        return false;
    }
    const std::string root = sdRoot + "/retrou/" + kind;
    ensureDir(root);
    const std::string dir = root + "/" + system;
    ensureDir(dir);
    const std::string safe = libretroName(title);
    const std::string dst = localAssetPath(sdRoot, system, title, kind);
    if (!force && assetExists(sdRoot, system, title, kind)) {
        return true;
    }
    const std::string temporary = dst + ".tmp";

    const char *type = std::string(kind) == "thumbnails" ? "Named_Boxarts" : "Named_Snaps";
    const std::string base = githubCatalog(system) ?
        "https://raw.githubusercontent.com/libretro-thumbnails/" + thumbnailRepository(system) + "/master/" +
            std::string(type) + "/" :
        "https://thumbnails.libretro.com/" + urlEncode(folder) + "/" + type + "/";
    std::string error;
    if (catalog && !catalog->empty()) {
        const auto matches = findCatalogMatches(*catalog, title);
        if (matches.empty()) {
            assetLog(sdRoot, "sin coincidencia " + std::string(kind) + " " + system +
                             " / " + title);
            return false;
        }
        // GitHub's tree also lists text placeholders with .png names. Try the
        // plain release first, then a small number of matching variants.
        const size_t attempts = std::min(matches.size(), size_t(6));
        for (size_t i = 0; i < attempts; ++i) {
            if (cancel && cancel->load()) return false;
            const CatalogEntry *match = matches[i];
            const bool fetched = downloadToFile(base + match->href, temporary, &error, cancel);
            const bool valid = fetched && validPngFile(temporary);
            if (fetched && !valid) {
                std::remove(temporary.c_str());
                error = "PNG invalido";
            }
            if (valid && replaceDownloadedFile(temporary, dst)) {
                assetLog(sdRoot, "descargado " + std::string(kind) + " " + system +
                                 " / " + title + " => " + match->name);
                return true;
            }
            assetLog(sdRoot, "fallo " + std::string(kind) + " " + system + " / " +
                             title + " => " + match->name + " " + error);
        }
        return false;
    }
    const char *suffixes[] = {"", " (USA)", " (Europe)", " (Japan)", " (World)"};
    for (const char *suffix : suffixes) {
        if (cancel && cancel->load()) return false;
        const std::string url = base + urlEncode(safe + suffix) + ".png";
        if (downloadToFile(url, temporary, &error, cancel)) {
            if (validPngFile(temporary)) {
                if (replaceDownloadedFile(temporary, dst)) return true;
            } else {
                std::remove(temporary.c_str());
                error = "PNG invalido";
            }
        }
    }
    assetLog(sdRoot, "fallo " + std::string(kind) + " " + system + " / " +
                     title + " " + error);
    return false;
}

bool downloadIfMissing(const std::string &sdRoot, const std::string &system,
                       const std::string &title, const char *kind, bool force)
{
    return downloadWithCatalog(sdRoot, system, title, kind, force, nullptr, nullptr);
}

int pendingAssetCount(const std::string &sdRoot, const std::string &system,
                      const std::vector<std::string> &titles, bool covers,
                      bool backdrops, bool force)
{
    if (libretroSystemFolder(system).empty()) return 0;
    int pending = 0;
    for (const std::string &title : titles) {
        const size_t split = title.find('|');
        if ((system == "fbneo" || system == "msx" || system == "atari2600" || system == "gba") && split != std::string::npos) {
            pending += pendingAssetCount(sdRoot, (system == "fbneo" ? "fb-" : "") + title.substr(0, split), {title.substr(split + 1)}, covers, backdrops, force);
            continue;
        }
        if (covers && (force || !assetExists(sdRoot, system, title, "thumbnails")))
            ++pending;
        if (backdrops && (force || !assetExists(sdRoot, system, title, "backdrops")))
            ++pending;
    }
    return pending;
}

static void downloadMetadataCached(const std::string &sdRoot, const std::string &system,
                      std::atomic<int> *progress, const std::atomic<bool> *cancel,
                      std::set<std::string> &requested)
{
    if (cancel && cancel->load()) return;
    const std::string folder = libretroSystemFolder(system);
    if (folder.empty()) {
        return;
    }
    const std::string dir = sdRoot + "/retrou/metadata";
    ensureDir(dir);
    if (system == "fbneo" || system == "fb-arcade" || system == "fb-neogeo" || system.compare(0, 6, "fb-cps") == 0) {
        // The arcade DAT supplies years, but there are no developer/genre DATs
        // for these systems. Do not invent developer data from publisher names.
        if (!requested.insert("fbneo-arcade-metadata").second) return;
        const std::string path = dir + "/fbneo-releaseyear.dat";
        const std::string temporary = path + ".tmp";
        const std::string url = "https://raw.githubusercontent.com/libretro/libretro-database/master/"
            "metadat/fbneo-split/FBNeo%20-%20Arcade%20Games.dat";
        std::string error;
        bool valid = downloadToFile(url, temporary, &error, cancel);
        if (valid) {
            std::ifstream input(temporary, std::ios::binary);
            char prefix[8192]{};
            input.read(prefix, sizeof(prefix));
            const std::string header(prefix, static_cast<size_t>(input.gcount()));
            valid = header.find("clrmamepro (") != std::string::npos &&
                header.find("game (") != std::string::npos && header.find("releaseyear \"") != std::string::npos;
            if (!valid) error = "DAT arcade invalido";
        }
        if (!valid || !replaceDownloadedFile(temporary, path)) {
            std::remove(temporary.c_str());
            assetLog(sdRoot, "fallo metadata arcade / releaseyear " + error);
        }
        assetLog(sdRoot, "metadata arcade: anio en DAT FBNeo; desarrollador/genero no disponibles en el origen");
        if (progress) ++(*progress);
        return;
    }
    if (system == "fb-neocd") {
        assetLog(sdRoot, "metadata fb-neocd no disponible en el origen; portadas/fondos independientes");
        return;
    }
    const char *kinds[] = {"developer", "genre", "releaseyear"};
    for (const char *kind : kinds) {
        if (cancel && cancel->load()) break;
        const std::string path = dir + "/" + system + "-" + kind + ".dat";
        const std::string url =
            "https://raw.githubusercontent.com/libretro/libretro-database/master/metadat/" +
            std::string(kind) + "/" + urlEncode(folder) + ".dat";
        const std::string temporary = path + ".tmp";
        std::string error;
        if (!downloadToFile(url, temporary, &error, cancel) || !replaceDownloadedFile(temporary, path))
            assetLog(sdRoot, "fallo metadata " + system + " / " + kind + " " + error);
        if (progress) ++(*progress);
    }
}

void downloadMetadata(const std::string &sdRoot, const std::string &system,
                      std::atomic<int> *progress, const std::atomic<bool> *cancel)
{
    std::set<std::string> requested;
    downloadMetadataCached(sdRoot, system, progress, cancel, requested);
}

struct DownloadContext {
    std::map<std::string, std::vector<CatalogEntry>> catalogs;
    std::set<std::string> metadata;
};

static int downloadAllCached(const std::string &sdRoot, const std::string &system,
                 const std::vector<std::string> &titles, bool covers, bool backdrops,
                 bool force, std::atomic<int> *progress, std::atomic<int> *failed,
                 const std::atomic<bool> *cancel, DownloadContext &context)
{
    if (system == "fbneo" || ((system == "msx" || system == "atari2600" || system == "gba") && std::any_of(titles.begin(), titles.end(), [](const std::string &s) { return s.find('|') != std::string::npos; }))) {
        std::map<std::string, std::vector<std::string>> grouped;
        for (const auto &title : titles) { const size_t split = title.find('|');
            grouped[split == std::string::npos ? (system == "fbneo" ? "fb-cps" : system) : (system == "fbneo" ? "fb-" : "") + title.substr(0, split)].push_back(split == std::string::npos ? title : title.substr(split + 1)); }
        if (grouped.empty()) for (const char *p : {"fb-neogeo", "fb-neocd", "fb-pocket", "fb-pocketcolor", "fb-cps"}) grouped[p] = {};
        int changed = 0;
        for (const auto &group : grouped) { if (cancel && cancel->load()) break;
            changed += downloadAllCached(sdRoot, group.first, group.second, covers, backdrops, force, progress, failed, cancel, context); }
        return changed;
    }
    assetLog(sdRoot, "inicio " + system + " roms=" + std::to_string(titles.size()) +
                     " portadas=" + std::to_string(covers) +
                     " fondos=" + std::to_string(backdrops) +
                     " forzar=" + std::to_string(force) +
                     " pendientes=" + std::to_string(pendingAssetCount(
                         sdRoot, system, titles, covers, backdrops, force)));
    auto catalog = [&](const char *type, bool refresh) -> const std::vector<CatalogEntry> & {
        const std::string key = libretroSystemFolder(system) + "/" + type;
        auto found = context.catalogs.find(key);
        if (found == context.catalogs.end())
            found = context.catalogs.emplace(key, loadCatalog(sdRoot, system, type, cancel, refresh)).first;
        return found->second;
    };
    const std::vector<CatalogEntry> emptyCatalog;
    const auto &coverCatalog = covers ? catalog("Named_Boxarts", true) : emptyCatalog;
    const auto &backdropCatalog = backdrops ?
        catalog("Named_Snaps", !covers || !githubCatalog(system) || fbneoCatalog(system)) : emptyCatalog;
    int failures = 0, changed = 0;
    if (covers && coverCatalog.empty()) assetLog(sdRoot, "origen de portadas sin catalogo: " + system + "; no se intentara un URL por juego");
    if (backdrops && backdropCatalog.empty()) assetLog(sdRoot, "origen de fondos sin catalogo: " + system + "; no se intentara un URL por juego");
    for (const std::string &title : titles) {
        if (cancel && cancel->load()) break;
        if (covers && (force || !assetExists(sdRoot, system, title, "thumbnails"))) {
            if (coverCatalog.empty() || !downloadWithCatalog(sdRoot, system, title, "thumbnails", force,
                                     &coverCatalog, cancel)) {
                ++failures;
                if (failed) ++(*failed);
            } else ++changed;
            if (progress) ++(*progress);
        }
        if (cancel && cancel->load()) break;
        if (backdrops && (force || !assetExists(sdRoot, system, title, "backdrops"))) {
            if (backdropCatalog.empty() || !downloadWithCatalog(sdRoot, system, title, "backdrops", force,
                                     &backdropCatalog, cancel)) {
                ++failures;
                if (failed) ++(*failed);
            }
            if (progress) ++(*progress);
        }
    }
    if (!cancel || !cancel->load()) downloadMetadataCached(sdRoot, system, nullptr, cancel, context.metadata);
    assetLog(sdRoot, std::string(cancel && cancel->load() ? "cancelado " : "fin ") +
                     system + " fallos=" + std::to_string(failures));
    return changed;
}

int downloadAll(const std::string &sdRoot, const std::string &system,
                 const std::vector<std::string> &titles, bool covers, bool backdrops,
                 bool force, std::atomic<int> *progress, std::atomic<int> *failed,
                 const std::atomic<bool> *cancel)
{
    DownloadContext context;
    return downloadAllCached(sdRoot, system, titles, covers, backdrops, force, progress, failed, cancel, context);
}

bool installDownloadedFile(const std::string &temporary, const std::string &destination)
{
    return replaceDownloadedFile(temporary, destination);
}

} // namespace retrou::assets
