#include "rom_settings.hpp"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

namespace retrou {
bool makeDataDirectory(const std::string &path)
{
    if (path.empty()) { errno = EINVAL; return false; }
    std::string directory = path;
    while (directory.size() > 1 && directory.back() == '/') directory.pop_back();
    struct stat status{};
    // Start at the nearest existing ancestor. Wii U mount parents such as
    // /vol are virtual and must not be passed to mkdir as if they were SD dirs.
    if (stat(directory.c_str(), &status) == 0) {
        if ((status.st_mode & S_IFMT) == S_IFDIR) return true;
        errno = ENOTDIR; return false;
    }
    if (errno != ENOENT) return false;
    const size_t slash = directory.find_last_of('/');
    if (slash != std::string::npos) {
        const std::string parent = slash == 0 ? "/" : directory.substr(0, slash);
        if (!makeDataDirectory(parent)) return false;
    }
#ifdef _WIN32
    const int result = _mkdir(directory.c_str());
#else
    const int result = mkdir(directory.c_str(), 0777);
#endif
    if (result == 0) return true;
    if (errno != EEXIST) return false;
    if (stat(directory.c_str(), &status) == 0 && (status.st_mode & S_IFMT) == S_IFDIR) return true;
    errno = ENOTDIR; return false;
}
bool RomSettings::load(const std::string &path)
{
    values_.clear(); std::ifstream input(path); std::string version;
    if (!input) { input.clear(); input.open(path + ".bak"); }
    if (!(input >> version) || version != "v1") return false;
    std::map<std::string, std::string> parsed;
    std::string key, value;
    while (input >> std::quoted(key)) {
        if (!(input >> std::quoted(value)) || key.empty() || key.size() > 256 || value.size() > 4096) return false;
        if (key == "output" || key == "audio_rate" || key == "audio_buffer" || key == "theme" || key == "view") continue;
        parsed[key] = value;
    }
    if (!input.eof()) return false;
    values_ = std::move(parsed); return true;
}
bool RomSettings::save(const std::string &path, std::string *error) const
{
    if (error) error->clear();
    auto fail = [&](const char *stage) {
        const int saved = errno;
        if (error) *error = std::string(stage) + " " + path + " errno=" +
            std::to_string(saved) + " " + std::strerror(saved);
        return false;
    };
    const size_t slash = path.find_last_of('/');
    if (slash != std::string::npos && !makeDataDirectory(path.substr(0, slash))) return fail("directorio");
    const std::string temp = path + ".tmp";
    { std::ofstream output(temp, std::ios::trunc); if (!output) return fail("abrir temporal");
      output << "v1\n";
      for (const auto &v : values_) output << std::quoted(v.first) << ' ' << std::quoted(v.second) << '\n';
      output.flush(); if (!output) { fail("escribir temporal"); std::remove(temp.c_str()); return false; }
      output.close(); if (!output) { fail("cerrar temporal"); std::remove(temp.c_str()); return false; } }
    if (std::rename(temp.c_str(), path.c_str()) != 0) {
        const std::string backup = path + ".bak"; struct stat info{};
        if (stat(path.c_str(), &info) || !stat(backup.c_str(), &info) || std::rename(path.c_str(), backup.c_str())) { fail("respaldar destino"); std::remove(temp.c_str()); return false; }
        if (std::rename(temp.c_str(), path.c_str())) { fail("reemplazar destino"); std::rename(backup.c_str(), path.c_str()); std::remove(temp.c_str()); return false; }
        std::remove(backup.c_str());
    }
    return true;
}
std::string RomSettings::get(const std::string &key, const std::string &fallback) const
{ const auto v = values_.find(key); return v == values_.end() ? fallback : v->second; }
int RomSettings::getInt(const std::string &key, int fallback, int minimum, int maximum) const
{
    const std::string value = get(key); if (value.empty()) return fallback;
    char *end = nullptr; errno = 0; const long n = std::strtol(value.c_str(), &end, 10);
    return errno || !end || *end || n < minimum || n > maximum ? fallback : static_cast<int>(n);
}
void RomSettings::set(const std::string &key, const std::string &value)
{
    if (key.empty() || key.size() > 256 || value.size() > 4096 || key.find_first_of("\r\n") != std::string::npos || value.find_first_of("\r\n") != std::string::npos) return;
    if (key == "output" || key == "audio_rate" || key == "audio_buffer" || key == "theme" || key == "view") return;
    values_[key] = value;
}
std::map<std::string, std::string> RomSettings::coreValues(const RomSettings &base) const
{
    std::map<std::string, std::string> result;
    for (const auto &p : base.values_) if (p.first.compare(0, 5, "core.") == 0) result[p.first.substr(5)] = p.second;
    const std::string preset = get("msx_preset");
    if (!preset.empty() && preset != "Auto") result["bluemsx_msxtype"] = preset;
    for (const auto &p : values_) if (p.first.compare(0, 5, "core.") == 0) result[p.first.substr(5)] = p.second;
    return result;
}
std::string romOptionsPath(const std::string &root, const std::string &app, const std::string &rom)
{
    const std::map<std::string, std::string> engines = {
        {"nes", "fceumm"}, {"snes", "snes9x"}, {"gba", "mgba"},
        {"n64", "not64-gliden64"}, {"msx", "bluemsx"}, {"fbneo", "fbneo"}};
    const auto engine = engines.find(app);
    const std::string identity = app + ":" + (engine == engines.end() ? app : engine->second) + ":" + rom;
    uint64_t hash = UINT64_C(14695981039346656037);
    for (unsigned char c : identity) { if (c == '\\') c = '/'; hash ^= c; hash *= UINT64_C(1099511628211); }
    std::ostringstream name; name << std::hex << std::setw(16) << std::setfill('0') << hash;
    return root + "/retrou/config/" + app + "/rom-options/" + name.str() + ".conf";
}
}
