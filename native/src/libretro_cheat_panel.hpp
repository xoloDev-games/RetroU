#pragma once

/*
 * Panel de trucos para las apps Libretro (NES/SNES/GBA/MSX).
 *
 * Reutiliza la logica del panel N64: descarga un .cht de libretro-database
 * (revision fijada), lee la lista, permite seleccionar trucos, activarlos en
 * caliente y recordar la seleccion/activacion automatica por ROM.
 *
 * Los .cht de libretro-database tienen el formato clave=valor de RetroArch:
 *   cheats = N
 *   cheat0_desc = "..."
 *   cheat0_code = "..."
 *   cheat0_enable = false
 * Algunos cores (MSX) usan address/value en lugar de code; se convierten al
 * formato MFC que acepta blueMSX en retro_cheat_set.
 */

#include "libretro_cheat_catalog.hpp"
#include "retrou_assets.hpp"
#include "rom_settings.hpp"
#include "search_fold.hpp"
#include <mbedtls/sha256.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <future>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

struct LibretroCheat {
    std::string name;
    std::string code;
};

inline std::string libretroCheatBaseTitle(const std::string &title)
{
    std::string result = title;
    for (;;) {
        std::string previous = result;
        size_t start = result.find_first_of("([");
        while (start != std::string::npos) {
            const char close = result[start] == '(' ? ')' : ']';
            const size_t end = result.find(close, start + 1);
            if (end == std::string::npos) {
                result.erase(start);
                break;
            }
            result.erase(start, end - start + 1);
            start = result.find_first_of("([");
        }
        if (result == previous) break;
    }
    return result;
}

inline uint32_t libretroCheatHash(const std::string &folded)
{
    uint32_t value = 0x811C9DC5u;
    for (unsigned char c : folded) {
        value ^= c;
        value = value * 0x01000193u;
    }
    return value;
}

inline std::string libretroCheatHtmlDecode(std::string text)
{
    struct Entity { const char *from, *to; };
    static const Entity entities[] = {
        {"&quot;", "\""}, {"&amp;", "&"}, {"&#39;", "'"},
        {"&lt;", "<"}, {"&gt;", ">"}
    };
    for (const auto &entity : entities) {
        size_t pos = 0;
        const size_t len = strlen(entity.from);
        while ((pos = text.find(entity.from, pos)) != std::string::npos) {
            text.replace(pos, len, entity.to);
            pos += strlen(entity.to);
        }
    }
    return text;
}

inline std::string libretroCheatSafeName(const std::string &name)
{
    std::string out;
    out.reserve(name.size());
    for (unsigned char c : name) {
        if (c < 0x20 || c == '<' || c == '>' || c == ':' || c == '"' ||
            c == '/' || c == '\\' || c == '|' || c == '?' || c == '*') {
            out += '_';
        } else if (c < 0x80 || c >= 0xC0) {
            out += static_cast<char>(c);
        } else {
            out += '_';
        }
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    while (!out.empty() && (out.front() == ' ' || out.front() == '.')) out.erase(out.begin());
    if (out.size() > 120) out.resize(120);
    return out;
}

inline std::string libretroCheatDigest(const std::string &path)
{
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() <= 0 || in.tellg() > 1024 * 1024) return {};
    std::string data(static_cast<size_t>(in.tellg()), '\0');
    in.seekg(0);
    if (!in.read(data.data(), data.size())) return {};
    unsigned char digest[32];
    if (mbedtls_sha256_ret(reinterpret_cast<const unsigned char *>(data.data()),
                           data.size(), digest, 0)) return {};
    char hex[65];
    for (size_t i = 0; i < sizeof(digest); ++i)
        std::snprintf(hex + i * 2, 3, "%02x", digest[i]);
    return hex;
}

inline std::string libretroTrim(const std::string &value)
{
    const size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

inline bool libretroParseCheatFile(const std::string &path, bool msx,
                                   std::vector<LibretroCheat> &list)
{
    list.clear();
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() <= 0 || in.tellg() > 1024 * 1024) return false;
    in.seekg(0);
    struct Entry {
        std::string desc, code, address, value;
    };
    std::map<int, Entry> entries;
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (first) {
            first = false;
            if (line.compare(0, 3, "\xef\xbb\xbf") == 0) line.erase(0, 3);
        }
        line = libretroTrim(line);
        if (line.empty() || line[0] == '#' || line.compare(0, 2, "//") == 0) continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = libretroTrim(line.substr(0, eq));
        std::string value = libretroTrim(line.substr(eq + 1));
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
            value = libretroCheatHtmlDecode(value.substr(1, value.size() - 2));
        for (char &c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (key.compare(0, 5, "cheat") != 0 || key.size() < 6 ||
            !std::isdigit(static_cast<unsigned char>(key[5]))) continue;
        size_t pos = 5;
        int index = 0;
        while (pos < key.size() && std::isdigit(static_cast<unsigned char>(key[pos]))) {
            if (index < 100000) index = index * 10 + (key[pos] - '0');
            ++pos;
        }
        if (pos < key.size() && key[pos] == '_') ++pos;
        const std::string field = key.substr(pos);
        Entry &entry = entries[index];
        if (field == "desc") entry.desc = value;
        else if (field == "code") entry.code = value;
        else if (field == "address") entry.address = value;
        else if (field == "value") entry.value = value;
    }
    for (const auto &item : entries) {
        if (list.size() >= 1024) break;
        LibretroCheat cheat;
        cheat.name = item.second.desc.empty()
                         ? ("Truco " + std::to_string(item.first))
                         : item.second.desc;
        cheat.code = item.second.code;
        if (cheat.code.empty() && msx && !item.second.address.empty() &&
            !item.second.value.empty()) {
            char *end = nullptr;
            const long address = std::strtol(item.second.address.c_str(), &end, 10);
            if (!end || *end != '\0' || address < 0 || address > 0xFFFF) continue;
            const long value = std::strtol(item.second.value.c_str(), &end, 10);
            if (!end || *end != '\0' || value < 0) continue;
            char mfc[64];
            std::snprintf(mfc, sizeof(mfc), "0,%ld,%ld", address, value);
            cheat.code = mfc;
        }
        if (cheat.code.empty() || cheat.code.size() > 4096) continue;
        list.push_back(std::move(cheat));
    }
    return !list.empty();
}

class LibretroCheatPanel {
public:
    int cursor = 0;
    std::string notice;
    bool error = false;
    uint32_t noticeAt = 0;

    ~LibretroCheatPanel() { stopDownloads(); }

    static int folderFor(const std::string &system, const std::string &platform)
    {
        if (system == "nes") return 0;
        if (system == "snes") return 1;
        if (system == "gba") {
            if (platform == "gb") return 3;
            if (platform == "gbc") return 4;
            return 2;
        }
        if (system == "msx") return platform == "msx2" ? 6 : 5;
        return -1;
    }

    static std::string unsupportedReason(const std::string &system)
    {
        if (system == "fbneo")
            return "FBNeo no expone retro_cheat_set en su core Libretro";
        if (system == "atari2600" || system == "atari")
            return "Este core Atari no implementa trucos Libretro";
        return "Trucos Libretro no disponibles para este sistema";
    }

    void open(const std::string &root, const std::string &title,
              const std::string &system, const std::string &platform,
              bool playing)
    {
        const std::string nextId = system + "|" + platform + "|" + title;
        if (nextId != id_) notice.clear();
        playing_ = playing;
        if (nextId != id_ || !playing) {
            id_ = nextId;
            root_ = root;
            title_ = title;
            system_ = system;
            platform_ = platform;
            supported_ = folderFor(system, platform) >= 0;
            dir_ = root + "/retrou/config/" + system + "/cheats";
            catalogFound_ = false;
            catalogFolder_ = -1;
            catalogFilename_.clear();
            if (supported_) {
                resolveCatalog();
                const std::string localFileForCatalog =
                    catalogFound_
                        ? dir_ + "/" +
                              libretroCheatSafeName(catalogFilename_.substr(
                                  0, catalogFilename_.size() - 4)) +
                              ".cht"
                        : std::string();
                const std::string manualBase = dir_ + "/" +
                    libretroCheatSafeName(title) + ".cht";
                base_ = !localFileForCatalog.empty() &&
                                fileExists(localFileForCatalog)
                            ? localFileForCatalog.substr(0, localFileForCatalog.size() - 4)
                            : (!localFileForCatalog.empty() && catalogFound_
                                   ? localFileForCatalog.substr(0, localFileForCatalog.size() - 4)
                                   : manualBase.substr(0, manualBase.size() - 4));
                read();
                enabled_ = id_ == queuedId_ ? queuedEnabled_ : automatic_;
            } else {
                list_.clear();
                selected_.clear();
                automatic_ = false;
                enabled_ = false;
                fingerprint_.clear();
                base_.clear();
            }
        }
        cursor = 0;
    }

    void prepareLaunch(const std::string &root, const std::string &title,
                       const std::string &system, const std::string &platform)
    {
        stopDownloads();
        open(root, title, system, platform, false);
        queuedId_.clear();
    }

    void collectEnabled(std::vector<std::string> &codes) const
    {
        codes.clear();
        if (!supported_ || !enabled_) return;
        for (size_t i = 0; i < list_.size(); ++i) {
            if (selected_.count(i) != 0) codes.push_back(list_[i].code);
        }
    }

    bool isPlaying() const { return playing_; }

    int count() const
    {
        if (!supported_) return 1;
        return static_cast<int>(list_.size()) + (playing_ ? 2 : 3);
    }

    int first() const { return std::max(0, cursor - 5); }

    std::string label(int row) const
    {
        if (!supported_) return "Trucos no disponibles";
        const int enableRow = playing_ ? 0 : 1;
        const int cheatOffset = playing_ ? 1 : 2;
        if (!playing_ && row == 0)
            return job_.valid() ? "Descargando trucos..." : "Descargar trucos";
        if (row == enableRow) return checked(enabled_) + "Activar trucos";
        if (row == count() - 1) return checked(automatic_) + "Activar automaticamente";
        const int index = row - cheatOffset;
        if (index < 0 || index >= static_cast<int>(list_.size()))
            return std::string();
        return checked(selected_.count(static_cast<size_t>(index)) != 0) + list_[index].name;
    }

    void move(int step) { cursor = std::clamp(cursor + step, 0, count() - 1); }

    void select(bool playing, uint32_t now)
    {
        (void)playing;
        if (!supported_) {
            toast(unsupportedReason(system_).c_str(), true, now);
            return;
        }
        if (!playing_ && cursor == 0) { download(now); return; }
        if (list_.empty()) { toast("No hay trucos compatibles", true, now); return; }
        const int enableRow = playing_ ? 0 : 1;
        const int cheatOffset = playing_ ? 1 : 2;
        const auto oldSelected = selected_;
        const bool oldEnabled = enabled_, oldAutomatic = automatic_;
        if (cursor == enableRow) {
            enabled_ = !enabled_;
        } else if (cursor == count() - 1) {
            automatic_ = !automatic_;
        } else {
            const int index = cursor - cheatOffset;
            if (index < 0 || index >= static_cast<int>(list_.size())) return;
            const auto idx = static_cast<size_t>(index);
            if (!selected_.erase(idx)) selected_.insert(idx);
        }
        if (!save()) {
            selected_ = oldSelected;
            enabled_ = oldEnabled;
            automatic_ = oldAutomatic;
            toast("No se pudo guardar la seleccion", true, now);
            return;
        }
        if (!playing_ && cursor == enableRow) {
            queuedId_ = id_;
            queuedEnabled_ = enabled_;
        }
    }

    bool poll(uint32_t now)
    {
        if (job_.valid() && job_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            const auto result = job_.get();
            if (jobId_ == id_) {
                if (result == 0) {
                    const bool enabled = enabled_;
                    read();
                    enabled_ = enabled;
                    cursor = std::min(cursor, count() - 1);
                    toast("Trucos descargados", false, now);
                } else {
                    toast(result == 1 ? "No hay trucos compatibles"
                                      : "Error al descargar trucos", true, now);
                }
            }
            return true;
        }
        if (!notice.empty() && now - noticeAt >= 3500) { notice.clear(); return true; }
        return false;
    }

    void stopDownloads()
    {
        cancel_ = true;
        if (job_.valid()) job_.wait();
    }

private:
    static std::string checked(bool value) { return value ? "[X] " : "[ ] "; }
    static bool fileExists(const std::string &path)
    {
        std::ifstream in(path, std::ios::binary);
        return static_cast<bool>(in);
    }

    void toast(const char *message, bool failed, uint32_t now)
    {
        notice = message;
        error = failed;
        noticeAt = now;
    }

    void resolveCatalog()
    {
        const int primary = folderFor(system_, platform_);
        if (primary < 0) return;
        std::vector<int> folders{primary};
        if (system_ == "msx") folders.push_back(primary == 6 ? 5 : 6);
        const uint32_t fullKey = libretroCheatHash(retrou::searchFold(title_));
        const uint32_t baseKey = libretroCheatHash(
            retrou::searchFold(libretroCheatBaseTitle(title_)));
        auto findMatch = [&](uint32_t key, bool useBase) {
            int folder = -1;
            std::string name;
            int matches = 0;
            for (int wantedFolder : folders) {
                int folderMatches = 0;
                std::string folderName;
                for (unsigned i = 0; i < kLibretroCheatCatalogCount; ++i) {
                    const auto &entry = kLibretroCheatCatalog[i];
                    if (entry.folder != wantedFolder) continue;
                    if ((useBase ? entry.baseHash : entry.keyHash) != key) continue;
                    folderMatches++;
                    folderName = entry.filename;
                }
                if (folderMatches == 1) {
                    matches = 1;
                    folder = wantedFolder;
                    name = folderName;
                    break;
                }
                if (folderMatches > 1) matches = folderMatches;
            }
            if (matches == 1 && folder >= 0) {
                catalogFound_ = true;
                catalogFolder_ = folder;
                catalogFilename_ = name;
            }
            return matches;
        };
        if (findMatch(fullKey, false) == 1) return;
        catalogFound_ = false;
        findMatch(baseKey, true);
    }

    void read()
    {
        list_.clear();
        selected_.clear();
        automatic_ = false;
        fingerprint_.clear();
        if (!supported_ || base_.empty()) return;
        const bool msx = system_ == "msx";
        if (!libretroParseCheatFile(base_ + ".cht", msx, list_) || list_.empty()) {
            list_.clear();
            return;
        }
        fingerprint_ = libretroCheatDigest(base_ + ".cht");
        retrou::RomSettings settings;
        if (fingerprint_.empty() || !settings.load(base_ + ".conf") ||
            settings.get("catalog") != fingerprint_) return;
        automatic_ = settings.getInt("automatic", 0, 0, 1) != 0;
        std::istringstream in(settings.get("selection"));
        int index;
        while (in >> index && selected_.size() < list_.size()) {
            if (index >= 0 && index < static_cast<int>(list_.size())) selected_.insert(index);
        }
    }

    bool save() const
    {
        retrou::RomSettings settings;
        settings.set("catalog", fingerprint_);
        settings.set("automatic", automatic_ ? "1" : "0");
        std::ostringstream selection;
        for (auto index : selected_) selection << index << ' ';
        settings.set("selection", selection.str());
        return !fingerprint_.empty() && !base_.empty() &&
               settings.save(base_ + ".conf");
    }

    static std::string urlEncode(const std::string &value)
    {
        std::string out;
        for (unsigned char c : value) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
                out += static_cast<char>(c);
            } else {
                char escaped[4];
                std::snprintf(escaped, sizeof(escaped), "%%%02X", c);
                out += escaped;
            }
        }
        return out;
    }

    void download(uint32_t now)
    {
        if (job_.valid()) return;
        if (!catalogFound_ || catalogFolder_ < 0 || catalogFilename_.empty()) {
            toast("No hay trucos compatibles", true, now);
            return;
        }
        const std::string folder =
            kLibretroCheatFolders[static_cast<size_t>(catalogFolder_)];
        const std::string url =
            std::string("https://raw.githubusercontent.com/libretro/libretro-database/") +
            kLibretroCheatRevision + "/cht/" + urlEncode(folder) + "/" +
            urlEncode(catalogFilename_);
        const bool msx = system_ == "msx";
        jobId_ = id_;
        cancel_ = false;
        const std::string dir = dir_;
        const std::string base = base_;
        try {
            job_ = std::async(std::launch::async,
                [url, dir, base, msx, this] {
                    const auto temporary = base + ".cht.part";
                    if (!retrou::makeDataDirectory(dir) ||
                        !retrou::assets::downloadToFile(url, temporary, nullptr,
                                                        &cancel_, 1024 * 1024))
                        return 2;
                    std::vector<LibretroCheat> parsed;
                    const bool compatible = libretroParseCheatFile(temporary, msx, parsed) &&
                                            !parsed.empty();
                    if (compatible)
                        return retrou::assets::installDownloadedFile(
                                   temporary, base + ".cht") ? 0 : 2;
                    std::remove(temporary.c_str());
                    return 1;
                });
        } catch (const std::system_error &) {
            toast("Error al iniciar la descarga", true, now);
        }
    }

    std::string id_, root_, title_, system_, platform_, dir_, base_;
    std::string jobId_, fingerprint_, queuedId_;
    int catalogFolder_ = -1;
    std::string catalogFilename_;
    bool catalogFound_ = false;
    bool supported_ = false;
    bool playing_ = false;
    std::vector<LibretroCheat> list_;
    std::set<size_t> selected_;
    bool enabled_ = false, automatic_ = false, queuedEnabled_ = false;
    std::atomic<bool> cancel_{false};
    std::future<int> job_;
};
