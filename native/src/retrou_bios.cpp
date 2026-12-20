#include "retrou_bios.hpp"
#include "rom_settings.hpp"
#include "msx_machine.hpp"
#include "retrou_paths.hpp"
#include <mbedtls/sha256.h>
#include <zlib.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <set>
#include <sys/stat.h>

namespace retrou::bios {
namespace {
constexpr const char *revision = "f51802ab31570675f8a5fd1d846b79d869538075";
std::string source(const char *path) {
    return std::string("https://raw.githubusercontent.com/Abdess/retrobios/") + revision + "/bios/" + path;
}
uint32_t le16(const unsigned char *p) { return p[0] | (uint32_t(p[1]) << 8); }
uint32_t le32(const unsigned char *p) { return le16(p) | (le16(p + 2) << 16); }
bool readBounded(const std::string &path, size_t maximum, std::vector<unsigned char> &data) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() <= 0 || static_cast<uint64_t>(in.tellg()) > maximum) return false;
    data.resize(static_cast<size_t>(in.tellg())); in.seekg(0);
    return bool(in.read(reinterpret_cast<char *>(data.data()), data.size()));
}
void log(const std::string &root, const std::string &message, bool msx = false) {
    std::ofstream out(logDirectory(root, msx ? "msx" : "fbneo") + "/retrou_scan.log", std::ios::app);
    if (out) out << "BIOS: " << message << "\n";
}
bool exists(const std::string &path) { struct stat s{}; return stat(path.c_str(), &s) == 0; }
std::string directory(const std::string &path) {
    const auto slash = path.find_last_of("/\\");
    return slash == std::string::npos ? "" : path.substr(0, slash);
}
std::string idFor(const std::string &platform) {
    if (platform == "pocket" || platform == "pocketcolor") return "ngp";
    if (platform == "neocd") return "neocdz";
    if (platform == "neogeo") return "neogeo";
    return "";
}
} // namespace

const std::vector<Definition> &fbneoCatalog() {
    static const std::vector<Definition> catalog = {
        {"ngp", "Pocket / Color", "ngp.zip", source("SNK/Neo%20Geo%20Pocket/ngp.zip"),
         "60c728ba3d2d846823e8c7aff9f34c46d6af1a947415f4eee81c54050fc9622b", 2*1024*1024,
         {{65536, 0x6232df8d}, {65536, 0x6eeb6f40}}},
        {"neogeo", "Neo Geo AES/MVS", "neogeo.zip", source("Arcade/Arcade/neogeo.zip"),
         "bf05cc848e403f8ae457bfe26faa8135cf4725cfff956fa030f5c0a00a26adcc", 4*1024*1024,
         {{131072, 0x91b64be3}, {131072, 0x94416d67}, {131072, 0xc2ea0cfd}, {131072, 0x5a86cff2}}},
        {"neocdz", "Neo Geo CD", "neocdz.zip", source("SNK/Neo%20Geo%20CD/neocdz.zip"),
         "ce9df4f0e7706c485713a143802ddcc43e13c533944ef29054bfe1cbab5f0c5b", 2*1024*1024,
         {{524288, 0xdf9de490}, {131072, 0x5a86cff2}}}
    };
    return catalog;
}

#include "msx_bios_catalog.inc"

std::string sha256File(const std::string &path, size_t maximum) {
    std::vector<unsigned char> data; if (!readBounded(path, maximum, data)) return "";
    unsigned char digest[32];
    if (mbedtls_sha256_ret(data.data(), data.size(), digest, 0)) return "";
    std::string result; const char *hex = "0123456789abcdef";
    for (auto byte : digest) { result += hex[byte >> 4]; result += hex[byte & 15]; }
    return result;
}

bool validArchive(const std::string &path, const Definition &def, std::string &error) {
    error.clear();
    if (def.raw) {
        // Preserve custom machine configs; only generated defaults are installed.
        if (!def.embedded.empty()) { std::ifstream in(path, std::ios::binary | std::ios::ate); return in && in.tellg() > 0; }
        const bool valid = sha256File(path, def.maxBytes) == def.sha256;
        if (!valid) error = "ausente o SHA-256 distinto";
        return valid;
    }
    const auto fail = [&](const char *why) { error = why; return false; };
    std::vector<unsigned char> data;
    if (!readBounded(path, def.maxBytes, data) || data.size() < 22) return fail("ausente o tamano invalido");
    size_t end = data.size();
    const size_t first = data.size() > 65557 ? data.size() - 65557 : 0;
    for (size_t at = data.size() - 22;; --at) {
        if (le32(data.data() + at) == 0x06054b50 && at + 22 + le16(data.data() + at + 20) == data.size()) { end = at; break; }
        if (at == first) break;
    }
    if (end == data.size()) return fail("ZIP truncado");
    const auto *e = data.data() + end;
    const uint32_t count = le16(e + 10), bytes = le32(e + 12), offset = le32(e + 16);
    if (le16(e + 4) || le16(e + 6) || le16(e + 8) != count || count > 256 || uint64_t(offset) + bytes != end)
        return fail("ZIP no compatible");
    size_t at = offset, expanded = 0;
    std::vector<Member> actual;
    for (unsigned i = 0; i < count; ++i) {
        if (at + 46 > end) return fail("directorio ZIP truncado");
        const auto *h = data.data() + at;
        if (le32(h) != 0x02014b50 || (le16(h + 8) & 1) || le16(h + 34)) return fail("ZIP cifrado o invalido");
        const uint32_t compressed = le32(h + 20), size = le32(h + 24), local = le32(h + 42);
        const unsigned method = le16(h + 10);
        const uint64_t next = uint64_t(at) + 46 + le16(h + 28) + le16(h + 30) + le16(h + 32);
        if (next > end || size > 2*1024*1024 || (expanded += size) > 16*1024*1024 ||
            uint64_t(local) + 30 > offset || (method != 0 && method != 8)) return fail("limites ZIP invalidos");
        const auto *l = data.data() + local;
        const uint64_t payload = uint64_t(local) + 30 + le16(l + 26) + le16(l + 28);
        if (le32(l) != 0x04034b50 || le16(l + 8) != method || (le16(l + 6) & 1) || payload + compressed > offset)
            return fail("entrada ZIP invalida");
        std::vector<unsigned char> plain(std::max<uint32_t>(size, 1));
        if (method == 0) {
            if (compressed != size) return fail("tamano ZIP incorrecto");
            std::copy_n(data.data() + payload, size, plain.data());
        } else {
            z_stream stream{}; stream.next_in = const_cast<Bytef *>(data.data() + payload); stream.avail_in = compressed;
            stream.next_out = plain.data(); stream.avail_out = static_cast<uInt>(plain.size());
            if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) return fail("no se pudo leer ZIP");
            const int code = inflate(&stream, Z_FINISH);
            const bool ok = code == Z_STREAM_END && stream.total_out == size && stream.total_in == compressed;
            inflateEnd(&stream); if (!ok) return fail("contenido ZIP corrupto");
        }
        const uint32_t crc = static_cast<uint32_t>(crc32(0, plain.data(), size));
        if (crc != le32(h + 16)) return fail("CRC de entrada incorrecto");
        actual.push_back({size, crc}); at = static_cast<size_t>(next);
    }
    if (at != end) return fail("directorio ZIP inconsistente");
    for (const auto &wanted : def.required) {
        if (std::none_of(actual.begin(), actual.end(), [&](const Member &m) { return m.size == wanted.size && m.crc == wanted.crc; }))
            return fail("BIOS incompleta o version incompatible");
    }
    return true;
}

Result ensure(const std::string &root, const std::vector<Content> &contents, const Fetch &fetch,
              const Status &status, std::atomic<int> &progress, std::atomic<int> &total,
              std::atomic<int> &failures, const std::atomic<bool> &cancel,
              const std::vector<Definition> &catalog, bool msx) {
    Result result; progress = 0; total = 0; failures = 0;
    const std::string system = root + (msx ? "/retrou/config/msx/system" : "/retrou/config/fbneo/system");
    std::vector<const Definition *> needed;
    for (const auto &def : catalog) {
        std::set<std::string> candidates;
        if (msx) candidates.insert(system + "/" + def.file);
        for (const auto &rom : contents) if (idFor(rom.platform) == def.id) {
            candidates.insert(directory(rom.path) + "/" + def.file);
            candidates.insert(system + "/fbneo/" + def.file); candidates.insert(system + "/" + def.file);
        }
        if (candidates.empty()) continue;
        ++result.checked; std::string error; bool valid = false;
        for (const auto &path : candidates) {
            if (cancel) break;
            if (validArchive(path, def, error)) { valid = true; log(root, def.id + " valid " + path, msx); break; }
        }
        if (!valid) needed.push_back(&def);
    }
    total = static_cast<int>(needed.size());
    for (const auto *definition : needed) {
        const auto &def = *definition;
        if (cancel) { result.cancelled = true; break; }
        status("Descargando BIOS: " + def.label);
        const std::string destination = system + (msx ? "/" : "/fbneo/") + def.file;
        const std::string temporary = destination + ".download";
        std::string error;
        bool dependenciesReady = true;
        if (msx && !def.embedded.empty()) {
            size_t at = 0;
            while ((at = def.embedded.find("\"Machines/", at)) != std::string::npos) {
                const auto end = def.embedded.find('"', ++at);
                if (end == std::string::npos) { dependenciesReady = false; break; }
                std::ifstream rom(system + "/" + def.embedded.substr(at, end - at), std::ios::binary | std::ios::ate);
                if (!rom || rom.tellg() <= 0) dependenciesReady = false;
                at = end + 1;
            }
        }
        bool ok = dependenciesReady && makeDataDirectory(directory(destination));
        if (!ok) error = dependenciesReady ? "no se pudo crear directorio" : "faltan ROMs del perfil; reintenta BIOS";
        if (ok && !def.embedded.empty()) {
            std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
            out.write(def.embedded.data(), def.embedded.size()); out.flush(); ok = bool(out);
            if (!ok) error = "no se pudo escribir perfil";
        } else if (ok) ok = fetch(def, temporary, error, &cancel);
        if (ok && !cancel && sha256File(temporary, def.maxBytes) != def.sha256) { error = "SHA-256 no coincide"; ok = false; }
        if (ok && !cancel) ok = validArchive(temporary, def, error);
        if (cancel) { std::remove(temporary.c_str()); result.cancelled = true; break; }
        if (ok) {
            // Recheck in case the user installed a valid file during the request.
            if (validArchive(destination, def, error)) std::remove(temporary.c_str());
            else {
                bool backed = false; std::string backup;
                if (exists(destination)) {
                    struct stat info{};
                    if (stat(destination.c_str(), &info) || (info.st_mode & S_IFMT) != S_IFREG) {
                        ok = false; error = "el destino no es un archivo";
                    }
                    for (unsigned n = 1; n <= 1000; ++n) {
                        backup = destination + ".bak." + std::to_string(n);
                        if (!exists(backup)) break;
                        backup.clear();
                    }
                    ok = ok && !backup.empty() && std::rename(destination.c_str(), backup.c_str()) == 0;
                    if (!ok && error.empty()) error = "no se pudo respaldar BIOS anterior";
                    backed = ok;
                }
                if (ok && std::rename(temporary.c_str(), destination.c_str())) {
                    ok = false; error = "no se pudo instalar BIOS";
                    if (backed && std::rename(backup.c_str(), destination.c_str())) error += "; original en " + backup;
                }
                if (ok) ++result.installed;
            }
        }
        if (!ok) { std::remove(temporary.c_str()); ++result.failed; failures = static_cast<int>(result.failed); }
        log(root, def.file + (ok ? " ready" : " failed " + error), msx); ++progress;
    }
    result.cancelled = result.cancelled || cancel;
    const std::string message = result.cancelled ? "Descarga BIOS cancelada" : result.failed ?
        "BIOS: " + std::to_string(result.failed) + " fallo(s). Reintenta desde Assets" :
        result.checked ? "BIOS verificadas: " + std::to_string(result.checked) + "; instaladas: " + std::to_string(result.installed) :
        "No hay juegos que requieran BIOS";
    status(message); log(root, message, msx); return result;
}
} // namespace retrou::bios
