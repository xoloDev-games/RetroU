#pragma once
#include <libretro.h>
#include <map>
#include <string>
#include <vector>

namespace retrou {
struct CoreOption {
    std::string key, description, info, defaultValue;
    std::vector<std::string> values, labels;
};

// Own all strings: cores may replace their definition tables per game.
class CoreOptions {
public:
    void define(const retro_variable *variables);
    void define(const retro_core_option_definition *definitions);
    void define(const retro_core_option_v2_definition *definitions);
    const char *get(const std::string &key) const;
    bool set(const std::string &key, const std::string &value);
    void setValues(const std::map<std::string, std::string> &values);
    bool takeUpdate();
    const std::vector<CoreOption> &definitions() const { return definitions_; }
    const std::map<std::string, std::string> &values() const { return values_; }
private:
    void add(CoreOption option);
    std::vector<CoreOption> definitions_;
    std::map<std::string, std::string> values_;
    bool updated_ = false;
};
}
