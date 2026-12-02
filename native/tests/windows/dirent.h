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
struct dirent { char d_name[1024]; };
struct DIR { std::vector<std::string> entries; size_t index = 0; dirent current{}; };
inline DIR *opendir(const char *path) {
    std::error_code error;
    if (!std::filesystem::is_directory(path, error)) return nullptr;
    auto *dir = new DIR;
    for (const auto &entry : std::filesystem::directory_iterator(path, error)) dir->entries.push_back(entry.path().filename().string());
    return dir;
}
inline dirent *readdir(DIR *dir) {
    if (dir->index == dir->entries.size()) return nullptr;
    strncpy_s(dir->current.d_name, dir->entries[dir->index++].c_str(), _TRUNCATE);
    return &dir->current;
}
inline void closedir(DIR *dir) { delete dir; }
