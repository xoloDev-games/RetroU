#pragma once

#include "cheat_catalog.hpp"
#include "n64_engine.h"
#include "../retrou_assets.hpp"
#include "../rom_settings.hpp"
#include <mbedtls/sha256.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <future>
#include <set>
#include <sstream>
#include <string>
#include <vector>

struct N64Cheat {
    std::string name;
    std::vector<N64CheatCode> codes;
};

inline std::string n64CheatId(const std::string &path) {
    std::array<unsigned char, 64> header{};
    std::ifstream in(path, std::ios::binary);
    if (!in.read(reinterpret_cast<char *>(header.data()), header.size())) return {};
    if (header[0] == 0x37 && header[1] == 0x80) {
        for (size_t i = 0; i < header.size(); i += 2) std::swap(header[i], header[i + 1]);
    } else if (header[0] == 0x40 && header[1] == 0x12) {
        for (size_t i = 0; i < header.size(); i += 4) std::reverse(header.begin() + i, header.begin() + i + 4);
    }
    if (header[0] != 0x80 || header[1] != 0x37 || header[2] != 0x12 || header[3] != 0x40) return {};
    char id[32];
    std::snprintf(id, sizeof(id), "%02X%02X%02X%02X-%02X%02X%02X%02X-C:%02X",
                  header[16], header[17], header[18], header[19], header[20], header[21],
                  header[22], header[23], header[62]);
    return id;
}

inline bool n64ParseCheatCode(const std::string &line, N64CheatCode &code) {
    if (line.size() != 13 || line[8] != ' ' ||
        line.find_first_not_of("0123456789abcdefABCDEF", 9) != std::string::npos ||
        line.substr(0, 8).find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return false;
    const auto address = static_cast<uint32_t>(std::stoul(line.substr(0, 8), nullptr, 16));
    const auto type = address >> 24;
    if (type != 0x80 && type != 0x81 && type != 0xa0 && type != 0xa1 &&
        !(type >= 0xd0 && type <= 0xd3)) return false;
    const bool wide = type == 0x81 || type == 0xa1 || type == 0xd2 || type == 0xd3;
    if ((address & 0xffffff) >= 0x800000 || (wide && (address & 1))) return false;
    code = {address, static_cast<uint16_t>(std::stoul(line.substr(9), nullptr, 16))};
    return true;
}

inline std::vector<N64Cheat> n64ReadCheats(const std::string &path, const std::string &id) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() > 512 * 1024) return {};
    in.seekg(0);
    std::vector<N64Cheat> result;
    N64Cheat item;
    bool section = false, valid = false;
    auto finish = [&] {
        if (valid && !item.codes.empty() && item.codes.back().address >> 24 < 0xd0 && result.size() < 512)
            result.push_back(std::move(item));
        item = {};
        valid = false;
    };
    std::string line;
    while (std::getline(in, line)) {
        if (line.compare(0, 3, "\xef\xbb\xbf") == 0) line.erase(0, 3);
        const auto last = line.find_last_not_of(" \t\r");
        if (last == std::string::npos) continue;
        line.resize(last + 1);
        if (line[0] == '[') {
            finish();
            std::transform(line.begin(), line.end(), line.begin(), [](unsigned char c) { return std::toupper(c); });
            section = line == "[" + id + "]";
        } else if (section && line[0] == '$') {
            finish();
            item.name = line.substr(1, 160);
            valid = !item.name.empty();
        } else if (section && valid && line[0] != '#' && line[0] != ';' &&
                   line.compare(0, 5, "Note=") != 0 && line.compare(0, 7, "Author=") != 0) {
            N64CheatCode code{};
            if (item.codes.size() >= 128 || !n64ParseCheatCode(line, code)) valid = false;
            else item.codes.push_back(code);
        }
    }
    finish();
    return result;
}

inline std::string n64CheatDigest(const std::string &path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() <= 0 || in.tellg() > 512 * 1024) return {};
    std::string data(static_cast<size_t>(in.tellg()), '\0');
    in.seekg(0);
    if (!in.read(data.data(), data.size())) return {};
    unsigned char digest[32];
    if (mbedtls_sha256_ret(reinterpret_cast<const unsigned char *>(data.data()), data.size(), digest, 0))
        return {};
    char hex[65];
    for (size_t i = 0; i < sizeof(digest); ++i) std::snprintf(hex + i * 2, 3, "%02x", digest[i]);
    return hex;
}

class N64CheatPanel {
public:
    int cursor = 0;
    std::string notice;
    ~N64CheatPanel() { stopDownloads(); }
    bool error = false;
    uint32_t noticeAt = 0;

    void open(const std::string &root, const std::string &rom, bool playing) {
        const auto nextId = n64CheatId(rom);
        if (nextId != id_) notice.clear();
        playing_ = playing;
        if (nextId != id_ || !playing) {
            id_ = nextId;
            dir_ = root + "/retrou/config/n64/cheats";
            read();
            enabled_ = id_ == queuedId_ ? queuedEnabled_ : automatic_;
        }
        cursor = 0;
    }

    void prepareLaunch(const std::string &root, const std::string &rom) {
        stopDownloads();
        open(root, rom, false);
        queuedId_.clear();
        apply();
    }

    void apply() const {
        std::vector<N64CheatCode> codes;
        if (enabled_) {
            for (size_t i = 0; i < list_.size(); ++i) {
                if (selected_.count(i)) codes.insert(codes.end(), list_[i].codes.begin(), list_[i].codes.end());
            }
        }
        n64_engine_set_cheats(codes.data(), static_cast<unsigned>(codes.size()));
    }

    bool isPlaying() const { return playing_; }

    int count() const { return static_cast<int>(list_.size()) + (playing_ ? 2 : 3); }
    int first() const { return std::max(0, cursor - 5); }

    std::string label(int row) const {
        const int enableRow = playing_ ? 0 : 1;
        const int cheatOffset = playing_ ? 1 : 2;
        if (!playing_ && row == 0) return job_.valid() ? "Descargando trucos..." : "Descargar trucos";
        if (row == enableRow) return checked(enabled_) + "Activar trucos";
        if (row == count() - 1) return checked(automatic_) + "Activar automáticamente";
        const int index = row - cheatOffset;
        if (index < 0 || index >= static_cast<int>(list_.size())) return std::string();
        return checked(selected_.count(static_cast<size_t>(index)) != 0) + list_[index].name;
    }

    void move(int step) { cursor = std::clamp(cursor + step, 0, count() - 1); }

    void select(bool playing, uint32_t now) {
        (void)playing;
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
        size_t codes = 0;
        for (auto index : selected_) codes += list_[index].codes.size();
        if (codes > 1024 || !save()) {
            selected_ = oldSelected;
            enabled_ = oldEnabled;
            automatic_ = oldAutomatic;
            toast(codes > 1024 ? "Demasiados códigos seleccionados" : "No se pudo guardar la selección", true, now);
            return;
        }
        if (playing_) apply();
        else if (cursor == enableRow) {
            queuedId_ = id_;
            queuedEnabled_ = enabled_;
        }
    }

    bool poll(uint32_t now) {
        if (job_.valid() && job_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            const auto result = job_.get();
            if (jobId_ == id_) {
                if (result == 0) {
                    const bool enabled = enabled_;
                    read();
                    enabled_ = enabled;
                    cursor = std::min(cursor, count() - 1);
                    toast("Trucos descargados", false, now);
                } else toast(result == 1 ? "No hay trucos compatibles" : "Error al descargar trucos", true, now);
            }
            return true;
        }
        if (!notice.empty() && now - noticeAt >= 3500) { notice.clear(); return true; }
        return false;
    }

    void stopDownloads() {
        cancel_ = true;
        if (job_.valid()) job_.wait();
    }

private:
    static std::string checked(bool value) { return value ? "[X] " : "[ ] "; }
    std::string base() const {
        std::string filename = id_;
        std::replace(filename.begin(), filename.end(), ':', '-');
        return dir_ + "/" + filename;
    }

    void toast(const char *message, bool failed, uint32_t now) {
        notice = message;
        error = failed;
        noticeAt = now;
    }

    void read() {
        list_ = id_.empty() ? std::vector<N64Cheat>{} : n64ReadCheats(base() + ".cht", id_);
        selected_.clear();
        automatic_ = false;
        if (list_.empty()) return;
        fingerprint_ = n64CheatDigest(base() + ".cht");
        retrou::RomSettings settings;
        if (fingerprint_.empty() || !settings.load(base() + ".conf") ||
            settings.get("catalog") != fingerprint_) return;
        automatic_ = settings.getInt("automatic", 0, 0, 1) != 0;
        std::istringstream in(settings.get("selection"));
        int index;
        while (in >> index && selected_.size() < list_.size()) {
            if (index >= 0 && index < static_cast<int>(list_.size())) selected_.insert(index);
        }
    }

    bool save() const {
        retrou::RomSettings settings;
        settings.set("catalog", fingerprint_);
        settings.set("automatic", automatic_ ? "1" : "0");
        std::ostringstream selection;
        for (auto index : selected_) selection << index << ' ';
        settings.set("selection", selection.str());
        return !fingerprint_.empty() && settings.save(base() + ".conf");
    }

    void download(uint32_t now) {
        if (job_.valid()) return;
        const auto *end = std::end(kN64CheatSources);
        const auto *it = std::lower_bound(std::begin(kN64CheatSources), end, id_,
            [](const auto &entry, const std::string &id) { return entry.id < id; });
        if (it == end || id_ != it->id) { toast("No hay trucos compatibles", true, now); return; }
        std::string url = std::string("https://raw.githubusercontent.com/project64/project64/") +
                          kN64CheatRevision + "/Config/Cheats/";
        for (unsigned char c : std::string(it->file)) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') url += static_cast<char>(c);
            else {
                char escaped[4];
                std::snprintf(escaped, sizeof(escaped), "%%%02X", c);
                url += escaped;
            }
        }
        jobId_ = id_;
        cancel_ = false;
        try {
            job_ = std::async(std::launch::async, [url, dir = dir_, target = base() + ".cht", id = id_,
                                                   hash = std::string(it->sha256), this] {
                const auto temporary = target + ".part";
                if (!retrou::makeDataDirectory(dir) ||
                    !retrou::assets::downloadToFile(url, temporary, nullptr, &cancel_, 512 * 1024)) return 2;
                const bool verified = n64CheatDigest(temporary) == hash;
                const bool compatible = verified && !n64ReadCheats(temporary, id).empty();
                if (compatible) return retrou::assets::installDownloadedFile(temporary, target) ? 0 : 2;
                std::remove(temporary.c_str());
                return verified ? 1 : 2;
            });
        } catch (const std::system_error &) { toast("Error al iniciar la descarga", true, now); }
    }

    std::string id_, dir_, jobId_, fingerprint_, queuedId_;
    bool playing_ = false;
    std::vector<N64Cheat> list_;
    std::set<size_t> selected_;
    bool enabled_ = false, automatic_ = false, queuedEnabled_ = false;
    std::atomic<bool> cancel_{false};
    std::future<int> job_;
};
