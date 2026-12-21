/*
 * netplay_profile.cpp - Fase 2.5 perfil de configuracion por sala
 */

#include "netplay_profile.hpp"
#include "netplay_identity.hpp"
#include "netplay_persistence.hpp"

#include <sstream>

namespace retrou {
namespace netplay_profile {

namespace {

bool validKey(const std::string &key)
{
    if (key.empty() || key.size() > kMaxKeyLength) {
        return false;
    }
    for (unsigned char c : key) {
        if (c < 0x20 || c == 0x7f || c == '=') {
            return false;
        }
    }
    return true;
}

bool validValue(const std::string &value)
{
    if (value.size() > kMaxValueLength) {
        return false;
    }
    for (unsigned char c : value) {
        if (c == '\n' || c == '\r' || c == 0) {
            return false;
        }
    }
    return true;
}

} /* namespace */

std::string serialize(const std::map<std::string, std::string> &values)
{
    std::string out;
    for (const auto &entry : values) {
        if (!validKey(entry.first) || !validValue(entry.second)) {
            return std::string();
        }
        out += entry.first;
        out += '=';
        out += entry.second;
        out += '\n';
        if (out.size() > kMaxSerializedSize) {
            return std::string();
        }
    }
    return out;
}

bool parse(const uint8_t *data, size_t len,
           std::map<std::string, std::string> &out)
{
    out.clear();
    if (len == 0) {
        return true;
    }
    if (!data || len > kMaxSerializedSize) {
        return false;
    }
    const std::string text(reinterpret_cast<const char *>(data), len);
    size_t start = 0;
    while (start < text.size()) {
        const size_t end = text.find('\n', start);
        const size_t lineLen = end == std::string::npos
                                   ? text.size() - start
                                   : end - start;
        if (lineLen == 0) {
            if (end == std::string::npos) {
                break;
            }
            return false;
        }
        const std::string line = text.substr(start, lineLen);
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            return false;
        }
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        if (!validKey(key) || !validValue(value)) {
            return false;
        }
        out[key] = value;
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return true;
}

std::string hash(const uint8_t *data, size_t len)
{
    static const uint8_t empty = 0;
    if (len > 0 && !data) {
        return std::string();
    }
    return netplay_identity::sha256Bytes(data ? data : &empty, len);
}

std::map<std::string, std::string> mergeLayer(
    const std::map<std::string, std::string> &local,
    const std::map<std::string, std::string> &layer)
{
    std::map<std::string, std::string> result = local;
    for (const auto &entry : layer) {
        result[entry.first] = entry.second;
    }
    return result;
}

bool saveOnline(const std::string &path, const std::string &serialized,
                std::string *error)
{
    if (serialized.size() > kMaxSerializedSize) {
        if (error) {
            *error = "perfil demasiado grande";
        }
        return false;
    }
    return netplay_persistence::writeFileAtomic(
        path, reinterpret_cast<const uint8_t *>(serialized.data()),
        serialized.size(), true, error);
}

bool loadOnline(const std::string &path,
                std::map<std::string, std::string> &out)
{
    out.clear();
    std::string text;
    if (!netplay_persistence::readFile(path, text) ||
        text.size() > kMaxSerializedSize) {
        return false;
    }
    return parse(reinterpret_cast<const uint8_t *>(text.data()), text.size(),
                 out);
}

} /* namespace netplay_profile */
} /* namespace retrou */
