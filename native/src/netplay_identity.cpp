/*
 * netplay_identity.cpp - Fase 2/2.5 huella de conexion y cache de hashes
 */

#include "netplay_identity.hpp"
#include "netplay_profile.hpp"
#include "rom_settings.hpp"

#include <mbedtls/sha256.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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

bool bytesFromHex(const std::string &value, uint8_t *out, size_t outSize)
{
    if (!out || value.size() < outSize * 2) {
        return false;
    }
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < outSize; ++i) {
        const int hi = nibble(value[i * 2]);
        const int lo = nibble(value[i * 2 + 1]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        out[i] = static_cast<uint8_t>((hi << 4) | lo);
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

std::string sha256Bytes(const void *data, size_t size)
{
    uint8_t digest[32];
    if (!sha256Digest(data, size, digest)) {
        return std::string();
    }
    return toHex(digest, sizeof(digest));
}

bool sha256Digest(const void *data, size_t size, uint8_t out[32])
{
    static const uint8_t empty = 0;
    if (!out || (size > 0 && !data)) {
        return false;
    }
    return mbedtls_sha256_ret(
               reinterpret_cast<const unsigned char *>(data ? data : &empty),
               size, out, 0) == 0;
}

bool hexToBytes(const std::string &hex, uint8_t *out, size_t outSize)
{
    return bytesFromHex(hex, out, outSize);
}

bool hashPrefix16(const void *data, size_t size, uint8_t out[16])
{
    if (!out) {
        return false;
    }
    const std::string full = sha256Bytes(data, size);
    if (!validHex64(full)) {
        return false;
    }
    return bytesFromHex(full, out, 16);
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
    if (!saveCache(cachePath, entries)) {
        /* La cache es una optimizacion; no invalida una ROM ya verificada. */
        error = "no se pudo guardar la cache de hashes";
    }
    return true;
}

std::string profileHash(const std::map<std::string, std::string> &profile)
{
    const std::string serialized = netplay_profile::serialize(profile);
    return netplay_profile::hash(
        reinterpret_cast<const uint8_t *>(serialized.data()),
        serialized.size());
}

bool buildFingerprint(const FingerprintInput &input,
                      netplay_fingerprint *out)
{
    if (!out) {
        return false;
    }
    netplay_fingerprint_reset(out);
    out->protocol = static_cast<uint16_t>(std::strtoul(
        input.protocolVersion.c_str(), nullptr, 10));
    const size_t appLen = std::min(input.appVersion.size(),
                                   static_cast<size_t>(NETPLAY_APP_VERSION_MAX - 1));
    memcpy(out->app, input.appVersion.data(), appLen);
    out->app[appLen] = '\0';

    const std::string coreText = input.coreName + "@" + input.coreVersion;
    if (!hashPrefix16(coreText.data(), coreText.size(), out->core)) {
        return false;
    }
    if (!bytesFromHex(input.contentHash, out->content,
                      NETPLAY_FINGERPRINT_HASH_SIZE)) {
        return false;
    }
    const std::string biosText = input.biosId.empty() ? "none" : input.biosId;
    if (!hashPrefix16(biosText.data(), biosText.size(), out->bios)) {
        return false;
    }
    const std::string serialized = netplay_profile::serialize(input.profile);
    if (!hashPrefix16(serialized.data(), serialized.size(), out->profile)) {
        return false;
    }
    return true;
}

} /* namespace netplay_identity */
} /* namespace retrou */
