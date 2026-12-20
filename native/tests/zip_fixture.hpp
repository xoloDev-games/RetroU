#pragma once
#include <cstdint>
#include <string>
// Synthetic central-directory fixture. Contains no cartridge data. Core-level
// decompression/CRC validation is separate from frontend identification.
inline std::string zipMetadataFixture(uint32_t size, uint32_t crc) {
    std::string zip(31, '\0');
    const auto put = [](std::string &s, size_t at, uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) s[at + i] = static_cast<char>(value >> (i * 8));
    };
    put(zip, 0, 0x04034b50, 4);
    std::string central(47, '\0');
    put(central, 0, 0x02014b50, 4); put(central, 16, crc, 4);
    put(central, 20, 1, 4); put(central, 24, size, 4); put(central, 28, 1, 2); central[46] = 'x';
    std::string end(22, '\0');
    put(end, 0, 0x06054b50, 4); put(end, 8, 1, 2); put(end, 10, 1, 2);
    put(end, 12, static_cast<uint32_t>(central.size()), 4); put(end, 16, static_cast<uint32_t>(zip.size()), 4);
    return zip + central + end;
}
