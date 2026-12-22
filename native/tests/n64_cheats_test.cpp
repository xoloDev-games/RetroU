#include "n64/cheat_panel.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>

static std::vector<N64CheatCode> active;
extern "C" void n64_engine_set_cheats(const N64CheatCode *codes, unsigned count) {
    active.clear();
    if (count) active.assign(codes, codes + count);
}

namespace retrou::assets {
bool downloadToFile(const std::string &, const std::string &, std::string *,
                    const std::atomic<bool> *, size_t) { return false; }
bool installDownloadedFile(const std::string &, const std::string &) { return false; }
}

static bool same(const N64CheatCode &left, const N64CheatCode &right) {
    return left.address == right.address && left.value == right.value;
}

int main(int argc, char **argv) {
    assert(argc == 2);
    const std::filesystem::path root(argv[1]);
    std::filesystem::create_directories(root);
    const std::string id = "DCBC50D1-09FD1AA3-C:45";
    const auto rom = (root / "test.z64").string();
    std::array<unsigned char, 64> header{};
    header[0] = 0x80; header[1] = 0x37; header[2] = 0x12; header[3] = 0x40;
    const unsigned char crc[] = {0xdc, 0xbc, 0x50, 0xd1, 0x09, 0xfd, 0x1a, 0xa3};
    std::copy(std::begin(crc), std::end(crc), header.begin() + 16);
    header[62] = 0x45;
    for (size_t unit : {1, 2, 4}) {
        auto bytes = header;
        for (size_t i = 0; i < bytes.size(); i += unit)
            std::reverse(bytes.begin() + i, bytes.begin() + i + unit);
        std::ofstream out(rom, std::ios::binary);
        out.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        out.close();
        assert(n64CheatId(rom) == id);
    }

    const auto path = (root / "test.cht").string();
    std::ofstream(path) << "[DCBC50D1-09FD1AA3-C:50]\n$Wrong region\n80000010 0001\n"
        << "[DCBC50D1-09FD1AA3-C:45]\n$Supported\nD0000000 0001\n81000002 1234\n"
        << "$Unsupported combination\n80000010 0001\n50000201 0000\n"
        << "$Unaligned\n81000001 1234\n$Outside RDRAM\n80800000 0001\n";
    auto cheats = n64ReadCheats(path, id);
    assert(cheats.size() == 1 && cheats.front().name == "Supported");
    assert(cheats.front().codes.size() == 2);
    assert(same(cheats.front().codes[0], {0xd0000000, 0x0001}));
    assert(same(cheats.front().codes[1], {0x81000002, 0x1234}));
    assert(n64CheatDigest(path).size() == 64);
    const auto *match = std::find_if(std::begin(kN64CheatSources), std::end(kN64CheatSources),
        [&](const auto &source) { return source.id == id; });
    assert(match != std::end(kN64CheatSources) && std::string(match->sha256).size() == 64);

    const auto cache = root / "retrou/config/n64/cheats";
    std::filesystem::create_directories(cache);
    std::filesystem::copy_file(path, cache / "DCBC50D1-09FD1AA3-C-45.cht", std::filesystem::copy_options::overwrite_existing);
    std::filesystem::remove(cache / "DCBC50D1-09FD1AA3-C-45.conf");
    N64CheatPanel panel;
    panel.open(root.string(), rom, false);
    panel.cursor = 2;
    panel.select(false, 0);
    panel.cursor = 1;
    panel.select(false, 0);
    panel.prepareLaunch(root.string(), rom);
    assert(active.size() == 2);
    panel.prepareLaunch(root.string(), rom);
    assert(active.empty());
    panel.cursor = panel.count() - 1;
    panel.select(true, 0);
    N64CheatPanel reloaded;
    reloaded.prepareLaunch(root.string(), rom);
    assert(active.size() == 2);
    reloaded.open(root.string(), rom, true);
    assert(reloaded.count() == 3); // activar, 1 truco, automatico (sin descarga en juego)
    reloaded.cursor = 0;
    reloaded.select(true, 0);
    assert(active.empty());
    std::cout << "OK: ROM byte orders, exact region, GameShark parsing, one-shot and automatic activation\n";
}
