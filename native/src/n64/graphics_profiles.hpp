#pragma once

#include "../retrou_assets.hpp"
#include "../rom_settings.hpp"
#include <mbedtls/sha256.h>
#include <fstream>
#include <iterator>

inline bool n64DownloadProfiles(const std::string &root, const std::atomic<bool> *cancel) {
    const auto directory = root + "/retrou/config/n64";
    const auto target = directory + "/GLideN64.downloaded.ini";
    const auto temporary = target + ".part";
    if (!retrou::makeDataDirectory(directory) ||
        !retrou::assets::downloadToFile(
            "https://raw.githubusercontent.com/gonetz/GLideN64/a04081ad6a966a9413bea63a55f502e0dc98bb18/ini/GLideN64.custom.ini",
            temporary, nullptr, cancel, 256 * 1024)) return false;
    std::ifstream in(temporary, std::ios::binary);
    const std::string data((std::istreambuf_iterator<char>(in)), {});
    unsigned char hash[32];
    char text[65];
    const bool valid = in.eof() || !in.fail();
    in.close();
    if (!valid || mbedtls_sha256_ret(reinterpret_cast<const unsigned char *>(data.data()), data.size(), hash, 0)) {
        std::remove(temporary.c_str());
        return false;
    }
    for (unsigned i = 0; i < 32; ++i) std::snprintf(text + i * 2, 3, "%02x", hash[i]);
    if (std::string(text) != "32aec6c61f564fdf606c2961f850f949041bd5d4623ac5e9fbdd395e35831f19" ||
        (cancel && cancel->load())) {
        std::remove(temporary.c_str());
        return false;
    }
    return retrou::assets::installDownloadedFile(temporary, target);
}
