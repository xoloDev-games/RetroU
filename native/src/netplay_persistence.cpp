/*
 * netplay_persistence.cpp - Fase 3 persistencia online
 */

#include "netplay_persistence.hpp"
#include "rom_settings.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>

namespace retrou {
namespace netplay_persistence {

std::string gameKey(const std::string &contentHash)
{
    if (contentHash.size() < 16) {
        return contentHash;
    }
    return contentHash.substr(0, 16);
}

std::string onlineSaveDirectory(const std::string &sdRoot,
                                const std::string &system,
                                const std::string &contentHash)
{
    return sdRoot + "/retrou/saves/" + system + "/online/" +
           gameKey(contentHash);
}

std::string onlineConfigDirectory(const std::string &sdRoot,
                                  const std::string &system,
                                  const std::string &contentHash)
{
    return sdRoot + "/retrou/config/" + system + "/online/" +
           gameKey(contentHash);
}

std::string onlineProfilePath(const std::string &sdRoot,
                              const std::string &system,
                              const std::string &contentHash)
{
    return onlineConfigDirectory(sdRoot, system, contentHash) + "/profile.conf";
}

std::string sramFileName(const std::string &romPath)
{
    std::string name = romPath;
    const size_t slash = name.find_last_of("/\\");
    if (slash != std::string::npos) {
        name = name.substr(slash + 1);
    }
    const size_t dot = name.find_last_of('.');
    if (dot != std::string::npos) {
        name = name.substr(0, dot);
    }
    return name + ".srm";
}

bool readFile(const std::string &path, std::string &out)
{
    out.clear();
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    out.assign((std::istreambuf_iterator<char>(in)),
               std::istreambuf_iterator<char>());
    return true;
}

void rotateBackups(const std::string &path, int keep)
{
    if (keep < 1) {
        return;
    }
    for (int i = keep - 1; i >= 1; --i) {
        const std::string from = path + ".bak." + std::to_string(i);
        const std::string to = path + ".bak." + std::to_string(i + 1);
        std::remove(to.c_str());
        std::rename(from.c_str(), to.c_str());
    }
    const std::string first = path + ".bak.1";
    std::remove(first.c_str());
    std::rename(path.c_str(), first.c_str());
}

bool writeFileAtomic(const std::string &path, const uint8_t *data, size_t len,
                     bool rotate, std::string *error)
{
    if (error) {
        error->clear();
    }
    if (path.empty() || (!data && len > 0)) {
        if (error) {
            *error = "ruta o datos invalidos";
        }
        return false;
    }
    const size_t slash = path.find_last_of('/');
    if (slash != std::string::npos &&
        !makeDataDirectory(path.substr(0, slash))) {
        if (error) {
            *error = "no se pudo crear el directorio";
        }
        return false;
    }
    const std::string temp = path + ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) {
            if (error) {
                *error = "no se pudo abrir el temporal";
            }
            return false;
        }
        if (len > 0) {
            out.write(reinterpret_cast<const char *>(data),
                      static_cast<std::streamsize>(len));
        }
        out.flush();
        if (!out) {
            if (error) {
                *error = "no se pudo escribir el temporal";
            }
            std::remove(temp.c_str());
            return false;
        }
        out.close();
        if (!out) {
            if (error) {
                *error = "no se pudo cerrar el temporal";
            }
            std::remove(temp.c_str());
            return false;
        }
    }
    if (rotate) {
        rotateBackups(path);
        if (std::rename(temp.c_str(), path.c_str()) != 0) {
            if (error) {
                *error = "no se pudo reemplazar el destino";
            }
            std::remove(temp.c_str());
            /* Intenta restaurar el respaldo mas reciente. */
            std::rename((path + ".bak.1").c_str(), path.c_str());
            return false;
        }
        return true;
    }
    if (std::rename(temp.c_str(), path.c_str()) != 0) {
        const std::string backup = path + ".bak";
        std::remove(backup.c_str());
        if (std::rename(path.c_str(), backup.c_str()) == 0) {
            if (std::rename(temp.c_str(), path.c_str()) != 0) {
                std::rename(backup.c_str(), path.c_str());
                std::remove(temp.c_str());
                if (error) {
                    *error = "no se pudo reemplazar el destino";
                }
                return false;
            }
            std::remove(backup.c_str());
            return true;
        }
        if (std::rename(temp.c_str(), path.c_str()) == 0) {
            return true;
        }
        std::remove(temp.c_str());
        if (error) {
            *error = "no se pudo reemplazar el destino";
        }
        return false;
    }
    return true;
}

bool writeFileAtomic(const std::string &path, const uint8_t *data, size_t len,
                     bool rotate)
{
    return writeFileAtomic(path, data, len, rotate, nullptr);
}

bool copyFileAtomic(const std::string &source, const std::string &dest,
                    bool rotate, std::string *error)
{
    std::string bytes;
    if (!readFile(source, bytes)) {
        if (error) {
            *error = "no se pudo leer el origen";
        }
        return false;
    }
    return writeFileAtomic(dest,
                           reinterpret_cast<const uint8_t *>(bytes.data()),
                           bytes.size(), rotate, error);
}

uint64_t hashBytes(const void *data, size_t len)
{
    const uint8_t *bytes = static_cast<const uint8_t *>(data);
    uint64_t hash = UINT64_C(14695981039346656037);
    if (!bytes) {
        return hash;
    }
    for (size_t i = 0; i < len; ++i) {
        hash ^= bytes[i];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

AsyncSramWriter::AsyncSramWriter() = default;

AsyncSramWriter::~AsyncSramWriter()
{
    stop();
}

void AsyncSramWriter::start(const std::string &path)
{
    stop();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        path_ = path;
        pending_.clear();
        pending_.reserve(131072);
        writeBuffer_.clear();
        writeBuffer_.reserve(131072);
        pendingValid_ = false;
        writing_ = false;
        stopping_ = false;
        lastOk_.store(true);
        lastError_.clear();
    }
    thread_ = std::thread(&AsyncSramWriter::worker, this);
}

void AsyncSramWriter::submit(const void *data, size_t len)
{
    if (!data || len == 0) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_ || !thread_.joinable()) {
            return;
        }
        if (pending_.capacity() < len) {
            pending_.reserve(len);
        }
        pending_.resize(len);
        memcpy(pending_.data(), data, len);
        pendingValid_ = true;
        busy_.store(true);
    }
    cv_.notify_one();
}

bool AsyncSramWriter::flush()
{
    std::unique_lock<std::mutex> lock(mutex_);
    cv_.notify_one();
    cv_.wait(lock, [this] { return !pendingValid_ && !writing_; });
    return lastOk_.load();
}

void AsyncSramWriter::stop()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
    }
    busy_.store(false);
}

void AsyncSramWriter::worker()
{
    for (;;) {
        std::string path;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] {
                return stopping_ || pendingValid_;
            });
            if (stopping_ && !pendingValid_) {
                break;
            }
            const size_t len = pending_.size();
            if (writeBuffer_.capacity() < len) {
                writeBuffer_.reserve(len);
            }
            writeBuffer_.resize(len);
            if (len > 0) {
                memcpy(writeBuffer_.data(), pending_.data(), len);
            }
            pendingValid_ = false;
            writing_ = true;
            path = path_;
        }
        std::string error;
        const bool ok = writeFileAtomic(path, writeBuffer_.data(),
                                        writeBuffer_.size(), true, &error);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            writing_ = false;
            lastOk_.store(ok);
            lastError_ = error;
            busy_.store(pendingValid_);
        }
        cv_.notify_all();
    }
}

std::string AsyncSramWriter::lastError() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return lastError_;
}

} /* namespace netplay_persistence */
} /* namespace retrou */
