#include "n64/n64_migration.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;

static void write(const fs::path &path, const std::string &value)
{
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << value;
    out.close();
    assert(out);
}

static std::string read(const fs::path &path)
{
    std::ifstream in(path, std::ios::binary);
    assert(in);
    return {std::istreambuf_iterator<char>(in), {}};
}

int main(int argc, char **argv)
{
    using namespace retrou;
    assert(argc == 2);
    const fs::path mount = argv[1], root = mount / "retrou", legacy = root / "n64";
    assert(fs::create_directories(mount));
    const MigrationProgress proceed = [](const std::string &) { return true; };
    std::string message;
    assert(n64MigrationState(mount.string()) == N64MigrationState::Absent);
    assert(migrateN64Data(mount.string(), proceed, message) == N64MigrationResult::Absent);
    assert(!fs::exists(root));

    write(root / "retrou_rpx.log.3", "legacy boot");
    write(root / "retrou_fbneo.log", "legacy scan");
    write(root / "logs/fbneo/historical/retrou_fbneo.log", "previous import");
    write(root / "retrou_user.txt", "do not import");
    assert(migrateHistoricalLogs(mount.string(), proceed, message));
    assert(read(root / "logs/legacy/retrou_rpx.log.3") == "legacy boot");
    assert(read(root / "logs/fbneo/historical/retrou_fbneo.log") == "previous import");
    assert(read(root / "logs/fbneo/historical/conflict-1/retrou_fbneo.log") == "legacy scan");
    assert(!fs::exists(root / "retrou_rpx.log.3"));
    assert(!fs::exists(root / "retrou_fbneo.log"));
    assert(read(root / "retrou_user.txt") == "do not import");

    write(legacy / "saves/Zelda.sra", "zelda");
    write(legacy / "states/Banjo/slot1.o64s", "banjo");
    write(legacy / "shaders/cache", std::string(256 * 1024, 'x'));
    write(legacy / "GLideN64.custom.ini", "ini");
    write(legacy / "retrou_n64.log.1", "old engine log");
    write(legacy / "unknown/plugin.bin", "keep me");
    fs::create_directories(legacy / "empty");
    write(root / "config/n64/active-profile.conf", "keep current preference");
    write(root / "logs/n64/historical/retrou_n64.log.1", "historical conflict");
    write(root / "saves/n64/save/Zelda.sra", "new zelda");
    write(root / "trash/n64/previous-backup", "never replace");

    assert(migrateN64Data(mount.string(), proceed, message) == N64MigrationResult::Pending);
    assert(read(root / "saves/n64/save/Zelda.sra") == "new zelda");
    assert(read(legacy / "saves/Zelda.sra") == "zelda");
    assert(!fs::exists(root / "snap/n64/Banjo/slot1.o64s"));
    write(root / "saves/n64/save/Zelda.sra", "zelda");

    const MigrationProgress interruptCopy = [&](const std::string &stage) {
        if (stage.rfind("Migrando ", 0) != 0) return true;
        for (auto &child : fs::recursive_directory_iterator(root))
            if (child.path().filename() == "copy.part") return false;
        return true;
    };
    assert(migrateN64Data(mount.string(), interruptCopy, message) == N64MigrationResult::Cancelled);
    assert(fs::exists(legacy / "shaders/cache"));

    const MigrationProgress interruptRename = [](const std::string &stage) {
        return stage != "Conservando la carpeta anterior en trash";
    };
    assert(migrateN64Data(mount.string(), interruptRename, message) == N64MigrationResult::Cancelled);
    assert(fs::exists(root / "trash/n64-1.manifest"));
    assert(!fs::exists(root / "trash/n64-1"));
    assert(fs::exists(legacy));
    assert(migrateN64Data(mount.string(), proceed, message) == N64MigrationResult::Complete);
    assert(read(root / "snap/n64/Banjo/slot1.o64s") == "banjo");
    assert(read(root / "saves/n64/save/Zelda.sra") == "zelda");
    assert(read(root / "shaders/n64/cache") == std::string(256 * 1024, 'x'));
    assert(read(root / "config/n64/GLideN64.custom.ini") == "ini");
    assert(read(root / "config/n64/active-profile.conf") == "keep current preference");
    assert(read(root / "logs/n64/historical/retrou_n64.log.1") == "historical conflict");
    assert(read(root / "trash/n64-2/retrou_n64.log.1") == "old engine log");
    assert(read(root / "trash/n64-2/unknown/plugin.bin") == "keep me");
    assert(fs::is_empty(root / "trash/n64-2/empty"));
    assert(read(root / "trash/n64/previous-backup") == "never replace");
    assert(read(root / "trash/n64-2.manifest").find("BACKUP_ONLY") != std::string::npos);
    assert(!fs::exists(legacy));
    assert(migrateN64Data(mount.string(), proceed, message) == N64MigrationResult::Absent);

    write(legacy / "saves/Rom.eep", "old");
    write(root / "saves/n64/save/rom.eep", "new");
    assert(migrateN64Data(mount.string(), proceed, message) == N64MigrationResult::Pending);
    assert(read(legacy / "saves/Rom.eep") == "old");
    assert(read(root / "saves/n64/save/rom.eep") == "new");
}
