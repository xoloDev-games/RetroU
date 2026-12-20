#pragma once
#include <cstddef>
#include <fstream>
#include <limits>
#include <ostream>
#include <string>

namespace retrou {
inline bool writeStateBuffer(std::ostream &out, const void *data, size_t size)
{
    if (!data || !size || size > static_cast<size_t>(std::numeric_limits<std::streamsize>::max())) return false;
    out.write(static_cast<const char *>(data), static_cast<std::streamsize>(size));
    out.flush();
    return bool(out);
}
inline bool writeStateFile(const std::string &path, const void *data, size_t size)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    const bool written = writeStateBuffer(out, data, size);
    out.close();
    return written && !out.fail();
}
}
