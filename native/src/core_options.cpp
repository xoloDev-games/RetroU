#include "core_options.hpp"
#include <algorithm>
#include <sstream>

namespace retrou {
void CoreOptions::add(CoreOption option)
{
    if (option.key.empty() || option.values.empty()) return;
    if (option.description.empty()) option.description = option.key;
    if (option.defaultValue.empty()) option.defaultValue = option.values.front();
    auto prior = std::find_if(definitions_.begin(), definitions_.end(),
        [&](const CoreOption &p) { return p.key == option.key; });
    if (prior == definitions_.end()) definitions_.push_back(std::move(option));
    else *prior = std::move(option);
}
void CoreOptions::define(const retro_variable *variables)
{
    definitions_.clear();
    if (!variables) return;
    for (auto v = variables; v->key; ++v) {
        if (!v->value) continue;
        CoreOption o; o.key = v->key;
        const std::string text = v->value;
        const size_t split = text.find(';');
        if (split == std::string::npos) continue;
        o.description = text.substr(0, split);
        size_t start = text.find_first_not_of(' ', split + 1);
        if (start == std::string::npos) continue;
        std::istringstream stream(text.substr(start)); std::string item;
        while (std::getline(stream, item, '|')) { o.values.push_back(item); o.labels.push_back(item); }
        add(std::move(o));
    }
}
void CoreOptions::define(const retro_core_option_definition *definitions)
{
    definitions_.clear(); if (!definitions) return;
    for (auto d = definitions; d->key; ++d) {
        CoreOption o; o.key = d->key; o.description = d->desc ? d->desc : d->key;
        o.info = d->info ? d->info : ""; o.defaultValue = d->default_value ? d->default_value : "";
        for (const auto &v : d->values) { if (!v.value) break; o.values.emplace_back(v.value); o.labels.emplace_back(v.label ? v.label : v.value); }
        add(std::move(o));
    }
}
void CoreOptions::define(const retro_core_option_v2_definition *definitions)
{
    definitions_.clear(); if (!definitions) return;
    for (auto d = definitions; d->key; ++d) {
        CoreOption o; o.key = d->key; o.description = d->desc ? d->desc : d->key;
        o.info = d->info ? d->info : ""; o.defaultValue = d->default_value ? d->default_value : "";
        for (const auto &v : d->values) { if (!v.value) break; o.values.emplace_back(v.value); o.labels.emplace_back(v.label ? v.label : v.value); }
        add(std::move(o));
    }
}
const char *CoreOptions::get(const std::string &key) const
{
    const auto d = std::find_if(definitions_.begin(), definitions_.end(), [&](const CoreOption &o) { return o.key == key; });
    if (d == definitions_.end()) return nullptr;
    const auto value = values_.find(key);
    if (value != values_.end() && std::find(d->values.begin(), d->values.end(), value->second) != d->values.end()) return value->second.c_str();
    return d->defaultValue.c_str();
}
bool CoreOptions::set(const std::string &key, const std::string &value)
{
    const auto d = std::find_if(definitions_.begin(), definitions_.end(), [&](const CoreOption &o) { return o.key == key; });
    if (d == definitions_.end() || std::find(d->values.begin(), d->values.end(), value) == d->values.end()) return false;
    const char *before = get(key);
    if (!before || value != before) { values_[key] = value; updated_ = true; }
    return true;
}
void CoreOptions::setValues(const std::map<std::string, std::string> &values)
{
    if (values_ != values) { values_ = values; updated_ = true; }
}
bool CoreOptions::takeUpdate() { const bool result = updated_; updated_ = false; return result; }
}
