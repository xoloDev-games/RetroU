/*
 * netplay_persistence.hpp - Fase 3 persistencia online
 *
 * Directorios online separados de los datos locales, escritura atomica con
 * respaldo rotativo (3 copias), copia segura de SRAM y escritor asincrono
 * para checkpoints.
 */

#ifndef RETROU_NETPLAY_PERSISTENCE_HPP
#define RETROU_NETPLAY_PERSISTENCE_HPP

#include <stddef.h>
#include <stdint.h>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace retrou {
namespace netplay_persistence {

constexpr int kBackupCopies = 3;

/* Clave corta y estable del juego a partir del hash SHA-256 del contenido. */
std::string gameKey(const std::string &contentHash);

/* Rutas online separadas para SRAM y configuracion/perfil. */
std::string onlineSaveDirectory(const std::string &sdRoot,
                                const std::string &system,
                                const std::string &contentHash);
std::string onlineConfigDirectory(const std::string &sdRoot,
                                  const std::string &system,
                                  const std::string &contentHash);
std::string onlineProfilePath(const std::string &sdRoot,
                              const std::string &system,
                              const std::string &contentHash);

/* Nombre del archivo SRAM que usa RplCore a partir de la ruta de la ROM. */
std::string sramFileName(const std::string &romPath);

bool readFile(const std::string &path, std::string &out);

/* Rota path -> path.bak.1 .. path.bak.3 y elimina la copia mas antigua. */
void rotateBackups(const std::string &path, int keep = kBackupCopies);

/*
 * Escritura atomica: temporal, flush, cierre, rotacion opcional del destino
 * y reemplazo. Devuelve false sin dejar el temporal si algo falla.
 */
bool writeFileAtomic(const std::string &path, const uint8_t *data, size_t len,
                     bool rotate, std::string *error);
bool writeFileAtomic(const std::string &path, const uint8_t *data, size_t len,
                     bool rotate);

bool copyFileAtomic(const std::string &source, const std::string &dest,
                    bool rotate, std::string *error);

/* Hash rapido para detectar cambios de SRAM. */
uint64_t hashBytes(const void *data, size_t len);

/*
 * Escritor en segundo plano: submit copia la ultima SRAM pendiente y el hilo
 * la escribe de forma atomica; flush espera a que termine la escritura.
 */
class AsyncSramWriter {
public:
    AsyncSramWriter();
    ~AsyncSramWriter();
    AsyncSramWriter(const AsyncSramWriter &) = delete;
    AsyncSramWriter &operator=(const AsyncSramWriter &) = delete;

    void start(const std::string &path);
    void submit(const void *data, size_t len);
    bool flush();
    void stop();
    bool busy() const { return busy_.load(); }
    bool lastOk() const { return lastOk_.load(); }
    std::string lastError() const;

private:
    void worker();
    std::string path_;
    std::thread thread_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<uint8_t> pending_;
    std::vector<uint8_t> writeBuffer_;
    bool pendingValid_ = false;
    bool writing_ = false;
    bool stopping_ = false;
    std::atomic<bool> busy_{false};
    std::atomic<bool> lastOk_{true};
    std::string lastError_;
};

} /* namespace netplay_persistence */
} /* namespace retrou */

#endif /* RETROU_NETPLAY_PERSISTENCE_HPP */
