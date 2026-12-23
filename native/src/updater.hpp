#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace retrou::update {
inline constexpr const char *buildVersion = "0.11.0";
struct App { const char *id, *name, *folder; };
const std::vector<App> &apps();
struct Installed { int app; bool wuhb, rpx; };
std::vector<Installed> installedApps(const std::string &root);
// Asset individual de un release (p. ej. RetroNESU.wuhb / RetroNESU.rpx).
struct Asset { bool present = false; std::string name, url, sha256; uint64_t bytes = 0; };
struct AppAssets { Asset wuhb, rpx; };
struct Release {
    std::string version, url, sha256;
    uint64_t bytes = 0;
    std::vector<AppAssets> apps; // mismo orden que apps()
};
// Aplicacion pedida para instalar/actualizar archivo por archivo.
struct AppRequest { int app = -1; bool wuhb = false, rpx = false; };
bool newer(const std::string &remote, const std::string &local);
bool parseRelease(const std::string &json, Release &release, std::string &error);
using Progress = std::function<bool(uint64_t, uint64_t)>;
using Download = std::function<bool(const std::string &, const std::string &, uint64_t, Progress, std::string &)>;
bool download(const std::string &url, const std::string &path, uint64_t limit, Progress progress, std::string &error);
bool recover(const std::string &root, std::string &error);
bool install(const std::string &root, const std::string &zip, const Release &release,
             const std::vector<Installed> &targets, Progress progress, std::string &error);
// Instala un .wuhb/.rpx ya descargado y verificado por SHA-256 con el mismo
// diario transaccional que install(); actualiza installed-versions.conf.
bool installFile(const std::string &root, const std::string &source, int app, bool wuhb,
                 const std::string &sha256, const std::string &version,
                 Progress progress, std::string &error);
enum class State { Idle, Checking, Available, Current, Downloading, Installing, Complete, Failed };
struct Status { State state = State::Idle; Release release; std::string message; uint64_t done = 0, total = 0; };
class Service {
public:
    Service(std::string root, std::string app, Download transport = download);
    ~Service();
    void check();
    void apply(int newApp = -1);
    void applyApps(const std::vector<AppRequest> &selection);
    Status status() const;
    void dismiss();
    void stop();
private:
    std::string root_, app_;
    Download transport_;
    std::thread worker_;
    std::atomic<bool> cancel_{false};
    mutable std::mutex mutex_;
    Status status_;
    void set(State state, std::string message);
    bool fetchRelease(Release &release, std::string &error);
};
}
