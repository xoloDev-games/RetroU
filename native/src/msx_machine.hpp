#pragma once
#include <fstream>
#include <string>

namespace retrou {
// blueMSX's machineCreate reads config.ini even when its referenced ROMs
// are absent. Reject incomplete explicit profiles before starting the core.
inline bool msxMachineReady(const std::string &system, const std::string &machine, std::string &missing)
{
    const std::string relative = "Machines/" + machine + "/config.ini";
    std::ifstream in(system + "/" + relative);
    if (!in) { missing = relative; return false; }
    std::string line;
    while (std::getline(in, line)) {
        size_t at = 0;
        while ((at = line.find("\"Machines/", at)) != std::string::npos) {
            const auto end = line.find('"', ++at);
            if (end == std::string::npos) { missing = relative; return false; }
            const auto rom = line.substr(at, end - at);
            std::ifstream data(system + "/" + rom, std::ios::binary | std::ios::ate);
            if (!data || data.tellg() <= 0) { missing = rom; return false; }
            at = end + 1;
        }
    }
    return true;
}
}
