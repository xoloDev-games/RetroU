#include "fbneo_content.hpp"
#include "audio_near_unity.hpp"
#include "zip_fixture.hpp"
#include "pocket_fixture.hpp"
#include <cassert>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <iterator>

int main(int argc, char **argv) {
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
#endif
    if (argc == 4 && std::string(argv[1]) == "--pack") {
        assert(retrou::packagePocketCartridge(argv[2], argv[3]));
        std::cout << "OK: cartridge packaged without modifying source\n"; return 0;
    }
    assert(argc == 2);
    const std::string root = argv[1]; std::filesystem::create_directories(root);
    const auto write = [&](const std::string &name, const std::string &body) {
        std::ofstream out(root + "/" + name, std::ios::binary); out.write(body.data(), body.size());
    };
    std::vector<retrou::ZipFingerprint> entries;
    unsigned identityCount = 0, reorderedCount = 0;
    const auto identity = retrou::zipMetadataSignature({{32, 0x1234}, {64, 0x5678}}, identityCount);
    assert(identity == 0x7bf9bcb1e86afa65ull); // Python generator uses the same byte order/hash.
    assert(identity == retrou::zipMetadataSignature({{64, 0x5678}, {32, 0x1234}, {32, 0x1234}, {0, 0}}, reorderedCount));
    assert(identityCount == 2 && reorderedCount == 2);
    assert(identity != retrou::zipMetadataSignature({{32, 0x1235}, {64, 0x5678}}, reorderedCount));
    const std::string metadata = zipMetadataFixture(524288, 0xf7180631);
    write("cart.zip", metadata);
    assert(retrou::zipFingerprints(root + "/cart.zip", entries) && entries.size() == 1);
    assert(entries[0].size == 524288 && entries[0].crc == 0xf7180631);
    write("truncated.zip", metadata.substr(0, metadata.size() - 1));
    assert(!retrou::zipFingerprints(root + "/truncated.zip", entries));
    std::string malformed = metadata; malformed[malformed.size() - 6] = '\xff';
    write("bad-offset.zip", malformed);
    assert(!retrou::zipFingerprints(root + "/bad-offset.zip", entries));
    malformed = metadata; malformed[39] = 1; // Encrypted central entry.
    write("encrypted.zip", malformed);
    assert(!retrou::zipFingerprints(root + "/encrypted.zip", entries));
    assert(retrou::copyPocketAlias(root + "/cart.zip", root + "/mazym.zip"));
    std::ifstream alias(root + "/mazym.zip", std::ios::binary);
    const std::string copy{std::istreambuf_iterator<char>(alias), {}};
    assert(copy == metadata && std::filesystem::exists(root + "/cart.zip"));
    assert(!retrou::copyPocketAlias(root + "/absent.zip", root + "/mazym.zip"));
    assert(std::filesystem::file_size(root + "/mazym.zip") == metadata.size());
    assert(retrou::pocketCrc32(0, "123456789", 9) == 0xcbf43926);
    assert(retrou::pocketCrc32(retrou::pocketCrc32(0, "1234", 4), "56789", 5) == 0xcbf43926);
    assert(retrou::rawPocketExtension("cart.NGC") && retrou::rawPocketExtension("cart.NgP"));
    assert(!retrou::rawPocketExtension("cart.zip") && !retrou::rawPocketExtension("cart.ngc.zip"));
    const auto raw = pocketFixture(2097152, 0x356f0849);
    write("synthetic.ngc", raw); write("empty.ngp", "");
    write("oversized.ngc", std::string(8 * 1024 * 1024 + 1, 'X'));
    retrou::ZipFingerprint cartridge{};
    assert(retrou::rawPocketFingerprint(root + "/synthetic.ngc", cartridge));
    assert(cartridge.size == 2097152 && cartridge.crc == 0x356f0849);
    for (const char *name : {"absent.ngp", "empty.ngp", "oversized.ngc"}) {
        assert(!retrou::rawPocketFingerprint(root + "/" + name, cartridge));
        assert(!cartridge.size && !cartridge.crc);
        assert(!retrou::packagePocketCartridge(root + "/" + name, root + "/mazym.zip"));
        assert(std::filesystem::file_size(root + "/mazym.zip") == metadata.size());
    }
    assert(!retrou::packagePocketCartridge(root + "/synthetic.ngc", root + "/synthetic.ngc"));
    assert(!retrou::packagePocketCartridge(root + "/synthetic.ngc", root + "/absent/sonic.zip"));
    assert(retrou::packagePocketCartridge(root + "/synthetic.ngc", root + "/sonic.zip"));
    assert(retrou::zipFingerprints(root + "/sonic.zip", entries) && entries.size() == 1);
    assert(entries[0].size == 2097152 && entries[0].crc == 0x356f0849);
    std::ifstream packed(root + "/sonic.zip", std::ios::binary), original(root + "/synthetic.ngc", std::ios::binary);
    const std::string archive{std::istreambuf_iterator<char>(packed), {}};
    assert(archive.substr(43, raw.size()) == raw);
    assert(std::string(std::istreambuf_iterator<char>(original), {}) == raw);
    assert(!std::filesystem::exists(root + "/sonic.zip.tmp"));
    // A failed atomic rename removes its partial file without touching source or destination.
    std::filesystem::create_directories(root + "/blocked.zip"); write("blocked.zip/keep.txt", "keep");
    assert(!retrou::packagePocketCartridge(root + "/synthetic.ngc", root + "/blocked.zip"));
    assert(!std::filesystem::exists(root + "/blocked.zip.tmp") && std::filesystem::exists(root + "/blocked.zip/keep.txt"));
    retrou::FbneoLoadDiagnostics diagnostics;
    diagnostics.consume("[FBNeo] No missing files, proceeding"); assert(!diagnostics.missing);
    diagnostics.consume("[FBNeo] ROM at index 15 with name avspu.key and CRC 0x4e68e346 is required\n");
    diagnostics.consume("[FBNeo] ROM at index 128 with name SNK Neo-Geo Pocket BIOS.bin and CRC 0x6232df8d is required\n");
    assert(diagnostics.missing == 2 && diagnostics.first == "avspu.key and CRC 0x4e68e346");
    assert(diagnostics.error().find("ROMset incompleto") != std::string::npos);
    diagnostics.reset(); assert(!diagnostics.missing && diagnostics.first.empty());
    // Stream one second in uneven blocks; no resets/clicks at block boundaries.
    std::vector<int16_t> input(48030 * 2);
    for (int i = 0; i < 48030; ++i) { input[2*i] = static_cast<int16_t>(10000 * std::sin(i * 0.04)); input[2*i+1] = -input[2*i]; }
    retrou::NearUnityAudio whole, blocks;
    auto reference = whole.convert(input.data(), 48030, 48030, 48000, 75);
    std::vector<int16_t> split;
    for (size_t at = 0; at < 48030;) {
        const size_t n = std::min<size_t>(137, 48030 - at);
        auto part = blocks.convert(input.data() + at * 2, n, 48030, 48000, 75);
        split.insert(split.end(), part.begin(), part.end()); at += n;
    }
    assert(reference.size() / 2 >= 47998 && reference.size() / 2 <= 48000 && reference == split);
    assert(!retrou::nearUnityAudioRates(65536, 48000) && !retrou::nearUnityAudioRates(48030, 32000));
    blocks.reset(); assert(blocks.convert(input.data(), 48030, 48030, 48000, 75) == reference);
    std::cout << "OK: ZIP metadata/bounds, canonical alias, missing files and streaming clock drift audio\n";
}
