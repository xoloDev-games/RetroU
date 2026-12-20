#pragma once
// Native Windows test shim only; the Wii U build uses newlib dirent.h.
#include <filesystem>
#include <vector>
#include <string>
#include <cstring>
#include <sys/stat.h>
#ifndef S_ISDIR
#define S_ISDIR(mode) (((mode) & _S_IFMT) == _S_IFDIR)
#define S_ISREG(mode) (((mode) & _S_IFMT) == _S_IFREG)
#endif
#define _DIRENT_HAVE_D_STAT 1
struct dirent { char d_name[1024]; struct stat d_stat{}; };
struct DIR { std::vector<std::filesystem::directory_entry> entries; size_t index = 0; dirent current{}; };
inline DIR *opendir(const char *path) {
    std::error_code error;
    if (!std::filesystem::is_directory(path, error)) return nullptr;
    auto *dir = new DIR;
    for (const auto &entry : std::filesystem::directory_iterator(path, error)) dir->entries.push_back(entry);
    return dir;
}
inline dirent *readdir(DIR *dir) {
    if (dir->index == dir->entries.size()) return nullptr;
    const auto &entry = dir->entries[dir->index++];
    strncpy_s(dir->current.d_name, entry.path().filename().u8string().c_str(), _TRUNCATE);
    dir->current.d_stat = {};
    dir->current.d_stat.st_mode = entry.is_directory() ? _S_IFDIR : _S_IFREG;
    if (entry.is_regular_file()) dir->current.d_stat.st_size = static_cast<decltype(dir->current.d_stat.st_size)>(entry.file_size());
    return &dir->current;
}
inline void closedir(DIR *dir) { delete dir; }
