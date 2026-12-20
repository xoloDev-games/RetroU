#include "n64_migration.hpp"

#include <mbedtls/sha256.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cerrno>
#include <memory>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#ifdef __WIIU__
#include <dirent.h>
#include <coreinit/filesystem.h>
#include <coreinit/filesystem_fsa.h>
#endif
#include <stdexcept>
#include <vector>

namespace retrou {
namespace {
namespace fs = std::filesystem;
using Path = fs::path;
using Size = std::uintmax_t;
struct Cancelled {};

std::string fold(std::string name)
{
    for (auto &c : name)
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return name;
}

[[noreturn]] void fail(const std::string &stage, const Path &path)
{
    throw std::runtime_error(stage + " · " + path.string());
}

fs::file_status statusOf(const Path &path)
{
    std::error_code error;
#ifdef __WIIU__
    // WUT's FAT device has stat but does not require an lstat callback.
    const auto status = fs::status(path, error);
#else
    const auto status = fs::symlink_status(path, error);
#endif
    if (error && error != std::errc::no_such_file_or_directory)
        fail("Error consultando la ruta", path);
    return status;
}

void requireDirectory(const Path &path)
{
    if (!fs::is_directory(statusOf(path))) fail("Se esperaba una carpeta", path);
}

std::vector<Path> listChildren(const Path &directory)
{
    std::vector<Path> children;
#ifdef __WIIU__
    const std::unique_ptr<DIR, decltype(&closedir)> handle(opendir(directory.c_str()), closedir);
    if (!handle) fail("Error abriendo carpeta", directory);
    for (;;) {
        errno = 0;
        const auto *entry = readdir(handle.get());
        if (!entry) {
            if (errno) fail("Error leyendo carpeta", directory);
            break;
        }
        const std::string name = entry->d_name;
        if (name != "." && name != "..") children.push_back(directory / name);
    }
#else
    for (const auto &entry : fs::directory_iterator(directory)) children.push_back(entry.path());
#endif
    return children;
}

template <typename Visitor, typename Enter>
void walk(const Path &directory, const Visitor &visit, const Enter &enter)
{
    enter(directory);
    for (const auto &child : listChildren(directory)) {
        const auto status = statusOf(child);
        visit(child, status);
        if (fs::is_directory(status)) walk(child, visit, enter);
    }
}

void checkpoint(const MigrationProgress &progress, const std::string &message)
{
    if (!progress(message)) throw Cancelled{};
}

struct Fingerprint {
    Size size = 0;
    std::array<unsigned char, 32> sha{};
    bool operator==(const Fingerprint &other) const { return size == other.size && sha == other.sha; }
};

Fingerprint fingerprint(const Path &path, const MigrationProgress &progress,
                        const std::string &stage, std::ostream *copy = nullptr)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) fail("Error abriendo archivo", path);
    struct Sha256 {
        mbedtls_sha256_context context;
        Sha256() { mbedtls_sha256_init(&context); }
        ~Sha256() { mbedtls_sha256_free(&context); }
    } hash;
    if (mbedtls_sha256_starts_ret(&hash.context, 0)) fail("Error iniciando SHA-256", path);

    Fingerprint result;
    std::vector<char> buffer(64 * 1024);
    while (input.read(buffer.data(), buffer.size()) || input.gcount()) {
        checkpoint(progress, stage);
        const auto length = static_cast<size_t>(input.gcount());
        if (copy && !copy->write(buffer.data(), length)) fail("Error escribiendo copia", path);
        if (mbedtls_sha256_update_ret(&hash.context,
                                      reinterpret_cast<const unsigned char *>(buffer.data()), length))
            fail("Error calculando SHA-256", path);
        result.size += length;
    }
    if (input.bad() || !input.eof() || mbedtls_sha256_finish_ret(&hash.context, result.sha.data()))
        fail("Error verificando archivo", path);
    return result;
}

class Journal {
public:
    Journal(const Path &path, std::ios::openmode mode) : path_(path)
    {
        const auto status = statusOf(path);
        if (fs::exists(status) && !fs::is_regular_file(status)) fail("Manifiesto inválido", path);
        output_.open(path, mode);
        if (!output_) fail("Error abriendo manifiesto", path);
    }

    void record(const char *event, const Path &source, const Path &dest = {},
                const Fingerprint *fingerprint = nullptr)
    {
        output_ << event << ' ' << std::quoted(source.generic_string()) << ' '
                << std::quoted(dest.generic_string());
        if (fingerprint) {
            output_ << ' ' << fingerprint->size << ' ';
            for (auto byte : fingerprint->sha)
                output_ << std::hex << std::setw(2) << std::setfill('0') << static_cast<unsigned>(byte);
            output_ << std::dec;
        }
        output_ << '\n' << std::flush;
        if (!output_) fail("Error escribiendo manifiesto", path_);
    }

    void close()
    {
        output_.close();
        if (!output_) fail("Error cerrando manifiesto", path_);
    }

private:
    Path path_;
    std::ofstream output_;
};

bool isGeneration(const std::string &name, const std::string &base)
{
    if (name == base) return true;
    if (name.compare(0, base.size() + 1, base + ".") != 0 || name.size() <= base.size() + 1)
        return false;
    return name.find_first_not_of("0123456789", base.size() + 1) == std::string::npos;
}

bool n64Log(const std::string &name)
{
    for (const auto *base : {"retrou_n64.log", "retrou64_gx2.log", "retrou64_gx2.prev.log", "retrocore64_n64.log", "retrocore64_rpx.log",
                             "retrocore64_gx2.log", "retrocore64_gx2.prev.log", "player-log.txt",
                             "gx2-log.txt", "gx2-log-prev.txt", "frame-check.txt"})
        if (isGeneration(name, base)) return true;
    return false;
}

std::string historicalSystem(const std::string &name)
{
    if (n64Log(name)) return "n64";
    for (const auto *base : {"retrou_rpx.log", "retrou_rpl.log", "launcher.log"})
        if (isGeneration(name, base)) return "legacy";
    for (const std::string system : {"nes", "snes", "gba", "msx", "fbneo", "atari", "atari2600"}) {
        if (isGeneration(name, "retrou_" + system + ".log") ||
            isGeneration(name, "retrou_ui_" + system + ".log"))
            return system == "atari" ? "atari2600" : system;
    }
    return {};
}

Path n64Destination(const Path &relative)
{
    static const std::map<std::string, Path> directories{
        {"saves", "saves/n64/save"}, {"states", "snap/n64"},
        {"shaders", "shaders/n64"}, {"config", "config/n64"}};
    auto part = relative.begin();
    const auto top = fold(part->string());
    const auto mapping = directories.find(top);
    if (mapping != directories.end()) {
        Path destination = mapping->second;
        for (++part; part != relative.end(); ++part) {
            destination /= *part;
        }
        return destination;
    }
    if (++part != relative.end()) return {};
    if (n64Log(top)) return Path("logs/n64/historical") / relative;
    for (const auto *name : {"GLideN64.custom.ini", "GLideN64.ini", "audio-on-cpu", "audio-due",
                             "lle-audio", "player-gx2-debug.txt", "copy-color", "sync-shaders",
                             "gx2-drain", "exact-texcoords", "present-waits"})
        if (top == fold(name)) return Path("config/n64") / name;
    return {};
}

struct Entry {
    Path relative, destination;
    bool directory = false;
    bool copy = false;
    Fingerprint content;
};

using NameIndex = std::map<std::string, Path>;

void registerName(NameIndex &names, const Path &path)
{
    const auto key = fold(path.generic_string());
    const auto [existing, inserted] = names.emplace(key, path);
    if (!inserted && existing->second != path) fail("Colisión de mayúsculas/minúsculas", path);
}

struct TargetTree {
    explicit TargetTree(const Path &root) : root(root) {}
    Path root;
    std::map<Path, NameIndex> children;
    std::map<Path, bool> types;

    // Check every component so a differently cased existing FAT directory
    // cannot alias a destination on one platform and fork it on another.
    void validate(const Path &relative, bool directory)
    {
        Path parent = root;
        for (auto it = relative.begin(); it != relative.end();) {
            const auto name = *it++;
            auto [index, inserted] = children.try_emplace(parent);
            if (inserted && fs::exists(statusOf(parent))) {
                requireDirectory(parent);
                for (const auto &entry : listChildren(parent))
                    registerName(index->second, entry.filename());
            }
            registerName(index->second, name);
            parent /= name;
            const auto status = statusOf(parent);
            const bool expectDirectory = it != relative.end() || directory;
            const auto [type, newType] = types.emplace(parent, expectDirectory);
            if (!newType && type->second != expectDirectory) fail("Destino ocupado por otro dato", parent);
            if (fs::exists(status) && !(expectDirectory ? fs::is_directory(status)
                                                       : fs::is_regular_file(status)))
                fail("Destino ocupado por un tipo de archivo incompatible", parent);
        }
    }
};

void copyVerified(const Path &source, const Path &dest, const Fingerprint &expected,
                  const MigrationProgress &progress, const std::string &stage)
{
    fs::create_directories(dest.parent_path());
    // mkdir reserves a temporary name atomically and never truncates existing
    // data. A retry can pick another name after an interrupted write.
    Path scratch;
    bool reserved = false;
    for (unsigned i = 0; i < 10000; ++i) {
        scratch = dest.parent_path() / (".retrou-migrate-" + std::to_string(i));
        if (fs::exists(statusOf(scratch))) continue;
        if (fs::create_directory(scratch)) {
            reserved = true;
            break;
        }
    }
    if (!reserved)
        fail("No se pudo reservar espacio temporal", dest);
    const auto temp = scratch / "copy.part";
    try {
        std::ofstream output(temp, std::ios::binary);
        if (!output) fail("Error abriendo copia temporal", temp);
        const auto copied = fingerprint(source, progress, stage, &output);
        output.close();
        if (!output || !(copied == expected) || !(fingerprint(temp, progress, stage) == expected))
            fail("La copia temporal no coincide por tamaño o SHA-256", dest);
        if (fs::exists(statusOf(dest))) fail("El destino apareció durante la copia", dest);
        fs::rename(temp, dest);
    } catch (...) {
        std::error_code error;
        fs::remove(temp, error);
        fs::remove(scratch, error);
        throw;
    }
    fs::remove(scratch);
}

#ifdef __WIIU__
std::string wiiuSdPath(std::string path)
{
    if (path.rfind("sd:/", 0) == 0) path.replace(0, 3, "/vol/external01");
    return path;
}
#endif

void flushSd(const std::string &mount)
{
#ifdef __WIIU__
    FSAInit();
    const auto client = FSAAddClient(nullptr);
    const std::string volume = wiiuSdPath(mount == "sd:" ? "sd:/" : mount);
    if (client < 0) fail("No se pudo confirmar la escritura en la SD", mount);
    const auto result = FSAFlushVolume(client, volume.c_str());
    FSADelClient(client);
    if (result < 0) fail("No se pudo confirmar la escritura en la SD", mount);
#else
    (void)mount;
#endif
}

Size availableSpace(const Path &root)
{
    std::error_code error;
    const auto free = fs::space(root, error);
    if (!error && free.available != std::numeric_limits<Size>::max()) return free.available;
#ifdef __WIIU__
    FSClient client{};
    FSCmdBlock command{};
    FSInit();
    if (FSAddClient(&client, FS_ERROR_FLAG_ALL) == FS_STATUS_OK) {
        FSInitCmdBlock(&command);
        uint64_t bytes = 0;
        const std::string path = wiiuSdPath(root.string());
        const auto result = FSGetFreeSpaceSize(&client, &command, path.c_str(),
                                               &bytes, FS_ERROR_FLAG_ALL);
        FSDelClient(&client, FS_ERROR_FLAG_ALL);
        if (result == FS_STATUS_OK) return bytes;
    }
#endif
    fail("No se pudo comprobar el espacio libre", root);
}

Path backupPath(const Path &trash)
{
    for (unsigned i = 0; i < 10000; ++i) {
        const auto path = trash / (i == 0 ? "n64" : "n64-" + std::to_string(i));
        if (!fs::exists(statusOf(path)) && !fs::exists(statusOf(path.string() + ".manifest")))
            return path;
    }
    fail("No se encontró nombre libre para el respaldo", trash);
}
} // namespace

N64MigrationState n64MigrationState(const std::string &mount)
{
    try {
        const auto root = Path(mount) / "retrou";
        const auto status = statusOf(root / "n64");
        if (fs::is_directory(status)) return N64MigrationState::Pending;
        if (fs::exists(status)) return N64MigrationState::Unavailable;
        requireDirectory(Path(mount) / "");
        return N64MigrationState::Absent;
    } catch (...) {
        return N64MigrationState::Unavailable;
    }
}

N64MigrationResult migrateN64Data(const std::string &mount, const MigrationProgress &progress,
                                  std::string &message)
{
    message.clear();
    const auto root = Path(mount) / "retrou";
    const auto source = root / "n64";
    try {
        const auto state = n64MigrationState(mount);
        if (state == N64MigrationState::Absent) return N64MigrationResult::Absent;
        if (state != N64MigrationState::Pending) fail("No se pudo leer el origen N64", source);
        checkpoint(progress, "Inventariando datos de N64");
        const auto trash = root / "trash";
        const auto backup = backupPath(trash);
        const auto audit = root / "logs/n64";
        TargetTree targets(root);
        targets.validate("logs/n64", true);
        targets.validate("trash", true);
        fs::create_directories(audit);
        Journal journal(audit / "migration.log", std::ios::app);
        journal.record("BEGIN", "n64", backup.lexically_relative(root));

        std::vector<Entry> entries;
        NameIndex sourceNames;
        std::map<Path, bool> mapped;
        Size required = 0;
        walk(source, [&](const Path &child, fs::file_status status) {
            checkpoint(progress, "Inventariando y verificando origen");
            Entry item;
            item.relative = child.lexically_relative(source);
            registerName(sourceNames, item.relative);
            item.directory = fs::is_directory(status);
            if (!item.directory && !fs::is_regular_file(status))
                fail("Entrada incompatible en el origen", child);
            if (!item.directory)
                item.content = fingerprint(child, progress, "Calculando SHA-256 del origen");
            item.destination = n64Destination(item.relative);
            if (!item.destination.empty()) {
                targets.validate(item.destination, item.directory);
                const auto [prior, inserted] = mapped.emplace(item.destination, item.directory);
                if (!inserted && !(prior->second && item.directory))
                    fail("Dos entradas apuntan al mismo destino", item.destination);
                const auto dest = root / item.destination;
                if (!item.directory) {
                    if (!fs::exists(statusOf(dest))) {
                        item.copy = true;
                        if (item.content.size > std::numeric_limits<Size>::max() - required)
                            fail("Inventario demasiado grande", source);
                        required += item.content.size;
                    } else if (!(fingerprint(dest, progress, "Comparando datos existentes") == item.content)) {
                        journal.record("CONFLICT", Path("n64") / item.relative, item.destination, &item.content);
                        if (item.destination.generic_string().rfind("logs/n64/historical/", 0) != 0)
                            fail("Hay datos distintos en el destino", item.destination);
                        item.destination.clear(); // historical log remains in the complete backup
                    }
                }
            }
            entries.push_back(std::move(item));
        }, [&](const Path &directory) {
            const auto relative = directory.lexically_relative(root);
            checkpoint(progress, "Inventariando " + relative.generic_string());
            journal.record("SCAN_DIR", relative);
        });
        journal.record("INVENTORY_READY", std::to_string(entries.size()));

        if (required && availableSpace(root) < required)
            fail("Espacio insuficiente en la SD", root);

        for (size_t i = 0; i < entries.size(); ++i) {
            const auto &item = entries[i];
            const auto stage = "Migrando " + std::to_string(i + 1) + " de " + std::to_string(entries.size());
            checkpoint(progress, stage);
            if (!item.destination.empty()) {
                if (item.directory) fs::create_directories(root / item.destination);
                else if (item.copy)
                    copyVerified(source / item.relative, root / item.destination, item.content, progress, stage);
            }
            journal.record(item.destination.empty() ? "BACKUP_ONLY" : "VERIFIED",
                           Path("n64") / item.relative, item.destination,
                           item.directory ? nullptr : &item.content);
        }

        checkpoint(progress, "Verificando datos y preparando respaldo");
        // The manifest is sealed before the final rename. Its paired backup
        // directory is the commit marker, including after a power interruption.
        fs::create_directories(trash);
        Journal manifest(backup.string() + ".manifest", std::ios::trunc);
        manifest.record("BACKUP", "n64", backup.lexically_relative(root));
        size_t checked = 0;
        walk(source, [&](const Path &child, fs::file_status) {
            checkpoint(progress, "Verificando que el inventario siga completo");
            if (!sourceNames.count(fold(child.lexically_relative(source).generic_string())))
                fail("El origen cambió durante la migración", child);
            ++checked;
        }, [](const Path &) {});
        if (checked != entries.size()) fail("El origen cambió durante la migración", source);
        for (const auto &item : entries) {
            checkpoint(progress, "Validando origen y destino");
            if (item.directory) {
                requireDirectory(source / item.relative);
                if (!item.destination.empty()) requireDirectory(root / item.destination);
            } else {
                if (!fs::is_regular_file(statusOf(source / item.relative)) ||
                    !(fingerprint(source / item.relative, progress, "Validando el respaldo") == item.content))
                    fail("El archivo de origen cambió", item.relative);
                if (!item.destination.empty() &&
                    !(fingerprint(root / item.destination, progress, "Validando destinos") == item.content))
                    fail("El archivo de destino cambió", item.destination);
            }
            manifest.record(item.destination.empty() ? "BACKUP_ONLY" : "VERIFIED",
                            Path("n64") / item.relative, item.destination,
                            item.directory ? nullptr : &item.content);
        }
        manifest.close();
        journal.record("READY_FOR_RENAME", "n64", backup.lexically_relative(root));
        journal.close();
        flushSd(mount);
        checkpoint(progress, "Conservando la carpeta anterior en trash");
        message = "Migracion terminada. Respaldo en " + backup.lexically_relative(root).generic_string();
        fs::rename(source, backup);
        return N64MigrationResult::Complete;
    } catch (const Cancelled &) {
        return N64MigrationResult::Cancelled;
    } catch (const std::exception &error) {
        message = error.what();
        return N64MigrationResult::Pending;
    }
}

bool migrateHistoricalLogs(const std::string &mount, const MigrationProgress &progress,
                           std::string &message)
{
    message.clear();
    const auto root = Path(mount) / "retrou";
    try {
        if (!fs::exists(statusOf(root))) return true;
        std::vector<Path> sources;
        for (const auto &entry : listChildren(root)) {
            if (fs::is_regular_file(statusOf(entry)) &&
                !historicalSystem(fold(entry.filename().string())).empty())
                sources.push_back(entry);
        }
        if (sources.empty()) return true;
        TargetTree targets(root);
        targets.validate("logs/legacy", true);
        fs::create_directories(root / "logs/legacy");
        Journal journal(root / "logs/legacy/log-import.log", std::ios::app);
        for (const auto &source : sources) {
            const std::string stage = "Archivando logs anteriores";
            checkpoint(progress, stage);
            const auto system = historicalSystem(fold(source.filename().string()));
            Path directory = Path("logs") / system;
            if (system != "legacy") directory /= "historical";
            const auto sourceHash = fingerprint(source, progress, stage);
            Path destination;
            bool verified = false;
            for (unsigned i = 0; i < 10000; ++i) {
                const Path archive = i == 0 ? directory : directory / ("conflict-" + std::to_string(i));
                destination = archive / source.filename();
                targets.validate(destination, false);
                const auto full = root / destination;
                if (!fs::exists(statusOf(full))) {
                    copyVerified(source, full, sourceHash, progress, stage);
                    verified = true;
                    break;
                }
                if (fingerprint(full, progress, stage) == sourceHash) {
                    verified = true;
                    break;
                }
            }
            if (!verified) fail("No hay destino libre para el log", source);
            journal.record("VERIFIED", source.filename(), destination, &sourceHash);
            if (!(fingerprint(source, progress, stage) == sourceHash))
                fail("El log original cambió", source);
            flushSd(mount);
            if (!fs::remove(source)) fail("No se pudo retirar el log original", source);
        }
        journal.close();
        return true;
    } catch (const Cancelled &) {
        return false;
    } catch (const std::exception &error) {
        message = error.what();
        return false;
    }
}
} // namespace retrou
