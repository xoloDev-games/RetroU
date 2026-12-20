#pragma once
#include <map>
#include <string>

namespace retrou {
class RomSettings {
public:
    bool load(const std::string &path);
    bool save(const std::string &path, std::string *error = nullptr) const;
    std::string get(const std::string &key, const std::string &fallback = {}) const;
    int getInt(const std::string &key, int fallback, int minimum, int maximum) const;
    void set(const std::string &key, const std::string &value);
    void erase(const std::string &key) { values_.erase(key); }
    void reset() { values_.clear(); }
    bool empty() const { for (const auto &v : values_) if (v.first != "map.format") return false; return true; }
    const std::map<std::string, std::string> &values() const { return values_; }
    std::map<std::string, std::string> coreValues(const RomSettings &base) const;
private:
    std::map<std::string, std::string> values_;
};
std::string romOptionsPath(const std::string &root, const std::string &app, const std::string &rom);
bool makeDataDirectory(const std::string &path);
}
