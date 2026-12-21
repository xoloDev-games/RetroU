/*
 * netplay_identity.cpp - Fase 2 huella de conexion y cache de hashes
 */

#include "netplay_identity.hpp"
#include "rom_settings.hpp"

#include <mbedtls/sha256.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <sys/stat.h>

namespace retrou {
namespace netplay_identity {

namespace {

std::string toHex(const uint8_t *data, size_t size)
{
    static const char digits[] = "0123456789abcdef";
    std::string result;
    result.resize(size * 2);
    for (size_t i = 0; i < size; ++i) {
        result[i * 2] = digits[(data[i] >> 4) & 0x0F];
        result[i * 2 + 1] = digits[data[i] & 0x0F];
    }
    return result;
}

std::string sha256String(const std::string &data)
{
    uint8_t digest[32];
    if (mbedtls_sha256_ret(reinterpret_cast<const unsigned char *>(data.data()),
                           data.size(), digest, 0) != 0) {
        return std::string();
    }
    return toHex(digest, sizeof(digest));
}

uint64_t pathKey(const std::string &path)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    for (unsigned char c : path) {
        if (c == '\\') {
            c = '/';
        }
        hash ^= c;
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

std::string pathKeyText(const std::string &path)
{
    std::ostringstream out;
    out << std::hex << std::setw(16) << std::setfill('0') << pathKey(path);
    return out.str();
}

bool validHex64(const std::string &value)
{
    if (value.size() != 64) {
        return false;
    }
    for (char c : value) {
        const bool digit = c >= '0' && c <= '9';
        const bool lower = c >= 'a' && c <= 'f';
        if (!digit && !lower) {
            return false;
        }
    }
    return true;
}

struct CacheEntry {
    std::string key;
    long long size = 0;
    long long mtime = 0;
    std::string sha256;
};

std::map<std::string, CacheEntry> loadCache(const std::string &path)
{
    std::map<std::string, CacheEntry> entries;
    std::ifstream input(path);
    std::string version;
    if (!(input >> version) || version != "v1") {
        return entries;
    }
    std::string line;
    std::getline(input, line);
    while (std::getline(input, line)) {
        std::istringstream row(line);
        CacheEntry entry;
        if (!(row >> entry.key >> entry.size >> entry.mtime >> entry.sha256)) {
            continue;
        }
        if (entry.key.size() != 16 || !validHex64(entry.sha256)) {
            continue;
        }
        entries[entry.key] = entry;
    }
    return entries;
}

bool saveCache(const std::string &path,
               const std::map<std::string, CacheEntry> &entries)
{
    const size_t slash = path.find_last_of('/');
    if (slash != std::string::npos &&
        !makeDataDirectory(path.substr(0, slash))) {
        return false;
    }
    const std::string temp = path + ".tmp";
    {
        std::ofstream output(temp, std::ios::trunc);
        if (!output) {
            return false;
        }
        output << "v1\n";
        for (const auto &pair : entries) {
            const CacheEntry &entry = pair.second;
            output << entry.key << ' ' << entry.size << ' ' << entry.mtime << ' '
                   << entry.sha256 << '\n';
        }
        output.flush();
        if (!output) {
            std::remove(temp.c_str());
            return false;
        }
        output.close();
        if (!output) {
            std::remove(temp.c_str());
            return false;
        }
    }
    if (std::rename(temp.c_str(), path.c_str()) != 0) {
        const std::string backup = path + ".bak";
        std::remove(backup.c_str());
        if (std::rename(path.c_str(), backup.c_str()) == 0) {
            if (std::rename(temp.c_str(), path.c_str()) != 0) {
                std::rename(backup.c_str(), path.c_str());
                std::remove(temp.c_str());
                return false;
            }
            std::remove(backup.c_str());
        } else if (std::rename(temp.c_str(), path.c_str()) != 0) {
            std::remove(temp.c_str());
            return false;
        }
    }
    return true;
}

} /* namespace */

std::string hex(const uint8_t *data, size_t size)
{
    if (!data) {
        return std::string();
    }
    return toHex(data, size);
}

bool sha256File(const std::string &path, std::string &hash, std::string &error)
{
    hash.clear();
    error.clear();
    FILE *file = std::fopen(path.c_str(), "rb");
    if (!file) {
        error = "no se pudo abrir la ROM";
        return false;
    }
    mbedtls_sha256_context context;
    mbedtls_sha256_init(&context);
    bool ok = mbedtls_sha256_starts_ret(&context, 0) == 0;
    uint8_t buffer[8192];
    while (ok) {
        const size_t read = std::fread(buffer, 1, sizeof(buffer), file);
        if (read > 0 &&
            mbedtls_sha256_update_ret(&context, buffer, read) != 0) {
            ok = false;
            break;
        }
        if (read < sizeof(buffer)) {
            if (std::ferror(file)) {
                ok = false;
            }
            break;
        }
    }
    uint8_t digest[32];
    if (ok && mbedtls_sha256_finish_ret(&context, digest) != 0) {
        ok = false;
    }
    mbedtls_sha256_free(&context);
    std::fclose(file);
    if (!ok) {
        error = "no se pudo leer la ROM para calcular SHA-256";
        return false;
    }
    hash = toHex(digest, sizeof(digest));
    return true;
}

bool cachedContentHash(const std::string &cachePath, const std::string &romPath,
                       std::string &hash, std::string &error)
{
    hash.clear();
    error.clear();
    struct stat info{};
    if (stat(romPath.c_str(), &info) != 0) {
        error = "no se encontro la ROM";
        return false;
    }
    const std::string key = pathKeyText(romPath);
    std::map<std::string, CacheEntry> entries = loadCache(cachePath);
    const auto found = entries.find(key);
    if (found != entries.end() &&
        found->second.size == static_cast<long long>(info.st_size) &&
        found->second.mtime == static_cast<long long>(info.st_mtime) &&
        validHex64(found->second.sha256)) {
        hash = found->second.sha256;
        return true;
    }
    if (!sha256File(romPath, hash, error)) {
        return false;
    }
    CacheEntry entry;
    entry.key = key;
    entry.size = static_cast<long long>(info.st_size);
    entry.mtime = static_cast<long long>(info.st_mtime);
    entry.sha256 = hash;
    entries[key] = entry;
    std::string saveError;
    if (!saveCache(cachePath, entries)) {
        /* La cache es una optimizacion; no invalida una ROM ya verificada. */
        error = "no se pudo guardar la cache de hashes";
    }
    return true;
}

std::string profileHash(const std::map<std::string, std::string> &profile)
{
    std::string canonical = "retrou-netplay-profile-v1\n";
    for (const auto &entry : profile) {
        canonical += std::to_string(entry.first.size());
        canonical += ':';
        canonical += entry.first;
        canonical += '=';
        canonical += std::to_string(entry.second.size());
        canonical += ':';
        canonical += entry.second;
        canonical += '\n';
    }
    return sha256String(canonical);
}

bool buildFingerprint(const FingerprintInput &input, uint8_t out[32])
{
    if (!out || input.contentHash.empty()) {
        return false;
    }
    std::string canonical = "retrou-netplay-fingerprint-v1\n";
    auto append = [&](const char *name, const std::string &value) {
        canonical += name;
        canonical += '=';
        canonical += std::to_string(value.size());
        canonical += ':';
        canonical += value;
        canonical += '\n';
    };
    append("app", input.appVersion);
    append("protocol", input.protocolVersion);
    append("system", input.system);
    append("core", input.coreName + "@" + input.coreVersion);
    append("content", input.contentHash);
    append("bios", input.biosId);
    append("profile", profileHash(input.profile));
    if (mbedtls_sha256_ret(
            reinterpret_cast<const unsigned char *>(canonical.data()),
            canonical.size(), out, 0) != 0) {
        return false;
    }
    return true;
}

} /* namespace netplay_identity */
} /* namespace retrou */
