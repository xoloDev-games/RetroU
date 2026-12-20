#pragma once

#include <cerrno>
#include <string>
#include <sys/stat.h>

#if defined(_WIN32) && !defined(__MSYS__) && !defined(__CYGWIN__)
#include <direct.h>
#endif

namespace retrou {
inline bool isDataDirectory(const struct stat &info)
{
#if defined(_MSC_VER)
    return (info.st_mode & _S_IFMT) == _S_IFDIR;
#else
    return S_ISDIR(info.st_mode);
#endif
}

inline bool dataDirectoryExists(const std::string &path)
{
    struct stat info{};
    return stat(path.c_str(), &info) == 0 && isDataDirectory(info);
}

inline bool ensureDataDirectory(const std::string &path)
{
#if defined(_WIN32) && !defined(__MSYS__) && !defined(__CYGWIN__)
    if (_mkdir(path.c_str()) == 0) return true;
#else
    if (mkdir(path.c_str(), 0777) == 0) return true;
#endif
    return errno == EEXIST && dataDirectoryExists(path);
}

inline std::string logDirectory(const std::string &mount, const std::string &system)
{
    const std::string base = mount + "/retrou/logs/";
    return base + (system == "atari" ? "atari2600" : system);
}

inline bool ensureLogDirectory(const std::string &mount, const std::string &system)
{
    const std::string base = mount + "/retrou";
    return ensureDataDirectory(base) && ensureDataDirectory(base + "/logs") &&
           ensureDataDirectory(logDirectory(mount, system));
}

inline std::string &appLogDirectory()
{
    static std::string directory;
    return directory;
}
}
