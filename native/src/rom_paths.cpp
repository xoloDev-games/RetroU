#include "rom_paths.hpp"
#include "fat_names.hpp"
#include "rom_settings.hpp"
#include <cerrno>
#include <fstream>
#include <iomanip>
#include <sys/stat.h>
#include <cstring>
#ifndef __wiiu__
#include <filesystem>
#endif

namespace retrou { namespace {
std::string changeLog;
bool journalReady = false;
bool prepareNameChange(const std::string &from, const std::string &to, bool directory) {
    if (!journalReady) { errno = EACCES; return false; }
    std::ofstream output(changeLog, std::ios::app);
    output << std::quoted(from) << ' ' << std::quoted(to) << ' ' << directory << '\n';
    output.flush();
    return bool(output);
}
} }

#ifdef __wiiu__
#include <coreinit/filesystem_fsa.h>
#include <coreinit/ios.h>
#include <sys/iosupport.h>
#include <sys/syslimits.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <limits>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace retrou { namespace {
struct RawFile { FatName entry; uint64_t offset = 0; };
struct PathAccess {
    std::recursive_mutex mutex;
    int client = -1, raw = -1, device = -1;
    std::string root;
    devoptab_t original{}, overlay{};
    const devoptab_t *previous = nullptr;
    std::unique_ptr<FatNames> fat;
    std::unordered_map<void *, RawFile> files;
    alignas(64) FSARequest request{};
    alignas(64) FSAResponse response{};
    alignas(64) IOSVec vectors[3]{};
    alignas(64) uint8_t sectors[65536]{};
    int lastError = 0;
    int ioctl(unsigned command) {
        return IOS_Ioctl(client, command, &request, sizeof(request), &response, sizeof(response));
    }
    bool read(uint64_t sector, uint32_t count, void *output) {
        if (sector > UINT32_MAX || uint64_t(count) + sector > uint64_t(UINT32_MAX) + 1) return false;
        auto *dest = static_cast<uint8_t *>(output);
        while (count) {
            const uint32_t n = std::min(128u, count);
            request = {}; response = {};
            request.rawRead.blocks_offset = sector; request.rawRead.count = n;
            request.rawRead.size = 512; request.rawRead.device_handle = raw;
            vectors[0].vaddr = &request; vectors[0].len = sizeof(request);
            vectors[1].vaddr = sectors; vectors[1].len = n * 512;
            vectors[2].vaddr = &response; vectors[2].len = sizeof(response);
            lastError = IOS_Ioctlv(client, FSA_COMMAND_RAW_READ, 1, 2, vectors);
            if (lastError < 0) return false;
            std::memcpy(dest, sectors, n * 512);
            dest += n * 512; sector += n; count -= n;
        }
        return true;
    }
    bool relative(const char *input, std::string &path) const {
        if (!input) return false;
        std::string full(input);
        const auto colon = full.find(':');
        if (colon != std::string::npos) {
            const auto prefix = full.substr(0, colon);
            full.erase(0, colon + 1);
            if (prefix == "sd" && full.compare(0, root.size(), root) != 0) full = root + full;
        }
        if (full.compare(0, root.size(), root) != 0 || full.size() <= root.size() || full[root.size()] != '/') return false;
        full.erase(0, root.size() + 1);
        std::vector<std::string> parts;
        for (size_t pos = 0; pos < full.size();) {
            const auto end = full.find('/', pos);
            auto part = full.substr(pos, end == std::string::npos ? end : end - pos);
            if (part == "..") { if (parts.empty()) return false; parts.pop_back(); }
            else if (!part.empty() && part != ".") parts.push_back(part);
            if (end == std::string::npos) break;
            pos = end + 1;
        }
        path.clear(); for (const auto &part : parts) { if (!path.empty()) path += '/'; path += part; }
        return path == "retrou" || path.compare(0, 7, "retrou/") == 0;
    }
    bool romDirectory(const std::string &relative) const {
        return relative == "retrou/roms" || relative.compare(0, 12, "retrou/roms/") == 0;
    }
    void statEntry(const FatName &entry, const std::string &path, struct stat *out) const {
        std::memset(out, 0, sizeof(*out));
        out->st_mode = (entry.directory ? S_IFDIR : S_IFREG) | 0444;
        out->st_size = entry.size; out->st_nlink = 1;
        uint32_t hash = 0; for (unsigned char c : path) hash = hash * 37 + c;
        out->st_ino = hash;
    }
} access;

int pathOpen(_reent *r, void *file, const char *path, int flags, int mode) {
    const std::string redirected = redirectedRomPath(path ? path : ""); path = redirected.c_str();
    if (!hasNonAscii(redirected)) return access.original.open_r(r, file, path, flags, mode);
    std::unique_lock<std::recursive_mutex> lock(access.mutex);
    std::string relative;
    if (!access.fat || !access.fat->ready() || !access.relative(path, relative) || !hasNonAscii(relative))
        return access.original.open_r(r, file, path, flags, mode);
    FatName entry; std::string alias;
    if (!access.fat->lookup(relative, entry, &alias)) { r->_errno = ENOENT; return -1; }
    if (entry.directory) { r->_errno = EISDIR; return -1; }
    // Prefer the existing SD driver for data throughput and its write policy.
    if (!hasNonAscii(alias)) {
        const std::string actual = access.root + "/" + alias;
        const int result = access.original.open_r(r, file, actual.c_str(), flags, mode);
        if (result >= 0) return result;
    }
    if ((flags & O_ACCMODE) != O_RDONLY || (flags & (O_CREAT | O_TRUNC | O_APPEND))) { r->_errno = EROFS; return -1; }
    access.files[file] = {entry, 0};
    return 0;
}
int pathClose(_reent *r, void *file) {
    std::unique_lock<std::recursive_mutex> lock(access.mutex);
    if (access.files.erase(file)) return 0;
    lock.unlock();
    return access.original.close_r(r, file);
}
ssize_t pathRead(_reent *r, void *file, char *out, size_t length) {
    std::unique_lock<std::recursive_mutex> lock(access.mutex);
    const auto found = access.files.find(file);
    if (found == access.files.end()) { lock.unlock(); return access.original.read_r(r, file, out, length); }
    auto &f = found->second;
    const size_t bytes = f.offset >= f.entry.size ? 0 : std::min<uint64_t>(length, f.entry.size - f.offset);
    if (!access.fat->readFile(f.entry, f.offset, bytes, out)) { r->_errno = EIO; return -1; }
    f.offset += bytes; return bytes;
}
ssize_t pathWrite(_reent *r, void *file, const char *data, size_t length) {
    std::unique_lock<std::recursive_mutex> lock(access.mutex);
    if (access.files.count(file)) { r->_errno = EROFS; return -1; }
    lock.unlock();
    return access.original.write_r(r, file, data, length);
}
off_t pathSeek(_reent *r, void *file, off_t offset, int whence) {
    std::unique_lock<std::recursive_mutex> lock(access.mutex);
    const auto found = access.files.find(file);
    if (found == access.files.end()) { lock.unlock(); return access.original.seek_r(r, file, offset, whence); }
    auto &f = found->second;
    const int64_t base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? f.offset : f.entry.size;
    if ((whence != SEEK_SET && whence != SEEK_CUR && whence != SEEK_END) ||
        int64_t(offset) < -base || int64_t(offset) > std::numeric_limits<off_t>::max() - base) { r->_errno = EINVAL; return -1; }
    f.offset = base + offset; return static_cast<off_t>(f.offset);
}
int pathFstat(_reent *r, void *file, struct stat *out) {
    std::unique_lock<std::recursive_mutex> lock(access.mutex);
    const auto found = access.files.find(file);
    if (found == access.files.end()) { lock.unlock(); return access.original.fstat_r(r, file, out); }
    access.statEntry(found->second.entry, "", out); return 0;
}
int pathStat(_reent *r, const char *path, struct stat *out) {
    const std::string redirected = redirectedRomPath(path ? path : ""); path = redirected.c_str();
    if (!hasNonAscii(redirected)) return access.original.stat_r(r, path, out);
    std::lock_guard<std::recursive_mutex> lock(access.mutex);
    std::string relative;
    if (!access.fat || !access.fat->ready() || !access.relative(path, relative) || !hasNonAscii(relative)) return access.original.stat_r(r, path, out);
    FatName entry;
    if (!access.fat->lookup(relative, entry)) { r->_errno = ENOENT; return -1; }
    access.statEntry(entry, relative, out); return 0;
}
DIR_ITER *pathDirOpen(_reent *r, DIR_ITER *dir, const char *path) {
    const std::string redirected = redirectedRomPath(path ? path : ""); path = redirected.c_str();
    if (!hasNonAscii(redirected)) return access.original.diropen_r(r, dir, path);
    std::lock_guard<std::recursive_mutex> lock(access.mutex);
    std::string relative;
    if (!access.fat || !access.fat->ready() || !access.relative(path, relative) || !hasNonAscii(relative))
        return access.original.diropen_r(r, dir, path);
    FatName entry; std::string alias;
    if (!access.fat->lookup(relative, entry, &alias) || !entry.directory || hasNonAscii(alias)) { r->_errno = ENOENT; return nullptr; }
    const auto actual = access.root + "/" + alias;
    return access.original.diropen_r(r, dir, actual.c_str());
}
int pathChdir(_reent *r, const char *path) {
    const auto redirected = redirectedRomPath(path ? path : "");
    return access.original.chdir_r(r, redirected.c_str());
}
int pathSync(_reent *r, void *file) {
    std::unique_lock<std::recursive_mutex> lock(access.mutex);
    if (access.files.count(file)) return 0;
    lock.unlock(); return access.original.fsync_r(r, file);
}
int pathTruncate(_reent *r, void *file, off_t size) {
    std::unique_lock<std::recursive_mutex> lock(access.mutex);
    if (access.files.count(file)) { r->_errno = EROFS; return -1; }
    lock.unlock();
    return access.original.ftruncate_r(r, file, size);
}
int pathFchmod(_reent *r, void *file, mode_t mode) {
    std::unique_lock<std::recursive_mutex> lock(access.mutex);
    if (access.files.count(file)) { r->_errno = EROFS; return -1; }
    lock.unlock();
    return access.original.fchmod_r(r, file, mode);
}
} // namespace

bool installUnicodeRomPaths(const std::string &root, std::string &status) {
    std::lock_guard<std::recursive_mutex> lock(access.mutex);
    if (access.previous) { status = "UTF-8 FAT ya activo"; return true; }
    access.root = root;
    access.client = IOS_Open("/dev/fsa", IOS_OPEN_READWRITE);
    if (access.client >= 0) {
        // Aroma/Tiramisu's existing FSA extension: grant this private client
        // raw-read access. No firmware patch or libmocha dependency is added.
        alignas(64) uint8_t permissions[64]{};
        access.lastError = IOS_Ioctl(access.client, 0x28, permissions, sizeof(permissions), permissions, sizeof(permissions));
        if (access.lastError >= 0) {
            access.request = {}; access.response = {};
            std::strcpy(access.request.rawOpen.path, "/dev/sdcard01");
            access.lastError = access.ioctl(FSA_COMMAND_RAW_OPEN);
            if (access.lastError >= 0) access.raw = access.response.rawOpen.handle;
        }
    } else access.lastError = access.client;
    if (access.raw >= 0) {
        access.fat.reset(new FatNames([](uint64_t sector, uint32_t count, void *out) { return access.read(sector, count, out); }));
        access.device = FindDevice(root.c_str());
        const auto *device = GetDeviceOpTab(root.c_str());
        if (device && (access.device < 3 || access.device >= STD_MAX || devoptab_list[access.device] != device)) {
            access.device = -1;
            for (int i = 3; i < STD_MAX; ++i)
            if (devoptab_list[i] == device) { access.device = i; break; }
        }
        if (access.fat->mount() && access.device >= 0 && device && device->open_r && device->stat_r && device->diropen_r) {
            access.previous = device; access.original = *device; access.overlay = *device;
            auto &v = access.overlay;
            v.open_r = pathOpen; v.close_r = pathClose; v.read_r = pathRead; v.write_r = pathWrite;
            v.seek_r = pathSeek; v.fstat_r = pathFstat; v.stat_r = pathStat; v.lstat_r = pathStat;
            v.diropen_r = pathDirOpen;
            if (v.chdir_r) v.chdir_r = pathChdir;
            if (v.fsync_r) v.fsync_r = pathSync;
            if (v.ftruncate_r) v.ftruncate_r = pathTruncate;
            if (v.fchmod_r) v.fchmod_r = pathFchmod;
            devoptab_list[access.device] = &access.overlay;
            status = "UTF-8 FAT activo: nombres originales, alias SFN y lectura segura";
            return true;
        }
    }
    status = "UTF-8 FAT no disponible; acceso SDK conservado, estado=" + std::to_string(access.lastError);
    shutdownUnicodeRomPaths(); return false;
}
int nativeRomDirectory(const std::string &path, std::vector<RomPathEntry> &entries) {
    std::lock_guard<std::recursive_mutex> lock(access.mutex);
    std::string relative;
    if (!access.fat || !access.fat->ready() || !access.relative(path.c_str(), relative) || !access.romDirectory(relative)) return 0;
    FatName entry; std::vector<FatName> names;
    if (!access.fat->lookup(relative, entry)) return 0;
    if (!entry.directory || !access.fat->directory(entry.cluster, names)) return -1;
    entries.clear(); for (const auto &name : names) entries.push_back({name.name, name.size, name.directory});
    return 1;
}
bool renameRomPath(const std::string &from, const std::string &to, std::string &error) {
    std::lock_guard<std::recursive_mutex> lock(access.mutex);
    struct stat existing{};
    if (::stat(to.c_str(), &existing) == 0) { error = "El destino ya existe"; errno = EEXIST; return false; }
    if (errno != ENOENT) { error = "No se pudo comprobar el destino"; return false; }
    std::string relative, alias;
    FatName entry;
    std::string source;
    if (access.fat && access.fat->ready() && access.relative(from.c_str(), relative) && access.fat->lookup(relative, entry, &alias)) {
        if (!hasNonAscii(alias)) source = access.root + "/" + alias;
        else {
            FSAStat exact{};
            if (FSAGetStat(access.client, from.c_str(), &exact) == FS_ERROR_OK) source = from;
        }
    } else if (!access.previous) {
        struct stat exact{};
        if (::stat(from.c_str(), &exact) == 0) { source = from; entry.directory = S_ISDIR(exact.st_mode); }
    }
    if (source.empty()) { error = "No hay una ruta FAT segura para renombrar; corrige el nombre manualmente"; errno = ENOTSUP; return false; }
    if (!prepareNameChange(from, to, entry.directory)) { error = "No se pudo guardar el registro previo; nombre conservado"; return false; }
    if (access.client >= 0 && FSAFlushVolume(access.client, access.root.c_str()) < 0) { error = "No se pudo confirmar el registro previo en SD; nombre conservado"; return false; }
    if (std::rename(source.c_str(), to.c_str())) { error = std::strerror(errno); return false; }
    // Metadata reads bypass CafeOS's filename codec. Flush its directory update
    // before reading the new LFN/SFN pair; ordinary ROM I/O still uses WUT.
    if (access.client >= 0) FSAFlushVolume(access.client, access.root.c_str());
    if (access.fat) access.fat->mount();
    return true;
}
bool physicalRomPathExists(const std::string &path) {
    std::lock_guard<std::recursive_mutex> lock(access.mutex);
    std::string relative; FatName entry;
    if (access.fat && access.fat->ready() && access.relative(path.c_str(), relative))
        return access.fat->lookup(relative, entry);
    struct stat info{}; return ::stat(path.c_str(), &info) == 0;
}
void shutdownUnicodeRomPaths() {
    std::lock_guard<std::recursive_mutex> lock(access.mutex);
    if (access.previous) { devoptab_list[access.device] = access.previous; access.previous = nullptr; }
    access.files.clear(); access.fat.reset();
    if (access.raw >= 0) {
        access.request = {}; access.response = {}; access.request.rawClose.handle = access.raw;
        access.ioctl(FSA_COMMAND_RAW_CLOSE); access.raw = -1;
    }
    if (access.client >= 0) { IOS_Close(access.client); access.client = -1; }
}
} // namespace retrou
#else
namespace retrou {
bool installUnicodeRomPaths(const std::string &, std::string &status) { status = "Rutas del sistema anfitrion"; return false; }
void shutdownUnicodeRomPaths() {}
int nativeRomDirectory(const std::string &, std::vector<RomPathEntry> &) { return 0; }
bool renameRomPath(const std::string &from, const std::string &to, std::string &error) {
    std::error_code ec;
    const auto source = std::filesystem::u8path(from), target = std::filesystem::u8path(to);
    if (std::filesystem::exists(target, ec)) { error = "El destino ya existe"; errno = EEXIST; return false; }
    if (ec || !prepareNameChange(from, to, std::filesystem::is_directory(source, ec))) { error = "No se pudo preparar el cambio"; return false; }
    std::filesystem::rename(source, target, ec);
    if (ec) { error = ec.message(); return false; }
    return true;
}
bool physicalRomPathExists(const std::string &path) { std::error_code ec; return std::filesystem::exists(std::filesystem::u8path(path), ec); }
}
#endif

namespace retrou { namespace {
std::vector<RomNameChange> changes;
bool prefixPath(const std::string &path, const std::string &prefix, bool directory) {
    if (path.size() < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); ++i) {
        auto fold = [](unsigned char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; };
        if (fold(path[i]) != fold(prefix[i])) return false;
    }
    return path.size() == prefix.size() || (directory && path[prefix.size()] == '/');
}
}
void beginRomNameScan(const std::string &root, const std::string &system) {
    changes.clear(); changeLog = root + "/retrou/config/" + system + "/rom-name-changes.conf";
    journalReady = makeDataDirectory(root + "/retrou/config/" + system);
    if (journalReady) {
        std::ifstream old(changeLog, std::ios::binary | std::ios::ate);
        const bool empty = !old || old.tellg() == std::streampos(0); old.close();
        std::ofstream output(changeLog, std::ios::app);
        if (empty) output << "v1\n";
        output.flush(); journalReady = bool(output);
    }
    std::ifstream input(changeLog); std::string version;
    if (!(input >> version) || version != "v1") { journalReady = false; return; }
    RomNameChange change;
    while (changes.size() < 32768 && input >> std::quoted(change.original) >> std::quoted(change.normalized) >> change.directory) {
        const auto allowed = [&](const std::string &path) { return path.compare(0, root.size() + 13, root + "/retrou/roms/") == 0 && path.find("/../") == std::string::npos; };
        if (allowed(change.original) && allowed(change.normalized) && change.original != change.normalized &&
            !physicalRomPathExists(change.original) && physicalRomPathExists(change.normalized)) {
            bool duplicate = false;
            for (const auto &old : changes) if (old.original == change.original && old.normalized == change.normalized) duplicate = true;
            if (!duplicate) changes.push_back(change);
        }
    }
}
void recordRomNameChange(const RomNameChange &change) {
    for (const auto &old : changes) if (old.original == change.original && old.normalized == change.normalized) return;
    // renameRomPath persists intent before touching the source. After a crash,
    // beginRomNameScan reconciles it against the actual names on the SD.
    changes.push_back(change);
}
const std::vector<RomNameChange> &romNameChanges() { return changes; }
std::string originalRomPath(const std::string &path) {
    std::string result = path;
    for (unsigned pass = 0; pass < 16; ++pass) {
        const RomNameChange *match = nullptr;
        for (const auto &change : changes) if (prefixPath(result, change.normalized, change.directory) &&
            (!match || change.normalized.size() > match->normalized.size())) match = &change;
        if (!match) break;
        const auto old = result; result.replace(0, match->normalized.size(), match->original);
        if (old == result) break;
    }
    return result;
}
std::string redirectedRomPath(const std::string &path) {
    std::string result = path;
    for (char &c : result) if (c == '\\') c = '/';
    if (!hasNonAscii(result)) return result;
#ifdef __wiiu__
    const std::string input = result;
    const auto colon = result.find(':');
    if (colon != std::string::npos) {
        const auto device = result.substr(0, colon);
        result.erase(0, colon + 1);
        if (device == "sd" && result.compare(0, access.root.size(), access.root) != 0) result = access.root + result;
    } else if (!result.empty() && result.front() != '/') {
        char current[FS_MAX_PATH + 1]{};
        if (getcwd(current, sizeof(current))) result = std::string(current) + "/" + result;
    }
    std::string canonical;
    if (access.relative(result.c_str(), canonical)) result = access.root + "/" + canonical;
    bool changed = false;
#endif
    for (unsigned pass = 0; pass < 16; ++pass) {
        const RomNameChange *match = nullptr;
        for (const auto &change : changes) if (prefixPath(result, change.original, change.directory) &&
            (!match || change.original.size() > match->original.size())) match = &change;
        if (!match) break;
        const auto old = result; result.replace(0, match->original.size(), match->normalized);
        if (old == result) break;
#ifdef __wiiu__
        changed = true;
#endif
    }
#ifdef __wiiu__
    if (!changed) return input;
#endif
    return result;
}
}
