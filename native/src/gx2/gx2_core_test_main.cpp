#if !defined(RETROU_N64_ENGINE) && !defined(RETROU_MSX) && !defined(RETROU_ATARI_MULTI)
#define RETROU_VIDEO_FILTERS 1
#endif
#include "atari_family.hpp"
#include "n64/state_feedback.hpp"
#include "action_mapping.hpp"
#include "gx2/gx2_renderer.hpp"
#include "gx2/gx2_text.hpp"
#include "gx2/gx2_image.hpp"
#include "gx2/retrou_data.hpp"
#include "asset_names.hpp"
#include "retrou_assets.hpp"
#include "retrou_bios.hpp"
#include "rpl_core.hpp"
#ifdef RETROU_NETPLAY
#include "netplay.hpp"
#include "netplay_session.hpp"
#include "netplay_identity.hpp"
#include "netplay_profile.hpp"
#include "netplay_persistence.hpp"
#include "netplay_nat.hpp"
#include "netplay_multi_session.hpp"
#include "netplay_socket_lib.hpp"
#include <functional>
#include <map>
#endif
#include "wpad_input.hpp"
#include "rom_settings.hpp"
#include "rom_paths.hpp"
#include "retrou_paths.hpp"
#include "updater.hpp"
#include "retrou_log_rotation.h"
#include "msx_keyboard.hpp"
#include "frame_pixel.hpp"
#include "search_fold.hpp"
#include "atari_controls.hpp"
#ifdef RETROU_N64_ENGINE
#include "n64/n64_frontend_core.hpp"
#include "n64/n64_migration.hpp"
#include "n64/n64_video.h"
#include "n64/cheat_panel.hpp"
#include "n64/graphics_profiles.hpp"
using FrontendCore = N64FrontendCore;
#else
#include "libretro_cheat_panel.hpp"
using FrontendCore = retrou::RplCore;
#endif

static std::atomic<unsigned> g_coreSubstage{0};
#ifdef RETROU_NETPLAY
static uint8_t g_netplaySramBuffer[131072];
#endif

#include <SDL.h>
#include <atomic>
#include <coreinit/debug.h>
#include <coreinit/time.h>
#include <coreinit/foreground.h>
#include <coreinit/memexpheap.h>
#include <coreinit/memheap.h>
#include <coreinit/systeminfo.h>
#include <coreinit/thread.h>
#include <libretro.h>
#include <png.h>
#include <padscore/wpad.h>
#include <proc_ui/procui.h>
#include <sysapp/launch.h>
#include <thread>
#include <vpad/input.h>
#include <gx2/event.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <vector>

// GX2 frontend per console: library grid with covers/focus, favorites, and a
// sidebar. A launches, B returns, X toggles favorite, Plus opens settings.

extern const unsigned char _binary_ui_ttf_start[];
extern const unsigned char _binary_ui_ttf_end[];
extern const unsigned char _binary_icon_png_start[];
extern const unsigned char _binary_icon_png_end[];

// CTRL-3: imagen del mando de la consola (assets/controles/<system>.png,
// incrustada con objcopy). RETROU_PAD_PNG lo define CMake por consola.
#ifndef RETROU_PAD_PNG
#define RETROU_PAD_PNG nes
#endif
#define RETROU_PAD_START1(name) _binary_##name##_png_start
#define RETROU_PAD_START(name) RETROU_PAD_START1(name)
#define RETROU_PAD_END1(name) _binary_##name##_png_end
#define RETROU_PAD_END(name) RETROU_PAD_END1(name)
extern const unsigned char RETROU_PAD_START(RETROU_PAD_PNG)[];
extern const unsigned char RETROU_PAD_END(RETROU_PAD_PNG)[];
// CTRL-IMG-1: ilustraciones por tipo de mando (assets/controles/pad_*.png).
extern const unsigned char _binary_pad_gamepad_png_start[];
extern const unsigned char _binary_pad_gamepad_png_end[];
extern const unsigned char _binary_pad_classic_png_start[];
extern const unsigned char _binary_pad_classic_png_end[];
extern const unsigned char _binary_pad_pro_png_start[];
extern const unsigned char _binary_pad_pro_png_end[];
extern const unsigned char _binary_pad_wiimote_png_start[];
extern const unsigned char _binary_pad_wiimote_png_end[];
extern const unsigned char _binary_pad_nunchuk_png_start[];
extern const unsigned char _binary_pad_nunchuk_png_end[];

using namespace retrou;
using namespace retrou::gx2;

#ifndef RETROU_CORE_SYSTEM
#define RETROU_CORE_SYSTEM "nes"
#endif
#ifndef RETROU_CORE_LABEL
#define RETROU_CORE_LABEL "NES"
#endif

static std::string &bootLogDirectory = appLogDirectory();
static std::string pendingBootLog;
static std::mutex bootLogMutex;
/* Rol de red de esta instancia: 0 = desconocido (aun en biblioteca/menu),
 * 1 = anfitrion, 2 = invitado. Dos Cemu en el mismo PC comparten la SD, asi
 * que en cuanto se conoce el rol todo lo que escribe la app va a archivos
 * propios del rol con prefijo de tiempo y [H]/[G]; el log compartido
 * retrou_rpx.log solo conserva el arranque previo al rol. */
static std::atomic<int> g_logRole{0};

static const char *roleTag(int role) { return role == 1 ? "[H]" : (role == 2 ? "[G]" : "[?]"); }

static void setBootLogRole(bool host)
{
    const int role = host ? 1 : 2;
    const int prev = g_logRole.exchange(role);
    if (prev == role) return;
    std::lock_guard<std::mutex> logLock(bootLogMutex);
    if (bootLogDirectory.empty()) return;
    const char *suffix = host ? "_host" : "_guest";
    std::ofstream out(bootLogDirectory + "/retrou_rpx" + suffix + ".log", std::ios::app);
    if (out) {
        out << "t=" << SDL_GetTicks() << " " << roleTag(role)
            << " ===== rol=" << (host ? "host" : "guest")
            << " (logs separados: retronet" << suffix << ".log, retrou_rpx" << suffix
            << ".log, retrou_ui" << suffix << ".log) =====\n";
    }
}

static void bootLog(const char *stage)
{
    std::lock_guard<std::mutex> logLock(bootLogMutex);
    const std::string line = std::string("GX2 boot " RETROU_CORE_SYSTEM ": ") + stage + "\n";
    if (bootLogDirectory.empty()) {
        if (pendingBootLog.size() + line.size() <= 8192) pendingBootLog += line;
        OSReport("%s", line.c_str());
        return;
    }
    const int role = g_logRole.load(std::memory_order_relaxed);
    if (role == 0) {
        std::ofstream out(bootLogDirectory + "/retrou_rpx.log", std::ios::app);
        if (out) out << line;
    } else {
        std::ofstream out(bootLogDirectory + (role == 1 ? "/retrou_rpx_host.log"
                                                        : "/retrou_rpx_guest.log"),
                          std::ios::app);
        if (out) out << "t=" << SDL_GetTicks() << " " << roleTag(role) << " " << line;
    }
}

#ifdef RETROU_RETRONET
/* Log de red RetroNet en archivo propio por rol (host/guest) para que dos
 * instancias en el mismo PC no se pisen las lineas al compartir SD. */
static void netplayBridgeLog(const char *message)
{
    if (!message) return;
    std::lock_guard<std::mutex> logLock(bootLogMutex);
    const bool host = message[0] == 'H';
    if (bootLogDirectory.empty()) return;
    std::ofstream out(bootLogDirectory + (host ? "/retronet_host.log" : "/retronet_guest.log"),
                      std::ios::app);
    if (out) out << "t=" << SDL_GetTicks() << " " << message << "\n";
}
#endif

static void startAppLogs(const std::string &mount)
{
    if (!ensureLogDirectory(mount, RETROU_CORE_SYSTEM)) return;
    bootLogDirectory = logDirectory(mount, RETROU_CORE_SYSTEM);
    for (const char *name : {"retrou_rpx.log", "retrou_scan.log", "retrou_ui.log", "retrou_rpl.log",
                             "retrou_rpx_host.log", "retrou_rpx_guest.log",
                             "retrou_ui_host.log", "retrou_ui_guest.log"})
        retrou_rotate_log((bootLogDirectory + "/" + name).c_str());
    std::ofstream out(bootLogDirectory + "/retrou_rpx.log", std::ios::app);
    if (out) out << pendingBootLog;
    pendingBootLog.clear();
}

#ifdef RETROU_NETPLAY
static retrou::RplCore *g_netplayCore = nullptr;

static void netplayCoreRunCb()
{
    g_coreSubstage.store(110u, std::memory_order_relaxed);
    if (g_netplayCore) g_netplayCore->runFrame();
}

static void netplayCoreResetCb()
{
    g_coreSubstage.store(118u, std::memory_order_relaxed);
    if (g_netplayCore) g_netplayCore->resetGame();
}

static size_t netplaySerializeSizeCb()
{
    return g_netplayCore ? g_netplayCore->netplaySerializeSize() : 0;
}

static bool netplaySerializeCb(void *data, size_t size)
{
    g_coreSubstage.store(114u, std::memory_order_relaxed);
    return g_netplayCore && g_netplayCore->netplaySerialize(data, size);
}

static bool netplayUnserializeCb(const void *data, size_t size)
{
    g_coreSubstage.store(115u, std::memory_order_relaxed);
    return g_netplayCore && g_netplayCore->netplayUnserialize(data, size);
}

static uint32_t netplayStateHashCb()
{
    g_coreSubstage.store(113u, std::memory_order_relaxed);
    return g_netplayCore ? g_netplayCore->netplayStateHash() : 0;
}

static netplay_input netplayNeutralInput()
{
    netplay_input input;
    memset(&input, 0, sizeof(input));
    input.device = 1;
    return input;
}

static bool g_netplayClientMenuOpen = false;

static netplay_input netplayGetInputCb()
{
    g_coreSubstage.store(111u, std::memory_order_relaxed);
    if (g_netplayClientMenuOpen || !g_netplayCore) {
        return netplayNeutralInput();
    }
    return g_netplayCore->captureNetplayInput();
}

static void netplaySetInputCb(const netplay_input *local, const netplay_input *remote,
                              bool repeating)
{
    g_coreSubstage.store(112u, std::memory_order_relaxed);
    if (g_netplayCore) g_netplayCore->setNetplayInput(local, remote, repeating);
}

static void netplaySessionLogCb(const char *message)
{
    if (message) {
        bootLog((std::string("netplay_session ") + message).c_str());
    }
}

static netplay_fingerprint g_netplayFingerprint;
static bool g_netplayFingerprintValid = false;
static bool g_netplayPreflightMode = false;
static std::string g_netplaySnapPaths[4];
static std::map<std::string, std::string> g_netplayProfileValues;
static std::string g_netplayContentHash;
static std::string g_netplayOnlineSaveDir;
static std::string g_netplayOnlineProfilePath;
static std::string g_netplayLocalSaveDir;
static std::string g_netplayLocalSramPath;
static std::string g_netplayOnlineSramPath;

static bool netplayGetFingerprintCb(netplay_fingerprint *out)
{
    if (!out || !g_netplayFingerprintValid) {
        return false;
    }
    *out = g_netplayFingerprint;
    return true;
}

static void netplaySetProfileCheatCodes(const std::vector<std::string> &codes)
{
    for (auto it = g_netplayProfileValues.begin();
         it != g_netplayProfileValues.end();) {
        if (it->first.compare(0, 6, "cheat.") == 0) {
            it = g_netplayProfileValues.erase(it);
        } else {
            ++it;
        }
    }
    const std::string baseSerialized =
        retrou::netplay_profile::serialize(g_netplayProfileValues);
    const size_t baseSize = baseSerialized.size();
    size_t budget = baseSize < retrou::netplay_profile::kMaxSerializedSize
                        ? retrou::netplay_profile::kMaxSerializedSize - baseSize
                        : 0;
    size_t index = 0;
    for (const auto &code : codes) {
        if (code.empty() || code.size() > 1024) continue;
        const std::string key = "cheat." + std::to_string(index);
        const size_t need = key.size() + 1 + code.size() + 1;
        if (need > budget) break;
        g_netplayProfileValues[key] = code;
        budget -= need;
        ++index;
    }
}

static void netplayApplyProfileCheats()
{
    if (!g_netplayCore) return;
    g_netplayCore->cheatReset();
    unsigned index = 0;
    for (const auto &entry : g_netplayProfileValues) {
        if (entry.first.compare(0, 6, "cheat.") != 0) continue;
        if (entry.second.empty() || entry.second.size() > 4096) continue;
        g_netplayCore->cheatSet(index++, true, entry.second.c_str());
    }
}

static std::map<std::string, std::string> netplayProfileCoreOptions(
    const std::map<std::string, std::string> &profile)
{
    std::map<std::string, std::string> result;
    for (const auto &entry : profile) {
        if (entry.first.compare(0, 6, "cheat.") != 0) {
            result[entry.first] = entry.second;
        }
    }
    return result;
}

static bool netplayGetProfileCb(uint8_t *out, size_t out_cap, size_t *out_len)
{
    g_coreSubstage.store(117u, std::memory_order_relaxed);
    if (!out || !out_len) {
        return false;
    }
    const std::string serialized = netplay_profile::serialize(g_netplayProfileValues);
    if (serialized.size() > out_cap) {
        bootLog("netplay_profile_serialize_too_large");
        return false;
    }
    if (!serialized.empty()) {
        memcpy(out, serialized.data(), serialized.size());
    }
    *out_len = serialized.size();
    return true;
}

static bool netplayApplyProfileCb(const uint8_t *data, size_t len)
{
    std::map<std::string, std::string> hostProfile;
    if (!netplay_profile::parse(data, len, hostProfile)) {
        bootLog("netplay_profile_parse_failed");
        return false;
    }
    if (g_netplayPreflightMode) {
        bootLog(("netplay_preflight_profile_received bytes=" +
                 std::to_string(len)).c_str());
        return true;
    }
    const std::string serialized = netplay_profile::serialize(hostProfile);
    std::string error;
    if (!g_netplayOnlineProfilePath.empty() &&
        !netplay_profile::saveOnline(g_netplayOnlineProfilePath, serialized,
                                     &error)) {
        bootLog(("netplay_profile_save_failed " + error).c_str());
        return false;
    }
    g_netplayProfileValues = hostProfile;
    if (g_netplayCore) {
        g_netplayCore->coreOptions().setValues(netplayProfileCoreOptions(hostProfile));
        netplayApplyProfileCheats();
    }
    bootLog(("netplay_online_profile_saved path=" + g_netplayOnlineProfilePath +
             " options=" + std::to_string(hostProfile.size())).c_str());
    return true;
}

static bool netplayApplySharedStateCb(const uint8_t *data, size_t len,
                                      uint8_t slot, uint8_t action)
{
    g_coreSubstage.store(116u, std::memory_order_relaxed);
    if (!g_netplayCore || !data || len == 0 || slot >= 4 ||
        g_netplaySnapPaths[slot].empty()) {
        return false;
    }
    if (!g_netplayCore->netplayUnserialize(data, len)) {
        bootLog("netplay_shared_state_unserialize_failed");
        return false;
    }
    std::ofstream out(g_netplaySnapPaths[slot],
                      std::ios::binary | std::ios::trunc);
    if (!out) {
        bootLog("netplay_shared_state_file_failed");
        return false;
    }
    out.write(reinterpret_cast<const char *>(data),
              static_cast<std::streamsize>(len));
    out.flush();
    if (!out) {
        bootLog("netplay_shared_state_file_failed");
        return false;
    }
    out.close();
    bootLog(("netplay_shared_state_applied action=" + std::to_string(action) +
             " slot=" + std::to_string(slot) + " bytes=" +
             std::to_string(len)).c_str());
    return true;
}
#endif

static bool saveFrameThumbnail(const FrontendCore &core, const std::string &path)
{
    if (!core.hasFrame()) return false;
    constexpr int width = 160, height = 120;
    const int sourceW = static_cast<int>(core.frameWidth());
    const int sourceH = static_cast<int>(core.frameHeight());
    const auto *source = static_cast<const uint8_t *>(core.frameData());
    std::vector<uint8_t> pixels(width * height * 4);
    for (int y = 0; y < height; ++y) {
        const uint8_t *row = source + static_cast<size_t>(y * sourceH / height) * core.framePitch();
        for (int x = 0; x < width; ++x) {
            const int sx = x * sourceW / width;
            uint8_t *dst = &pixels[(y * width + x) * 4];
            if (core.pixelFormat() == RETRO_PIXEL_FORMAT_RGB565) {
                const uint16_t value = reinterpret_cast<const uint16_t *>(row)[sx];
                dst[0] = static_cast<uint8_t>(((value >> 11) & 31) * 255 / 31);
                dst[1] = static_cast<uint8_t>(((value >> 5) & 63) * 255 / 63);
                dst[2] = static_cast<uint8_t>((value & 31) * 255 / 31);
            } else {
                xrgb8888ToRgba(row + static_cast<size_t>(sx) * 4, dst);
            }
            dst[3] = 255;
        }
    }
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    image.width = width;
    image.height = height;
    image.format = PNG_FORMAT_RGBA;
    return png_image_write_to_file(&image, path.c_str(), 0, pixels.data(), 0, nullptr) != 0;
}

static Texture makeCover(uint8_t r0, uint8_t g0, uint8_t b0,
                         uint8_t r1, uint8_t g1, uint8_t b1)
{
    constexpr int w = 96, h = 128;
    std::vector<uint8_t> px(static_cast<size_t>(w) * h * 4);
    for (int y = 0; y < h; ++y) {
        const float t = static_cast<float>(y) / (h - 1);
        for (int x = 0; x < w; ++x) {
            uint8_t *p = &px[(static_cast<size_t>(y) * w + x) * 4];
            p[0] = static_cast<uint8_t>(r0 * (1.0f - t) + r1 * t);
            p[1] = static_cast<uint8_t>(g0 * (1.0f - t) + g1 * t);
            p[2] = static_cast<uint8_t>(b0 * (1.0f - t) + b1 * t);
            p[3] = 255;
        }
    }
    return createTexture(w, h, px.data());
}

// Region id: 0 unknown, 1 USA, 2 Europe, 3 Japan.
static int detectRegion(const std::string &title)
{
    std::string t;
    t.reserve(title.size());
    for (char c : title) {
        t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (t.find("(usa)") != std::string::npos || t.find("[usa]") != std::string::npos ||
        t.find("(u)") != std::string::npos) {
        return 1;
    }
    if (t.find("(europe)") != std::string::npos || t.find("(spain)") != std::string::npos ||
        t.find("(france)") != std::string::npos || t.find("(germany)") != std::string::npos ||
        t.find("(italy)") != std::string::npos || t.find("(australia)") != std::string::npos ||
        t.find("(world)") != std::string::npos || t.find("(scandinavia)") != std::string::npos ||
        t.find("(europe") != std::string::npos) {
        return 2;
    }
    if (t.find("(japan)") != std::string::npos || t.find("[japan]") != std::string::npos ||
        t.find("(j)") != std::string::npos) {
        return 3;
    }
    return 0;
}

static std::string toLower(const std::string &s)
{
    std::string r;
    r.reserve(s.size());
    for (char c : s) r += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

static const char *kbChars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"; // 36

static void drawStar(float cx, float cy, float outer, float inner, Color color)
{
    const float pi = 3.14159265f;
    float px[10], py[10];
    for (int i = 0; i < 10; ++i) {
        const float r = (i % 2 == 0) ? outer : inner;
        const float a = -pi / 2.0f + i * (pi / 5.0f);
        px[i] = cx + std::cos(a) * r;
        py[i] = cy + std::sin(a) * r;
    }
    for (int i = 0; i < 10; ++i) {
        const int j = (i + 1) % 10;
        drawTriangle(cx, cy, px[i], py[i], px[j], py[j], color);
    }
}

static std::string titleYear(const std::string &title)
{
    for (size_t i = 0; i + 4 < title.size(); ++i) {
        if (title[i] == '(' && (title[i + 1] == '1' || title[i + 1] == '2') &&
            std::isdigit(static_cast<unsigned char>(title[i + 2])) &&
            std::isdigit(static_cast<unsigned char>(title[i + 3])) &&
            std::isdigit(static_cast<unsigned char>(title[i + 4]))) {
            return title.substr(i + 1, 4);
        }
    }
    return {};
}

static void loadMetaFile(const std::string &sdRoot, const std::string &system,
                        const char *kind, std::map<std::string, std::string> &out)
{
    std::ifstream in(sdRoot + "/retrou/metadata/" + system + "-" + kind + ".dat");
    if (!in) return;
    const std::string keyPrefix = std::string(kind) + " \"";
    std::string line;
    std::string currentTitle;
    while (std::getline(in, line)) {
        size_t c = line.find("comment \"");
        size_t titlePrefix = 9;
        // Arcade metadata uses game/name rather than comment. Ignore names
        // nested inside rom(...) records; those identify ZIP files, not games.
        const size_t first = line.find_first_not_of(" \t");
        if (c == std::string::npos && first != std::string::npos &&
            line.compare(first, 6, "name \"") == 0) {
            c = first;
            titlePrefix = 6;
        }
        if (c != std::string::npos) {
            const size_t s = c + titlePrefix;
            const size_t e = line.find('"', s);
            if (e != std::string::npos) {
                currentTitle = line.substr(s, e - s);
            }
            continue;
        }
        const size_t k = line.find(keyPrefix);
        if (k != std::string::npos && !currentTitle.empty()) {
            const size_t s = k + keyPrefix.size();
            const size_t e = line.find('"', s);
            if (e != std::string::npos) {
                out[currentTitle] = line.substr(s, e - s);
            }
        }
    }
}

static void loadMetaMap(const std::string &root, const std::string &system,
                        const char *kind, std::map<std::string, std::string> &out,
                        const Library &library)
{
    loadMetaFile(root, system, kind, out);
#ifdef RETROU_ATARI_MULTI
    for (const char *atari : {"atari5200", "atari7800"}) {
        std::map<std::string,std::string> group;
        loadMetaFile(root, atari, kind, group);
        for (const auto &entry : group) out[std::string(atari) + "|" + entry.first] = entry.second;
    }
#endif
    if (system == "msx") loadMetaFile(root, "msx2", kind, out);
    if (system == "fbneo") for (const char *group : {"neogeo", "neocd", "pocket", "pocketcolor", "cps", "cps1", "cps2", "cps3"})
        loadMetaFile(root, std::string("fb-") + group, kind, out);
    if (system == "gba") for (const char *group : {"gb", "gbc"}) loadMetaFile(root, group, kind, out);
    // ROM-NORM-1: los alias normalizados de metadata (anio/desarrollador) ya
    // no son exclusivos de FBNeo; se aplican a todas las apps para casar
    // titulos con etiquetas de region o signos distintos.
    {
        std::vector<std::string> titles;
        for (const auto &rom : library.roms) {
            if (rom.platform == "neocd") continue;
            titles.push_back(rom.system == "atari" ? romAssetTitle(rom) : rom.title);
        }
        assets::addMetadataAliases(titles, out);
    }
}


struct Theme {
    const char *name;
    Color bgTop;
    Color bgBottom;
    Color accent;
};

static const Theme kThemes[5] = {
    {"Gris",   {28, 34, 48, 255},  {8, 11, 18, 255},   {210, 214, 222, 255}},
    {"Azul",   {16, 30, 52, 255},  {8, 10, 20, 255},   {92, 160, 255, 255}},
    {"Verde",  {14, 36, 30, 255},  {6, 12, 12, 255},   {96, 224, 142, 255}},
    {"Dorado", {38, 30, 16, 255},  {13, 9, 5, 255},    {245, 217, 127, 255}},
    {"Rosa",   {42, 20, 36, 255},  {15, 7, 13, 255},   {255, 122, 182, 255}},
};

static int loadThemeIndex(const std::string &sdRoot)
{
    std::ifstream in(sdRoot + "/retrou/config/theme.conf");
    std::string name;
    if (in >> name) {
        for (int i = 0; i < 5; ++i) {
            if (name == kThemes[i].name) return i;
        }
    }
    return 0;
}

static void saveThemeIndex(const std::string &sdRoot, int idx)
{
    std::ofstream out(sdRoot + "/retrou/config/theme.conf", std::ios::trunc);
    if (out) {
        out << kThemes[idx].name << "\n";
    }
}

static void loadVideoOptions(const std::string &sdRoot, int &aspect, int &scale, int &filter, int &output)
{
    std::ifstream in(sdRoot + "/retrou/config/" RETROU_CORE_SYSTEM "/video.conf");
    if (in >> aspect >> scale >> filter) {
        if (!(in >> output) || output < 0 || output > 2) output = 0;
        return;
    }
    aspect = 0;
    scale = 0;
    filter = 1;
    output = 0;
}

static void saveVideoOptions(const std::string &sdRoot, int aspect, int scale, int filter, int output)
{
    std::ofstream out(sdRoot + "/retrou/config/" RETROU_CORE_SYSTEM "/video.conf", std::ios::trunc);
    if (out) {
        out << aspect << " " << scale << " " << filter << " " << output << "\n";
    }
}

#ifdef RETROU_NETPLAY
#ifdef RETROU_FBNEO
static std::string fbneoRetronetSystemForPlatform(const std::string &platform)
{
    std::string p = platform;
    for (char &c : p) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (p == "pocket" || p == "pocketcolor") return "pocket";
    if (p.compare(0, 3, "cps") == 0) return "cps";
    return "neogeo"; /* neogeo, arcade, neocd */
}
#endif
// Fase 1.10: conexion de depuracion por IP y puerto escritos a mano en
// sd:/retrou/config/<sistema>/netplay.conf. Desactivada por defecto.
struct NetplayDebugConfig {
    bool enabled = false;
    std::string role = "host";
    std::string host = "127.0.0.1";
    int port = 54321;
    int delay = 2;
    int forceDelay = -1;   // -1 = automatico por RTT; 0..10 = forzado por el host
    int joinAt = 0;        // guest: solicitar union en caliente tras N frames
    int kickAt = 0;        // host: expulsar al guest tras N frames
    bool hasPassword = false;
    uint8_t passwordHash[32] = {};
    std::string passwordPlain; // solo en memoria, nunca se persiste
    std::string username = "Invitado";
    bool separateSave = true; // host: partida online aparte de la local
    bool natEnabled = true;   // host: intentar UPnP/NAT-PMP al iniciar sala
    int localSlots = 0;       // FBNeo multi: slots locales del host (0 = auto)
    int guestSlots = 0;       // FBNeo multi: slots por guest (0 = auto)
    bool autoStart = false;    // depuracion: permite arrancar online sin UI
    // NES/SNES: RetroNet (lobby HTTPS + STUN/hole punching + relay WebSocket).
    bool retronet = true;
    std::string retronetLobby = "https://retronet.xolodev.dev";
    std::string retronetRoomCode;     // guest: codigo de sala; host: opcional
    bool retronetListed = true;       // host: abierta (Partida rapida) o personalizada (oculta)
    bool retronetForceRelay = false;  // depuracion: forzar relay WebSocket
};

static void loadNetplayConfig(const std::string &sdRoot, NetplayDebugConfig &config)
{
    auto trim = [](const std::string &value) {
        const size_t first = value.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return std::string();
        const size_t last = value.find_last_not_of(" \t\r\n");
        return value.substr(first, last - first + 1);
    };
    auto lower = [](std::string value) {
        for (char &c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return value;
    };

    std::ifstream in(sdRoot + "/retrou/config/" RETROU_CORE_SYSTEM "/netplay.conf");
    if (!in) return;
    std::string line;
    while (std::getline(in, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = lower(trim(line.substr(0, eq)));
        const std::string value = trim(line.substr(eq + 1));
        if (key == "enabled") {
            const std::string v = lower(value);
            config.enabled = (v == "1" || v == "true" || v == "yes" || v == "on");
        } else if (key == "role" || key == "peer") {
            const std::string v = lower(value);
            if (v == "guest" || v == "client" || v == "cliente") config.role = "guest";
            else if (v == "host" || v == "server" || v == "servidor" || v == "anfitrion") config.role = "host";
        } else if (key == "host" || key == "ip") {
            if (!value.empty()) config.host = value;
        } else if (key == "port") {
            const int port = std::atoi(value.c_str());
            if (port > 0 && port <= 65535) config.port = port;
        } else if (key == "delay") {
            const int delay = std::atoi(value.c_str());
            config.delay = std::max(0, std::min(10, delay));
        } else if (key == "force_delay" || key == "delay_force" || key == "forced_delay") {
            const int delay = std::atoi(value.c_str());
            config.forceDelay = delay < 0 ? -1 : std::max(0, std::min(10, delay));
        } else if (key == "join_at" || key == "join_frames") {
            const int frames = std::atoi(value.c_str());
            config.joinAt = std::max(0, frames);
        } else if (key == "kick_at" || key == "kick_frames") {
            const int frames = std::atoi(value.c_str());
            config.kickAt = std::max(0, frames);
        } else if (key == "password") {
            if (value.empty()) {
                config.hasPassword = false;
                config.passwordPlain.clear();
                memset(config.passwordHash, 0, sizeof(config.passwordHash));
            } else if (netplay_identity::sha256Digest(value.data(), value.size(),
                                                     config.passwordHash)) {
                config.hasPassword = true;
                config.passwordPlain = value;
            }
        } else if (key == "username" || key == "user" || key == "name") {
            if (!value.empty()) {
                config.username = value.substr(0, NETPLAY_USERNAME_MAX);
            }
        } else if (key == "password_sha256") {
            uint8_t parsed[32];
            if (value.size() == 64 &&
                netplay_identity::hexToBytes(value, parsed, sizeof(parsed))) {
                memcpy(config.passwordHash, parsed, sizeof(parsed));
                config.hasPassword = true;
            }
        } else if (key == "separate_save" || key == "host_separate") {
            const std::string v = lower(value);
            config.separateSave = !(v == "0" || v == "false" || v == "no" || v == "off");
        } else if (key == "upnp" || key == "nat" || key == "nat_traversal") {
            const std::string v = lower(value);
            config.natEnabled = !(v == "0" || v == "false" || v == "no" || v == "off");
        } else if (key == "local_slots") {
            config.localSlots = std::max(0, std::min(4, atoi(value.c_str())));
        } else if (key == "guest_slots") {
            config.guestSlots = std::max(0, std::min(4, atoi(value.c_str())));
        } else if (key == "retronet" || key == "transport") {
            const std::string v = lower(value);
            if (key == "transport") {
                if (v == "tcp" || v == "directo" || v == "direct" || v == "off") config.retronet = false;
                else if (v == "retronet" || v == "lobby" || v == "udp" || v == "on") config.retronet = true;
            } else {
                config.retronet = (v == "1" || v == "true" || v == "yes" || v == "on");
            }
        } else if (key == "lobby" || key == "retronet_lobby") {
            if (!value.empty() && value.size() <= NETPLAY_RETRONET_LOBBY_MAX) {
                config.retronetLobby = value;
            }
        } else if (key == "room_code" || key == "retronet_room") {
            if (value.size() <= 12) {
                std::string code;
                for (char c : value) {
                    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
                    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) code += c;
                }
                config.retronetRoomCode = code;
            }
        } else if (key == "retronet_force_relay" || key == "force_relay") {
            const std::string v = lower(value);
            config.retronetForceRelay = (v == "1" || v == "true" || v == "yes" || v == "on");
        } else if (key == "retronet_listed" || key == "room_listed" || key == "listed" ||
                   key == "room_open" || key == "room_public") {
            const std::string v = lower(value);
            config.retronetListed = !(v == "0" || v == "false" || v == "no" ||
                                      v == "off" || v == "privada" || v == "personalizada");
        } else if (key == "auto_start") {
            const std::string v = lower(value);
            config.autoStart = (v == "1" || v == "true" || v == "yes" || v == "on");
        }
    }
    /* Migracion: el lobby paso del subdominio workers.dev personal a
     * retronet.xolodev.dev; las configuraciones antiguas se actualizan solas. */
    if (config.retronetLobby.find("joguel96") != std::string::npos) {
        config.retronetLobby = "https://retronet.xolodev.dev";
    }
}

static std::string netplayConfigPath(const std::string &sdRoot)
{
    return sdRoot + "/retrou/config/" RETROU_CORE_SYSTEM "/netplay.conf";
}

static std::string netplayRoomsPath(const std::string &sdRoot)
{
    return sdRoot + "/retrou/config/" RETROU_CORE_SYSTEM "/netplay-rooms.conf";
}

static bool saveNetplayConfig(const std::string &sdRoot,
                              const NetplayDebugConfig &config)
{
    std::string text;
    /* El netplay ya no se autostartea al lanzar un juego normal. */
    text += "enabled=0\n";
    text += "role=" + config.role + "\n";
    text += "host=" + config.host + "\n";
    text += "port=" + std::to_string(config.port) + "\n";
    text += "delay=" + std::to_string(config.delay) + "\n";
    if (config.forceDelay >= 0) {
        text += "force_delay=" + std::to_string(config.forceDelay) + "\n";
    }
    if (config.joinAt > 0) {
        text += "join_at=" + std::to_string(config.joinAt) + "\n";
    }
    if (config.kickAt > 0) {
        text += "kick_at=" + std::to_string(config.kickAt) + "\n";
    }
    if (config.hasPassword) {
        text += "password_sha256=" +
                netplay_identity::hex(config.passwordHash, 32) + "\n";
    }
    if (!config.username.empty()) {
        text += "username=" + config.username.substr(0, NETPLAY_USERNAME_MAX) + "\n";
    }
    text += std::string("separate_save=") + (config.separateSave ? "1" : "0") + "\n";
    text += std::string("upnp=") + (config.natEnabled ? "1" : "0") + "\n";
    text += std::string("retronet=") + (config.retronet ? "1" : "0") + "\n";
    text += "lobby=" + config.retronetLobby + "\n";
    if (!config.retronetRoomCode.empty()) {
        text += "room_code=" + config.retronetRoomCode + "\n";
    }
    text += std::string("retronet_listed=") + (config.retronetListed ? "1" : "0") + "\n";
    text += std::string("retronet_force_relay=") + (config.retronetForceRelay ? "1" : "0") + "\n";
    std::string error;
    const bool ok = netplay_persistence::writeFileAtomic(
        netplayConfigPath(sdRoot),
        reinterpret_cast<const uint8_t *>(text.data()), text.size(), true,
        &error);
    if (!ok) {
        bootLog(("netplay_config_save_failed " + error).c_str());
    }
    return ok;
}

static void loadNetplayRooms(const std::string &sdRoot,
                             std::vector<std::string> &rooms)
{
    rooms.clear();
    std::string text;
    if (!netplay_persistence::readFile(netplayRoomsPath(sdRoot), text)) {
        return;
    }
    std::istringstream stream(text);
    std::string line;
    while (std::getline(stream, line) && rooms.size() < 5) {
        const size_t space = line.find_last_of(" \t");
        if (space == std::string::npos || space == 0) continue;
        const std::string host = line.substr(0, space);
        const int port = std::atoi(line.substr(space + 1).c_str());
        if (host.empty() || host.size() > 64 || port <= 0 || port > 65535) continue;
        rooms.push_back(host + ":" + std::to_string(port));
    }
}

static void saveNetplayRooms(const std::string &sdRoot,
                             const std::vector<std::string> &rooms)
{
    std::string text;
    for (const auto &room : rooms) {
        const size_t colon = room.find_last_of(':');
        if (colon == std::string::npos || colon == 0) continue;
        text += room.substr(0, colon) + " " + room.substr(colon + 1) + "\n";
    }
    std::string error;
    netplay_persistence::writeFileAtomic(
        netplayRoomsPath(sdRoot),
        reinterpret_cast<const uint8_t *>(text.data()), text.size(), true,
        &error);
}

static void addRecentNetplayRoom(const std::string &sdRoot,
                                 std::vector<std::string> &rooms,
                                 const std::string &host, int port)
{
    const std::string entry = host + ":" + std::to_string(port);
    rooms.erase(std::remove(rooms.begin(), rooms.end(), entry), rooms.end());
    rooms.insert(rooms.begin(), entry);
    if (rooms.size() > 5) rooms.resize(5);
    saveNetplayRooms(sdRoot, rooms);
}

static std::string netplaySharedUserPath(const std::string &sdRoot)
{
    return sdRoot + "/retrou/config/netplay-user.conf";
}

static std::string normalizeNetplayUsername(const std::string &value)
{
    std::string out;
    for (unsigned char c : value) {
        if (c < 0x20 || c == 0x7f) continue;
        if (out.size() >= NETPLAY_USERNAME_MAX) break;
        out += static_cast<char>(c);
    }
    const size_t first = out.find_first_not_of(" \t");
    const size_t last = out.find_last_not_of(" \t");
    out = first == std::string::npos ? std::string() : out.substr(first, last - first + 1);
    if (out.empty()) out = "Invitado";
    return out;
}

static std::string loadSharedNetplayUsername(const std::string &sdRoot,
                                             const std::string &fallback)
{
    std::string text;
    if (!netplay_persistence::readFile(netplaySharedUserPath(sdRoot), text)) {
        return fallback;
    }
    std::istringstream stream(text);
    std::string line;
    while (std::getline(stream, line)) {
        const size_t first = line.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) continue;
        const size_t last = line.find_last_not_of(" \t\r\n");
        line = line.substr(first, last - first + 1);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            if (line[0] != '[') return normalizeNetplayUsername(line);
            continue;
        }
        std::string key = line.substr(0, eq);
        for (char &c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (key == "username" || key == "user" || key == "name") {
            return normalizeNetplayUsername(line.substr(eq + 1));
        }
    }
    return fallback;
}

static bool saveSharedNetplayUsername(const std::string &sdRoot,
                                      const std::string &username)
{
    const std::string name = normalizeNetplayUsername(username);
    const std::string text = "username=" + name + "\n";
    std::string error;
    const bool ok = netplay_persistence::writeFileAtomic(
        netplaySharedUserPath(sdRoot),
        reinterpret_cast<const uint8_t *>(text.data()), text.size(), true,
        &error);
    if (!ok) bootLog(("netplay_username_save_failed " + error).c_str());
    return ok;
}
#endif

// CTRL-3 (modelo RetroU64): el editor muestra las ACCIONES del core y cada una
// puede tener varias fuentes físicas (máscara del dispositivo). Acción ->
// fuentes en vez de botón físico -> acción. Acción: 0=B, 1=Y, 2=Select,
// 3=Start, 4..7=D-Pad, 8=A, 9=X, 10=L, 11=R.
struct PhysBtn {
    const char *label;
    uint32_t mask;
};

static const PhysBtn kVpadButtons[] = {
    {"A", VPAD_BUTTON_A},
    {"B", VPAD_BUTTON_B},
    {"X", VPAD_BUTTON_X},
    {"Y", VPAD_BUTTON_Y},
    {"L", VPAD_BUTTON_L},
    {"R", VPAD_BUTTON_R},
    {"ZL", VPAD_BUTTON_ZL},
    {"ZR", VPAD_BUTTON_ZR},
    {"+", VPAD_BUTTON_PLUS},
    {"-", VPAD_BUTTON_MINUS},
    {"D-Pad Arriba", VPAD_BUTTON_UP},
    {"D-Pad Abajo", VPAD_BUTTON_DOWN},
    {"D-Pad Izquierda", VPAD_BUTTON_LEFT},
    {"D-Pad Derecha", VPAD_BUTTON_RIGHT},
    {"Palanca L (boton)", VPAD_BUTTON_STICK_L},
};

static const PhysBtn kProButtons[] = {
    {"A", WPAD_PRO_BUTTON_A},
    {"B", WPAD_PRO_BUTTON_B},
    {"X", WPAD_PRO_BUTTON_X},
    {"Y", WPAD_PRO_BUTTON_Y},
    {"L", WPAD_PRO_BUTTON_L},
    {"R", WPAD_PRO_BUTTON_R},
    {"ZL", WPAD_PRO_BUTTON_ZL},
    {"ZR", WPAD_PRO_BUTTON_ZR},
    {"+", WPAD_PRO_BUTTON_PLUS},
    {"-", WPAD_PRO_BUTTON_MINUS},
    {"D-Pad Arriba", WPAD_PRO_BUTTON_UP},
    {"D-Pad Abajo", WPAD_PRO_BUTTON_DOWN},
    {"D-Pad Izquierda", WPAD_PRO_BUTTON_LEFT},
    {"D-Pad Derecha", WPAD_PRO_BUTTON_RIGHT},
    {"Palanca L (boton)", WPAD_PRO_BUTTON_STICK_L},
    {"Palanca R (boton)", WPAD_PRO_BUTTON_STICK_R},
};

constexpr int kVpadBtnCount = static_cast<int>(sizeof(kVpadButtons) / sizeof(kVpadButtons[0]));
constexpr int kProBtnCount = static_cast<int>(sizeof(kProButtons) / sizeof(kProButtons[0]));

#ifdef RETROU_ATARI_MULTI
static std::string g_atariSystem = "atari2600";
#endif
static bool multiSystemLibrary() {
#ifdef RETROU_ATARI_MULTI
    return true;
#else
    return std::string(RETROU_CORE_SYSTEM) == "fbneo" || std::string(RETROU_CORE_SYSTEM) == "gba";
#endif
}
static std::string gameDataSystem(const RomEntry &rom) {
#ifdef RETROU_ATARI_MULTI
    return retrou::atariDataNamespace(rom.platform);
#else
    (void)rom; return RETROU_CORE_SYSTEM;
#endif
}

// Fuentes físicas por acción (máscara del dispositivo; 0 = sin mapear).
// Es el mismo tipo que aplica el core (retrou::CoreActionMap).
using ActionSources = retrou::CoreActionMap;
#ifdef RETROU_N64_ENGINE
constexpr int kStoredActions = 18;
#elif defined(RETROU_ATARI2600)
constexpr int kStoredActions = 16;
#elif defined(RETROU_FBNEO)
constexpr int kStoredActions = 14;
#else
constexpr int kStoredActions = 12;
#endif

// Etiqueta legible de una fuente (para el editor y el conf v2 no se usa,
// el conf guarda máscaras hexadecimales).
static std::string maskLabel(uint32_t mask, int device)
{
    const PhysBtn *btns = device == 0 ? kVpadButtons : kProButtons;
    const int n = device == 0 ? kVpadBtnCount : kProBtnCount;
    switch (mask) {
        case kStickSrcUp:     return "Stick L Arriba";
        case kStickSrcDown:   return "Stick L Abajo";
        case kStickSrcLeft:   return "Stick L Izquierda";
        case kStickSrcRight:  return "Stick L Derecha";
        case kStickRSrcUp:    return "Stick R Arriba";
        case kStickRSrcDown:  return "Stick R Abajo";
        case kStickRSrcLeft:  return "Stick R Izquierda";
        case kStickRSrcRight: return "Stick R Derecha";
        default: break;
    }
    for (int i = 0; i < n; ++i) {
        if (btns[i].mask == mask) return btns[i].label;
    }
    return "?";
}

// Defaults (idénticos a los del modelo invertido anterior, más el stick L
// como D-Pad por dirección, que antes era un toggle aparte).
static ActionSources defaultActionMap(const PhysBtn *btns, int n)
{
    ActionSources m;
    auto bind = [&m](uint32_t mask, int action) { m.sources[action] |= mask; };
#ifdef RETROU_N64_ENGINE
    bind(btns[0].mask, 0);  // A
    bind(btns[1].mask, 1);  // B
    bind(btns[6].mask, 2);  // ZL/ZR -> Z
    bind(btns[7].mask, 2);
    bind(btns[8].mask, 3);  // Plus -> Start
    for (int direction = 0; direction < 4; ++direction)
        bind(btns[10 + direction].mask, 4 + direction);
    bind(btns[4].mask, 8);  // L
    bind(btns[5].mask, 9);  // R
    bind(btns[2].mask, 10); // X -> C arriba
    bind(btns[3].mask, 12); // Y -> C izquierda
    bind(kStickRSrcUp, 10);
    bind(kStickRSrcDown, 11);
    bind(kStickRSrcLeft, 12);
    bind(kStickRSrcRight, 13);
    bind(kStickSrcUp, 14);
    bind(kStickSrcDown, 15);
    bind(kStickSrcLeft, 16);
    bind(kStickSrcRight, 17);
    return m;
#endif
    bind(btns[0].mask, 8);  // A -> A
    bind(btns[1].mask, 0);  // B -> B
    if (n > 3) {
        bind(btns[2].mask, 9); // X -> X
        bind(btns[3].mask, 1); // Y -> Y
    }
    if (n > 5) {
        bind(btns[4].mask, 10); // L -> L
        bind(btns[5].mask, 11); // R -> R
    }
    bind(btns[8].mask, 3);  // + -> Start
    bind(btns[9].mask, 2);  // - -> Select
    bind(btns[10].mask, 4); // D-Pad -> D-Pad
    bind(btns[11].mask, 5);
    bind(btns[12].mask, 6);
    bind(btns[13].mask, 7);
    bind(kStickSrcUp, 4);
    bind(kStickSrcDown, 5);
    bind(kStickSrcLeft, 6);
    bind(kStickSrcRight, 7);
#ifdef RETROU_ATARI2600
#ifdef RETROU_ATARI_MULTI
    if (g_atariSystem != "atari2600") {
        m.sources[12] = btns[6].mask; m.sources[13] = btns[7].mask;
        m.sources[14] = btns[14].mask; m.sources[15] = btns[15].mask;
        return m;
    }
#endif
    m.sources[0] = btns[0].mask | btns[1].mask; // A or B: joystick fire.
    m.sources[1] = m.sources[0]; // The same button fires a detected paddle.
    m.sources[8] = 0;
    m.sources[9] = 0;
    m.sources[12] = btns[6].mask;
    m.sources[13] = btns[7].mask;
    m.sources[14] = btns[2].mask;
    m.sources[15] = btns[3].mask;
#endif
    return m;
}

// Migración del formato v1 (botón físico -> acción, una acción por botón)
// al modelo por acciones: vuelca cada máscara en la acción que le tocaba.
static void assignToActionMap(const PhysBtn *btns, int n,
                              const std::array<int8_t, 16> &assign,
                              bool stickDpad, ActionSources &out)
{
    out = defaultActionMap(btns, n);
    for (int a = 0; a < kStoredActions; ++a) out.sources[a] = 0;
    for (int i = 0; i < n; ++i) {
        const int id = assign[i];
        if (id >= 0 && id < 12) out.sources[id] |= btns[i].mask;
    }
    if (stickDpad) {
        out.sources[4] |= kStickSrcUp;
        out.sources[5] |= kStickSrcDown;
        out.sources[6] |= kStickSrcLeft;
        out.sources[7] |= kStickSrcRight;
    }
}

static void setAssignByMask(std::array<int8_t, 16> &assign, const PhysBtn *btns, int n, uint32_t mask, int id)
{
    for (int i = 0; i < n; ++i) {
        if (btns[i].mask == mask) {
            assign[i] = static_cast<int8_t>(id);
            return;
        }
    }
}

static const char *retroName(int id);
static const char *actionToken(int id) {
#ifdef RETROU_ATARI2600
#ifdef RETROU_ATARI_MULTI
    return retrou::atariActionToken(id, g_atariSystem);
#else
    return retrou::atariActionToken(id);
#endif
#endif
#ifdef RETROU_FBNEO
    if (id == 12) return "Punch3";
    if (id == 13) return "Kick3";
#endif
    return retroName(id);
}

// Nombre legible del tipo de mando conectado (para la lista de Mando 1/2).
static const char *wpadTypeLabel(int type)
{
    switch (type) {
        case WPAD_TYPE_PRO:     return "Wii U Pro Controller";
        case WPAD_TYPE_CLASSIC: return "Classic Controller";
        case WPAD_TYPE_NUNCHUK: return "Wii Remote + Nunchuk";
        case WPAD_TYPE_WIIMOTE: return "Wii Remote";
        default:                return "Mando";
    }
}

// Direcciones de los sticks L/R como fuentes pseudo (para la captura del
// editor). Misma convención que rpl_core (+y = arriba).
static uint32_t stickSourceBits(float lx, float ly, float rx, float ry)
{
    const float dz = 0.5f;
    uint32_t bits = 0;
    if (ly > dz) bits |= kStickSrcUp;
    else if (ly < -dz) bits |= kStickSrcDown;
    else if (lx < -dz) bits |= kStickSrcLeft;
    else if (lx > dz) bits |= kStickSrcRight;
    if (ry > dz) bits |= kStickRSrcUp;
    else if (ry < -dz) bits |= kStickRSrcDown;
    else if (rx < -dz) bits |= kStickRSrcLeft;
    else if (rx > dz) bits |= kStickRSrcRight;
    return bits;
}

static int g_contentPorts = 2;

static bool hasSecondCorePort()
{
    return std::string(RETROU_CORE_SYSTEM) != "gba" && (std::string(RETROU_CORE_SYSTEM) != "fbneo" || g_contentPorts > 1);
}

static int controlPortCount()
{
#ifdef RETROU_N64_ENGINE
    return 4;
#else
    return std::string(RETROU_CORE_SYSTEM) == "fbneo" ? 4 : (hasSecondCorePort() ? 2 : 1);
#endif
}

static int controlOrderItem() { return controlPortCount(); }
static int controlMapItem() { return controlPortCount() + 1; }
static int controlItemCount() {
#ifdef RETROU_N64_ENGINE
    return controlPortCount() + 3;
#else
    return controlPortCount() + 2;
#endif
}

// CTRL-3: resaltado sobre la imagen del mando (coordenadas en píxeles de
// assets/controles/<consola>.png). r == 0 = botón no visible en la imagen.
struct PadSpot {
    float x, y, r;
};

static const PadSpot *padSpots()
{
#ifdef RETROU_ATARI2600
    // The square 1280 px generated reference is contained at x=256 on 1536x1024.
    static const PadSpot atari[18] = {
        {496, 488, 48}, {}, {}, {}, {766, 62, 22}, {766, 134, 22},
        {730, 98, 22}, {802, 98, 22}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}
    };
    return atari;
#endif
    if (std::string(RETROU_CORE_SYSTEM) == "fbneo") {
        // Generated F700 reference, contained on the 1536x1024 mapping canvas.
        static const PadSpot arcade[18] = {
            {711, 529, 48}, {762, 398, 48}, // B / Y
            {383, 186, 20}, {443, 186, 20}, // Coin / Start
            {409, 311, 23}, {409, 383, 23}, // joystick up / down
            {373, 347, 23}, {445, 347, 23}, // joystick left / right
            {851, 501, 48}, {896, 371, 48}, // A / X
            {1031, 371, 48}, {988, 501, 48}, // L / R
            {1165, 371, 48}, {1126, 501, 48}, // L2 / R2
            {}, {}, {}, {}
        };
        return arcade;
    }
    if (std::string(RETROU_CORE_SYSTEM) == "msx") {
        // Core joypad actions are not physical keys on the MSX computer.
        // Do not mark Space/Return as fire/start unless a keyboard binding exists.
        static const PadSpot generic[18] = {};
        return generic;
    }
#ifdef RETROU_N64_ENGINE
    // N64 PNG: 610x469. Z y los hombros están ocultos en esta vista frontal.
    static const PadSpot n64Spots[18] = {
        {452, 181, 15}, // A (azul)
        {430, 142, 15}, // B (verde)
        {0, 0, 0},      // Z (gatillo trasero)
        {329, 124, 15}, // Start
        {175, 65, 14},  // D-Pad arriba
        {175, 104, 14}, // D-Pad abajo
        {147, 88, 14},  // D-Pad izquierda
        {201, 88, 14},  // D-Pad derecha
        {0, 0, 0},      // L (gatillo superior izquierdo)
        {0, 0, 0},      // R (gatillo superior derecho)
        {537, 119, 14}, // C arriba
        {511, 165, 14}, // C abajo
        {490, 131, 14}, // C izquierda
        {559, 153, 14}, // C derecha
        {280, 158, 13}, // Stick arriba
        {280, 194, 13}, // Stick abajo
        {262, 176, 13}, // Stick izquierda
        {298, 176, 13}, // Stick derecha
    };
    return n64Spots;
#endif
    if (std::string(RETROU_CORE_SYSTEM) == "nes") {
        static const PadSpot spots[12] = {
            {1080.0f, 768.0f, 70.0f}, // B
            {0, 0, 0},                // Y (no existe en NES)
            {640.0f, 770.0f, 55.0f},  // Select
            {820.0f, 770.0f, 55.0f},  // Start
            {320.0f, 575.0f, 55.0f},  // D-Pad Arriba
            {320.0f, 815.0f, 55.0f},  // Abajo
            {190.0f, 695.0f, 55.0f},  // Izquierda
            {450.0f, 695.0f, 55.0f},  // Derecha
            {1272.0f, 756.0f, 70.0f}, // A
            {0, 0, 0},                // X (no existe)
            {0, 0, 0}, {0, 0, 0},     // L/R (no existen)
        };
        return spots;
    }
    if (std::string(RETROU_CORE_SYSTEM) == "snes") {
        static const PadSpot spots[12] = {
            {1206.0f, 744.0f, 60.0f}, // B (amarillo)
            {1079.0f, 638.0f, 60.0f}, // Y (verde)
            {680.0f, 680.0f, 48.0f},  // Select
            {855.0f, 680.0f, 48.0f},  // Start
            {320.0f, 545.0f, 55.0f},  // D-Pad Arriba
            {320.0f, 740.0f, 55.0f},  // Abajo
            {205.0f, 640.0f, 55.0f},  // Izquierda
            {435.0f, 640.0f, 55.0f},  // Derecha
            {1323.0f, 642.0f, 60.0f}, // A (rojo)
            {1204.0f, 533.0f, 60.0f}, // X (azul)
            {310.0f, 340.0f, 80.0f},  // L
            {1230.0f, 340.0f, 80.0f}, // R
        };
        return spots;
    }
    // gba
    static const PadSpot spots[12] = {
        {1235.0f, 525.0f, 48.0f}, // B
        {0, 0, 0},                // Y (no existe en GBA)
        {337.0f, 751.0f, 26.0f},  // Select
        {337.0f, 677.0f, 26.0f},  // Start
        {261.0f, 430.0f, 45.0f},  // D-Pad Arriba
        {261.0f, 557.0f, 45.0f},  // Abajo
        {196.0f, 493.0f, 45.0f},  // Izquierda
        {326.0f, 493.0f, 45.0f},  // Derecha
        {1345.0f, 470.0f, 48.0f}, // A
        {0, 0, 0},                // X (no existe)
        {240.0f, 255.0f, 65.0f},  // L
        {1300.0f, 255.0f, 65.0f}, // R
    };
    return spots;
}

// New keyword format (v2, CTRL-3 modelo RetroU64):
//   v2
//   p1 <device> / p2 <device>
//   [gamepad] / [pro]  followed by:  <accion> = <mascara> <mascara> ...
//   (acción con el nombre de retroName; máscaras hexadecimales; las
//   pseudo-máscaras 0x01000000..0x08000000 son las direcciones del stick L).
// Formats v1 and pre-v1 (one line of 13 ints) are migrated on load.
static std::string controlConfigDir(const std::string &sdRoot)
{
#ifdef RETROU_ATARI_MULTI
    return sdRoot + "/retrou/config/" + retrou::atariDataNamespace(g_atariSystem);
#else
    return sdRoot + "/retrou/config/" RETROU_CORE_SYSTEM;
#endif
}

static std::string romControlPath(const std::string &sdRoot, const std::string &romPath)
{
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : romPath) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    char name[24];
    std::snprintf(name, sizeof(name), "%016llx.conf", static_cast<unsigned long long>(hash));
    return controlConfigDir(sdRoot) + "/rom-maps/" + name;
}

static std::string controlProfilePath(const std::string &sdRoot, int device, int slot)
{
    return controlConfigDir(sdRoot) + "/profiles/" +
        (device == 0 ? "gamepad-" : "pro-") + std::to_string(slot + 1) + ".conf";
}

static bool loadActionProfile(const std::string &path, ActionSources &map)
{
    std::ifstream in(path);
    std::string magic;
    if (!(in >> magic) || magic !=
#ifdef RETROU_N64_ENGINE
        "profile-n64-v1") return false;
#else
        "profile-v1") return false;
#endif
    ActionSources candidate{};
    if (!readActionMasks(in, candidate.sources.data(), kStoredActions,
#ifdef RETROU_FBNEO
                         12
#else
                         kStoredActions
#endif
                         )) return false;
    map = candidate;
    return true;
}

static bool saveActionProfile(const std::string &path, const ActionSources &map)
{
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;
    out <<
#ifdef RETROU_N64_ENGINE
        "profile-n64-v1\n";
#else
        "profile-v1\n";
#endif
    out << std::hex;
    for (int i = 0; i < kStoredActions; ++i) out << map.sources[i] << "\n";
    out.flush();
    return static_cast<bool>(out);
}

static bool loadControlOptions(const std::string &sdRoot, int &player1, int &player2,
                               ActionSources &vpadMap, ActionSources &proMap,
                               const std::string &path = {})
{
    vpadMap = defaultActionMap(kVpadButtons, kVpadBtnCount);
    proMap = defaultActionMap(kProButtons, kProBtnCount);
    player1 = 0;
    player2 = 0;
    std::ifstream in(path.empty() ? controlConfigDir(sdRoot) + "/control-map.conf" : path);
    std::string tok;
    if (!(in >> tok)) return false;
    if (tok == "v2") {
        ActionSources *cur = nullptr;
        std::string line;
        while (std::getline(in, line)) {
            std::istringstream ls(line);
            if (!(ls >> tok)) continue;
            if (tok == "[gamepad]") {
                cur = &vpadMap;
            } else if (tok == "[pro]") {
                cur = &proMap;
            } else if (tok == "p1") {
                ls >> player1;
            } else if (tok == "p2") {
                ls >> player2;
            } else if (cur != nullptr) {
                std::string values;
                if (!splitActionBinding(line, tok, values)) continue;
                ls.clear(); ls.str(values);
                int action = -1;
                for (int a = 0; a < kStoredActions; ++a) {
                    if (tok == actionToken(a)) {
                        action = a;
                        break;
                    }
                }
                if (action < 0) continue;
                uint32_t sources = 0;
                std::string m;
                while (ls >> m) {
                    if (m == "none") continue;
                    char *end = nullptr;
                    errno = 0;
                    const unsigned long value = std::strtoul(m.c_str(), &end, 0);
                    if (m[0] == '-' || errno == ERANGE || end == m.c_str() || *end != '\0' ||
                        value > 0xffffffffUL) {
                        vpadMap = defaultActionMap(kVpadButtons, kVpadBtnCount);
                        proMap = defaultActionMap(kProButtons, kProBtnCount);
                        player1 = 0;
                        player2 = 0;
                        bootLog("control_map_parse_failed");
                        return false;
                    }
                    sources |= static_cast<uint32_t>(value);
                }
                cur->sources[action] = sources;
            }
        }
        return true;
    }
    // v1: botón físico -> acción (una acción por botón) + toggle del stick.
    if (tok == "v1") {
        std::array<int8_t, 16> vpadAssign{};
        std::array<int8_t, 16> proAssign{};
        vpadAssign.fill(-1);
        proAssign.fill(-1);
        bool vpadStick = false;
        bool proStick = false;
        while (in >> tok) {
            if (tok == "p1") {
                in >> player1;
            } else if (tok == "p2") {
                in >> player2;
            } else if (tok == "vpad") {
                unsigned m = 0;
                int id = -1;
                if (in >> m >> id) setAssignByMask(vpadAssign, kVpadButtons, kVpadBtnCount, m, id);
            } else if (tok == "vpadstick") {
                int v = 0;
                if (in >> v) vpadStick = (v != 0);
            } else if (tok == "pro") {
                unsigned m = 0;
                int id = -1;
                if (in >> m >> id) setAssignByMask(proAssign, kProButtons, kProBtnCount, m, id);
            } else if (tok == "prostick") {
                int v = 0;
                if (in >> v) proStick = (v != 0);
            }
        }
        assignToActionMap(kVpadButtons, kVpadBtnCount, vpadAssign, vpadStick, vpadMap);
        assignToActionMap(kProButtons, kProBtnCount, proAssign, proStick, proMap);
        return true;
    }
    // Old format migration: p1 followed by 12 masks indexed by core action id.
    player1 = std::atoi(tok.c_str());
    std::array<int8_t, 16> vpadAssign{};
    vpadAssign.fill(-1);
    for (int id = 0; id < 12; ++id) {
        unsigned m = 0;
        if (!(in >> m)) break;
        if (m != 0) setAssignByMask(vpadAssign, kVpadButtons, kVpadBtnCount, m, id);
    }
    assignToActionMap(kVpadButtons, kVpadBtnCount, vpadAssign, false, vpadMap);
    return true;
}

static bool saveControlOptions(const std::string &sdRoot, int player1, int player2,
                               const ActionSources &vpadMap, const ActionSources &proMap,
                               const std::string &path = {})
{
    std::ofstream out(path.empty() ? controlConfigDir(sdRoot) + "/control-map.conf" : path,
                      std::ios::trunc);
    if (!out) return false;
    out << "v2\n";
    out << "p1 " << player1 << "\n";
    out << "p2 " << player2 << "\n";
    auto writeSection = [&out](const char *name, const ActionSources &m) {
        out << "[" << name << "]\n";
        for (int a = 0; a < kStoredActions; ++a) {
            out << actionToken(a) << " =";
            if (m.sources[a] == 0) {
                out << " none\n";
                continue;
            }
            for (uint32_t bit = 1; bit; bit <<= 1) {
                if (m.sources[a] & bit) {
                    char hex[16];
                    std::snprintf(hex, sizeof(hex), " 0x%x", bit);
                    out << hex;
                }
            }
            out << "\n";
        }
    };
    writeSection("gamepad", vpadMap);
    writeSection("pro", proMap);
    out.flush();
    return static_cast<bool>(out);
}

static std::vector<int> consoleActions()
{
    const std::string s = RETROU_CORE_SYSTEM;
#ifdef RETROU_N64_ENGINE
    if (s == "n64") return {0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
                            10, 11, 12, 13, 14, 15, 16, 17};
#endif
#ifdef RETROU_ATARI_MULTI
    if (g_atariSystem == "atari7800") return {0,8,2,3,9,4,5,6,7,10,11};
    if (g_atariSystem == "atari5200") return {8,0,2,3,4,5,6,7,10,1,9,11,12,13,14,15};
#endif
    if (s == "atari2600") return {0, 2, 3, 4, 5, 6, 7, 10, 12, 11, 13, 14, 15, 1, 8, 9};
    if (s == "nes") return {0, 8, 2, 3, 4, 5, 6, 7};
    if (s == "fbneo") return {0, 1, 8, 9, 10, 11, 12, 13, 2, 3, 4, 5, 6, 7};
    if (s == "snes" || s == "msx") return {0, 1, 8, 9, 10, 11, 2, 3, 4, 5, 6, 7};
    return {0, 8, 10, 11, 2, 3, 4, 5, 6, 7};
}

// NAV-6: el stick L navega toda la UI como si fuera el D-Pad (igual que
// RetroU64). Devuelve los bits "pulsados" al empujar hacia una nueva dirección;
// hay que volver al centro y empujar de nuevo para otro paso (igual que el
// trigger del D-Pad físico).
static uint32_t stickNavBits(const VPADStatus &vpad, uint32_t &lastDir)
{
    const float dz = 0.5f;
    uint32_t dir = 0;
    if (vpad.leftStick.y > dz) dir = VPAD_BUTTON_UP;
    else if (vpad.leftStick.y < -dz) dir = VPAD_BUTTON_DOWN;
    else if (vpad.leftStick.x < -dz) dir = VPAD_BUTTON_LEFT;
    else if (vpad.leftStick.x > dz) dir = VPAD_BUTTON_RIGHT;
    const uint32_t bits = (dir != 0 && dir != lastDir) ? dir : 0;
    lastDir = dir;
    return bits;
}

// CTRL-4: los mandos externos (Pro, Classic, Wii Remote...) también navegan
// la UI. Traduce sus botones a las constantes VPAD que usa la UI y trata el
// stick como D-Pad. Edge-triggered: solo dispara el cambio frente al frame
// anterior (un empuje = un paso, igual que el D-Pad físico).
static uint32_t wpadNavBits(const WpadSnapshot &s, uint32_t &lastBits)
{
    if (!s.connected) {
        lastBits = 0;
        return 0;
    }
    uint32_t bits = 0;
    if (s.type == WPAD_TYPE_PRO || s.type == WPAD_TYPE_CLASSIC) {
        if (s.buttons & WPAD_PRO_BUTTON_A) bits |= VPAD_BUTTON_A;
        if (s.buttons & WPAD_PRO_BUTTON_B) bits |= VPAD_BUTTON_B;
        if (s.buttons & WPAD_PRO_BUTTON_X) bits |= VPAD_BUTTON_X;
        if (s.buttons & WPAD_PRO_BUTTON_Y) bits |= VPAD_BUTTON_Y;
        #ifdef RETROU_FBNEO
        if (s.buttons & WPAD_PRO_BUTTON_L) bits |= VPAD_BUTTON_L;
        if (s.buttons & WPAD_PRO_BUTTON_R) bits |= VPAD_BUTTON_R;
        if (s.buttons & WPAD_PRO_BUTTON_ZL) bits |= VPAD_BUTTON_ZL;
        if (s.buttons & WPAD_PRO_BUTTON_ZR) bits |= VPAD_BUTTON_ZR;
#else
        if (s.buttons & (WPAD_PRO_BUTTON_L | WPAD_PRO_BUTTON_ZL)) bits |= VPAD_BUTTON_L;
        if (s.buttons & (WPAD_PRO_BUTTON_R | WPAD_PRO_BUTTON_ZR)) bits |= VPAD_BUTTON_R;
#endif
        if (s.buttons & WPAD_PRO_BUTTON_PLUS) bits |= VPAD_BUTTON_PLUS;
        if (s.buttons & WPAD_PRO_BUTTON_MINUS) bits |= VPAD_BUTTON_MINUS;
        if (s.buttons & WPAD_PRO_BUTTON_UP) bits |= VPAD_BUTTON_UP;
        if (s.buttons & WPAD_PRO_BUTTON_DOWN) bits |= VPAD_BUTTON_DOWN;
        if (s.buttons & WPAD_PRO_BUTTON_LEFT) bits |= VPAD_BUTTON_LEFT;
        if (s.buttons & WPAD_PRO_BUTTON_RIGHT) bits |= VPAD_BUTTON_RIGHT;
    } else if (s.type == WPAD_TYPE_WIIMOTE || s.type == WPAD_TYPE_NUNCHUK) {
        if (s.buttons & WPAD_BUTTON_A) bits |= VPAD_BUTTON_A;
        if (s.buttons & WPAD_BUTTON_B) bits |= VPAD_BUTTON_B;
        if (s.buttons & WPAD_BUTTON_PLUS) bits |= VPAD_BUTTON_PLUS;
        if (s.buttons & WPAD_BUTTON_MINUS) bits |= VPAD_BUTTON_MINUS;
        if (s.buttons & WPAD_BUTTON_UP) bits |= VPAD_BUTTON_UP;
        if (s.buttons & WPAD_BUTTON_DOWN) bits |= VPAD_BUTTON_DOWN;
        if (s.buttons & WPAD_BUTTON_LEFT) bits |= VPAD_BUTTON_LEFT;
        if (s.buttons & WPAD_BUTTON_RIGHT) bits |= VPAD_BUTTON_RIGHT;
    }
    // Stick como D-Pad (el centro o un cambio de dirección reinician el paso).
    const int32_t dz = 16383; // ~0.5
    uint32_t dir = 0;
    if (s.left_y > dz) dir = VPAD_BUTTON_UP;
    else if (s.left_y < -dz) dir = VPAD_BUTTON_DOWN;
    else if (s.left_x < -dz) dir = VPAD_BUTTON_LEFT;
    else if (s.left_x > dz) dir = VPAD_BUTTON_RIGHT;
    if (dir != 0) bits |= dir;
    const uint32_t trig = bits & ~lastBits;
    lastBits = bits;
    return trig;
}

static const char *retroName(int id)
{
#ifdef RETROU_ATARI2600
#ifdef RETROU_ATARI_MULTI
    return retrou::atariActionName(id, g_atariSystem);
#else
    return retrou::atariActionName(id);
#endif
#endif
#ifdef RETROU_N64_ENGINE
    static const char *const names[18] = {
        "A", "B", "Z", "Start", "D-Arriba", "D-Abajo", "D-Izquierda", "D-Derecha",
        "L", "R", "C-Arriba", "C-Abajo", "C-Izquierda", "C-Derecha",
        "Stick Arriba", "Stick Abajo", "Stick Izquierda", "Stick Derecha"};
    return id >= 0 && id < 18 ? names[id] : "?";
#endif
    switch (id) {
        case 0: return "B";
        case 1: return "Y";
        case 2: return "Select";
        case 3: return "Start";
        case 4: return "Arriba";
        case 5: return "Abajo";
        case 6: return "Izquierda";
        case 7: return "Derecha";
        case 8: return "A";
        case 9: return "X";
        case 10: return "L";
        case 11: return "R";
#ifdef RETROU_FBNEO
        case 12: return "Puño ×3";
        case 13: return "Patada ×3";
#endif
    }
    return "?";
}

static void loadAppSettings(const std::string &sdRoot, int &columns, bool &showCovers,
                            int &uiVolume, bool &bgMusicOn, bool &sfxOn, int &coreVolume)
{
    std::ifstream in(sdRoot + "/retrou/config/" RETROU_CORE_SYSTEM "/" RETROU_CORE_SYSTEM ".conf");
    int c = 0, v = 0, bg = 0, sfx = 0, cv = 80;
    if (in >> columns >> c >> v >> bg >> sfx) {
        showCovers = (c != 0);
        uiVolume = v;
        bgMusicOn = (bg != 0);
        sfxOn = (sfx != 0);
        if (!(in >> cv)) cv = uiVolume;
        // VOL-1: el volumen del juego admite hasta 180 %; valores mayores
        // en el archivo se recortan al rango seguro.
        coreVolume = std::max(0, std::min(180, cv));
        return;
    }
    columns = 5;
    showCovers = true;
    uiVolume = 80;
    bgMusicOn = true;
    sfxOn = true;
    coreVolume = 80;
}

static void saveAppSettings(const std::string &sdRoot, int columns, bool showCovers,
                            int uiVolume, bool bgMusicOn, bool sfxOn, int coreVolume)
{
    std::ofstream out(sdRoot + "/retrou/config/" RETROU_CORE_SYSTEM "/" RETROU_CORE_SYSTEM ".conf", std::ios::trunc);
    if (out) {
        out << columns << " " << (showCovers ? 1 : 0) << " " << uiVolume << " "
            << (bgMusicOn ? 1 : 0) << " " << (sfxOn ? 1 : 0) << " " << coreVolume << "\n";
    }
}

// Each console app owns its output settings. The SDL device is opened once at
// startup, so changes to these values take effect on the next app launch.
struct AudioOutputSettings {
    int rateMode = 0;   // Auto, 32000 Hz, 48000 Hz
    int bufferMode = 0; // 512, 1024, 2048 samples
};

static std::string audioConfigPath(const std::string &sdRoot)
{
    return sdRoot + "/retrou/config/" RETROU_CORE_SYSTEM "/audio.conf";
}

static AudioOutputSettings loadAudioOutputSettings(const std::string &sdRoot)
{
    AudioOutputSettings settings;
    std::ifstream in(audioConfigPath(sdRoot));
    std::string version;
    int rateMode = 0, bufferMode = 0;
    if (in >> version >> rateMode >> bufferMode && version == "v1" &&
        rateMode >= 0 && rateMode <= 2 && bufferMode >= 0 && bufferMode <= 2) {
        settings.rateMode = rateMode;
        settings.bufferMode = bufferMode;
    }
    return settings;
}

static bool saveAudioOutputSettings(const std::string &sdRoot,
                                    const AudioOutputSettings &settings)
{
    std::ofstream out(audioConfigPath(sdRoot), std::ios::trunc);
    if (!out) return false;
    out << "v1 " << settings.rateMode << " " << settings.bufferMode << "\n";
    return static_cast<bool>(out);
}

// ---- Asset download (covers/backdrops/metadata) ----
static std::atomic<bool> g_downloading{false};
static std::atomic<bool> g_downloadDone{false};
static std::atomic<unsigned> g_coverGeneration{0};
static std::atomic<int> g_downloadProgress{0};
static std::atomic<int> g_downloadTotal{0};
static std::atomic<int> g_downloadFailures{0};
static std::atomic<int> g_downloadQueued{0};
static std::atomic<bool> g_downloadCancel{false};
enum class UiStage : unsigned { ProcUI, Metadata, Cache, Wpad, Vpad, Input,
    Audio, Core, Artwork, BuildFrame, Present, Background, Shutdown, LoadGame,
    ArtworkRequest, ArtworkReceive, ArtworkUpload, ArtworkEvict };
static std::atomic<unsigned> g_uiStage{0}, g_uiFrames{0}, g_uiButtons{0}, g_uiInputEvents{0};
static std::atomic<int> g_uiVpadError{0};
static void uiStage(UiStage stage) { g_uiStage.store(static_cast<unsigned>(stage), std::memory_order_relaxed); }
static std::atomic<bool> g_gameplayActive{false};

static const char *debugSubstageName(unsigned stage)
{
    switch (stage) {
    case 0u: return "none";
    case 1u: return "netplay_frame_enter";
    case 2u: return "netplay_transport";
    case 3u: return "netplay_pump";
    case 4u: return "netplay_peer_check";
    case 5u: return "netplay_send_msg";
    case 6u: return "netplay_drain";
    case 7u: return "netplay_message";
    case 8u: return "netplay_handshake";
    case 9u: return "netplay_solo_input";
    case 10u: return "netplay_solo_set_input";
    case 11u: return "netplay_solo_core";
    case 12u: return "netplay_delay_send_input";
    case 13u: return "netplay_delay_lookup";
    case 14u: return "netplay_delay_core";
    case 15u: return "netplay_delay_hash";
    case 16u: return "netplay_sync_send";
    case 17u: return "netplay_sync_apply";
    case 18u: return "netplay_sync_capture";
    case 19u: return "netplay_join_handle";
    case 100u: return "netplay_frame_call";
    case 101u: return "netplay_frame_returned";
    case 102u: return "netplay_peer_drop";
    case 103u: return "checkpoint_copy_sram";
    case 104u: return "checkpoint_hash";
    case 105u: return "checkpoint_submit";
    case 106u: return "checkpoint_log";
    case 110u: return "core_run_cb";
    case 111u: return "get_input_cb";
    case 112u: return "set_input_cb";
    case 113u: return "state_hash_cb";
    case 114u: return "serialize_cb";
    case 115u: return "unserialize_cb";
    case 116u: return "apply_shared_state_cb";
    case 117u: return "get_profile_cb";
    case 118u: return "core_reset_cb";
    case 119u: return "stop_netplay";
    case 201u: return "rpl_core_run";
    case 202u: return "rpl_core_after_run";
    case 210u: return "rpl_audio_enter";
    case 211u: return "rpl_audio_wait";
    case 212u: return "rpl_audio_after_wait";
    case 213u: return "rpl_audio_resample";
    case 214u: return "rpl_audio_queue_resampled";
    case 215u: return "rpl_audio_queued";
    case 216u: return "rpl_audio_queue_direct";
    case 220u: return "sram_get_size";
    case 221u: return "sram_get_data";
    case 222u: return "sram_copy";
    default: return "unknown";
    }
}

// A separate observer can report a blocked UI even when that loop cannot log.
// No GPU/input calls, recovery attempts or per-frame filesystem writes here.
class UiWatchdog {
    std::atomic<bool> stopping_{false};
    std::thread worker_;
public:
    UiWatchdog() {
        if (std::string(RETROU_CORE_SYSTEM) == "n64") return; // N64 owns its engine threads.
        worker_ = std::thread([this] {
            unsigned previous = g_uiFrames.load(), normalReports = 0, stallReports = 0;
            OSTime advanced = OSGetTime(), reported = advanced;
            const char *names[] = {"procui", "metadata", "cache", "wpad", "vpad", "input",
                "audio", "core", "artwork", "build_frame", "present", "background", "shutdown", "load_game",
                "artwork_request", "artwork_receive", "artwork_upload", "artwork_evict"};
            while (!stopping_.load()) {
                OSSleepTicks(OSMillisecondsToTicks(250));
                const OSTime now = OSGetTime();
                const unsigned frame = g_uiFrames.load(std::memory_order_relaxed);
                const unsigned stage = g_uiStage.load(std::memory_order_relaxed);
                if (frame != previous || stage == static_cast<unsigned>(UiStage::Background)) {
                    previous = frame; advanced = now;
                }
                const bool stalled = now - advanced >= static_cast<OSTime>(OSMillisecondsToTicks(3000));
                const OSTime interval = OSMillisecondsToTicks(stalled ? 5000 : 10000);
                if (now - reported < interval || (stalled ? stallReports >= 64 : normalReports >= 360)) continue;
                reported = now;
                if (stalled) ++stallReports; else ++normalReports;
                char line[512];
                const unsigned substage = g_coreSubstage.load(std::memory_order_relaxed);
                std::snprintf(line, sizeof(line), "UI %s app=%s frame=%u stage=%s sub=%s(%u) vpad_error=%d buttons=%08x input_events=%u download=%d done=%d progress=%d/%d failed=%d\n",
                    stalled ? "stalled" : "alive", RETROU_CORE_SYSTEM, frame,
                    stage < sizeof(names) / sizeof(names[0]) ? names[stage] : "unknown",
                    debugSubstageName(substage), substage,
                    g_uiVpadError.load(), g_uiButtons.load(), g_uiInputEvents.load(), int(g_downloading.load()),
                    int(g_downloadDone.load()), g_downloadProgress.load(), g_downloadTotal.load(), g_downloadFailures.load());
                OSReport("%s", line); // Emit first, even if filesystem I/O is the blocked service.
                if (!bootLogDirectory.empty()) {
                    const int role = g_logRole.load(std::memory_order_relaxed);
                    /* Con rol conocido se escribe siempre en el log del rol
                     * (tambien en partida: es un aviso cada 5-10 s, imprescindible
                     * para ver congelaciones del host). El log compartido solo se
                     * escribe fuera de partida y sin rol. */
                    if (role != 0 || !g_gameplayActive.load(std::memory_order_relaxed)) {
                        const char *name = role == 1 ? "/retrou_ui_host.log"
                                           : (role == 2 ? "/retrou_ui_guest.log" : "/retrou_ui.log");
                        if (FILE *file = std::fopen((bootLogDirectory + name).c_str(), "a")) {
                            if (role == 0) {
                                std::fputs(line, file);
                            } else {
                                std::fprintf(file, "t=%u %s %s", static_cast<unsigned>(OSTicksToMilliseconds(now)),
                                             roleTag(role), line);
                            }
                            std::fclose(file);
                        }
                    }
                }
            }
        });
    }
    void stop() { stopping_ = true; if (worker_.joinable()) worker_.join(); }
    ~UiWatchdog() { stop(); }
};
static std::thread g_downloadThread;
struct AssetJob {
    std::string sdRoot;
    std::string system;
    std::vector<std::string> titles;
    bool covers;
    bool backdrops;
    bool force;
    bool bios = false;
    bool profiles = false;
    std::vector<retrou::bios::Content> biosContents;
};
static std::mutex g_downloadMutex;
static std::deque<AssetJob> g_assetQueue;
static std::atomic<bool> g_biosDownloading{false};
#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
static std::mutex g_biosStatusMutex;
static std::string g_biosStatus;
static void setBiosStatus(const std::string &value) { std::lock_guard<std::mutex> lock(g_biosStatusMutex); g_biosStatus = value; }
static std::string biosStatus() { std::lock_guard<std::mutex> lock(g_biosStatusMutex); return g_biosStatus; }
#endif
static constexpr int assetItemCount() {
#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
    return 7;
#elif defined(RETROU_N64_ENGINE)
    return 6;
#else
    return 5;
#endif
}
static constexpr float assetRowStep() { return assetItemCount() > 5 ? 48.0f : 70.0f; }

static bool loadAutoDownload(const std::string &sdRoot)
{
    std::ifstream in(sdRoot + "/retrou/config/" RETROU_CORE_SYSTEM "/auto.conf");
    int v = 1;
    if (in >> v) return v != 0;
    return true;
}

static void saveAutoDownload(const std::string &sdRoot, bool on)
{
    std::ofstream out(sdRoot + "/retrou/config/" RETROU_CORE_SYSTEM "/auto.conf", std::ios::trunc);
    if (out) out << (on ? 1 : 0) << "\n";
}

static void startAssetDownload(const std::string &sdRoot, const std::string &system,
                               std::vector<std::string> titles, bool covers,
                               bool backdrops, bool force,
                               std::vector<retrou::bios::Content> biosContents = {}, bool bios = false, bool profiles = false)
{
    AssetJob job{sdRoot, system, std::move(titles), covers, backdrops, force};
    job.profiles = profiles;
    job.bios = bios; job.biosContents = std::move(biosContents);
    bool queued = false;
    {
        std::lock_guard<std::mutex> lock(g_downloadMutex);
        if (g_downloading) {
            if (g_downloadCancel) return; // Wait for cancellation before accepting a new batch.
            if (bios && (g_biosDownloading || std::any_of(g_assetQueue.begin(), g_assetQueue.end(), [](const AssetJob &j) { return j.bios; }))) return;
            g_assetQueue.push_back(std::move(job));
            g_downloadQueued = static_cast<int>(g_assetQueue.size());
            queued = true;
        } else {
            g_downloading = true;
            g_downloadDone = false;
            g_biosDownloading = bios;
        }
    }
    if (queued) {
        bootLog("asset_download_queued");
        return;
    }
    if (g_downloadThread.joinable()) g_downloadThread.join();
    g_downloadCancel = false;
    g_downloadThread = std::thread([job = std::move(job)]() mutable {
        for (;;) {
            if (g_downloadCancel) {
                std::lock_guard<std::mutex> lock(g_downloadMutex);
                g_downloading = false; g_biosDownloading = false; g_downloadDone = true;
                return;
            }
            g_downloadDone = false;
            g_downloadProgress = 0;
            g_downloadFailures = 0;
            g_downloadTotal = retrou::assets::pendingAssetCount(
                job.sdRoot, job.system, job.titles, job.covers, job.backdrops, job.force);
            g_biosDownloading = job.bios;
#ifdef RETROU_N64_ENGINE
            if (job.profiles) {
                g_downloadTotal = 1;
                const bool ok = n64DownloadProfiles(job.sdRoot, &g_downloadCancel);
                g_downloadProgress = 1;
                g_downloadFailures = ok ? 0 : 1;
                bootLog(ok ? "n64_profiles_download_ok" : "n64_profiles_download_failed");
            } else
#endif
#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
            if (job.bios) {
                setBiosStatus("Comprobando BIOS...");
                retrou::bios::ensure(job.sdRoot, job.biosContents,
                    [](const retrou::bios::Definition &definition, const std::string &path, std::string &error, const std::atomic<bool> *cancel) {
                        return retrou::assets::downloadToFile(definition.url, path, &error, cancel, definition.maxBytes);
                    }, setBiosStatus, g_downloadProgress, g_downloadTotal, g_downloadFailures, g_downloadCancel, job.system == "msx" ? retrou::bios::msxCatalog() : retrou::bios::fbneoCatalog(), job.system == "msx");
            } else
#endif
            {
            const int coversChanged = retrou::assets::downloadAll(job.sdRoot, job.system, job.titles,
                                        job.covers, job.backdrops, job.force,
                                        &g_downloadProgress, &g_downloadFailures,
                                        &g_downloadCancel);
            if (coversChanged > 0) ++g_coverGeneration;
            }
            std::lock_guard<std::mutex> lock(g_downloadMutex);
            if (g_downloadCancel || g_assetQueue.empty()) {
                g_downloading = false;
                g_biosDownloading = false;
                g_downloadDone = true;
                return;
            }
            job = std::move(g_assetQueue.front());
            g_assetQueue.pop_front();
            g_downloadQueued = static_cast<int>(g_assetQueue.size());
        }
    });
}

#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
static void cancelAssetDownloads() {
    g_downloadCancel = true;
    std::lock_guard<std::mutex> lock(g_downloadMutex);
    g_assetQueue.clear(); g_downloadQueued = 0;
}
#endif

static void stopAssetDownload()
{
    if (!g_downloadThread.joinable()) return;
    bootLog("asset_shutdown_begin");
    g_downloadCancel = true;
    {
        std::lock_guard<std::mutex> lock(g_downloadMutex);
        g_assetQueue.clear();
        g_downloadQueued = 0;
    }
    g_downloadThread.join();
    g_downloading = false;
    bootLog("asset_shutdown_complete");
}

// ---- UI audio: 16-bit retro background loop + navigation blip (queue-based) ----
static SDL_AudioDeviceID g_uiDevice = 0;
static int g_uiDeviceRate = 0;
static std::vector<int16_t> g_loop;
static std::vector<int16_t> g_blip;
static size_t g_loopPos = 0;
static bool g_navBlipPending = false;
static int g_uiVolume = 80;
static bool g_bgMusicOn = true;
static bool g_sfxOn = true;

static void initUiAudio(const AudioOutputSettings &settings)
{
    const std::string audioSystem = RETROU_CORE_SYSTEM;
    const int automaticRate = audioSystem == "gba" || audioSystem == "fbneo" ? 48000 : 32000;
    const int rate = settings.rateMode == 1 ? 32000 :
                     settings.rateMode == 2 ? 48000 : automaticRate;
    SDL_AudioSpec want{};
    want.freq = rate;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = settings.bufferMode == 1 ? 1024 :
                   settings.bufferMode == 2 ? 2048 : 512;
    // AX updates every 3 ms. Use whole AX frames so its double-buffer
    // boundary cannot drift between callbacks (48 kHz: 144 samples).
    const int axFrames = rate * 3 / 1000;
    want.samples = static_cast<Uint16>(((want.samples + axFrames - 1) / axFrames) * axFrames);
    want.callback = nullptr;
    SDL_AudioSpec obtained{};
    g_uiDevice = SDL_OpenAudioDevice(nullptr, 0, &want, &obtained, 0);
    if (!g_uiDevice) {
        bootLog(("audio_open_failed requested=" + std::to_string(rate) +
                 " buffer=" + std::to_string(want.samples) +
                 " error=" + SDL_GetError()).c_str());
        want.freq = rate == 48000 ? 32000 : 48000;
        g_uiDevice = SDL_OpenAudioDevice(nullptr, 0, &want, &obtained, 0);
    }
    if (g_uiDevice) {
        g_uiDeviceRate = obtained.freq;
        bootLog(("audio_opened requested=" + std::to_string(want.freq) +
                 " obtained=" + std::to_string(obtained.freq) +
                 " format=" + std::to_string(obtained.format) +
                 " channels=" + std::to_string(obtained.channels) +
                 " buffer=" + std::to_string(obtained.samples) +
                 " rate_mode=" + std::to_string(settings.rateMode) +
                 " buffer_mode=" + std::to_string(settings.bufferMode)).c_str());
        const int blipFrames = static_cast<int>(g_uiDeviceRate * 0.05f);
        for (int i = 0; i < blipFrames; ++i) {
            const float t = static_cast<float>(i) / g_uiDeviceRate;
            const float w = std::sin(6.2831853f * 880.0f * t);
            const float fade = std::min(1.0f, std::min(i, blipFrames - 1 - i) /
                                                   static_cast<float>(g_uiDeviceRate / 200));
            g_blip.push_back(static_cast<int16_t>(w * fade * 0.15f * 32767.0f));
        }
        SDL_PauseAudioDevice(g_uiDevice, 1);
    } else {
        bootLog((std::string("audio_open_failed ") + SDL_GetError()).c_str());
    }
}

static void navBlip()
{
    if (!g_sfxOn) {
        return;
    }
    g_navBlipPending = true;
}

static void queueScaled(const int16_t *data, size_t samples)
{
    if (samples == 0) {
        return;
    }
    static std::vector<int16_t> tmp;
    const float gain = g_uiVolume / 100.0f;
    tmp.resize(samples * 2);
    for (size_t i = 0; i < samples; ++i) {
        const int16_t s = static_cast<int16_t>(data[i] * gain);
        tmp[i * 2] = s;
        tmp[i * 2 + 1] = s;
    }
    SDL_QueueAudio(g_uiDevice, tmp.data(), static_cast<Uint32>(tmp.size() * sizeof(int16_t)));
}

static void uiAudioTick(bool gameAudio)
{
    if (!g_uiDevice) {
        return;
    }
    static bool previousGameAudio = false;
    if (gameAudio != previousGameAudio) {
        SDL_ClearQueuedAudio(g_uiDevice);
        previousGameAudio = gameAudio;
    }
    if (gameAudio) {
        g_navBlipPending = false;
        return;
    }
    if (g_navBlipPending) {
        queueScaled(g_blip.data(), g_blip.size());
        g_navBlipPending = false;
    }
    if (g_bgMusicOn && !g_loop.empty()) {
        Uint32 queued = SDL_GetQueuedAudioSize(g_uiDevice);
        const Uint32 minBytes = 8192;
        while (queued < minBytes) {
            const size_t remaining = g_loop.size() - g_loopPos;
            const size_t n = std::min<size_t>(remaining, 2048);
            queueScaled(g_loop.data() + g_loopPos, n);
            g_loopPos += n;
            if (g_loopPos >= g_loop.size()) {
                g_loopPos = 0;
            }
            queued += static_cast<Uint32>(n * 2 * sizeof(int16_t));
        }
    }
    // Feed silence between UI sounds; the hardware clock stays continuous
    // even before the first ROM. Never add it to the core's audio stream.
    static const int16_t silence[1024] = {};
    const Uint32 minimum = static_cast<Uint32>(g_uiDeviceRate * 4 * 60 / 1000);
    Uint32 queued = SDL_GetQueuedAudioSize(g_uiDevice);
    while (queued < minimum) {
        if (SDL_QueueAudio(g_uiDevice, silence, sizeof(silence)) != 0) break;
        queued += sizeof(silence);
    }
}

#ifdef RETROU_N64_ENGINE
static bool runN64Migration(const std::string &mount)
{
    const auto state = n64MigrationState(mount);
    const bool showNotice = state == N64MigrationState::Pending;
    std::atomic<bool> finished{false}, cancel{false};
    std::mutex progressLock;
    std::string progress = "Comprobando datos";
    std::string result, logResult;
    const auto publish = [&](const std::string &stage) {
        if (cancel.load()) return false;
        std::lock_guard<std::mutex> lock(progressLock);
        progress = stage;
        return true;
    };
    const auto render = [&](const std::string &label) {
        const Color white{240, 242, 249, 255};
        const Color muted{181, 203, 225, 255};
        beginFrame({16, 24, 42, 255});
        text::drawText(showNotice ? "Actualizando datos de N64" : "Datos de RetroU",
                       70, 130, 36, white);
        if (showNotice) {
            text::drawText("RetroU ahora usa otra estructura para los datos de N64.", 70, 220, 24, white);
            text::drawText("Migraremos tus datos automaticamente, sin perdida de datos.", 70, 265, 24, white);
            text::drawText("La carpeta original se conservara en la papelera de RetroU.", 70, 310, 24, white);
        }
        text::drawText(text::fitText(label.c_str(), 22, 1140).c_str(), 70, 422, 22, muted);
        endFrame();
    };

    wpad_input_init();
    bool queued = false;
    const auto drainInputs = [&] {
        VPADStatus samples[16]{};
        VPADReadError error;
        const int count = VPADRead(VPAD_CHAN_0, samples, 16, &error);
        wpad_input_poll();
        queued = count > 0 && (samples[0].hold || samples[0].tpNormal.touched ||
                 std::abs(samples[0].leftStick.x) > 0.4f || std::abs(samples[0].leftStick.y) > 0.4f);
        for (const auto &pad : wpad_input_states())
            queued |= pad.connected && (pad.buttons || std::abs(pad.left_x) > 13000 ||
                                        std::abs(pad.left_y) > 13000);
    };
    if (showNotice && ProcUIInForeground()) render(progress);
    const auto updateSystem = [&] {
        const auto status = ProcUIProcessMessages(TRUE);
        if (status == PROCUI_STATUS_RELEASE_FOREGROUND) ProcUIDrawDoneRelease();
        return status != PROCUI_STATUS_EXITING;
    };
    auto migration = N64MigrationResult::Absent;
    std::thread worker([&] {
        migration = migrateN64Data(mount, publish, result);
        if (!cancel.load()) migrateHistoricalLogs(mount, publish, logResult);
        finished.store(true);
    });

    while (!finished.load()) {
        if (!updateSystem()) {
            cancel.store(true);
            break;
        }
        if (ProcUIInForeground()) {
            drainInputs();
            if (showNotice) {
                std::string label;
                {
                    std::lock_guard<std::mutex> lock(progressLock);
                    label = progress;
                }
                render(label);
            }
        }
        OSSleepTicks(OSMillisecondsToTicks(16));
    }
    worker.join();
    if (cancel.load()) return false;
    if (!logResult.empty()) bootLog(("log_import_pending " + logResult).c_str());
    if (migration == N64MigrationResult::Pending)
        result = "Migracion pendiente. " + result;

    const bool showResult = !result.empty() || !logResult.empty();
    if (!showResult && !showNotice) return true;
    int shown = 0;
    unsigned neutralFrames = 0;
    while (shown < 180 || neutralFrames < 3) {
        if (!updateSystem()) return false;
        if (ProcUIInForeground()) {
            drainInputs();
            neutralFrames = queued ? 0 : neutralFrames + 1;
            render(!result.empty() ? result : "Archivo de logs pendiente. " + logResult);
            ++shown;
        }
        OSSleepTicks(OSMillisecondsToTicks(16));
    }
    return true;
}
#endif

int main()
{
    bootLog("main_enter");
    bootLog("build " __DATE__ " " __TIME__);
    // HOME belongs to RetroU while a ROM runs. This must precede ProcUIInit.
    OSEnableHomeButtonMenu(FALSE);
    // Without ProcUI the system cannot ever show the HOME menu (and cannot
    // hand the screen over on power press); VPADRead is dead without
    // VPADInit. The save callback cannot be NULL (wut docs) and must call
    // OSSavesDone_ReadyToRelease() — same pattern as RetroArch's Wii U port.
    ProcUIInit([]() { OSSavesDone_ReadyToRelease(); });
    OSEnableHomeButtonMenu(TRUE);
    bootLog("procui_ready");
    VPADInit();
    SDL_Init(SDL_INIT_AUDIO | SDL_INIT_TIMER);
    bootLog("sdl_ready");

    if (!init()) {
        bootLog("gx2_init_failed");
        return 1;
    }
    bootLog("gx2_ready");
    if (!text::loadFont(_binary_ui_ttf_start,
                        static_cast<size_t>(_binary_ui_ttf_end - _binary_ui_ttf_start))) {
        bootLog("font_failed");
        return 1;
    }
    bootLog("font_ready");

    Library library;
    library.sd_root = mountSd();
    startAppLogs(library.sd_root);
    bootLog("sd_ready");
    {
        // UPDATE-STABLE: recupera una instalación interrumpida. Sin journal son
        // solo dos stat, así que no se registra nada en el arranque normal.
        const std::string updateJournal = library.sd_root + "/retrou/updates/transaction.conf";
        struct stat updateJournalInfo{};
        if (stat(updateJournal.c_str(), &updateJournalInfo) == 0 ||
            stat((updateJournal + ".bak").c_str(), &updateJournalInfo) == 0) {
            std::string updateError;
            bootLog(retrou::update::recover(library.sd_root, updateError)
                        ? "update_recovered"
                        : ("update_recover_failed " + updateError).c_str());
        }
    }
#ifdef RETROU_N64_ENGINE
    if (!runN64Migration(library.sd_root)) {
        ProcUIShutdown();
        text::unloadFont();
        shutdown();
        SDL_Quit();
        return 0;
    }
#endif
    mkdir((library.sd_root + "/retrou").c_str(), 0777);
    mkdir((library.sd_root + "/retrou/config").c_str(), 0777);
    mkdir(controlConfigDir(library.sd_root).c_str(), 0777);
    AudioOutputSettings audioOutput = loadAudioOutputSettings(library.sd_root);
    const AudioOutputSettings activeAudioOutput = audioOutput;
    bool audioRestartRequired = false;
    bootLog(("audio_config_loaded system=" RETROU_CORE_SYSTEM
             " rate_mode=" + std::to_string(audioOutput.rateMode) +
             " buffer_mode=" + std::to_string(audioOutput.bufferMode)).c_str());
    initUiAudio(audioOutput);
    bootLog("audio_ready");
    bootLog("rom_scan_begin");
    std::string pathStatus;
    installUnicodeRomPaths(library.sd_root, pathStatus);
    bootLog(("rom_paths " + pathStatus).c_str());
#ifdef RETROU_ATARI_MULTI
    scanRoms(library, "atari", true);
#else
    scanRoms(library, RETROU_CORE_SYSTEM, true);
#endif
    bootLog("rom_scan_ready");
    migrateNormalizedRomData(library, RETROU_CORE_SYSTEM);
    loadFavorites(library, RETROU_CORE_SYSTEM);
    int themeIndex = loadThemeIndex(library.sd_root);
    int videoAspect = 0;
    int videoScale = 0;
    int videoFilter = 1;
    int videoOutput = 0;
    loadVideoOptions(library.sd_root, videoAspect, videoScale, videoFilter, videoOutput);
    setOutputMode(videoOutput);
    bootLog(("video_output_loaded system=" RETROU_CORE_SYSTEM " mode=" +
             std::to_string(videoOutput)).c_str());
    int player1Device = 0;
    int player2Device = 0;
    ActionSources vpadMap;
    ActionSources proMap;
    loadControlOptions(library.sd_root, player1Device, player2Device, vpadMap, proMap);
    int globalPlayer1 = player1Device;
    int globalPlayer2 = player2Device;
#ifdef RETROU_N64_ENGINE
    // N64 has four independent ports. The older p1/p2 fields remain readable
    // for migration, while this small file keeps all four assignments.
    std::array<int, 4> n64Devices{{
        player1Device == 0 ? 0 : player1Device,
        player2Device == 0 ? -1 : player2Device == 1 ? 0 : player2Device - 1,
        -1, -1}};
    const std::string n64PortsPath = controlConfigDir(library.sd_root) + "/n64-ports.conf";
    {
        std::ifstream ports(n64PortsPath);
        std::string version;
        if (ports >> version && version == "v1") {
            std::array<int, 4> saved{};
            if (ports >> saved[0] >> saved[1] >> saved[2] >> saved[3]) {
                std::array<bool, 5> used{};
                for (int &device : saved) {
                    if (device < -1 || device > 4 ||
                        (device >= 0 && used[device])) device = -1;
                    if (device >= 0) used[device] = true;
                }
                n64Devices = saved;
            }
        }
    }
    std::array<int, 4> globalN64Devices = n64Devices;
    int selectedControlPort = 0;
    std::array<int, 4> orderOriginalN64Devices = n64Devices;
    int n64OrderTotal = 0;
#else
    std::array<int, 4> n64Devices{{player1Device, player2Device == 0 ? -1 : player2Device - 1, -1, -1}};
#ifdef RETROU_FBNEO
    {
        std::ifstream ports(controlConfigDir(library.sd_root) + "/ports.conf"); std::string version;
        std::array<int, 4> saved{};
        if (ports >> version >> saved[0] >> saved[1] >> saved[2] >> saved[3] && version == "v1") {
            std::array<bool, 5> used{};
            for (int &device : saved) { if (device < -1 || device > 4 || (device >= 0 && used[device])) device = -1; if (device >= 0) used[device] = true; }
            n64Devices = saved;
        }
    }
#endif
    std::array<int, 4> globalN64Devices = n64Devices;
    int selectedControlPort = 0;
    std::array<int, 4> orderOriginalN64Devices = n64Devices;
    int n64OrderTotal = 0;
#endif
    ActionSources globalVpadMap = vpadMap;
    ActionSources globalProMap = proMap;
    mkdir((controlConfigDir(library.sd_root) + "/profiles").c_str(), 0777);
    mkdir((controlConfigDir(library.sd_root) + "/rom-maps").c_str(), 0777);
    auto mapOfDevice = [&](int device) -> ActionSources & {
        return device == 0 ? vpadMap : proMap;
    };
    // CTRL-3: editor de mapeo estilo RetroU64 (acciones -> botones físicos).
    bool mapMode = false;
    bool profileMode = false;
    int profileSlot = 0;
    std::string profileStatus;
    bool orderMode = false;
    bool orderSingle = false;
    int orderPort = 0;
    bool orderArmed = false;
    int mapDevice = 0;      // 0 = GamePad, 1 = Pro/Classic
    int mapRow = 0;         // índice sobre consoleActions()
    int mapTop = 0;         // primera fila visible (paginación, 4 por página)
    int mapCapture = 0;     // 0 = no, 1 = reemplazar (A), 2 = añadir (Y)
    double mapCaptureUntil = 0.0;
    bool mapCaptureArmed = false; // espera a que se suelten los botones antes de aceptar
    int columns = 5;
    bool showCovers = true;
    int uiVolume = 80;
    bool bgMusicOn = true;
    bool sfxOn = true;
    int coreVolume = 80;
    loadAppSettings(library.sd_root, columns, showCovers, uiVolume, bgMusicOn, sfxOn, coreVolume);
    int systemFilter = 0;
    bool systemBarFocus = false;
    int viewMode = 0; // cards, lista, carrusel
    bool dynamicBg = true;
    constexpr int backdropDelaysMs[] = {0, 1000, 3000, 5000, 10000};
    int backdropDelayIndex = 2;
    {
        std::ifstream viewIn(library.sd_root + "/retrou/config/" RETROU_CORE_SYSTEM "/view.conf");
        int backdrop = 1;
        if (viewIn >> viewMode >> backdrop) {
            viewMode = std::max(0, std::min(2, viewMode));
            dynamicBg = backdrop != 0;
            int savedDelay = 2;
            if (viewIn >> savedDelay)
                backdropDelayIndex = std::max(0, std::min(4, savedDelay));
            if (viewIn >> systemFilter) systemFilter = std::max(0, std::min(3, systemFilter));
        }
    }
    auto saveViewOptions = [&]() {
        std::ofstream viewOut(library.sd_root + "/retrou/config/" RETROU_CORE_SYSTEM "/view.conf", std::ios::trunc);
        if (viewOut) viewOut << viewMode << " " << (dynamicBg ? 1 : 0) << " "
                             << backdropDelayIndex << " " << systemFilter << "\n";
    };
    g_uiVolume = uiVolume;
    g_bgMusicOn = bgMusicOn;
    g_sfxOn = sfxOn;
    bool autoDownload = loadAutoDownload(library.sd_root);
#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
    const std::string biosOptionsPath = controlConfigDir(library.sd_root) + "/bios.conf";
    RomSettings biosOptions; biosOptions.load(biosOptionsPath);
    bool autoBios = biosOptions.getInt("auto", 1, 0, 1) != 0;
    auto requestBios = [&]() {
        std::vector<retrou::bios::Content> contents;
        for (const auto &rom : library.roms) contents.push_back({rom.platform, rom.path});
        startAssetDownload(library.sd_root, RETROU_CORE_SYSTEM, {}, false, false, false, std::move(contents), true);
    };
    if (autoBios) requestBios();
#endif
#ifdef RETROU_N64_ENGINE
    {
        std::ifstream profiles(library.sd_root + "/retrou/config/n64/GLideN64.downloaded.ini");
        std::ifstream custom(library.sd_root + "/retrou/config/n64/GLideN64.custom.ini");
        if (!profiles && !custom)
            startAssetDownload(library.sd_root, RETROU_CORE_SYSTEM, {}, false, false, false, {}, false, true);
    }
#endif
    bool downloadAllMode = false;
    std::vector<std::string> autoTitles;
    if (autoDownload)
        for (const auto &rom : library.roms) autoTitles.push_back(romAssetTitle(rom));
    // AS-2: metadata se actualiza al inicio incluso con auto-descarga apagada.
    startAssetDownload(library.sd_root, RETROU_CORE_SYSTEM, autoTitles,
                       autoDownload, autoDownload, false);

    std::map<std::string, std::string> metaDev, metaYear;
    loadMetaMap(library.sd_root, RETROU_CORE_SYSTEM, "developer", metaDev, library);
    loadMetaMap(library.sd_root, RETROU_CORE_SYSTEM, "releaseyear", metaYear, library);
    bool metaApplied = false;
    int settingsSection = -1; // -1 = section list, 0..6 = inside a section
    int sectionCursor = 0;
    int settingsItem = 0;
    // UPDATE-STABLE: el servicio corre en su propio hilo; la interfaz solo lee
    // status() y lanza check()/apply() por petición explícita del usuario.
    update::Service updater(library.sd_root, RETROU_CORE_SYSTEM);
    update::State updaterLastState = update::State::Idle;
    std::string updaterLocalVersion = update::buildVersion;
    bool updaterConfirm = false;
    // SISTEMA: menú de acciones y selector de aplicaciones (archivo por archivo).
    int updateChoice = 0;
    bool updatePicking = false;
    int updatePickRow = 0;
    std::vector<char> updatePicks(update::apps().size(), 0);
    // UPDATE-SELF-1: app que se esta ejecutando (no puede reemplazar su archivo).
    const int runningAppIndex = [&]() {
        for (int i = 0; i < static_cast<int>(update::apps().size()); ++i)
            if (std::string(update::apps()[i].id) == RETROU_CORE_SYSTEM) return i;
        return -1;
    }();
    const auto updaterInstalledFlags = [&](int app, bool &wuhb, bool &rpx) {
        wuhb = rpx = false;
        for (const auto &t : update::installedApps(library.sd_root))
            if (t.app == app) { wuhb = t.wuhb; rpx = t.rpx; return; }
    };
    // 0 comprobar, 1 actualizar todo con el ZIP, 2 actualizar todo archivo por
    // archivo, 3 elegir aplicaciones (incluye instalar las no instaladas).
    const auto updaterActions = [&]() {
        std::vector<int> out;
        const auto s = updater.status().state;
        if (s == update::State::Available) out = {1, 2, 3, 0};
        else if (s == update::State::Current || s == update::State::Complete || s == update::State::Failed) out = {3, 0};
        else out = {0};
        return out;
    };
    const auto updaterActionLabel = [](int action) {
        switch (action) {
            case 1: return std::string("Actualizar todo - paquete ZIP completo");
            case 2: return std::string("Actualizar todo - archivo por archivo");
            case 3: return std::string("Elegir aplicaciones...");
            default: return std::string("Buscar actualización");
        }
    };
    const auto refreshUpdaterLocalVersion = [&] {
        RomSettings versions;
        versions.load(library.sd_root + "/retrou/config/installed-versions.conf");
        updaterLocalVersion = versions.get(RETROU_CORE_SYSTEM, update::buildVersion);
        if (update::newer(update::buildVersion, updaterLocalVersion))
            updaterLocalVersion = update::buildVersion;
    };
    const auto enterSystemSection = [&] {
        refreshUpdaterLocalVersion();
        updaterConfirm = false;
        updateChoice = 0;
        updatePicking = false;
        if (updater.status().state == update::State::Idle) updater.check();
    };
    bool searchActive = false;
    std::string searchQuery;
    int searchCursor = 0;
    int scroll = 0;

    std::vector<int> visible;
    for (int i = 0; i < static_cast<int>(library.roms.size()); ++i) {
        visible.push_back(i);
    }
    bool favoritesOnly = false;
    bool sidebarOpen = false;
    bool settingsOpen = false;
    bool romOptionsOpen = false, mapReturnToRomOptions = false;
    int optionsRom = -1, optionsRow = 0;
    RomSettings editedOptions, generalCoreOptions;
#ifdef RETROU_NETPLAY
#ifdef RETROU_RETRONET
    netplay_set_logger(&netplayBridgeLog);
    netplay_retronet_set_role_hook(&setBootLogRole);
#else
    netplay_set_logger(&bootLog);
#endif
    NetplayDebugConfig netplayConfig;
    loadNetplayConfig(library.sd_root, netplayConfig);
#ifndef RETROU_RETRONET
    netplayConfig.retronet = false;
#endif
    {
        const std::string sharedName = loadSharedNetplayUsername(library.sd_root, "");
        if (!sharedName.empty()) {
            netplayConfig.username = sharedName;
        } else if (netplayConfig.username != "Invitado") {
            saveSharedNetplayUsername(library.sd_root, netplayConfig.username);
        }
        netplayConfig.username = normalizeNetplayUsername(netplayConfig.username);
    }
    netplayConfig.enabled = false;
    bool netplayArmed = netplayConfig.autoStart;
    bool netplayUiOpen = false;
    int netplayUiScreen = 0; // 0 principal, 1 crear sala, 2 unirse, 3 avanzadas
    int netplayUiRow = 0;
    int netplayUiEditField = -1; // 0 IP, 1 puerto, 2 contrasena, 3 usuario
    int netplayUiKeyCursor = 0;
    std::string netplayUiHost = netplayConfig.host;
    std::string netplayUiPort = std::to_string(netplayConfig.port);
    std::string netplayUiRoomCode = netplayConfig.retronetRoomCode;
    std::string netplayUiPassword;
    std::string netplayUiUsername = netplayConfig.username;
    auto commitNetplayUiUsername = [&]() {
        netplayUiUsername = normalizeNetplayUsername(netplayUiUsername);
        netplayConfig.username = netplayUiUsername;
        saveSharedNetplayUsername(library.sd_root, netplayUiUsername);
    };
    bool netplayUiKeepPassword = netplayConfig.hasPassword;
    std::string netplayUiStatus;
    std::string netplayUiBanner;
    std::string netplayLocalIp;
    std::string netplayInvitePassword;
    bool netplayInviteOpen = false;
    retrou::netplay_nat::Service netplayNatService;
    std::string netplayNatLastLog;
    bool netplayNatMappedNoticeShown = false;
    bool netplayCancelHoldActive = false;
    bool netplayCancelHoldCancelled = false;
    Uint32 netplayCancelHoldStart = 0;
    bool netplayAnnouncedGuest = false;
    std::string netplayNoticeBanner;
    Uint32 netplayNoticeUntil = 0;
    std::vector<std::string> netplayRecentRooms;
    loadNetplayRooms(library.sd_root, netplayRecentRooms);
    std::string netplayErrorBanner;
    Uint32 netplayErrorUntil = 0;
    int netplaySelectedRom = -1;      // ROM desde cuyas opciones se abrio Partida online
    bool netplayUiRoomOpen = true;    // crear sala: true = abierta, false = personalizada
    std::vector<netplay_room_info> netplayQuickRooms;
    int netplayQuickIndex = 0;
    int netplayQuickScroll = 0;
    std::string netplayQuickError;
    std::string netplayQuickSystem; // sistema de la busqueda en curso (plataforma FBNeo)
    bool netplayQuickSearchPending = false; // consulta asincrona al lobby en curso
    int netplayPendingLaunchRom = -1; // Partida rapida: lanzar esta ROM automaticamente
    static const char *kNetplayKbChars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_ ";
    const int kNetplayKbCharsLen = static_cast<int>(strlen(kNetplayKbChars));
#endif
    std::string optionsStatus;
    generalCoreOptions.load(library.sd_root + "/retrou/config/" RETROU_CORE_SYSTEM "/core-options.conf");
    // GBA (fase 0): el motor trae "Remove Known" por defecto; "Detect and Remove"
    // aprovecha mejor bucles de espera de los juegos. Se siembra como valor
    // general la primera vez y queda editable en core-options.conf y por ROM
    // desde «Este juego».
    if (std::string(RETROU_CORE_SYSTEM) == "gba" &&
        generalCoreOptions.get("core.mgba_idle_optimization").empty()) {
        generalCoreOptions.set("core.mgba_idle_optimization", "Detect and Remove");
        const std::string configDir = library.sd_root + "/retrou/config/" RETROU_CORE_SYSTEM;
        makeDataDirectory(configDir);
        generalCoreOptions.save(configDir + "/core-options.conf");
    }
    uint32_t lastStickDir = 0; // última dirección del stick para la navegación UI
    uint32_t wpadNavLastBits[4] = {0, 0, 0, 0}; // CTRL-4: edge por mando externo
    bool wpadHomeHeld[4] = {false, false, false, false};
    bool vpadComboHeld = false;
    bool wpadComboHeld[4] = {false, false, false, false};
    int sidebarIndex = 0;
    int focused = 0;
    int sortMode = 0;      // 0 name, 1 region
    int regionFilter = 0;  // 0 all, 1 USA, 2 Europe, 3 Japan
    int alphaFilter = 0;   // 0 = All, 1 = favoritos, 2 = #, 3..28 = A..Z
    RomSettings screenEffects;
    const std::string screenEffectsPath = library.sd_root + "/retrou/config/" RETROU_CORE_SYSTEM "/screen.conf";
    screenEffects.load(screenEffectsPath);
    int crtFilter = screenEffects.getInt("crt", 0, 0, 1);
    const int crtRow =
#ifdef RETROU_N64_ENGINE
        7;
#elif defined(RETROU_VIDEO_FILTERS)
        6;
#else
        3;
#endif
    const int defaultsRow = crtRow + 1;
#ifdef RETROU_VIDEO_FILTERS
    // GBA: la configuracion validada por el usuario (bilineal y nitidez 1)
    // pasa a ser la de una instalacion nueva; su screen.conf existente manda.
    const bool gbaBilinearDefault = std::string(RETROU_CORE_SYSTEM) == "gba";
    int gameSampling = screenEffects.getInt("sampling", gbaBilinearDefault ? 1 : 0, 0, 1);
    int gameSharpness = screenEffects.getInt("sharpness", gbaBilinearDefault ? 1 : 0, 0, 3);
    int gameFxaa = screenEffects.getInt("fxaa", 0, 0, 1);
    auto saveGameFilters = [&] {
        screenEffects.set("sampling", std::to_string(gameSampling));
        screenEffects.set("sharpness", std::to_string(gameSharpness));
        screenEffects.set("fxaa", std::to_string(gameFxaa));
        return screenEffects.save(screenEffectsPath);
    };
#endif
    auto saveCrt = [&] {
        screenEffects.set("crt", std::to_string(crtFilter));
        return screenEffects.save(screenEffectsPath);
    };
#ifdef RETROU_N64_ENGINE
    int romMenuIndex = -1;
    int romMenuRow = 0;
    bool libraryCheatsOpen = false;
    N64CheatPanel cheatPanel;
    RomSettings pictureQuality;
    const std::string qualityPath = library.sd_root + "/retrou/config/n64/picture.conf";
    pictureQuality.load(qualityPath);
    int sharpness = pictureQuality.getInt("sharpness", 2, 0, 3);
    int outputFilter = pictureQuality.getInt("filter", 0, 0, 1);
    int edgeFilter = pictureQuality.getInt("edges", 2, 0, 3);
    int anisotropy = pictureQuality.getInt("anisotropy", 1, 0, 2);
    auto applyPictureQuality = [&] {
        n64_video_set_quality(outputFilter, edgeFilter, sharpness, anisotropy, crtFilter);
    };
    applyPictureQuality();
#else
    int retroMenuIndex = -1;
    int retroMenuRow = 0;
#endif

    auto rebuildVisible = [&]() {
        visible.clear();
        const std::string q = searchFold(searchQuery);
        for (int i = 0; i < static_cast<int>(library.roms.size()); ++i) {
#ifdef RETROU_ATARI_MULTI
            if (systemFilter && library.roms[i].platform != (systemFilter == 1 ? "atari2600" : systemFilter == 2 ? "atari5200" : "atari7800")) continue;
#endif
            if (std::string(RETROU_CORE_SYSTEM) == "fbneo" && systemFilter) {
                const std::string &p = library.roms[i].platform;
                if (systemFilter == 1 && p != "neogeo" && p != "neocd" && p != "arcade") continue;
                if (systemFilter == 2 && p != "pocket" && p != "pocketcolor") continue;
                if (systemFilter == 3 && p.compare(0, 3, "cps") != 0) continue;
            }
            if (std::string(RETROU_CORE_SYSTEM) == "gba" && systemFilter) {
                const std::string &p = library.roms[i].platform;
                if (systemFilter == 1 && p != "gb") continue;
                if (systemFilter == 2 && p != "gbc") continue;
                if (systemFilter == 3 && p != "gba") continue;
            }
            if (favoritesOnly && !library.roms[i].favorite) continue;
            if (regionFilter != 0 && detectRegion(library.roms[i].title) != regionFilter) {
                continue;
            }
            if (viewMode != 0 && alphaFilter >= 2) {
                const unsigned char first = library.roms[i].title.empty() ? 0 :
                    static_cast<unsigned char>(library.roms[i].title.front());
                const char letter = static_cast<char>(std::toupper(first));
                if (alphaFilter == 2 ? (letter >= 'A' && letter <= 'Z')
                                     : letter != 'A' + alphaFilter - 3) continue;
            }
            if (!q.empty() && searchFold(library.roms[i].title).find(q) == std::string::npos) {
                continue;
            }
            visible.push_back(i);
        }
        std::sort(visible.begin(), visible.end(), [&](int a, int b) {
            const RomEntry &ra = library.roms[a];
            const RomEntry &rb = library.roms[b];
            if (sortMode == 1) {
                const int ka = detectRegion(ra.title);
                const int kb = detectRegion(rb.title);
                const int oa = ka == 0 ? 4 : ka;
                const int ob = kb == 0 ? 4 : kb;
                if (oa != ob) return oa < ob;
            } else if (sortMode == 2) {
                auto ita = ra.platform == "neocd" ? metaYear.end() : metaYear.find(ra.system == "atari" ? romAssetTitle(ra) : ra.title);
                auto itb = rb.platform == "neocd" ? metaYear.end() : metaYear.find(rb.system == "atari" ? romAssetTitle(rb) : rb.title);
                const std::string ya = ita != metaYear.end() ? ita->second : titleYear(ra.title);
                const std::string yb = itb != metaYear.end() ? itb->second : titleYear(rb.title);
                if (ya != yb) return ya < yb;
            } else if (sortMode == 3) {
                auto ita = ra.platform == "neocd" ? metaDev.end() : metaDev.find(ra.system == "atari" ? romAssetTitle(ra) : ra.title);
                auto itb = rb.platform == "neocd" ? metaDev.end() : metaDev.find(rb.system == "atari" ? romAssetTitle(rb) : rb.title);
                const std::string da = ita != metaDev.end() ? ita->second : std::string();
                const std::string db = itb != metaDev.end() ? itb->second : std::string();
                if (da != db) return da < db;
            } else if (sortMode == 4) {
                if (ra.favorite != rb.favorite) return ra.favorite;
            }
            return ra.title < rb.title;
        });
        if (focused >= static_cast<int>(visible.size())) focused = 0;
        scroll = 0;
    };

    auto changeAlphaFilter = [&](int next) {
        if (next == alphaFilter) return;
        alphaFilter = next;
        favoritesOnly = alphaFilter == 1;
        focused = 0;
        scroll = 0;
        rebuildVisible();
    };

    auto changeSystem = [&](int next) {
        systemFilter = (next + 4) % 4; alphaFilter = 0; favoritesOnly = false;
        focused = scroll = 0; rebuildVisible(); saveViewOptions();
    };
    rebuildVisible();
    const int rows = 2;
    const float gridX = 24.0f, gridY = 88.0f;
    const float gridW = 1280.0f - 48.0f, gridH = 560.0f;
    const float gap = 14.0f;
    float cardW = (gridW - gap * (columns - 1)) / columns;
    float cardH = (gridH - gap * (rows - 1)) / rows;
    float coverH = cardH * 0.62f;
    int lastColumns = columns;

    image::AsyncLoader artLoader;
    std::map<int, Texture> coverCache;
    std::vector<int> coverOrder;
    static Texture thumbTex = -2;
    if (thumbTex == -2) {
        thumbTex = image::loadFromMemory(
            _binary_icon_png_start,
            static_cast<size_t>(_binary_icon_png_end - _binary_icon_png_start));
        if (thumbTex < 0) {
            thumbTex = image::loadFromFile(
                (library.sd_root + "/retrou/thumb_" + RETROU_CORE_SYSTEM + ".png").c_str());
        }
        if (thumbTex < 0) thumbTex = makeCover(54, 72, 120, 10, 14, 24);
        bootLog(thumbTex >= 0 ? "cover_fallback_ready" : "cover_fallback_failed");
    }
    auto getCover = [&](int romIndex) -> Texture {
        auto it = coverCache.find(romIndex);
        if (it != coverCache.end()) {
            coverOrder.erase(std::remove(coverOrder.begin(), coverOrder.end(), romIndex),
                             coverOrder.end());
            coverOrder.push_back(romIndex);
            return it->second;
        }
        return thumbTex; // Missing artwork is decoded by artLoader, never from draw calls.
    };
    auto clearCoverCache = [&]() {
        artLoader.reset();
        GX2DrawDone();
        for (auto &entry : coverCache)
            if (entry.second >= 0 && entry.second != thumbTex)
                destroyTexture(entry.second);
        coverCache.clear();
        coverOrder.clear();
    };
    unsigned seenCoverGeneration = 0;

    std::map<int, Texture> backdropCache;
    auto getBackdrop = [&](int romIndex) -> Texture {
        auto it = backdropCache.find(romIndex);
        if (it != backdropCache.end()) return it->second;
        return -1; // Background requests use the same bounded CPU loader.
    };
    // CTRL-3: imagen del mando de la consola para el editor de mapeo
    // (carga perezosa del PNG incrustado).
    Texture padTexture = -1;
    auto getPadTexture = [&]() -> Texture {
        if (padTexture < 0) {
            padTexture = image::loadFromMemory(
                RETROU_PAD_START(RETROU_PAD_PNG),
                static_cast<size_t>(RETROU_PAD_END(RETROU_PAD_PNG) -
                                    RETROU_PAD_START(RETROU_PAD_PNG)));
        }
        return padTexture;
    };
    // CTRL-IMG-1: miniaturas por tipo de mando para las tarjetas de Controles.
    // Indice: 0 GamePad, 1 Wii U Pro, 2 Classic, 3 Wii Remote, 4 Remote+Nunchuk.
    std::array<Texture, 5> controllerTex{{-1, -1, -1, -1, -1}};
    auto getControllerTexture = [&](int kind) -> Texture {
        if (kind < 0 || kind >= 5) return -1;
        if (controllerTex[kind] < 0) {
            static const unsigned char *starts[5] = {
                _binary_pad_gamepad_png_start, _binary_pad_pro_png_start,
                _binary_pad_classic_png_start, _binary_pad_wiimote_png_start,
                _binary_pad_nunchuk_png_start};
            static const unsigned char *ends[5] = {
                _binary_pad_gamepad_png_end, _binary_pad_pro_png_end,
                _binary_pad_classic_png_end, _binary_pad_wiimote_png_end,
                _binary_pad_nunchuk_png_end};
            controllerTex[kind] = image::loadFromMemory(
                starts[kind], static_cast<size_t>(ends[kind] - starts[kind]));
        }
        return controllerTex[kind];
    };

    uint32_t focusedTick = SDL_GetTicks();
    int lastFocused = -1;
    int lastFocusedRom = -1;
    int activeRom = -1;

    std::string saveRoot = library.sd_root + "/retrou/saves/" RETROU_CORE_SYSTEM;
    mkdir((library.sd_root + "/retrou/saves").c_str(), 0777);
    mkdir(saveRoot.c_str(), 0777);
    mkdir((saveRoot + "/save").c_str(), 0777);
    std::string snapRoot = library.sd_root + "/retrou/snap/" RETROU_CORE_SYSTEM;
    mkdir((library.sd_root + "/retrou/snap").c_str(), 0777);
    mkdir(snapRoot.c_str(), 0777);
    auto snapPath = [&](int slot) -> std::string {
        std::string safe = activeRom >= 0 ? library.roms[activeRom].title : std::string("state");
        if (activeRom >= 0 && (std::string(RETROU_CORE_SYSTEM) == "msx" || std::string(RETROU_CORE_SYSTEM) == "fbneo"
            || (std::string(RETROU_CORE_SYSTEM) == "gba" && library.roms[activeRom].platform != "gba")
#ifdef RETROU_ATARI_MULTI
            || library.roms[activeRom].platform != "atari2600"
#endif
            )) {
            const auto identity = romOptionsPath(library.sd_root, gameDataSystem(library.roms[activeRom]), library.roms[activeRom].path);
            safe = library.roms[activeRom].platform + "-" + identity.substr(identity.find_last_of('/') + 1, 16);
        }
        for (char &c : safe) {
            if (std::string("&*/:`<>?\\|\"").find(c) != std::string::npos) c = '_';
        }
        return snapRoot + "/" + safe + "-" + std::to_string(slot + 1) + ".state";
    };

    std::map<int, std::string> titleCache;
    auto getTitle = [&](int romIndex) -> const std::string & {
        auto it = titleCache.find(romIndex);
        if (it != titleCache.end()) return it->second;
        titleCache[romIndex] =
            text::fitText(library.roms[romIndex].title.c_str(), 15, cardW - 24.0f);
        return titleCache[romIndex];
    };

    text::prewarm("Biblioteca", 34);
    text::prewarm("FILTRAR Y ORGANIZAR", 16);
    text::prewarm("Buscar", 15);
    text::prewarm("Ordenar por", 15);
    text::prewarm("Región", 15);
    text::prewarm("Favoritos", 15);
    text::prewarm("Nombre", 15);
    text::prewarm("Todas", 15);
    text::prewarm("USA", 15);
    text::prewarm("Europa", 15);
    text::prewarm("Japón", 15);
    text::prewarm("Sí", 15);
    text::prewarm("No", 15);
    text::prewarm("Ajustes", 34);
    text::prewarm("PERSONALIZAR", 24);
    text::prewarm("ASSETS", 24);
    text::prewarm("CONTROLES", 24);
    text::prewarm("SONIDO", 24);
    text::prewarm("VÍDEO", 24);
    text::prewarm("Tema", 22);
    text::prewarm("Gris", 22);
    text::prewarm("Azul", 22);
    text::prewarm("Verde", 22);
    text::prewarm("Dorado", 22);
    text::prewarm("Rosa", 22);
    text::prewarm("Original", 22);
    text::prewarm("Ajustar", 22);
    text::prewarm("Entero", 22);
    text::prewarm("Estirar", 22);
    text::prewarm("Aspecto", 22);
    text::prewarm("Escala", 22);
    text::prewarm("Pendiente", 22);
    text::prewarm("Mando 1", 22);
    text::prewarm("GamePad", 22);
    text::prewarm("Wii U Pro Controller", 22);
    text::prewarm("Classic Controller", 22);
    text::prewarm("Wii Remote + Nunchuk", 22);
    text::prewarm("Wii Remote", 22);
    text::prewarm("Mapear botones", 34);
    text::prewarm("Mapear botones  (A)", 22);
    text::prewarm("Mando 2", 22);
    text::prewarm("Sin mapear", 24);
    text::prewarm("Stick Arriba", 24);
    text::prewarm("Stick Abajo", 24);
    text::prewarm("Stick Izquierda", 24);
    text::prewarm("Stick Derecha", 24);
    text::prewarm("Pulsa un botón para ", 22);
    text::prewarm("Pulsa un botón para añadir a ", 22);
    text::prewarm("La captura admite GamePad o Pro/Classic según el dispositivo", 14);
    text::prewarm("Mando Pro / Classic", 16);
    text::prewarm("A  CAMBIAR    Y  AÑADIR    X  DESASIGNAR    -  REINICIAR    L/R  DISPOSITIVO    B  VOLVER", 14);
    for (int i = 0; i < kStoredActions; ++i) text::prewarm(retroName(i), 24);
    text::prewarm("Dispositivo: GamePad    (L/R cambia)", 16);
    text::prewarm("Dispositivo: Mando Pro / Classic    (L/R cambia)", 16);
#ifdef RETROU_N64_ENGINE
    text::prewarm("Z: gatillo detrás del stick", 16);
    text::prewarm("L: gatillo superior izquierdo", 16);
    text::prewarm("R: gatillo superior derecho", 16);
#endif
    text::prewarm("Columnas", 22);
    text::prewarm("Carátulas", 22);
    text::prewarm("Música", 22);
    text::prewarm("Efectos", 22);
    text::prewarm("Volumen", 22);
    text::prewarm("ESP", 16);
    text::prewarm("BORR", 16);
    text::prewarm("OK", 16);
    text::prewarm("Buscar...", 24);
    text::prewarm("A  TECLA    B  BORRAR    X  ACEPTAR    L  CANCELAR", 15);
    text::prewarm("A  ABRIR    B  BIBLIOTECA", 15);
    text::prewarm("IZQ/DER  CAMBIAR    B  ATRÁS", 15);
    text::prewarm("Sin ROMs", 24);
    text::prewarm("A  JUGAR    X  FAVORITO    -  FILTROS    +  AJUSTES", 15);
    text::prewarm("MENU", 26);
    text::prewarm("Continuar", 20);
    text::prewarm("Guardar estado", 20);
    text::prewarm("Cargar estado", 20);
    text::prewarm("Cerrar core", 20);
    text::prewarm(RETROU_CORE_LABEL, 12);
#ifdef RETROU_NETPLAY
    text::prewarm("Conectando...", 22);
    text::prewarm("Sincronizando...", 22);
    text::prewarm("Juego en pausa", 22);
    text::prewarm("Partida online", 30);
    text::prewarm("Crear sala", 25);
    text::prewarm("Unirse a sala", 25);
    text::prewarm("Partida rapida", 25);
    text::prewarm("Partida personalizada", 25);
    text::prewarm("Unirse", 22);
    text::prewarm("Salir", 25);
    text::prewarm("Puerto: ", 23);
    text::prewarm("Contrasena: ", 23);
    text::prewarm("Partida aparte: ", 23);
    text::prewarm("Iniciar sala", 23);
    text::prewarm("Volver", 23);
    text::prewarm("IP / host: ", 22);
    text::prewarm("Ultima sala: ", 22);
    text::prewarm("Conectar", 22);
    text::prewarm("Partida online: guardado", 28);
    text::prewarm("Compartir progreso del host", 21);
    text::prewarm("Guardar aparte", 21);
    text::prewarm("MENU ONLINE", 24);
    text::prewarm("Mapear controles", 21);
    text::prewarm("Abandonar sala", 21);
    text::prewarm("Salir del juego", 21);
    text::prewarm("ZL PARTIDA ONLINE   ZR CREAR SALA", 15);
    text::prewarm("Expulsar invitado", 20);
    text::prewarm("Cerrar sala", 20);
#endif

    FrontendCore core;
#ifdef RETROU_NETPLAY
    netplay_session_set_stage_hook([](unsigned stage) {
        g_coreSubstage.store(stage, std::memory_order_relaxed);
    });
    core.setDebugStageHook([](unsigned stage) {
        g_coreSubstage.store(stage, std::memory_order_relaxed);
    });
#endif
#ifndef RETROU_N64_ENGINE
    LibretroCheatPanel retroCheatPanel;
    bool retroCheatsOpen = false;
    auto applyRetroCheats = [&]() {
        core.cheatReset();
        std::vector<std::string> codes;
        retroCheatPanel.collectEnabled(codes);
        for (size_t i = 0; i < codes.size(); ++i)
            core.cheatSet(static_cast<unsigned>(i), true, codes[i].c_str());
#ifdef RETROU_NETPLAY
        netplaySetProfileCheatCodes(codes);
#endif
    };
    auto prepareRetroCheats = [&](int romIndex) {
        retroCheatsOpen = false;
        if (romIndex < 0 || romIndex >= static_cast<int>(library.roms.size())) return;
        const auto &rom = library.roms[romIndex];
        retroCheatPanel.stopDownloads();
        retroCheatPanel.prepareLaunch(library.sd_root, rom.title, rom.system, rom.platform);
        applyRetroCheats();
    };
#endif
    std::string error;
    core.setSystemDirectory(library.sd_root + "/retrou/config/" RETROU_CORE_SYSTEM "/system");
    core.setSaveDirectory(saveRoot + "/save");
    makeDataDirectory(library.sd_root + "/retrou/config/" RETROU_CORE_SYSTEM "/system/fbneo");
    core.coreOptions().setValues(generalCoreOptions.coreValues(RomSettings{}));
    const char *libraryGlyphs = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 .,:;!?+-_()/&'éáíóúñÉÁÍÓÚÑ";
    for (int size : {15, 20, 22, 24}) text::prewarm(libraryGlyphs, size);
    bootLog("before_static_core");
    if (!core.loadStaticCore(nullptr, nullptr, error)) {
        bootLog("static_core_failed");
        stopAssetDownload();
        return 1;
    }
    bootLog("static_core_ready");
    core.setSaveDirectory(saveRoot + "/save");
    core.setControllers(nullptr, nullptr);
    core.setVpadEnabled(true);
    core.setVideoOptions(videoAspect, videoScale, videoFilter);
    core.setExternalAudioDevice(g_uiDevice, g_uiDeviceRate);
    core.setAudioOptions(coreVolume, 0);

    wpad_input_init();
    // Controllers are re-detected in the loop (hot-plug): poll first, then
    // rebuild the device list and the core port assignment when it changes.
    std::vector<int> proChannels;
    std::array<int, 4> slotChannels{{-1, -1, -1, -1}};
    std::array<int, 4> slotTypes{{WPAD_TYPE_NONE, WPAD_TYPE_NONE,
                                  WPAD_TYPE_NONE, WPAD_TYPE_NONE}};
    std::vector<std::string> devOpts;   // core port 1 options: GamePad + Pros
    std::vector<std::string> p2Opts;    // core port 2 options: none + Pros
    auto applyControlMaps = [&]() {
        core.setVpadActionMap(vpadMap);
        core.setWpadActionMap(proMap);
    };
    auto refreshControllers = [&]() {
#ifndef RETROU_N64_ENGINE
        player1Device = n64Devices[0];
        player2Device = hasSecondCorePort() ? n64Devices[1] + 1 : 0;
#endif
        proChannels = wpad_input_channels();
        const auto &states = wpad_input_states();
        // Conserva el slot logico al perder el canal. Una reconexion en otro
        // canal reclama primero un slot libre del mismo tipo.
        for (int i = 0; i < 4; ++i) {
            const int ch = slotChannels[i];
            if (ch >= 0 && (states[ch].type != slotTypes[i] || !states[ch].connected)) {
                slotChannels[i] = -1;
                bootLog(("controller_disconnected slot=" + std::to_string(i)).c_str());
            }
        }
        for (int ch : proChannels) {
            if (std::find(slotChannels.begin(), slotChannels.end(), ch) != slotChannels.end())
                continue;
            int slot = -1;
            for (int i = 0; i < 4; ++i)
                if (slotChannels[i] < 0 && slotTypes[i] == states[ch].type) { slot = i; break; }
            if (slot < 0) for (int i = 0; i < 4; ++i)
                if (slotChannels[i] < 0 && slotTypes[i] == WPAD_TYPE_NONE) { slot = i; break; }
            if (slot < 0) for (int i = 0; i < 4; ++i)
                if (slotChannels[i] < 0 && player1Device != i + 1 && player2Device != i + 2)
                    { slot = i; break; }
            if (slot < 0) continue;
            slotChannels[slot] = ch;
            slotTypes[slot] = states[ch].type;
            bootLog(("controller_rebound slot=" + std::to_string(slot) +
                     " channel=" + std::to_string(ch) +
                     " type=" + std::to_string(states[ch].type)).c_str());
        }
        // Si el nuevo canal apareció antes de caducar el viejo, recupera el
        // slot seleccionado en cuanto se confirme la desconexión.
        for (int target : {player1Device - 1, player2Device - 2}) {
            if (target < 0 || target >= 4 || slotChannels[target] >= 0 ||
                slotTypes[target] == WPAD_TYPE_NONE) continue;
            for (int i = 0; i < 4; ++i) {
                if (i == target || slotChannels[i] < 0 ||
                    slotTypes[i] != slotTypes[target] ||
                    player1Device == i + 1 || player2Device == i + 2) continue;
                slotChannels[target] = slotChannels[i];
                slotChannels[i] = -1;
                bootLog(("controller_restored slot=" + std::to_string(target) +
                         " channel=" + std::to_string(slotChannels[target])).c_str());
                break;
            }
        }
        // El indice de cada opcion permanece fijo mientras la app esta abierta.
        int typeCount[5] = {0, 0, 0, 0, 0};
        int typeSeen[5] = {0, 0, 0, 0, 0};
        for (int type : slotTypes) if (type != WPAD_TYPE_NONE) typeCount[type]++;
        devOpts.clear();
        devOpts.push_back("GamePad");
        p2Opts.clear();
        p2Opts.push_back("-");
        p2Opts.push_back("GamePad");
        for (int i = 0; i < 4; ++i) {
            const int t = slotTypes[i];
            std::string name = t == WPAD_TYPE_NONE ? "Mando sin conectar" : wpadTypeLabel(t);
            if (t != WPAD_TYPE_NONE && typeCount[t] > 1)
                name += " " + std::to_string(++typeSeen[t]);
            if (slotChannels[i] < 0 && t != WPAD_TYPE_NONE) name += " (desconectado)";
            devOpts.push_back(name);
            p2Opts.push_back(name);
        }
        if (player1Device >= static_cast<int>(devOpts.size())) player1Device = 0;
        if (player2Device >= static_cast<int>(p2Opts.size())) player2Device = 0;
        auto chan1 = [&](int dev) -> int {
            return dev >= 1 && dev <= 4 ? slotChannels[dev - 1] : -1;
        };
        auto chan2 = [&](int dev) -> int {
            return dev >= 2 && dev <= 5 ? slotChannels[dev - 2] : -1;
        };
        core.setWpadPorts(chan1(player1Device), hasSecondCorePort() ? chan2(player2Device) : -1);
        // El GamePad alimenta el puerto del core donde esté asignado
        // (Mando 1 tiene prioridad si está en ambos).
        int vpadPort = -1;
        if (player1Device == 0) vpadPort = 0;
        else if (hasSecondCorePort() && player2Device == 1) vpadPort = 1;
        core.setVpadPort(vpadPort);
core.setPortDevices(n64Devices, slotChannels);
        applyControlMaps();
    };
    wpad_input_poll();
    refreshControllers();

    bool inGame = false;
#ifdef RETROU_N64_ENGINE
    bool n64Running = false;
    unsigned n64LastStartupStage = ~0u;
    bool n64LaunchPending = false;
    bool n64NeedsGx2Restore = false;
    bool n64FirstFrameAfterRestore = false;
    bool n64MenuVisible = false;
    N64StateFeedback n64StateFeedback;
    int n64ThumbnailGeneration = 0;
    bool n64ExitToSystem = false;
    bool n64RestartPending = false;
    int n64MenuStateError = 0;
    bool n64MapCapture = false, n64MapArmed = false;
    int n64CaptureShown = -1;
    int n64CaptureMode = 1, n64OrderJoined = 0, n64OrderNeeded = 0;
    std::array<int, 4> n64OrderBackup{};
    uint32_t n64MapUntil = 0;
    int n64ControlPort = 0;
    int n64ControlRow = 0;
    std::array<uint16_t, 160 * 120> n64MenuThumbnail{};
    static std::array<std::array<uint16_t, 160 * 120>, 4> n64SavedThumbs{};
    std::array<bool, 4> n64HasSavedThumb{};
#endif
    auto loadRomMaps = [&](int index) {
        vpadMap = globalVpadMap; proMap = globalProMap;
        n64Devices = globalN64Devices;
        RomSettings options; options.load(romOptionsPath(library.sd_root, gameDataSystem(library.roms[index]), library.roms[index].path));
        if (options.get("map.format") != "deltas") {
            int ignored1 = 0, ignored2 = 0;
            loadControlOptions(library.sd_root, ignored1, ignored2, vpadMap, proMap, romControlPath(library.sd_root, library.roms[index].path));
        }
        for (int port = 0; port < 4; ++port)
            n64Devices[port] = options.getInt("port." + std::to_string(port), n64Devices[port], -1, 4);
        for (int device = 0; device < 2; ++device) {
            auto &map = device == 0 ? vpadMap : proMap;
            for (int action = 0; action < kStoredActions; ++action) {
                const auto value = options.get(std::string(device == 0 ? "map.gamepad." : "map.pro.") + std::to_string(action));
                if (value.empty()) continue;
                char *end = nullptr; errno = 0; const auto mask = std::strtoull(value.c_str(), &end, 10);
                if (!errno && end && !*end && mask <= 0xffffffffULL) map.sources[action] = static_cast<uint32_t>(mask);
                else bootLog("rom_map_invalid");
            }
        }
        core.setPortDevices(n64Devices, slotChannels);
        applyControlMaps();
    };
#ifdef RETROU_FBNEO
    bool fbneoOnlineControls = false;
#endif
    auto persistControls = [&]() {
#ifdef RETROU_FBNEO
        if (fbneoOnlineControls && inGame && activeRom >= 0) {
            RomSettings options;
            const std::string path = controlConfigDir(library.sd_root) + "/online-controls.conf";
            options.load(path);
            options.set("p1", std::to_string(player1Device));
            options.set("p2", std::to_string(player2Device));
            for (int port = 0; port < 4; ++port)
                options.set("port." + std::to_string(port), std::to_string(n64Devices[port]));
            for (int device = 0; device < 2; ++device) {
                const auto &m = device == 0 ? vpadMap : proMap;
                for (int a = 0; a < kStoredActions; ++a)
                    options.set(std::string(device == 0 ? "map.gamepad." : "map.pro.") + std::to_string(a),
                                std::to_string(m.sources[a]));
            }
            std::string reason;
            const bool saved = options.save(path, &reason);
            bootLog(((saved ? "online_controls_saved " : "online_controls_save_failed ") + path).c_str());
            return;
        }
#endif
#ifndef RETROU_N64_ENGINE
        player1Device = n64Devices[0];
        player2Device = hasSecondCorePort() ? n64Devices[1] + 1 : 0;
        if (!inGame && !mapReturnToRomOptions) globalN64Devices = n64Devices;
#endif
#ifdef RETROU_N64_ENGINE
        if (!inGame && !mapReturnToRomOptions) {
            std::ofstream ports(n64PortsPath, std::ios::trunc);
            if (ports) {
                ports << "v1";
                for (int device : n64Devices) ports << ' ' << device;
                ports << '\n';
                ports.flush();
            }
            globalN64Devices = n64Devices;
            bootLog(ports ? "n64_ports_saved" : "n64_ports_save_failed");
        }
#endif
        if ((inGame && activeRom >= 0) || (mapReturnToRomOptions && optionsRom >= 0)) {
            const int index = inGame ? activeRom : optionsRom;
            const std::string path = romOptionsPath(library.sd_root, gameDataSystem(library.roms[index]), library.roms[index].path);
            RomSettings options; options.load(path); options.set("map.format", "deltas");
            for (int port = 0; port < controlPortCount(); ++port) {
                const auto key = "port." + std::to_string(port);
                if (n64Devices[port] == globalN64Devices[port]) options.erase(key);
                else options.set(key, std::to_string(n64Devices[port]));
            }
            for (int device = 0; device < 2; ++device) {
                const auto &current = device == 0 ? vpadMap : proMap;
                const auto &base = device == 0 ? globalVpadMap : globalProMap;
                for (int action = 0; action < kStoredActions; ++action) {
                    const auto key = std::string(device == 0 ? "map.gamepad." : "map.pro.") + std::to_string(action);
                    if (current.sources[action] == base.sources[action]) options.erase(key);
                    else options.set(key, std::to_string(current.sources[action]));
                }
            }
            std::string reason;
            const bool saved = options.save(path, &reason);
            bootLog(((saved ? "rom_controls_saved " : "rom_controls_save_failed ") + path + " " + reason).c_str());
            if (index == optionsRom) editedOptions = options;
        } else {
#ifdef RETROU_FBNEO
            std::ofstream ports(controlConfigDir(library.sd_root) + "/ports.conf", std::ios::trunc);
            if (ports) { ports << "v1"; for (int device : n64Devices) ports << ' ' << device; ports << '\n'; }
            globalN64Devices = n64Devices;
#endif
            const bool saved = saveControlOptions(library.sd_root, player1Device, player2Device,
                                                  vpadMap, proMap);
            globalPlayer1 = player1Device;
            globalPlayer2 = player2Device;
            globalVpadMap = vpadMap;
            globalProMap = proMap;
            bootLog(saved ? "global_controls_saved" : "global_controls_save_failed");
        }
    };
    auto restoreGlobalControls = [&]() {
        loadVideoOptions(library.sd_root, videoAspect, videoScale, videoFilter, videoOutput);
        core.setVideoOptions(videoAspect, videoScale, videoFilter);
        core.coreOptions().setValues(generalCoreOptions.coreValues(RomSettings{}));
        n64Devices = globalN64Devices;
        player1Device = globalPlayer1;
        player2Device = globalPlayer2;
        vpadMap = globalVpadMap;
        proMap = globalProMap;
        refreshControllers();
        bootLog("global_controls_restored");
    };
    struct GameOptionRow { std::string key, label; std::vector<std::string> values, labels; };
    auto optionsPath = [&](int index) { return romOptionsPath(library.sd_root, gameDataSystem(library.roms[index]), library.roms[index].path); };
    auto saveGameOptions = [&](const RomSettings &options, int index) {
        std::string reason;
        const std::string path = optionsPath(index);
        const bool saved = options.save(path, &reason);
        bootLog(((saved ? "rom_options_saved " : "rom_options_save_failed ") + path + " " + reason).c_str());
        return saved;
    };
    auto selectRomCore = [&](int index) {
#ifdef RETROU_ATARI_MULTI
        if (index < 0 || index >= static_cast<int>(library.roms.size())) return false;
        const std::string system = library.roms[index].platform;
        const bool changing = core.atariSystem() != system;
        if (inGame) {
            if (changing) { error = "Cierra el juego antes de cambiar de motor"; return false; }
            // Quick settings must not replace the active ROM's hashed SRAM directory.
            return true;
        }
        const std::string identity = gameDataSystem(library.roms[index]);
        const std::string config = library.sd_root + "/retrou/config/" + identity;
        makeDataDirectory(config + "/system");
        core.setSystemDirectory(config + "/system");
        saveRoot = library.sd_root + "/retrou/saves/" + identity;
        snapRoot = library.sd_root + "/retrou/snap/" + identity;
        makeDataDirectory(saveRoot + "/save"); makeDataDirectory(snapRoot);
        core.setSaveDirectory(saveRoot + "/save");
        if (!core.selectAtariCore(system, error)) return false;
        if (changing) {
            g_atariSystem = system;
            vpadMap = defaultActionMap(kVpadButtons, kVpadBtnCount);
            proMap = defaultActionMap(kProButtons, kProBtnCount);
            player1Device = 0; player2Device = 0;
            loadControlOptions(library.sd_root, player1Device, player2Device, vpadMap, proMap);
            n64Devices = {{player1Device, player2Device == 0 ? -1 : player2Device - 1, -1, -1}};
            globalN64Devices = n64Devices;
            globalPlayer1 = player1Device; globalPlayer2 = player2Device;
            globalVpadMap = vpadMap; globalProMap = proMap;
            makeDataDirectory(controlConfigDir(library.sd_root) + "/profiles");
            makeDataDirectory(controlConfigDir(library.sd_root) + "/rom-maps");
            refreshControllers();
        }
#else
        (void)index;
#endif
        return true;
    };
    auto openRomOptions = [&](int index) {
        if (index < 0 || index >= static_cast<int>(library.roms.size())) return;
        if (!selectRomCore(index)) return;
        optionsRom = index; editedOptions.load(optionsPath(index)); optionsRow = 0;
        optionsStatus.clear(); romOptionsOpen = true;
    };
    auto gameOptionRows = [&]() {
        std::vector<GameOptionRow> result;
#ifdef RETROU_ATARI_MULTI
        if (optionsRom >= 0) result.push_back({"@engine", std::string("Motor: ") + retrou::atariEngine(library.roms[optionsRom].platform), {}, {}});
#endif
        result.push_back({"@controls", "Controles y teclado", {}, {}});
        if (std::string(RETROU_CORE_SYSTEM) == "msx") {
            result.push_back({"msx_preset", "Preset de maquina", {"Auto", "MSX", "MSX2", "MSX2+", "MSXturboR"}, {"Automatico", "MSX", "MSX2", "MSX2+", "turboR"}});
            const std::vector<std::string> keys = {"0", "32", "13", "282", "283", "284", "285", "286", "27"};
            const std::vector<std::string> labels = {"Sin tecla", "Espacio", "Enter", "F1", "F2", "F3", "F4", "F5", "Escape"};
            for (const char *name : {"X", "Y", "R"}) result.push_back({std::string("key.") + name, std::string("Tecla en ") + name, keys, labels});
            if (inGame) result.push_back({"@keyboard", "Abrir teclado virtual", {}, {}});
        }
#ifndef RETROU_N64_ENGINE
        result.push_back({"aspect", "Aspecto", {"-1", "0", "1", "2"}, {"General", "Original", "4:3", "16:9"}});
        result.push_back({"scale", "Escala", {"-1", "0", "1", "2"}, {"General", "Ajustar", "Entero", "Estirar"}});
        result.push_back({"filter", "Filtro", {"-1", "0", "1"}, {"General", "Nitido", "Suave"}});
#endif
#ifdef RETROU_N64_ENGINE
        for (int port = 0; port < 4; ++port) result.push_back({"rumble." + std::to_string(port), "Vibracion mando " + std::to_string(port + 1), {"-1", "1", "0"}, {generalCoreOptions.getInt("rumble." + std::to_string(port), 1, 0, 1) ? "General (Si)" : "General (No)", "Si", "No"}});
#endif
        for (const auto &o : core.coreOptions().definitions()) {
            if (o.key == "bluemsx_msxtype") continue;
            auto values = o.values, labels = o.labels; values.insert(values.begin(), "@inherit"); labels.insert(labels.begin(), "General");
#ifdef RETROU_ATARI2600
            for (size_t i = 1; i < labels.size() && i < values.size(); ++i)
                labels[i] = retrou::atariOptionLabel(values[i], labels[i]);
            result.push_back({"core." + o.key, retrou::atariOptionName(o.key, o.description), values, labels});
#else
            result.push_back({"core." + o.key, o.description, values, labels});
#endif
        }
        if (inGame && core.diskCount() > 1) result.push_back({"@disk", "Disco " + std::to_string(core.diskIndex() + 1) + " / " + std::to_string(core.diskCount()), {}, {}});
        result.push_back({"@reset", "Restablecer ajustes de este juego", {}, {}});
#ifndef RETROU_N64_ENGINE
        if (inGame) result.push_back({"@restart", "Reiniciar y aplicar", {}, {}});
#endif
        return result;
    };
    auto prepareRomOptions = [&](int index) {
        if (!selectRomCore(index)) return false;
        RomSettings options; options.load(optionsPath(index));
#ifdef RETROU_ATARI_MULTI
        if (library.roms[index].platform != "atari2600") {
            const auto identity = optionsPath(index);
            const std::string directory = saveRoot + "/save/" + identity.substr(identity.find_last_of('/') + 1, 16);
            makeDataDirectory(directory); core.setSaveDirectory(directory);
        }
#endif
        // GBA-GB-1: gb/gbc usan identidad por hash (patron msx/fbneo); .gba conserva su stem.
        // La carpeta se fija en CADA carga: si solo se cambiara para gb/gbc, una ROM
        // de Game Boy dejaria su directorio activo para la siguiente ROM .gba y su
        // SRAM se guardaria (y se buscaria) en el sitio equivocado.
        if (std::string(RETROU_CORE_SYSTEM) == "gba") {
            std::string save = saveRoot + "/save";
            if (library.roms[index].platform != "gba") {
                const auto identity = optionsPath(index);
                save += "/" + library.roms[index].platform + "/" + identity.substr(identity.find_last_of('/') + 1, 16);
            }
            makeDataDirectory(save); core.setSaveDirectory(save);
        } else if (std::string(RETROU_CORE_SYSTEM) == "msx" || std::string(RETROU_CORE_SYSTEM) == "fbneo") {
            const auto identity = optionsPath(index);
            const auto save = saveRoot + "/save/" + library.roms[index].platform + "/" + identity.substr(identity.find_last_of('/') + 1, 16);
            makeDataDirectory(save); core.setSaveDirectory(save);
        }
        loadRomMaps(index);
        core.setContentSystem(library.roms[index].platform);
#ifdef RETROU_FBNEO
        core.setContentDriver(library.roms[index].content_driver);
#endif
#ifdef RETROU_NETPLAY
        {
            auto effective = options.coreValues(generalCoreOptions);
            if (netplayArmed) {
                const std::string cachePath = library.sd_root + "/retrou/config/" +
                    RETROU_CORE_SYSTEM "/netplay-hash-cache.conf";
                std::string contentHash, hashError;
                if (netplay_identity::cachedContentHash(cachePath,
                        library.roms[index].path, contentHash, hashError)) {
                    std::map<std::string, std::string> onlineProfile;
                    const std::string profilePath =
                        netplay_persistence::onlineProfilePath(library.sd_root,
                            RETROU_CORE_SYSTEM, contentHash);
                    if (netplay_profile::loadOnline(profilePath, onlineProfile)) {
                        effective = onlineProfile;
                        bootLog(("netplay_online_profile_loaded path=" +
                                 profilePath + " options=" +
                                 std::to_string(onlineProfile.size())).c_str());
                    }
                } else {
                    bootLog(("netplay_hash_cache_failed " + hashError).c_str());
                }
            }
            g_netplayProfileValues = effective;
            core.coreOptions().setValues(netplayProfileCoreOptions(effective));
        }
#else
        core.coreOptions().setValues(options.coreValues(generalCoreOptions));
#endif
        int a = 0, scale = 0, filter = 0, output = videoOutput;
        loadVideoOptions(library.sd_root, a, scale, filter, output);
        videoAspect = options.getInt("aspect", a, 0, 2);
        videoScale = options.getInt("scale", scale, 0, 2);
        videoFilter = options.getInt("filter", filter, 0, 1);
        core.setVideoOptions(videoAspect, videoScale, videoFilter);
        core.setKeyMapping(RETRO_DEVICE_ID_JOYPAD_X, options.getInt("key.X", 0, 0, RETROK_LAST - 1));
        core.setKeyMapping(RETRO_DEVICE_ID_JOYPAD_Y, options.getInt("key.Y", 0, 0, RETROK_LAST - 1));
        core.setKeyMapping(RETRO_DEVICE_ID_JOYPAD_R, options.getInt("key.R", 0, 0, RETROK_LAST - 1));
        std::array<bool, 4> rumble{};
        for (int port = 0; port < 4; ++port) rumble[port] = options.getInt("rumble." + std::to_string(port), generalCoreOptions.getInt("rumble." + std::to_string(port), 1, 0, 1), 0, 1) != 0;
        core.setRumbleSettings(rumble);
        g_contentPorts = std::max(1, std::min(4, library.roms[index].players));
        return true;
    };
#ifdef RETROU_NETPLAY
    bool netplayActive = false;
    bool netplayWasConnected = false;
    bool netplaySessionActive = false;
    bool netplaySessionPaused = false;
    bool netplayJoinRequested = false;
    bool netplayKickSent = false;
    bool netplayEverPlayed = false;
    bool netplayShareProgress = false;
    bool netplaySramChosen = true;
    bool netplaySramDialogOpen = false;
    bool onlineSramWriterStarted = false;
    uint64_t netplayLastSramHash = 0;
    Uint32 netplayLastCheckpointTick = 0;
    retrou::netplay_persistence::AsyncSramWriter onlineSramWriter;
    netplay_peer_id netplayRemote = NETPLAY_PEER_NONE;
    netplay_session netplaySession{};
    netplay_session_callbacks netplayCallbacks{};
    netplayCallbacks.core_run = netplayCoreRunCb;
    netplayCallbacks.core_reset = netplayCoreResetCb;
    netplayCallbacks.core_serialize_size = netplaySerializeSizeCb;
    netplayCallbacks.core_serialize = netplaySerializeCb;
    netplayCallbacks.core_unserialize = netplayUnserializeCb;
    netplayCallbacks.core_state_hash = netplayStateHashCb;
    netplayCallbacks.get_input = netplayGetInputCb;
    netplayCallbacks.set_input = netplaySetInputCb;
    netplayCallbacks.get_fingerprint = netplayGetFingerprintCb;
    netplayCallbacks.get_profile = netplayGetProfileCb;
    netplayCallbacks.apply_profile = netplayApplyProfileCb;
    netplayCallbacks.apply_shared_state = netplayApplySharedStateCb;
    auto pollNetplayNat = [&]() {
        const auto nat = netplayNatService.status();
        if (!netplayNatService.active() &&
            nat.state == retrou::netplay_nat::State::Idle &&
            nat.method == retrou::netplay_nat::Method::None &&
            nat.message.empty()) {
            return;
        }
        char line[512];
        std::snprintf(line, sizeof(line),
                      "state=%s method=%s internal=%s:%d external=%s:%d "
                      "router=%s lease=%d elapsed_ms=%u msg=%s",
                      retrou::netplay_nat::stateLabel(nat.state),
                      retrou::netplay_nat::methodLabel(nat.method),
                      nat.internal_ip.c_str(), nat.internal_port,
                      nat.external_ip.empty() ? "-" : nat.external_ip.c_str(),
                      nat.external_port,
                      nat.router.empty() ? "-" : nat.router.c_str(),
                      nat.lease_seconds, (unsigned)nat.elapsed_ms,
                      nat.message.empty() ? "-" : nat.message.c_str());
        if (netplayNatLastLog != line) {
            netplayNatLastLog = line;
            bootLog((std::string("netplay_nat ") + line).c_str());
            if (netplayActive && netplaySessionActive &&
                netplaySession.local_peer == NETPLAY_PEER_HOST &&
                nat.state == retrou::netplay_nat::State::Mapped &&
                !netplayNatMappedNoticeShown && inGame) {
                netplayNatMappedNoticeShown = true;
                const std::string ip = !nat.external_ip.empty()
                                           ? nat.external_ip
                                           : netplayLocalIp;
                netplayNoticeBanner = std::string("UPnP/NAT-PMP: puerto abierto en ") +
                                      (ip.empty() ? std::string("tu IP publica") : ip) +
                                      ":" + std::to_string(nat.external_port ? nat.external_port
                                                                            : netplayConfig.port) +
                                      (netplayConfig.hasPassword ? "" : " (sin contrasena)");
                netplayNoticeUntil = SDL_GetTicks() + 8000;
            }
        }
    };
    auto retronetSystemForRom = [&](int romIndex) -> std::string {
#ifdef RETROU_FBNEO
        if (romIndex >= 0 && romIndex < static_cast<int>(library.roms.size())) {
            return fbneoRetronetSystemForPlatform(library.roms[romIndex].platform);
        }
#endif
        (void)romIndex;
        return RETROU_CORE_SYSTEM;
    };
    auto buildNetplayFingerprintFor = [&](int romIndex) {
        g_netplayFingerprintValid = false;
        if (romIndex < 0 || romIndex >= static_cast<int>(library.roms.size())) {
            bootLog("netplay_fingerprint_failed sin_rom");
            return;
        }
        const std::string cachePath = library.sd_root + "/retrou/config/" +
            RETROU_CORE_SYSTEM + "/netplay-hash-cache.conf";
        std::string contentHash, error;
        if (!netplay_identity::cachedContentHash(cachePath,
                library.roms[romIndex].path, contentHash, error)) {
            bootLog(("netplay_fingerprint_failed " + error).c_str());
            return;
        }
        netplay_identity::FingerprintInput input;
        input.appVersion = update::buildVersion;
        input.protocolVersion = std::to_string(NETPLAY_PROTOCOL_VERSION);
        input.system = RETROU_CORE_SYSTEM;
        input.coreName = core.name();
        input.coreVersion = core.libraryVersion();
        input.contentHash = contentHash;
        input.biosId = "none";
        input.profile = g_netplayProfileValues;
#ifdef RETROU_FBNEO
        if (romIndex >= 0 && romIndex < static_cast<int>(library.roms.size())) {
            input.profile["_fbneo_platform"] = library.roms[romIndex].platform;
            input.profile["_fbneo_driver"] = library.roms[romIndex].content_driver;
        }
#endif
        if (!netplay_identity::buildFingerprint(input, &g_netplayFingerprint)) {
            bootLog("netplay_fingerprint_failed build");
            return;
        }
        g_netplayContentHash = contentHash;
        g_netplayOnlineSaveDir = netplay_persistence::onlineSaveDirectory(
            library.sd_root, RETROU_CORE_SYSTEM, contentHash);
        g_netplayOnlineProfilePath = netplay_persistence::onlineProfilePath(
            library.sd_root, RETROU_CORE_SYSTEM, contentHash);
        g_netplayFingerprintValid = true;
        bootLog(("netplay_fingerprint app=" + input.appVersion +
                 " protocol=" + input.protocolVersion +
                 " system=" + input.system +
                 " core=" + input.coreName + "@" + input.coreVersion +
                 " content_sha256=" + contentHash +
                 " profile_sha256=" +
                 netplay_identity::profileHash(input.profile) +
                 " biometric=" + netplay_identity::hex(
                     reinterpret_cast<const uint8_t *>(&g_netplayFingerprint),
                     sizeof(g_netplayFingerprint))).c_str());
    };
    auto buildNetplayFingerprint = [&]() {
        buildNetplayFingerprintFor(activeRom);
    };
    auto preflightProfileForRom = [&](int romIndex) {
        std::map<std::string, std::string> effective;
        if (romIndex >= 0 && romIndex < static_cast<int>(library.roms.size())) {
            RomSettings options;
            options.load(optionsPath(romIndex));
            effective = options.coreValues(generalCoreOptions);
            const std::string cachePath = library.sd_root + "/retrou/config/" +
                RETROU_CORE_SYSTEM + "/netplay-hash-cache.conf";
            std::string contentHash, hashError;
            if (netplay_identity::cachedContentHash(cachePath,
                    library.roms[romIndex].path, contentHash, hashError)) {
                std::map<std::string, std::string> onlineProfile;
                const std::string profilePath =
                    netplay_persistence::onlineProfilePath(library.sd_root,
                        RETROU_CORE_SYSTEM, contentHash);
                if (netplay_profile::loadOnline(profilePath, onlineProfile)) {
                    effective = onlineProfile;
                }
            }
        }
        return effective;
    };
    auto runGuestPreflight = [&](int romIndex, std::string &reason) -> bool {
        reason.clear();
        g_netplayPreflightMode = true;
        g_netplayProfileValues = preflightProfileForRom(romIndex);
        buildNetplayFingerprintFor(romIndex);
        if (!g_netplayFingerprintValid) {
            reason = "No se pudo preparar la huella de la ROM";
            g_netplayPreflightMode = false;
            return false;
        }
        netplay_config np;
        memset(&np, 0, sizeof(np));
        np.peer_id = NETPLAY_PEER_GUEST;
        np.host_ip = netplayConfig.host.c_str();
        np.host_port = netplayConfig.port;
        np.input_delay = netplayConfig.delay;
        np.has_password = netplayConfig.hasPassword;
        if (netplayConfig.hasPassword) {
            memcpy(np.password_hash, netplayConfig.passwordHash, 32);
        }
        {
            const std::string name = normalizeNetplayUsername(netplayConfig.username);
            snprintf(np.username, sizeof(np.username), "%.*s",
                     NETPLAY_USERNAME_MAX, name.c_str());
        }
#ifdef RETROU_RETRONET
        np.retronet = netplayConfig.retronet;
        if (np.retronet) {
            snprintf(np.retronet_lobby, sizeof(np.retronet_lobby), "%s",
                     netplayConfig.retronetLobby.c_str());
            snprintf(np.retronet_room, sizeof(np.retronet_room), "%s",
                     netplayConfig.retronetRoomCode.c_str());
            snprintf(np.retronet_password, sizeof(np.retronet_password), "%s",
                     netplayConfig.passwordPlain.c_str());
            np.retronet_force_relay = netplayConfig.retronetForceRelay;
            np.retronet_listed = false;
            snprintf(np.retronet_hash, sizeof(np.retronet_hash), "%s",
                     g_netplayContentHash.c_str());
            if (romIndex >= 0 && romIndex < static_cast<int>(library.roms.size())) {
                snprintf(np.retronet_game, sizeof(np.retronet_game), "%s",
                         library.roms[romIndex].title.c_str());
            }
            const std::string expectedSystem = retronetSystemForRom(romIndex);
            snprintf(np.retronet_system, sizeof(np.retronet_system), "%s", expectedSystem.c_str());
        }
#endif
#ifdef RETROU_RETRONET
        if (np.retronet) {
            const std::string expectedSystem = retronetSystemForRom(romIndex);
            netplay_room_info roomInfo;
            char probeReason[160] = {};
            bool ok = netplay_retronet_probe_room(np.retronet_lobby, np.retronet_room,
                                                  &roomInfo, probeReason,
                                                  sizeof(probeReason));
            if (ok) {
                auto lowerText = [](std::string value) {
                    for (char &c : value) {
                        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                    }
                    return value;
                };
                if (lowerText(roomInfo.system) != lowerText(expectedSystem)) {
                    ok = false;
                    snprintf(probeReason, sizeof(probeReason),
                             "La sala es de %s, no de %s",
                             roomInfo.system[0] ? roomInfo.system : "otro sistema",
                             expectedSystem.c_str());
                } else if (!g_netplayContentHash.empty() && roomInfo.fingerprint[0] &&
                           g_netplayContentHash != roomInfo.fingerprint) {
                    ok = false;
                    snprintf(probeReason, sizeof(probeReason),
                             "%s", "La sala es de otra ROM (hash distinto)");
                } else if (roomInfo.max_players > 0 &&
                           roomInfo.players >= roomInfo.max_players) {
                    ok = false;
                    snprintf(probeReason, sizeof(probeReason),
                             "La sala esta llena (%d/%d)",
                             roomInfo.players, roomInfo.max_players);
                } else if (roomInfo.password_required && !netplayConfig.hasPassword) {
                    ok = false;
                    snprintf(probeReason, sizeof(probeReason),
                             "%s", "La sala requiere contrasena");
                }
            }
            if (!ok) {
                reason = probeReason[0] ? probeReason
                                        : std::string("Sala no encontrada en RetroNet");
                g_netplayPreflightMode = false;
                bootLog((std::string("netplay_preflight_failed reason=") + reason).c_str());
                return false;
            }
            g_netplayPreflightMode = false;
            bootLog(("netplay_preflight_ok mode=retronet code=" +
                     netplayConfig.retronetRoomCode + " system=" + roomInfo.system +
                     " hash=" + std::string(roomInfo.fingerprint)).c_str());
            return true;
        }
#endif
        if (!netplay_init(&np)) {
            reason = "No se pudo iniciar la conexion de netplay";
            g_netplayPreflightMode = false;
            return false;
        }
        netplay_session preflight{};
        if (!netplay_session_init(&preflight, &np)) {
            netplay_cleanup();
            reason = "No se pudo iniciar la validacion de netplay";
            g_netplayPreflightMode = false;
            return false;
        }
        preflight.preflight_only = true;
        netplay_session_set_logger(&preflight, netplaySessionLogCb);
        const Uint32 started = SDL_GetTicks();
        bool ok = false;
        while (SDL_GetTicks() - started < 5200u) {
            if (!netplay_session_frame(&preflight, &netplayCallbacks)) {
                if (preflight.sync_rejected || preflight.connection_lost ||
                    preflight.remote_closed) {
                    reason = preflight.reject_reason[0]
                                 ? preflight.reject_reason
                                 : (preflight.connection_lost
                                        ? "Se perdio la conexion con el servidor"
                                        : "El host rechazo la conexion");
                }
                break;
            }
            if (preflight.sync_rejected) {
                reason = preflight.reject_reason[0]
                             ? preflight.reject_reason
                             : std::string("El host rechazo la conexion");
                break;
            }
            if (preflight.remote_ready && preflight.auth_ok &&
                preflight.fingerprint_base_checked &&
                preflight.fingerprint_base_ok && preflight.profile_ok) {
                ok = true;
                break;
            }
            OSSleepTicks(OSMillisecondsToTicks(5));
        }
        if (!ok && reason.empty()) {
            reason = preflight.reject_reason[0]
                         ? preflight.reject_reason
                         : std::string("Sala no encontrada o host no disponible");
        }
        netplay_session_cleanup(&preflight);
        netplay_cleanup();
        g_netplayPreflightMode = false;
        bootLog((std::string(ok ? "netplay_preflight_ok reason="
                               : "netplay_preflight_failed reason=") +
                 (ok ? std::string("validada") : reason)).c_str());
        return ok;
    };
#ifdef RETROU_FBNEO
    retrou::netplay_multi_session::Session fbneoMulti;
    bool fbneoMultiActive = false;
    bool fbneoMultiSocketAcquired = false;
    bool fbneoMultiStarted = false;
    uint32_t fbneoMultiFrame = 0;
    int fbneoMultiTotalPlayers = 2;
    uint8_t fbneoMultiHostMask = 0x01;
    uint8_t fbneoMultiGuestMask = 0;
    std::vector<int> fbneoLocalSlots;
    std::map<uint32_t, std::array<uint16_t, 6>> fbneoHostLocal;
    std::map<uint32_t, std::array<uint16_t, 6>> fbneoGuestInputs;
    std::map<uint32_t, uint8_t> fbneoGuestSeen;
    std::map<uint8_t, uint32_t> fbneoGuestJoinFrame;
    uint8_t fbneoExpectedFp[16] = {};
    uint8_t fbneoExpectedAuth[32] = {};
    bool fbneoHostPassword = false;
    std::map<uint32_t, uint32_t> fbneoLocalHashes;
    std::map<uint32_t, uint32_t> fbneoRemoteHashes;
    int fbneoPeerPorts[6] = {0, 0, 0, 0, 0, 0};
    bool fbneoPeerKnown[6] = {false, false, false, false, false, false};
    uint8_t fbneoOwners[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    int fbneoSpectatorPeer = -1;
    int fbneoLastSentPorts = -1;
    auto fbneoLocalPortCount = [&]() {
        int count = 0;
        for (int i = 0; i < 4; ++i)
            if (n64Devices[i] >= 0) ++count;
        return count;
    };
    auto fbneoRebalance = [&](int newPeer, uint8_t *newMaskOut) -> bool {
        int req[6] = {0, 0, 0, 0, 0, 0};
        req[0] = std::max(1, fbneoLocalPortCount());
        for (int p = 1; p <= 5; ++p) {
            if (fbneoPeerKnown[p]) {
                req[p] = fbneoPeerPorts[p] > 0 ? fbneoPeerPorts[p] : std::max(1, (int)fbneoMultiGuestMask);
            }
        }
        uint8_t owners[6];
        for (int i = 0; i < 6; ++i) owners[i] = fbneoOwners[i];
        int totalReq = 0;
        for (int p = 0; p <= 5; ++p) {
            if (p > 0 && !fbneoPeerKnown[p]) continue;
            if (p == 0 || fbneoPeerKnown[p]) totalReq += req[p];
        }
        if (totalReq > fbneoMultiTotalPlayers) {
            /* Si los puertos pedidos superan los slots del driver, recortar
             * empezando por los peers con menos prioridad (host conserva). */
            int excess = totalReq - fbneoMultiTotalPlayers;
            for (int p = 5; p >= 0 && excess > 0; --p) {
                if (p > 0 && !fbneoPeerKnown[p]) continue;
                int cut = std::min(req[p], excess);
                req[p] -= cut;
                excess -= cut;
            }
        }
        /* Liberar slots de peers desconectados o con exceso de peticion. */
        for (int i = 0; i < 6; ++i) {
            const uint8_t o = owners[i];
            if (o > 0 && !fbneoPeerKnown[o]) owners[i] = 0xFF;
        }
        for (int p = 0; p <= 5; ++p) {
            if (p > 0 && !fbneoPeerKnown[p]) continue;
            int have = 0;
            for (int i = 0; i < 6; ++i) if (owners[i] == p) ++have;
            for (int i = 5; i >= 0 && have > req[p]; --i) {
                if (owners[i] == p) {
                    owners[i] = 0xFF;
                    --have;
                }
            }
        }
        /* Asignar deficits en slots libres (los slots liberados por un kick
         * se reutilizan sin desplazar a los demas peers). */
        for (int p = 0; p <= 5; ++p) {
            if (p > 0 && !fbneoPeerKnown[p]) continue;
            int have = 0;
            for (int i = 0; i < 6; ++i) if (owners[i] == p) ++have;
            for (int i = 0; i < 6 && have < req[p]; ++i) {
                if (owners[i] == 0xFF) {
                    owners[i] = static_cast<uint8_t>(p);
                    ++have;
                }
            }
        }
        int spectators = 0;
        int spectatorPeer = -1;
        for (int p = 1; p <= 5; ++p) {
            if (!fbneoPeerKnown[p]) continue;
            int have = 0;
            for (int i = 0; i < 6; ++i) if (owners[i] == p) ++have;
            if (have == 0) {
                ++spectators;
                spectatorPeer = p;
            }
        }
        if (spectators > 1 && newPeer > 0) {
            int haveNew = 0;
            for (int i = 0; i < 6; ++i) if (owners[i] == newPeer) ++haveNew;
            if (haveNew == 0) return false;
        }
        bool changed = false;
        for (int i = 0; i < 6; ++i) if (owners[i] != fbneoOwners[i]) changed = true;
        for (int i = 0; i < 6; ++i) fbneoOwners[i] = owners[i];
        fbneoSpectatorPeer = spectatorPeer;
        fbneoMulti.setOwnership(fbneoOwners);
        fbneoLocalSlots.clear();
        if (newMaskOut) *newMaskOut = 0;
        for (int i = 0; i < 6; ++i) {
            if (owners[i] == 0) fbneoLocalSlots.push_back(i);
            if (newMaskOut && newPeer > 0 && owners[i] == newPeer)
                *newMaskOut |= static_cast<uint8_t>(1u << i);
        }
        if (changed) {
            fbneoHostLocal.clear();
            fbneoGuestInputs.clear();
            fbneoGuestSeen.clear();
            for (int p = 1; p <= 5; ++p)
                if (owners[0] != 0xFF) {
                    bool has = false;
                    for (int i = 0; i < 6; ++i) if (owners[i] == p) has = true;
                    if (has) fbneoGuestJoinFrame[static_cast<uint8_t>(p)] = fbneoMultiFrame;
                }
        }
        return true;
    };
#ifdef RETROU_FBNEO
    std::array<int, 4> fbneoLocalBackupDevices = n64Devices;
    ActionSources fbneoLocalBackupVpad = vpadMap;
    ActionSources fbneoLocalBackupPro = proMap;
    int fbneoLocalBackupP1 = player1Device;
    int fbneoLocalBackupP2 = player2Device;
#endif
    bool fbneoHostSyncing = false;
    bool fbneoReturnToLibrary = false;
    std::string fbneoPeerNames[6];
    bool fbneoKickMenuOpen = false;
    int fbneoKickIndex = 0;
    auto fbneoKickPeers = [&]() {
        std::vector<uint8_t> out;
        for (uint8_t p = 1; p <= 5; ++p) {
            if (fbneoPeerKnown[p] || fbneoMulti.ownership().ownedCount(p) > 0)
                out.push_back(p);
        }
        return out;
    };
    uint32_t fbneoSeedFrame = 0;
    uint8_t fbneoHostSyncPeer = 0;
    bool fbneoHostSyncStartSent = false;
    bool fbneoHostSyncEndSent = false;
    uint32_t fbneoHostSyncStartTick = 0;
    std::vector<uint8_t> fbneoHostSyncData;
    size_t fbneoHostSyncOffset = 0;

    auto fbneoHandlePeerGone = [&](uint8_t peer, bool kicked) {
        if (peer < 1 || peer > 5) return;
        const std::string peerName = fbneoPeerNames[peer].empty()
                                         ? std::string("Invitado") : fbneoPeerNames[peer];
        fbneoPeerKnown[peer] = false;
        fbneoPeerPorts[peer] = 0;
        fbneoPeerNames[peer].clear();
        fbneoGuestJoinFrame.erase(peer);
        if (fbneoHostSyncing && fbneoHostSyncPeer == peer) {
            fbneoHostSyncing = false;
            fbneoHostSyncStartSent = false;
            fbneoHostSyncEndSent = false;
            fbneoHostSyncStartTick = 0;
            fbneoHostSyncData.clear();
            fbneoHostSyncOffset = 0;
            fbneoSeedFrame = 0;
        }
        uint8_t dummy = 0;
        if (fbneoRebalance(-1, &dummy))
            fbneoMulti.broadcastRemap(fbneoOwners);
        if (!kicked) {
            netplayNoticeBanner = "<<" + peerName + ">> se ha desconectado";
            netplayNoticeUntil = SDL_GetTicks() + 6000;
            bootLog(("fbneo_multi_peer_lost peer=" + std::to_string(peer) +
                     " name=" + peerName).c_str());
        }
    };

    auto fbneoStopMulti = [&]() {
        if (!fbneoMultiActive) return;
        fbneoMulti.stop();
#ifdef RETROU_RETRONET
        netplay_retronet_publish_external(false, "", "none", "", "");
#endif
#ifdef __WUT__
        if (fbneoMultiSocketAcquired) {
            fbneoMultiSocketAcquired = false;
            retrou::netplay_socket_lib::release();
        }
#endif
        if (fbneoOnlineControls) {
            fbneoOnlineControls = false;
            n64Devices = fbneoLocalBackupDevices;
            vpadMap = fbneoLocalBackupVpad;
            proMap = fbneoLocalBackupPro;
            player1Device = fbneoLocalBackupP1;
            player2Device = fbneoLocalBackupP2;
            applyControlMaps();
            core.setPortDevices(n64Devices, slotChannels);
            bootLog("online_controls_restored_local");
        }
        fbneoMultiActive = false;
        fbneoMultiStarted = false;
        fbneoKickMenuOpen = false;
        netplayArmed = false;
        netplayConfig.enabled = false;
        netplayUiBanner.clear();
        for (int i = 0; i < 6; ++i) fbneoPeerNames[i].clear();
        core.setNetplayActive(false);
        netplayLocalIp.clear();
        bootLog("fbneo_multi_stopped");
    };
    auto fbneoStartMulti = [&]() {
        fbneoStopMulti();
        fbneoLocalBackupDevices = n64Devices;
        fbneoLocalBackupVpad = vpadMap;
        fbneoLocalBackupPro = proMap;
        fbneoLocalBackupP1 = player1Device;
        fbneoLocalBackupP2 = player2Device;
        fbneoOnlineControls = false;
        {
            const std::string path = controlConfigDir(library.sd_root) + "/online-controls.conf";
            RomSettings options;
            options.load(path);
            if (false && options.get("p1") != "") {
                player1Device = options.getInt("p1", player1Device, 0, 5);
                player2Device = options.getInt("p2", player2Device, 0, 5);
                for (int port = 0; port < 4; ++port)
                    n64Devices[port] = options.getInt("port." + std::to_string(port), n64Devices[port], -1, 4);
                for (int device = 0; device < 2; ++device) {
                    auto &m = device == 0 ? vpadMap : proMap;
                    for (int a = 0; a < kStoredActions; ++a) {
                        const auto v = options.get(std::string(device == 0 ? "map.gamepad." : "map.pro.") + std::to_string(a));
                        if (!v.empty()) { char *e=nullptr; const auto mask=strtoull(v.c_str(), &e, 10); if (e && !*e) m.sources[a]=static_cast<uint32_t>(mask); }
                    }
                }
                applyControlMaps();
                core.setPortDevices(n64Devices, slotChannels);
                bootLog("online_controls_loaded");
            } else {
                bootLog("online_controls_new");
            }
        }
        int players = 2;
        if (activeRom >= 0 && activeRom < static_cast<int>(library.roms.size()))
            players = std::max(1, std::min(6, library.roms[activeRom].players));
        int hostSlots = netplayConfig.localSlots > 0 ? netplayConfig.localSlots
                                                     : (players >= 6 ? 3 : (players >= 4 ? 2 : 1));
        hostSlots = std::max(1, std::min(4, std::min(hostSlots, std::max(1, players - 1))));
        int guestSlots = netplayConfig.guestSlots > 0 ? netplayConfig.guestSlots : hostSlots;
        guestSlots = std::max(1, std::min(4, std::min(guestSlots, players - hostSlots)));
        fbneoMultiTotalPlayers = players;
        fbneoMultiHostMask = static_cast<uint8_t>((1u << hostSlots) - 1u);
        fbneoMultiGuestMask = static_cast<uint8_t>((1u << guestSlots) - 1u);
        netplayConfig.role = netplayConfig.role == "guest" ? "guest" : "host";
        fbneoLocalSlots.clear();
        if (netplayConfig.role == "host") {
            for (int i = 0; i < 6; ++i)
                if (fbneoMultiHostMask & (1u << i)) fbneoLocalSlots.push_back(i);
        }
        retrou::netplay_multi_session::Config cfg;
        cfg.maxPlayers = fbneoMultiTotalPlayers;
        cfg.localSlotsMask = fbneoMultiHostMask;
        cfg.username = normalizeNetplayUsername(netplayConfig.username);
        std::string fbneoContentHash;
        {
            if (activeRom >= 0 && activeRom < static_cast<int>(library.roms.size())) {
                const auto &rom = library.roms[activeRom];
                const std::string cachePath = library.sd_root + "/retrou/config/" RETROU_CORE_SYSTEM "/netplay-hash-cache.conf";
                std::string hashErr;
                netplay_identity::cachedContentHash(cachePath, rom.path, fbneoContentHash, hashErr);
                const std::string ident = std::string(update::buildVersion) + "|" +
                    core.name() + "|" + core.libraryVersion() + "|" + RETROU_CORE_SYSTEM + "|" +
                    rom.platform + "|" + rom.content_driver + "|" + fbneoContentHash;
                uint8_t digest[32] = {};
                netplay_identity::sha256Digest(ident.data(), ident.size(), digest);
                std::memcpy(cfg.fingerprint, digest, 16);
            }
            if (netplayConfig.hasPassword)
                std::memcpy(cfg.auth, netplayConfig.passwordHash, 32);
            std::memcpy(fbneoExpectedFp, cfg.fingerprint, 16);
            std::memcpy(fbneoExpectedAuth, cfg.auth, 32);
            fbneoHostPassword = netplayConfig.hasPassword;
        }
        const bool host = netplayConfig.role != "guest";
#ifdef __WUT__
        if (!fbneoMultiSocketAcquired) {
            retrou::netplay_socket_lib::acquire();
            fbneoMultiSocketAcquired = true;
        }
#endif
        bool ok = false;
#ifdef RETROU_RETRONET
        if (netplayConfig.retronet) {
            retrou::netplay_retronet::Config rcfg;
            rcfg.host = host;
            rcfg.lobbyUrl = netplayConfig.retronetLobby;
            rcfg.roomCode = host ? std::string() : netplayConfig.retronetRoomCode;
            rcfg.password = (host && netplayConfig.retronetListed)
                ? std::string() : netplayConfig.passwordPlain;
            rcfg.username = cfg.username;
            const std::string platform = (activeRom >= 0 && activeRom < static_cast<int>(library.roms.size()))
                ? library.roms[activeRom].platform : std::string("neogeo");
            rcfg.game = (activeRom >= 0 && activeRom < static_cast<int>(library.roms.size()))
                ? library.roms[activeRom].title : std::string();
            rcfg.system = fbneoRetronetSystemForPlatform(platform);
            rcfg.fingerprint = fbneoContentHash;
            rcfg.listed = host ? netplayConfig.retronetListed : false;
            const int maxGuests = std::max(1, players - hostSlots);
            rcfg.maxPlayers = host ? std::max(2, std::min(6, 1 + maxGuests)) : 2;
            rcfg.forceRelay = netplayConfig.retronetForceRelay;
            rcfg.connectTimeoutMs = 4500;
            netplay_retronet_set_role(host);
            rcfg.log = &netplay_retronet_log_line;
            ok = host ? fbneoMulti.startHostRetronet(rcfg, cfg)
                      : fbneoMulti.startGuestRetronet(rcfg, cfg);
        } else
#endif
        {
            ok = host ? fbneoMulti.startHost(netplayConfig.port, cfg)
                      : fbneoMulti.startGuest(netplayConfig.host, netplayConfig.port, cfg);
        }
        if (!ok) {
#ifdef __WUT__
            if (fbneoMultiSocketAcquired) {
                fbneoMultiSocketAcquired = false;
                retrou::netplay_socket_lib::release();
            }
#endif
            bootLog("fbneo_multi_start_failed");
            return;
        }
        fbneoMultiActive = true;
        fbneoMultiStarted = false;
        netplayArmed = false;
        netplayConfig.enabled = false;
        fbneoMultiFrame = 0;
        fbneoHostLocal.clear();
        fbneoGuestInputs.clear();
        fbneoGuestSeen.clear();
        bootLog((std::string("fbneo_multi_start role=") + (host ? "host" : "guest") +
                 " total=" + std::to_string(fbneoMultiTotalPlayers) +
                 " host_mask=" + std::to_string((int)fbneoMultiHostMask) +
                 " guest_mask=" + std::to_string((int)fbneoMultiGuestMask)).c_str());
    };
    auto fbneoMultiTick = [&](bool paused, bool menuOpen) {
        if (!fbneoMultiActive) return;
        fbneoMulti.update();
        if (fbneoMulti.isHost()) {
#ifdef RETROU_RETRONET
            uint8_t gonePeer = 0;
            while (fbneoMulti.popDisconnected(&gonePeer)) {
                if (gonePeer >= 1 && gonePeer <= 5 &&
                    (fbneoPeerKnown[gonePeer] || fbneoMulti.ownership().ownedCount(gonePeer) > 0))
                    fbneoHandlePeerGone(gonePeer, false);
            }
#endif
            uint8_t peer = 0;
            retrou::netplay_room::Hello hello;
            while (fbneoMulti.popHello(&peer, &hello)) {
                if (hello.protocol != 1) {
                    fbneoMulti.sendReject(peer, "Handshake incompatible");
                    continue;
                }
                if (std::memcmp(hello.fingerprint, fbneoExpectedFp, 16) != 0) {
                    fbneoMulti.sendReject(peer, "ROM no identica");
                    continue;
                }
                if (fbneoHostPassword &&
                    std::memcmp(hello.auth, fbneoExpectedAuth, 32) != 0) {
                    fbneoMulti.sendReject(peer, "Contrasena incorrecta");
                    continue;
                }
                fbneoPeerKnown[peer] = true;
                if (fbneoPeerPorts[peer] <= 0)
                    fbneoPeerPorts[peer] = std::max(1, (int)fbneoMultiGuestMask);
                uint8_t slotMask = 0;
                const uint8_t before[6] = {fbneoOwners[0], fbneoOwners[1], fbneoOwners[2], fbneoOwners[3], fbneoOwners[4], fbneoOwners[5]};
                if (!fbneoRebalance(peer, &slotMask)) {
                    fbneoPeerKnown[peer] = false;
                    fbneoMulti.sendReject(peer, "Sala llena");
                    continue;
                }
                retrou::netplay_room::Welcome w;
                w.peerId = peer;
                w.slotMask = slotMask;
                w.players = static_cast<uint8_t>(fbneoMultiTotalPlayers);
                w.frame = fbneoMultiFrame;
                if (!fbneoMulti.sendWelcome(peer, w)) {
                    bootLog(("fbneo_multi_welcome_send_failed peer=" +
                             std::to_string(peer)).c_str());
                }
                if (fbneoMultiStarted) {
                    bool changed = false;
                    for (int i = 0; i < 6; ++i) if (before[i] != fbneoOwners[i]) changed = true;
                    if (changed) fbneoMulti.broadcastRemap(fbneoOwners);
                }
                const std::string peerName = hello.username[0]
                                                  ? std::string(hello.username)
                                                  : std::string("Invitado");
                fbneoPeerNames[peer] = peerName;
                netplayNoticeBanner = "<<" + peerName +
                                      ">> se ha conectado a la partida";
                netplayNoticeUntil = SDL_GetTicks() + 6000;
                bootLog(("fbneo_multi_welcome peer=" + std::to_string(peer) +
                         " name=" + peerName + " slotmask=" +
                         std::to_string((int)slotMask)).c_str());
                /* Hot-join sin reiniciar: capturar estado actual y enviarlo al guest. */
                fbneoHostSyncPeer = peer;
                fbneoHostSyncStartSent = false;
                fbneoHostSyncEndSent = false;
                fbneoHostSyncStartTick = 0;
                fbneoSeedFrame = 0;
                fbneoHostSyncOffset = 0;
                fbneoHostSyncData.clear();
                core.setNetplayActive(true);
                const size_t stateSize = core.netplaySerializeSize();
                fbneoHostSyncData.resize(stateSize);
                if (stateSize == 0 || !core.netplaySerialize(fbneoHostSyncData.data(), stateSize)) {
                    fbneoHostSyncData.clear();
                } else {
                    fbneoHostSyncing = true;
                    fbneoMultiStarted = true;
                    core.setNetplayActive(true);
                    bootLog(("fbneo_multi_sync_begin peer=" + std::to_string(peer) +
                             " frame=" + std::to_string(fbneoMultiFrame) +
                             " size=" + std::to_string(stateSize)).c_str());
                }
            }
            if (fbneoMultiStarted && fbneoHostSyncing) {
                const uint32_t syncNow = SDL_GetTicks();
                const bool syncExpired = fbneoHostSyncStartTick != 0 &&
                                         syncNow - fbneoHostSyncStartTick > 10000u;
                if (syncExpired) {
                    /* Deadline por reloj real (no por frames): si el invitado no
                     * recibe/completa el estado en 10 s, liberar su slot y seguir. */
                    const uint8_t timeoutPeer = fbneoHostSyncPeer;
                    bootLog(("fbneo_multi_sync_timeout peer=" + std::to_string(timeoutPeer) +
                             " offset=" + std::to_string(fbneoHostSyncOffset) + "/" +
                             std::to_string(fbneoHostSyncData.size()) +
                             " start_sent=" + (fbneoHostSyncStartSent ? "1" : "0") +
                             " end_sent=" + (fbneoHostSyncEndSent ? "1" : "0")).c_str());
                    fbneoHostSyncing = false;
                    fbneoHostSyncStartSent = false;
                    fbneoHostSyncEndSent = false;
                    fbneoHostSyncStartTick = 0;
                    fbneoHostSyncData.clear();
                    fbneoHostSyncOffset = 0;
                    fbneoSeedFrame = 0;
                    fbneoMulti.sendReject(timeoutPeer, "Timeout sincronizacion");
                    fbneoHandlePeerGone(timeoutPeer, true);
                    bool anySlots = false;
                    for (int i = 0; i < 6; ++i)
                        if (fbneoOwners[i] >= 1 && fbneoOwners[i] <= 5) anySlots = true;
                    if (!anySlots) {
                        fbneoMultiStarted = false;
                        core.setNetplayActive(false);
                    }
                    return;
                }
                if (!fbneoHostSyncStartSent) {
                    if (!fbneoMulti.sendStateStart(fbneoHostSyncPeer, fbneoMultiFrame,
                                                   (uint32_t)fbneoHostSyncData.size())) {
                        if (fbneoHostSyncStartTick == 0) fbneoHostSyncStartTick = syncNow;
                        return;
                    }
                    fbneoHostSyncStartSent = true;
                    fbneoHostSyncStartTick = SDL_GetTicks();
                    fbneoHostSyncEndSent = false;
                }
                /* Varios bloques por frame (8 KB): el estado ronda 400 KB y con
                 * 2 KB/frame el invitado tardaba mas de 3 s en reanudar. */
                for (int n = 0; n < 8 && fbneoHostSyncOffset < fbneoHostSyncData.size(); ++n) {
                    const size_t chunk = std::min<size_t>(1024, fbneoHostSyncData.size() - fbneoHostSyncOffset);
                    if (!fbneoMulti.sendStateChunk(fbneoHostSyncPeer, (uint32_t)fbneoHostSyncOffset,
                                                   fbneoHostSyncData.data() + fbneoHostSyncOffset, chunk))
                        break;
                    fbneoHostSyncOffset += chunk;
                }
                if (fbneoHostSyncOffset >= fbneoHostSyncData.size() && !fbneoHostSyncEndSent) {
                    if (fbneoMulti.sendStateEnd(fbneoHostSyncPeer)) fbneoHostSyncEndSent = true;
                }
                ++fbneoSeedFrame;
                uint8_t readyPeer = 0;
                while (fbneoMulti.popReady(&readyPeer)) {
                    if (readyPeer == fbneoHostSyncPeer) {
                        fbneoGuestJoinFrame[readyPeer] = fbneoMultiFrame;
                        fbneoHostSyncing = false;
                        fbneoHostSyncStartSent = false;
                        fbneoHostSyncEndSent = false;
                        fbneoHostSyncStartTick = 0;
                        fbneoHostSyncData.clear();
                        fbneoHostSyncOffset = 0;
                        fbneoGuestSeen.clear();
                        bootLog(("fbneo_multi_sync_done peer=" + std::to_string(readyPeer) +
                                 " frame=" + std::to_string(fbneoMultiFrame) +
                                 " ticks=" + std::to_string(fbneoSeedFrame)).c_str());
                    }
                }
                return;
            }
            if (!fbneoMultiStarted) {
                /* Host sigue jugando en solo mientras espera invitado. */
                if (!paused) {
                    core.runFrame();
                    ++fbneoMultiFrame;
                }
                return;
            }
            uint8_t pp = 0, pc = 0;
            while (fbneoMulti.popPeerPorts(&pp, &pc)) {
                if (pp > 0 && fbneoPeerKnown[pp] && fbneoPeerPorts[pp] != pc) {
                    fbneoPeerPorts[pp] = pc;
                    uint8_t dummy = 0;
                    if (fbneoRebalance(-1, &dummy)) fbneoMulti.broadcastRemap(fbneoOwners);
                }
            }
            if (fbneoLocalPortCount() != fbneoLastSentPorts) {
                fbneoLastSentPorts = fbneoLocalPortCount();
                uint8_t dummy = 0;
                if (fbneoRebalance(-1, &dummy)) fbneoMulti.broadcastRemap(fbneoOwners);
            }
            if (paused) return;
            retrou::netplay_room::InputMessage gi;
            while (fbneoMulti.popPeerInput(&gi)) {
                auto &arr = fbneoGuestInputs[gi.frame];
                for (int i = 0; i < 6; ++i) {
                    if (fbneoMulti.ownership().owner[i] == gi.peerId &&
                        (gi.slotMask & (1u << i)))
                        arr[i] = gi.slots[i].buttons;
                }
                fbneoGuestSeen[gi.frame] |= static_cast<uint8_t>(1u << gi.peerId);
            }
            /* Captura local para frame+3 (delay 3). */
            uint16_t ports[4] = {};
            core.captureNetplayLocalPorts(ports);
            std::array<uint16_t, 6> future{};
            for (size_t i = 0; i < fbneoLocalSlots.size() && i < 4; ++i)
                future[fbneoLocalSlots[i]] = ports[i];
            fbneoHostLocal[fbneoMultiFrame + 3] = future;
            /* Para F<3 no hay input; F>=3 exige entrada de todos los guests activos. */
            {
                uint8_t needed = 0;
                for (int p = 1; p <= 5; ++p) {
                    if (fbneoMulti.ownership().ownedCount(p) <= 0) continue;
                    auto jt = fbneoGuestJoinFrame.find(static_cast<uint8_t>(p));
                    const uint32_t joinFrame = jt != fbneoGuestJoinFrame.end() ? jt->second : 0;
                    if (fbneoMultiFrame >= joinFrame + 3) needed |= static_cast<uint8_t>(1u << p);
                }
                if ((fbneoGuestSeen[fbneoMultiFrame] & needed) != needed)
                    return;
            }
            uint16_t buttons[6] = {};
            auto hit = fbneoHostLocal.find(fbneoMultiFrame);
            if (hit != fbneoHostLocal.end()) {
                for (int i = 0; i < 6; ++i) buttons[i] |= hit->second[i];
            }
            auto git = fbneoGuestInputs.find(fbneoMultiFrame);
            if (git != fbneoGuestInputs.end()) {
                for (int i = 0; i < 6; ++i) buttons[i] |= git->second[i];
            }
            retrou::netplay_room::FrameInputs fi;
            fi.frame = fbneoMultiFrame;
            for (int i = 0; i < 6; ++i) fi.slots[i].buttons = buttons[i];
            fbneoMulti.broadcastFrame(fi);
            core.setNetplaySlotButtons(buttons);
            core.runFrame();
            fbneoMultiFrame++;
            if (fbneoMultiFrame >= 4) fbneoHostLocal.erase(fbneoMultiFrame - 4);
            if (fbneoMultiFrame % 60u == 0u) {
                const uint32_t h = core.netplayStateHash();
                fbneoLocalHashes[fbneoMultiFrame] = h;
                auto rt = fbneoRemoteHashes.find(fbneoMultiFrame);
                if (rt != fbneoRemoteHashes.end()) {
                    if (rt->second != h) {
                        netplayErrorBanner = "Desync detectado frame " + std::to_string(fbneoMultiFrame);
                        netplayErrorUntil = SDL_GetTicks() + 6000;
                        bootLog(("fbneo_multi_desync frame=" + std::to_string(fbneoMultiFrame) +
                                 " local=" + std::to_string(h) +
                                 " remote=" + std::to_string(rt->second)).c_str());
                    }
                    fbneoRemoteHashes.erase(rt);
                }
            }
            uint8_t hp = 0; uint32_t hf = 0, hh = 0;
            while (fbneoMulti.popHash(&hp, &hf, &hh)) {
                auto lt = fbneoLocalHashes.find(hf);
                if (lt != fbneoLocalHashes.end()) {
                    if (lt->second != hh) {
                        netplayErrorBanner = "Desync detectado frame " + std::to_string(hf);
                        netplayErrorUntil = SDL_GetTicks() + 6000;
                        bootLog(("fbneo_multi_desync peer=" + std::to_string(hp) +
                                 " frame=" + std::to_string(hf) +
                                 " local=" + std::to_string(lt->second) +
                                 " remote=" + std::to_string(hh)).c_str());
                    }
                    fbneoLocalHashes.erase(lt);
                } else {
                    fbneoRemoteHashes[hf] = hh;
                }
            }
            return;
        }
        /* Guest */
#ifdef RETROU_RETRONET
        if (fbneoMulti.retronetMode()) {
            const bool hadPeer = fbneoMulti.localPeerId() != 0;
            if (hadPeer && !fbneoMulti.running()) {
                netplayErrorBanner = "Se perdio la conexion con el anfitrion";
                netplayErrorUntil = SDL_GetTicks() + 8000;
                bootLog("fbneo_multi_retronet_disconnected");
                fbneoStopMulti();
                fbneoReturnToLibrary = true;
                return;
            }
            if (!hadPeer && !fbneoMulti.retronetRunning() &&
                !fbneoMulti.retronetError().empty()) {
                const std::string reason = fbneoMulti.retronetError();
                netplayErrorBanner = reason;
                netplayErrorUntil = SDL_GetTicks() + 8000;
                bootLog(("fbneo_multi_retronet_connect_failed reason=" + reason).c_str());
                fbneoStopMulti();
                fbneoReturnToLibrary = true;
                return;
            }
        }
#endif
        uint8_t remap[6];
        if (fbneoMulti.popRemap(remap)) {
            fbneoMulti.setOwnership(remap);
            fbneoLocalSlots.clear();
            for (int i = 0; i < 6; ++i)
                if (remap[i] == fbneoMulti.localPeerId()) fbneoLocalSlots.push_back(i);
            fbneoGuestInputs.clear();
            fbneoGuestSeen.clear();
            bootLog("fbneo_multi_remap_applied");
        }
        if (fbneoMulti.localPeerId() != 0) {
            const int ports = fbneoLocalPortCount();
            if (ports != fbneoLastSentPorts) {
                fbneoLastSentPorts = ports;
                fbneoMulti.sendPeerPorts(static_cast<uint8_t>(ports));
            }
        }
        std::string rejectReason;
        if (fbneoMulti.popReject(&rejectReason)) {
            netplayErrorBanner = rejectReason;
            netplayErrorUntil = SDL_GetTicks() + 8000;
            bootLog(("fbneo_multi_rejected reason=" + rejectReason).c_str());
            fbneoStopMulti();
            fbneoReturnToLibrary = true;
            return;
        }
        uint32_t gotFrame = 0;
        std::vector<uint8_t> gotState;
        if (!fbneoMultiStarted && fbneoMulti.popReceivedState(&gotFrame, &gotState)) {
            /* Mismo contexto netplay que el host para que serialize_size coincida. */
            core.setNetplayActive(true);
            if (!core.netplayUnserialize(gotState.data(), gotState.size())) {
                bootLog(("fbneo_multi_state_apply_failed size=" +
                         std::to_string(gotState.size())).c_str());
                fbneoStopMulti();
                return;
            }
            fbneoLocalSlots.clear();
            for (int i = 0; i < 6; ++i)
                if (fbneoMulti.slotMask() & (1u << i)) fbneoLocalSlots.push_back(i);
            fbneoMultiStarted = true;
            fbneoMultiFrame = gotFrame;
            fbneoGuestInputs.clear();
            fbneoGuestSeen.clear();
            fbneoMulti.sendReady();
            netplayNoticeBanner = "Sincronizacion completada";
            netplayNoticeUntil = SDL_GetTicks() + 4000;
            bootLog(("fbneo_multi_guest_ready slotmask=" +
                     std::to_string((int)fbneoMulti.slotMask()) +
                     " frame=" + std::to_string(gotFrame)).c_str());
            return;
        }
        if (!fbneoMultiStarted) {
            if (fbneoMulti.localPeerId() == 0 && !paused) {
                /* Guest sigue en solo mientras conecta. */
                core.runFrame();
            }
            return;
        }
        retrou::netplay_room::FrameInputs fi;
        if (!fbneoMulti.popFrame(&fi) || fi.frame != fbneoMultiFrame) return;
        uint16_t ports[4] = {};
        if (!menuOpen) core.captureNetplayLocalPorts(ports);
        retrou::netplay_room::InputMessage in;
        in.peerId = fbneoMulti.localPeerId();
        in.frame = fbneoMultiFrame + 3;
        in.slotMask = fbneoMulti.slotMask();
        for (size_t i = 0; i < fbneoLocalSlots.size() && i < 4; ++i)
            in.slots[fbneoLocalSlots[i]].buttons = ports[i];
        fbneoMulti.sendLocalInput(in);
        uint16_t buttons[6] = {};
        for (int i = 0; i < 6; ++i) buttons[i] = fi.slots[i].buttons;
        core.setNetplaySlotButtons(buttons);
        core.runFrame();
        fbneoMultiFrame++;
        if (fbneoMultiFrame % 60u == 0u) {
            fbneoMulti.sendHash(fbneoMultiFrame, core.netplayStateHash());
        }
    };
#endif
    auto startNetplay = [&]() {
        if (!netplayArmed || netplayActive) return;
#ifdef RETROU_FBNEO
        fbneoStartMulti();
        return;
#endif
        netplay_config np;
        memset(&np, 0, sizeof(np));
        np.peer_id = netplayConfig.role == "guest" ? NETPLAY_PEER_GUEST : NETPLAY_PEER_HOST;
        np.host_ip = netplayConfig.host.c_str();
        np.host_port = netplayConfig.port;
        np.input_delay = netplayConfig.delay;
        np.has_password = netplayConfig.hasPassword;
        if (netplayConfig.hasPassword) {
            memcpy(np.password_hash, netplayConfig.passwordHash, 32);
        }
        {
            const std::string name = normalizeNetplayUsername(netplayConfig.username);
            snprintf(np.username, sizeof(np.username), "%.*s",
                     NETPLAY_USERNAME_MAX, name.c_str());
        }
#ifdef RETROU_RETRONET
        np.retronet = netplayConfig.retronet;
        if (np.retronet) {
            const bool host = np.peer_id == NETPLAY_PEER_HOST;
            const std::string lobbyRoom = host ? std::string() : netplayConfig.retronetRoomCode;
            snprintf(np.retronet_lobby, sizeof(np.retronet_lobby), "%s",
                     netplayConfig.retronetLobby.c_str());
            snprintf(np.retronet_room, sizeof(np.retronet_room), "%s", lobbyRoom.c_str());
            snprintf(np.retronet_password, sizeof(np.retronet_password), "%s",
                     netplayConfig.passwordPlain.c_str());
            np.retronet_force_relay = netplayConfig.retronetForceRelay;
            np.retronet_listed = host ? netplayConfig.retronetListed : false;
            snprintf(np.retronet_hash, sizeof(np.retronet_hash), "%s",
                     g_netplayContentHash.c_str());
            if (activeRom >= 0 && activeRom < static_cast<int>(library.roms.size())) {
                snprintf(np.retronet_game, sizeof(np.retronet_game), "%s",
                         library.roms[activeRom].title.c_str());
            }
            snprintf(np.retronet_system, sizeof(np.retronet_system), "%s", RETROU_CORE_SYSTEM);
            if (host && np.retronet_listed) {
                /* Las salas abiertas (Partida rapida) nunca llevan contrasena. */
                np.has_password = false;
                memset(np.password_hash, 0, sizeof(np.password_hash));
                np.retronet_password[0] = '\0';
            }
        }
#endif
        netplayRemote = np.peer_id == NETPLAY_PEER_HOST ? NETPLAY_PEER_GUEST : NETPLAY_PEER_HOST;
        buildNetplayFingerprint();
#ifdef RETROU_RETRONET
        if (np.retronet) {
            /* El hash de contenido se calcula en buildNetplayFingerprint(); debe
             * copiarse despues para que la sala lo anuncie y Partida rapida la
             * encuentre. */
            snprintf(np.retronet_hash, sizeof(np.retronet_hash), "%s",
                     g_netplayContentHash.c_str());
        }
#endif
        for (int slot = 0; slot < 4; ++slot) g_netplaySnapPaths[slot] = snapPath(slot);
        if (activeRom >= 0 && activeRom < static_cast<int>(library.roms.size()) &&
            !g_netplayContentHash.empty()) {
            g_netplayLocalSaveDir = core.saveDirectory();
            g_netplayLocalSramPath = g_netplayLocalSaveDir + "/" +
                netplay_persistence::sramFileName(library.roms[activeRom].path);
            g_netplayOnlineSramPath = g_netplayOnlineSaveDir + "/" +
                netplay_persistence::sramFileName(library.roms[activeRom].path);
            makeDataDirectory(g_netplayOnlineSaveDir);
            std::string existing;
            if (!netplay_persistence::readFile(g_netplayOnlineSramPath, existing) &&
                netplay_persistence::readFile(g_netplayLocalSramPath, existing)) {
                std::string copyError;
                const bool copied = netplay_persistence::copyFileAtomic(
                    g_netplayLocalSramPath, g_netplayOnlineSramPath, false,
                    &copyError);
                bootLog((std::string("netplay_online_sram_seed ok=") +
                         (copied ? "1" : "0") + " path=" +
                         g_netplayOnlineSramPath).c_str());
            }
            core.setSaveDirectory(g_netplayOnlineSaveDir);
            onlineSramWriter.start(g_netplayOnlineSramPath);
            onlineSramWriterStarted = true;
            bootLog(("netplay_online_sram_dir path=" + g_netplayOnlineSaveDir).c_str());
        }
        if (netplay_init(&np)) {
            bootLog(("netplay_init role=" + netplayConfig.role +
                     " host=" + netplayConfig.host +
                     " port=" + std::to_string(netplayConfig.port) +
                     " delay=" + std::to_string(netplayConfig.delay) +
                     " force_delay=" + std::to_string(netplayConfig.forceDelay) +
                     " join_at=" + std::to_string(netplayConfig.joinAt) +
                     " kick_at=" + std::to_string(netplayConfig.kickAt) +
                     " password=" + (netplayConfig.hasPassword ? "1" : "0") +
                     " username=" + std::string(np.username) +
                     " separate_save=" + (netplayConfig.separateSave ? "1" : "0") +
                     " upnp=" + (netplayConfig.natEnabled ? "1" : "0") +
                     " retronet=" + (np.retronet ? "1" : "0") +
                     " lobby=" + (np.retronet ? std::string(np.retronet_lobby) : std::string("-")) +
                     " room=" + (np.retronet ? std::string(np.retronet_room) : std::string("-")) +
                     " listed=" + (np.retronet_listed ? "1" : "0") +
                     " hash=" + (np.retronet ? std::string(np.retronet_hash) : std::string("-")) +
                     " force_relay=" + (netplayConfig.retronetForceRelay ? "1" : "0")).c_str());
            if (np.peer_id == NETPLAY_PEER_HOST) {
                char ip[64];
                if (netplay_local_ip(ip, sizeof(ip))) {
                    netplayLocalIp = ip;
                    bootLog(("netplay_local_ip ip=" + netplayLocalIp).c_str());
                }
            }
            g_netplayCore = &core;
            if (!netplay_session_init(&netplaySession, &np)) {
                bootLog("netplay_session_init_failed");
                g_netplayCore = nullptr;
                netplay_cleanup();
                return;
            }
            netplay_session_set_logger(&netplaySession, netplaySessionLogCb);
            bootLog(("netplay_session_init_ok role=" + netplayConfig.role +
                     " username=" + std::string(np.username)).c_str());
            if (np.peer_id == NETPLAY_PEER_HOST && netplayConfig.forceDelay >= 0) {
                netplay_session_force_delay(&netplaySession, netplayConfig.forceDelay);
                bootLog(("netplay_force_delay delay=" +
                         std::to_string(netplayConfig.forceDelay)).c_str());
            }
            netplaySessionActive = true;
            netplaySessionPaused = false;
            netplayJoinRequested = false;
            netplayKickSent = false;
            netplayEverPlayed = false;
            netplaySramChosen = (np.peer_id == NETPLAY_PEER_HOST);
            netplaySramDialogOpen = (np.peer_id == NETPLAY_PEER_GUEST);
            netplay_session_block_ready(&netplaySession,
                                        np.peer_id == NETPLAY_PEER_GUEST);
            netplayShareProgress = (np.peer_id == NETPLAY_PEER_HOST)
                                       ? !netplayConfig.separateSave
                                       : false;
            netplayLastSramHash = 0;
            netplayLastCheckpointTick = SDL_GetTicks();
            netplayActive = true;
            netplayArmed = false;
            netplayWasConnected = false;
            netplayInviteOpen = false;
            netplayInvitePassword = netplayConfig.hasPassword
                                        ? netplayConfig.passwordPlain
                                        : std::string();
            netplayAnnouncedGuest = false;
            netplayNoticeBanner.clear();
            netplayNoticeUntil = 0;
            if (np.peer_id == NETPLAY_PEER_HOST) {
                if (np.retronet) {
                    netplayNatService.stop();
                    bootLog("netplay_retronet_nat_skipped");
                } else {
                retrou::netplay_nat::Config natConfig;
                natConfig.enabled = netplayConfig.natEnabled;
                natConfig.local_ip = netplayLocalIp;
                natConfig.internal_port = netplayConfig.port;
                netplayNatMappedNoticeShown = false;
                netplayNatLastLog.clear();
                netplayNatService.start(natConfig);
                bootLog(("netplay_nat_start enabled=" +
                         std::string(natConfig.enabled ? "1" : "0") +
                         " local_ip=" + natConfig.local_ip +
                         " port=" + std::to_string(natConfig.internal_port)).c_str());
                }
            } else {
                netplayNatService.stop();
            }
            netplay_set_state(np.peer_id == NETPLAY_PEER_HOST
                                  ? NETPLAY_STATE_PLAYING
                                  : NETPLAY_STATE_CONNECTING);
            core.setNetplayHost(np.peer_id == NETPLAY_PEER_HOST);
            core.setNetplayActive(true);
        } else {
            bootLog("netplay_init_failed");
            netplayErrorBanner = "No se pudo iniciar la sala de netplay";
            netplayErrorUntil = SDL_GetTicks() + 8000;
            netplayArmed = false;
            if (onlineSramWriterStarted) {
                onlineSramWriter.stop();
                onlineSramWriterStarted = false;
            }
            if (!g_netplayLocalSaveDir.empty()) {
                core.setSaveDirectory(g_netplayLocalSaveDir);
            }
        }
    };
    auto stopNetplay = [&]() {
        g_coreSubstage.store(119u, std::memory_order_relaxed);
#ifdef RETROU_FBNEO
        fbneoStopMulti();
#endif
        if (!netplayActive && !netplaySessionActive) {
            g_coreSubstage.store(0u, std::memory_order_relaxed);
            return;
        }
        {
            const bool natWasActive = netplayNatService.active() ||
                netplayNatService.status().state != retrou::netplay_nat::State::Idle;
            netplayNatService.stop();
            if (natWasActive) {
                bootLog("netplay_nat_stopped");
            }
        }
        if (onlineSramWriterStarted) {
            size_t sramSize = 0;
            if (core.copySramTo(g_netplaySramBuffer, sizeof(g_netplaySramBuffer),
                                &sramSize) && sramSize > 0) {
                onlineSramWriter.submit(g_netplaySramBuffer, sramSize);
            }
            const bool flushed = onlineSramWriter.flush();
            onlineSramWriter.stop();
            onlineSramWriterStarted = false;
            bootLog(("netplay_online_sram_flush ok=" +
                     std::string(flushed ? "1" : "0")).c_str());
        }
        if (netplayEverPlayed && netplayShareProgress &&
            !g_netplayOnlineSramPath.empty() && !g_netplayLocalSramPath.empty()) {
            std::string commitError;
            const bool committed = netplay_persistence::copyFileAtomic(
                g_netplayOnlineSramPath, g_netplayLocalSramPath, true,
                &commitError);
            bootLog((std::string("netplay_sram_commit_local ok=") +
                     (committed ? "1" : "0") +
                     (committed ? "" : " error=" + commitError)).c_str());
        }
        if (!g_netplayLocalSaveDir.empty()) {
            core.setSaveDirectory(g_netplayLocalSaveDir);
            std::string localBytes;
            if (netplay_persistence::readFile(g_netplayLocalSramPath, localBytes) &&
                !localBytes.empty()) {
                std::vector<uint8_t> data(localBytes.begin(), localBytes.end());
                core.restoreSram(data);
            } else {
                std::vector<uint8_t> zeros;
                if (core.copySram(zeros)) {
                    std::fill(zeros.begin(), zeros.end(), 0);
                    core.restoreSram(zeros);
                }
            }
            bootLog("netplay_local_sram_restored");
        }
        if (netplaySessionActive) {
            netplay_session_close(&netplaySession);
            netplay_session_cleanup(&netplaySession);
            netplaySessionActive = false;
        }
        netplaySessionPaused = false;
        netplayJoinRequested = false;
        netplayKickSent = false;
        netplayEverPlayed = false;
        netplaySramDialogOpen = false;
        netplayArmed = false;
        netplayInviteOpen = false;
        netplayAnnouncedGuest = false;
        netplayNoticeBanner.clear();
        netplayNoticeUntil = 0;
        g_netplayFingerprintValid = false;
        core.setNetplayActive(false);
#ifndef RETROU_N64_ENGINE
        applyRetroCheats();
#endif
        if (g_netplayCore == &core) g_netplayCore = nullptr;
        if (netplayActive) {
            bootLog("netplay_cleanup");
            netplay_cleanup();
        }
        netplayActive = false;
        netplayWasConnected = false;
        netplayRemote = NETPLAY_PEER_NONE;
        g_coreSubstage.store(0u, std::memory_order_relaxed);
    };
#endif
    enum class CoreMenuItem {
        Continue, Invite, Save, Load, Settings, Cheats, Restart,
        Kick, CloseRoom, LeaveRoom, ExitGame, CloseApp
    };
    auto buildCoreMenuItems = [&]() {
        std::vector<CoreMenuItem> items;
        items.push_back(CoreMenuItem::Continue);
#ifdef RETROU_NETPLAY
        const bool npMenuHost = netplaySession.local_peer == NETPLAY_PEER_HOST;
        const bool npHostRoom = netplayActive && netplaySessionActive && npMenuHost;
        const bool npGuestRoom = netplayActive && netplaySessionActive &&
                                 !npMenuHost && netplaySession.ever_connected;
        bool multiHostRoom = false, multiGuestRoom = false;
#ifdef RETROU_FBNEO
        multiHostRoom = fbneoMultiActive && fbneoMulti.isHost();
        multiGuestRoom = fbneoMultiActive && !fbneoMulti.isHost() &&
                         fbneoMulti.localPeerId() != 0;
#endif
        if (npHostRoom || npGuestRoom || multiHostRoom || multiGuestRoom)
            items.push_back(CoreMenuItem::Invite);
#endif
#ifdef RETROU_FBNEO
        if (!fbneoMultiActive) {
#endif
        items.push_back(CoreMenuItem::Save);
        items.push_back(CoreMenuItem::Load);
#ifdef RETROU_FBNEO
        }
#endif
        items.push_back(CoreMenuItem::Settings);
#ifndef RETROU_N64_ENGINE
        items.push_back(CoreMenuItem::Cheats);
#endif
#ifdef RETROU_FBNEO
        if (!fbneoMultiActive)
#endif
        items.push_back(CoreMenuItem::Restart);
#ifdef RETROU_NETPLAY
        if ((npHostRoom && netplaySession.ever_connected &&
             !netplaySession.host_handshake_phase) || multiHostRoom)
            items.push_back(CoreMenuItem::Kick);
        if (npHostRoom || multiHostRoom) items.push_back(CoreMenuItem::CloseRoom);
        else if (npGuestRoom || multiGuestRoom) items.push_back(CoreMenuItem::LeaveRoom);
#endif
        items.push_back(CoreMenuItem::ExitGame);
        items.push_back(CoreMenuItem::CloseApp);
        return items;
    };
    auto coreMenuItemLabel = [](CoreMenuItem item) -> const char * {
        switch (item) {
            case CoreMenuItem::Continue: return "Continuar";
            case CoreMenuItem::Invite: return "Invitar";
            case CoreMenuItem::Save: return "Guardar estado";
            case CoreMenuItem::Load: return "Cargar estado";
            case CoreMenuItem::Settings: return "Ajustes";
            case CoreMenuItem::Cheats: return "Trucos";
            case CoreMenuItem::Restart: return "Reiniciar";
            case CoreMenuItem::Kick: return "Expulsar invitado";
            case CoreMenuItem::CloseRoom: return "Cerrar sala";
            case CoreMenuItem::LeaveRoom: return "Abandonar sala";
            case CoreMenuItem::ExitGame: return "Salir del juego";
            case CoreMenuItem::CloseApp: return "Cerrar aplicación";
        }
        return "";
    };
    bool coreMenu = false;
    bool waitingRelease = false;
    int slotMode = 0; // 0 = menu, 1 = guardar, 2 = cargar
#ifdef RETROU_NETPLAY
    bool netplayClientMenu = false;
    int netplayClientMenuIndex = 0;
    bool netplayClientMapReturn = false;
    auto resetHostRoom = [&]() {
        netplay_drop_connection();
        netplay_session_reset_host(&netplaySession);
        netplaySessionPaused = false;
        netplayAnnouncedGuest = false;
        netplayJoinRequested = false;
        netplaySramDialogOpen = false;
        netplayClientMenu = false;
        g_netplayClientMenuOpen = false;
        buildNetplayFingerprint();
        bootLog("netplay_host_room_waiting");
    };
    auto kickHostGuest = [&]() -> bool {
        const std::string peerName = netplaySession.remote_username[0]
                                         ? std::string(netplaySession.remote_username)
                                         : std::string("Invitado");
        bootLog(("netplay_host_kick name=" + peerName).c_str());
        const bool sent = netplay_session_kick(
            &netplaySession, (uint8_t)NETPLAY_PEER_GUEST);
        if (sent) {
            netplayNoticeBanner = "<<" + peerName +
                                  ">> ha sido expulsado del servidor";
            netplayNoticeUntil = SDL_GetTicks() + 6000;
        }
        resetHostRoom();
        return sent;
    };
    auto handleHostPeerDrop = [&]() {
        const std::string peerName = netplaySession.remote_username[0]
                                         ? std::string(netplaySession.remote_username)
                                         : std::string("Invitado");
        if (netplaySession.connection_lost) {
            if (netplayAnnouncedGuest) {
                netplayErrorBanner = "Se perdio la conexion con <<" +
                                     peerName + ">>";
                netplayErrorUntil = SDL_GetTicks() + 8000;
                bootLog(("netplay_host_guest_lost name=" + peerName).c_str());
            }
        } else if (netplaySession.remote_closed && !netplaySession.remote_kicked) {
            if (netplayAnnouncedGuest) {
                netplayNoticeBanner = "<<" + peerName +
                                      ">> ha abandonado la sala";
                netplayNoticeUntil = SDL_GetTicks() + 6000;
                bootLog(("netplay_host_guest_left name=" + peerName).c_str());
            }
        } else {
            bootLog(("netplay_host_peer_rejected reason=" +
                     std::string(netplaySession.reject_reason)).c_str());
        }
        resetHostRoom();
    };
    auto guestLeaveRoom = [&]() {
        const bool restartLocal = !netplayShareProgress;
        bootLog(("netplay_client_leave restart=" +
                 std::string(restartLocal ? "1" : "0")).c_str());
        netplay_session_close(&netplaySession);
        stopNetplay();
        netplayClientMenu = false;
        g_netplayClientMenuOpen = false;
        coreMenu = false;
        slotMode = 0;
        if (restartLocal) {
            const int index = activeRom;
            beginFrame(kThemes[themeIndex].bgBottom);
            text::drawText("Reiniciando...", 370.0f, 330.0f, 28,
                           Color{255, 255, 255, 255});
            endFrame();
            core.unloadGame();
            error.clear();
            if (index >= 0 && prepareRomOptions(index) &&
                core.loadGame(library.roms[index].path, error)) {
#ifndef RETROU_N64_ENGINE
                prepareRetroCheats(index);
#endif
                core.setInputEnabled(false);
                waitingRelease = true;
            } else {
                inGame = false;
                activeRom = -1;
                restoreGlobalControls();
                OSEnableHomeButtonMenu(TRUE);
            }
        } else {
            core.setInputEnabled(false);
            waitingRelease = true;
        }
    };
    auto guestExitGame = [&]() {
        bootLog("netplay_client_exit_game");
        netplay_session_close(&netplaySession);
        stopNetplay();
        netplayClientMenu = false;
        g_netplayClientMenuOpen = false;
        beginFrame(kThemes[themeIndex].bgBottom);
        text::drawText("Volviendo a la biblioteca...", 370.0f, 330.0f, 28,
                       Color{255, 255, 255, 255});
        endFrame();
        core.unloadGame();
        inGame = false;
        coreMenu = false;
        activeRom = -1;
        restoreGlobalControls();
        OSEnableHomeButtonMenu(TRUE);
        waitingRelease = false;
    };
#ifdef RETROU_RETRONET
    /* Lanzamiento de una ROM desde la biblioteca (A o Partida rapida). */
    auto launchLibraryRom = [&](int romIndex) {
        if (romIndex < 0 || romIndex >= static_cast<int>(library.roms.size())) return;
        netplayUiBanner.clear();
        bool guestPreflightOk = true;
#ifdef RETROU_FBNEO
        /* FBNeo TCP clasico (retronet=false) no usa el preflight del netplay v6. */
        if (netplayConfig.retronet && netplayArmed && netplayConfig.role == "guest") {
#else
        if (netplayArmed && netplayConfig.role == "guest") {
#endif
            beginFrame(kThemes[themeIndex].bgBottom);
            text::drawText("Buscando sala...", 430.0f, 330.0f, 28,
                           Color{255, 255, 255, 255});
            endFrame();
            std::string preflightReason;
            guestPreflightOk = runGuestPreflight(romIndex, preflightReason);
            if (!guestPreflightOk) {
                netplayErrorBanner = preflightReason.empty()
                                         ? std::string("Sala no encontrada o host no disponible")
                                         : preflightReason;
                netplayErrorUntil = SDL_GetTicks() + 8000;
                bootLog(("netplay_preflight_failed host=" +
                         netplayConfig.host + " port=" +
                         std::to_string(netplayConfig.port) + " reason=" +
                         preflightReason).c_str());
            } else {
                bootLog(("netplay_preflight_ok host=" +
                         netplayConfig.host + " port=" +
                         std::to_string(netplayConfig.port)).c_str());
            }
        }
        if (!guestPreflightOk) return;
        OSEnableHomeButtonMenu(FALSE);
        beginFrame(kThemes[themeIndex].bgBottom);
        text::drawText("Cargando juego...", 440.0f, 330.0f, 28,
                       Color{255, 255, 255, 255});
        endFrame();
        error.clear();
        uiStage(UiStage::LoadGame);
        if (prepareRomOptions(romIndex) && core.loadGame(library.roms[romIndex].path, error)) {
            activeRom = romIndex;
            player1Device = globalPlayer1;
            player2Device = globalPlayer2;
            loadRomMaps(activeRom);
            player1Device = globalPlayer1;
            player2Device = globalPlayer2;
            bootLog(("core_ports_global p1=" + std::to_string(player1Device) +
                     " p2=" + std::to_string(player2Device)).c_str());
            refreshControllers();
            inGame = true;
            prepareRetroCheats(activeRom);
            startNetplay();
            slotMode = 0;
        } else {
            restoreGlobalControls();
            OSEnableHomeButtonMenu(TRUE);
        }
    };
#endif
#endif
    N64StateFeedback stateToast; // Same feedback/timing as the N64 menu.
    bool scanToastStarted = false;
    Uint32 scanToastStartedAt = 0;
    int coreMenuIndex = 0;
    int slotIndex = 0;
    std::array<Texture, 4> slotThumbs{{-1, -1, -1, -1}};
    auto slotThumbPath = [&](int slot) {
        const std::string state = snapPath(slot);
        return state.substr(0, state.size() - 6) + ".png";
    };
    auto refreshSlotThumbs = [&]() {
        for (int slot = 0; slot < 4; ++slot) {
            if (slotThumbs[slot] >= 0) destroyTexture(slotThumbs[slot]);
            slotThumbs[slot] = image::loadFromFile(slotThumbPath(slot).c_str());
        }
    };
    bool touchHeld = false;
    bool libraryTouch = false;
    bool touchMoved = false;
    float touchStartX = 0, touchStartY = 0, touchLastX = 0, touchLastY = 0;
    int touchStartFocus = -1;
    Texture frameTex = -1;
#ifndef RETROU_N64_ENGINE
    uint64_t lastUploadedFrameSerial = 0;
#endif
    // GBA-PERF-1: coste de subir el frame del core y de presentarlo, para
    // atribuir los picos de run_max sin tocar la cadencia.
    double uiUploadMs = 0, uiUploadMaxMs = 0, uiPresentMs = 0, uiPresentMaxMs = 0;
    int uiPerfFrames = 0;
    double pendingUploadMs = 0;
    // Las lineas de rendimiento se acumulan en RAM y solo se escriben cuando el
    // juego se pausa o termina; escribir en la SD durante la partida causaria
    // los tirones que intentamos medir.
    std::string uiPerfLog;
    auto uiPerfTick = [&](double uploadMs, double presentMs) {
        uiUploadMs += uploadMs; uiUploadMaxMs = std::max(uiUploadMaxMs, uploadMs);
        uiPresentMs += presentMs; uiPresentMaxMs = std::max(uiPresentMaxMs, presentMs);
        if (++uiPerfFrames < 300) return;
        char line[220];
        std::snprintf(line, sizeof line,
                      "perf ui frames=300 upload_avg_ms=%.3f upload_max_ms=%.3f present_avg_ms=%.3f present_max_ms=%.3f\n",
                      uiUploadMs / 300.0, uiUploadMaxMs, uiPresentMs / 300.0, uiPresentMaxMs);
        uiPerfLog += line;
        if (uiPerfLog.size() > 32768) {
            const size_t cut = uiPerfLog.find('\n', uiPerfLog.size() - 16384);
            uiPerfLog.erase(0, cut == std::string::npos ? uiPerfLog.size() : cut + 1);
        }
        uiUploadMs = uiUploadMaxMs = uiPresentMs = uiPresentMaxMs = 0;
        uiPerfFrames = 0;
    };
    auto flushGameplayPerf = [&]() {
        if (!uiPerfLog.empty()) { bootLog(uiPerfLog.c_str()); uiPerfLog.clear(); }
        core.flushPerfLog();
    };
#ifdef RETROU_N64_ENGINE
    auto releaseGx2ForN64 = [&]() {
        bootLog("n64_gx2_release_begin");
        artLoader.stop();
        n64_video_begin_loading();
        clearCoverCache();
        bootLog("n64_gx2_release_covers");
        for (auto &entry : backdropCache)
            if (entry.second >= 0) destroyTexture(entry.second);
        backdropCache.clear();
        bootLog("n64_gx2_release_backdrops");
        for (Texture &texture : slotThumbs) {
            if (texture >= 0) destroyTexture(texture);
            texture = -1;
        }
        if (frameTex >= 0) destroyTexture(frameTex);
        frameTex = -1;
        if (padTexture >= 0) destroyTexture(padTexture);
        padTexture = -1;
        for (Texture &texture : controllerTex) {
            if (texture >= 0) destroyTexture(texture);
            texture = -1;
        }
        if (thumbTex >= 0) destroyTexture(thumbTex);
        thumbTex = -2;
        bootLog("n64_gx2_release_textures");
        if (g_uiDevice) {
            SDL_ClearQueuedAudio(g_uiDevice);
            SDL_PauseAudioDevice(g_uiDevice, 1);
        }
        bootLog("n64_gx2_release_audio");
        text::unloadFont();
        bootLog("n64_gx2_release_font");
        shutdown();
        bootLog("n64_gx2_released");
    };
    auto restoreGx2AfterN64 = [&]() -> bool {
        bootLog("n64_gx2_restore_begin");
        if (!init()) return false;
        bootLog("n64_gx2_restore_renderer_ready");
        if (!text::loadFont(_binary_ui_ttf_start,
                            static_cast<size_t>(_binary_ui_ttf_end - _binary_ui_ttf_start))) {
            shutdown();
            return false;
        }
        setOutputMode(videoOutput);
        beginFrame(kThemes[themeIndex].bgBottom);
        text::drawText(n64RestartPending ? "Reiniciando..." : "Volviendo a la biblioteca...",
                       370.0f, 330.0f, 28, Color{255, 255, 255, 255});
        endFrame();
        GX2DrawDone();
        GX2WaitForVsync();
        n64_video_end_loading();
        setOutputMode(videoOutput);
        thumbTex = image::loadFromMemory(
            _binary_icon_png_start,
            static_cast<size_t>(_binary_icon_png_end - _binary_icon_png_start));
        if (thumbTex < 0) thumbTex = makeCover(54, 72, 120, 10, 14, 24);
        if (g_uiDevice) SDL_PauseAudioDevice(g_uiDevice, 0);
        n64NeedsGx2Restore = false;
        n64FirstFrameAfterRestore = true;
        bootLog("n64_gx2_restored");
        return true;
    };
#endif

    const Color white{255, 255, 255, 255};
    const Color muted{148, 163, 184, 255};
    const Color panel{21, 27, 40, 235};
    const Color cardPanel{16, 21, 33, 235};
    const Color cardFooter{10, 14, 24, 235};
    const Color gold{245, 217, 127, 255};

    UiWatchdog uiWatchdog;
    while (true) {
#ifdef RETROU_NETPLAY
        pollNetplayNat();
        if (netplayActive) {
            if (netplaySessionActive) netplay_session_poll_ex(&netplaySession, &netplayCallbacks);
            else netplay_update();
            if (netplayActive && netplaySessionActive &&
                netplaySession.local_peer == NETPLAY_PEER_HOST &&
                (netplaySession.connection_lost || netplaySession.remote_closed ||
                 netplaySession.sync_rejected || netplaySession.remote_rejected ||
                 netplaySession.state == NETPLAY_SESSION_CLOSING)) {
                handleHostPeerDrop();
            }
            const bool connected = netplay_peer_is_connected(netplayRemote);
            if (connected && !netplayWasConnected) {
                bootLog(("netplay_connected peer=" +
                         std::to_string(static_cast<unsigned>(netplayRemote))).c_str());
            } else if (!connected && netplayWasConnected) {
                bootLog("netplay_disconnected");
            }
            netplayWasConnected = connected;
            if (netplayActive && netplaySessionActive &&
                netplaySession.local_peer == NETPLAY_PEER_GUEST &&
                netplaySession.ever_connected && !netplaySramChosen &&
                !netplaySramDialogOpen) {
                netplaySramDialogOpen = true;
                bootLog("netplay_sram_dialog_open");
            }
        }
#endif
#ifdef RETROU_FBNEO
        const auto frontendFrameStarted = SDL_GetPerformanceCounter();
#endif
        uiStage(ProcUIInForeground() ? UiStage::ProcUI : UiStage::Background);
        if (multiSystemLibrary() && !inGame && !mapMode && !orderMode && !visible.empty())
            g_contentPorts = std::max(1, std::min(4, library.roms[visible[focused]].players));
        // System ownership of the screen (HOME menu, power dialog, ...): the
        // app only draws and reads input in the foreground. ProcUI runs with
        // block=TRUE (the non-blocking return value is undefined). On
        // RELEASE_FOREGROUND the system waits for ProcUIDrawDoneRelease()
        // before it can show the HOME menu; the game stays paused (the core
        // runs in this loop) and nothing is drawn until we get the screen
        // back (same pattern as RetroArch's Wii U port).
        const ProcUIStatus pui = ProcUIProcessMessages(TRUE);
        if (pui == PROCUI_STATUS_EXITING) {
#ifdef RETROU_N64_ENGINE
            if (n64Running) { core.requestStop(); core.join(); n64Running = false; }
#endif
            break;
        }
        if (pui == PROCUI_STATUS_RELEASE_FOREGROUND) {
#ifdef RETROU_N64_ENGINE
            if (n64Running) {
                core.requestStop();
                core.join();
                n64Running = false;
                n64NeedsGx2Restore = true;
                inGame = false;
                core.unloadGame();
                activeRom = -1;
                restoreGlobalControls();
                bootLog("n64_stopped_for_foreground_release");
            }
#endif
            if (g_uiDevice) {
                SDL_PauseAudioDevice(g_uiDevice, 1);
                SDL_ClearQueuedAudio(g_uiDevice);
            }
            bootLog("foreground_release_draw_done_begin");
            ProcUIDrawDoneRelease();
            bootLog("foreground_release_draw_done_end");
            waitingRelease = true;
            // Wait for the next foreground acquisition before initializing GX2
            // again; the system can still own the scan buffers at this point.
            continue;
        }
        if (!ProcUIInForeground()) {
            uiStage(UiStage::Background);
            waitingRelease = true; // do not replay the buttons held at the switch
            OSSleepTicks(OSMillisecondsToTicks(16));
            continue;
        }
#ifdef RETROU_N64_ENGINE
        if (n64Running) {
            const unsigned stage = core.startupStage();
            if (stage != n64LastStartupStage) {
                static const char *stages[] = {"hilo pendiente", "hilo iniciado", "motor iniciado",
                    "validando archivo ROM", "validando core JIT", "preparando rutas del motor",
                    "rutas del motor listas", "hilo grafico listo", "JIT listo", "ROM leida", "ejecutando"};
                bootLog((std::string("n64_startup stage=") + std::to_string(stage) +
                         " resume=" + std::to_string(core.resumeCount()) + " " +
                         (stage < 11 ? stages[stage] : "desconocido")).c_str());
                n64LastStartupStage = stage;
            }
            if (!core.finished()) {
                const int menuSource = core.takeMenuRequest();
                bool menuChanged = false;
                bool closeMenu = false;
                bool stopGame = false;
                if (menuSource > 0 && core.menuPaused() && !n64MenuVisible) {
                    n64MenuVisible = true;
                    coreMenu = true;
                    coreMenuIndex = 0;
                    slotMode = 0;
                    slotIndex = 0;
                    n64MapCapture = n64MapArmed = false;
                    n64ControlPort = 0;
                    n64ControlRow = 0;
                    n64StateFeedback.reset();
                    n64MenuStateError = 0;
                    n64_video_capture_thumb(n64MenuThumbnail.data());
                    for (int slot = 0; slot < 4; ++slot)
                        n64HasSavedThumb[slot] =
                            core.readStateThumbnail(slot, n64SavedThumbs[slot].data());
                    menuChanged = true;
                    bootLog("n64_menu_home_opened");
                }
                if (n64MenuVisible) {
                    const bool stateCompleted = n64StateFeedback.complete(core.stateResult(), SDL_GetTicks());
                    if (stateCompleted) {
                        bootLog(("n64_menu_state_result=" + std::to_string(core.stateResult())).c_str());
                        n64MenuStateError = n64StateFeedback.error() ? core.stateResult() : 0;
                        if (!n64StateFeedback.error() && n64StateFeedback.saving()) {
                            for (int slot = 0; slot < 4; ++slot)
                                n64HasSavedThumb[slot] = core.readStateThumbnail(slot, n64SavedThumbs[slot].data());
                            ++n64ThumbnailGeneration;
                        } else if (!n64StateFeedback.error()) {
                            // A save made while this menu remains open must use
                            // the loaded state's picture, not the pre-load one.
                            if (!core.readStateThumbnail(slotIndex, n64MenuThumbnail.data()))
                                n64MenuThumbnail.fill(0);
                        }
                        slotMode = 0;
                        menuChanged = true;
                    }
                    if (cheatPanel.poll(SDL_GetTicks()) && slotMode == 9) menuChanged = true;
                    if (n64StateFeedback.tick(SDL_GetTicks())) { n64MenuStateError = 0; menuChanged = true; }
                    // Consume pending slot-screen input without activating an
                    // item in the root menu on the completion frame.
                    const uint32_t pendingButtons = core.takeMenuButtons();
                    const uint32_t buttons = stateCompleted ? 0 : pendingButtons;
                    const int menuDevice = (buttons & 1) ? core.takeMenuDevice() : -1;
                    auto applyN64Rumble = [&]() {
                        std::array<bool, 4> allowed{};
                        for (int p = 0; p < 4; ++p) allowed[p] = editedOptions.getInt("rumble." + std::to_string(p), generalCoreOptions.getInt("rumble." + std::to_string(p), 1, 0, 1), 0, 1) != 0;
                        core.setRumbleSettings(allowed);
                    };
                    if (n64StateFeedback.busy()) {
                        // Finish the current operation before processing menu actions.
                    } else if (buttons & 64) { if (slotMode == 7) { n64Devices = n64OrderBackup; core.setPortDevices(n64Devices, slotChannels); applyControlMaps(); } n64MapCapture = false; if (slotMode) slotMode = 0; else closeMenu = true; menuChanged = true; }
                    else if (slotMode == 9) {
                        if (buttons & 2) slotMode = 0;
                        else if (buttons & 4) cheatPanel.move(-1);
                        else if (buttons & 8) cheatPanel.move(1);
                        else if (buttons & 1) cheatPanel.select(true, SDL_GetTicks());
                        menuChanged |= buttons != 0;
                    }
                    else if (n64MapCapture) {
                        uint32_t physical = 0;
                        if (mapDevice == 0) physical = core.deviceSources(0);
                        else for (int device = 1; device < 5; ++device) physical |= core.deviceSources(device);
                        if (!physical) n64MapArmed = true;
                        const int seconds = std::max(0, static_cast<int>(n64MapUntil - SDL_GetTicks() + 999) / 1000);
                        if (seconds != n64CaptureShown) { n64CaptureShown = seconds; menuChanged = true; }
                        if (SDL_GetTicks() > n64MapUntil) { n64MapCapture = false; menuChanged = true; }
                        else if (n64MapArmed && physical) {
                            ActionSources &m = mapDevice ? proMap : vpadMap;
                            const uint32_t one = physical & (~physical + 1);
                            if (n64CaptureMode == 2) m.sources[n64ControlRow] |= one;
                            else {
                                const uint32_t old = m.sources[n64ControlRow]; int displaced = -1;
                                for (int row = 0; row < kStoredActions; ++row) if (row != n64ControlRow && (m.sources[row] & one)) {
                                    m.sources[row] &= ~one; if (displaced < 0) displaced = row;
                                }
                                m.sources[n64ControlRow] = one;
                                if (displaced >= 0 && old) m.sources[displaced] = old;
                            }
                            persistControls(); applyControlMaps();
                            n64MapCapture = false; menuChanged = true;
                        }
                    } else if (slotMode == 7) {
                        if (buttons & 2) { n64Devices = n64OrderBackup; core.setPortDevices(n64Devices, slotChannels); applyControlMaps(); slotMode = 6; n64ControlRow = 4; }
                        else if ((buttons & 1) && menuDevice >= 0 && std::find(n64Devices.begin(), n64Devices.end(), menuDevice) == n64Devices.end()) {
                            n64Devices[n64OrderJoined++] = menuDevice;
                            if (n64OrderJoined == n64OrderNeeded) { persistControls(); core.setPortDevices(n64Devices, slotChannels); applyControlMaps(); slotMode = 6; n64ControlPort = n64ControlRow = 0; }
                        }
                        menuChanged = buttons != 0;
                    } else if (slotMode == 6) {
                        if (buttons & 2) { slotMode = 5; n64ControlRow = 4; }
                        else if (buttons & 16) { if (n64ControlRow < 4) n64ControlRow = (n64ControlRow + 3) % 4; else if (n64ControlRow == 4) n64ControlRow = 5; }
                        else if (buttons & 32) { if (n64ControlRow < 4) n64ControlRow = (n64ControlRow + 1) % 4; else if (n64ControlRow == 5) n64ControlRow = 4; }
                        else if (buttons & 8) n64ControlRow = n64ControlRow < 4 ? (n64ControlRow < 2 ? 5 : 4) : 6;
                        else if (buttons & 4) n64ControlRow = n64ControlRow == 6 ? 5 : n64ControlRow >= 4 ? n64ControlPort : n64ControlRow;
                        else if (buttons & 1) {
                            if (n64ControlRow < 4 && menuDevice >= 0) {
                                int target = n64ControlRow;
                                for (int port = 0; port < 4; ++port) if (n64Devices[port] == menuDevice) target = port;
                                n64Devices[target] = menuDevice; n64ControlPort = n64ControlRow = target;
                                persistControls(); core.setPortDevices(n64Devices, slotChannels); applyControlMaps();
                            } else if (n64ControlRow == 4) {
                                n64OrderBackup = n64Devices; n64OrderNeeded = 0;
                                for (unsigned bits = core.connectedDevices(); bits; bits >>= 1) n64OrderNeeded += bits & 1;
                                n64OrderNeeded = std::min(4, n64OrderNeeded); n64OrderJoined = 0;
                                if (n64OrderNeeded) { n64Devices.fill(-1); slotMode = 7; }
                            } else if (n64ControlRow == 5 && n64Devices[n64ControlPort] >= 0) {
                                slotMode = 3; n64ControlRow = 0; mapDevice = n64Devices[n64ControlPort] == 0 ? 0 : 1;
                            } else if (n64ControlRow == 6) {
                                const auto key = "rumble." + std::to_string(n64ControlPort);
                                const int old = editedOptions.getInt(key, generalCoreOptions.getInt(key, 1, 0, 1), 0, 1);
                                editedOptions.set(key, old ? "0" : "1"); saveGameOptions(editedOptions, activeRom); applyN64Rumble();
                            }
                        }
                        if (slotMode == 6 && n64ControlRow < 4) n64ControlPort = n64ControlRow;
                        menuChanged = buttons != 0;
                    } else if (slotMode == 8) {
                        ActionSources &m = mapDevice ? proMap : vpadMap;
                        if (buttons & 2) { slotMode = 3; profileStatus.clear(); }
                        else if (buttons & 4) profileSlot = (profileSlot + 2) % 3;
                        else if (buttons & 8) profileSlot = (profileSlot + 1) % 3;
                        else if (buttons & 1) {
                            const bool ok = loadActionProfile(controlProfilePath(library.sd_root, mapDevice, profileSlot), m);
                            if (ok) { persistControls(); applyControlMaps(); }
                            profileStatus = ok ? "Perfil cargado" : "No se pudo cargar el perfil";
                        } else if (buttons & 256) {
                            const bool ok = saveActionProfile(controlProfilePath(library.sd_root, mapDevice, profileSlot), m);
                            profileStatus = ok ? "Perfil guardado" : "No se pudo guardar el perfil";
                        }
                        menuChanged = buttons != 0;
                    } else if (slotMode == 3 && (buttons & (128 | 256 | 512 | 1024 | 2048 | 4096))) {
                        ActionSources &m = mapDevice ? proMap : vpadMap;
                        if (buttons & 128) { m.sources[n64ControlRow] = 0; persistControls(); applyControlMaps(); }
                        else if (buttons & 256) { n64MapCapture = true; n64MapArmed = false; n64CaptureMode = 2; n64MapUntil = SDL_GetTicks() + 5000; }
                        else if (buttons & 512) { m = mapDevice ? defaultActionMap(kProButtons, kProBtnCount) : defaultActionMap(kVpadButtons, kVpadBtnCount); persistControls(); applyControlMaps(); }
                        else if (buttons & 1024) { slotMode = 8; profileSlot = 0; profileStatus.clear(); }
                        else { mapDevice = 1 - mapDevice; n64ControlRow = 0; }
                        menuChanged = true;
                    } else if (slotMode == 5 && (buttons & (1 | 16 | 32))) {
                        if (n64ControlRow < 4) {
                            const std::string key = "rumble." + std::to_string(n64ControlRow);
                            const std::string current = editedOptions.get(key, "-1");
                            int index = current == "1" ? 1 : current == "0" ? 2 : 0;
                            index = (index + ((buttons & 16) ? 2 : 1)) % 3;
                            if (!index) editedOptions.erase(key); else editedOptions.set(key, index == 1 ? "1" : "0");
                            if (!editedOptions.save(optionsPath(activeRom))) bootLog("n64_rom_options_save_failed");
                            applyN64Rumble(); menuChanged = true;
                        } else if (buttons & 1) {
                            if (n64ControlRow == 4) { slotMode = 6; n64ControlRow = 0; n64ControlPort = 0; }
                            else if (n64ControlRow == 5) {
                                editedOptions.reset(); editedOptions.set("map.format", "deltas");
                                if (editedOptions.save(optionsPath(activeRom))) { loadRomMaps(activeRom); applyN64Rumble(); }
                                else bootLog("n64_rom_options_reset_failed");
                            }
                            menuChanged = true;
                        }
                    } else if (buttons & 2) {
                        if (slotMode) { slotMode = slotMode == 3 ? 6 : 0; n64ControlRow = 0; menuChanged = true; }
                        else closeMenu = true;
                    } else if (buttons & 4) {
                        if (slotMode == 1 || slotMode == 2) slotIndex = (slotIndex + 3) % 4;
                        else if (slotMode == 3) n64ControlRow = (n64ControlRow + 17) % 18;
                        else if (slotMode == 5) n64ControlRow = (n64ControlRow + 5) % 6;
                        else if (slotMode == 0) coreMenuIndex = (coreMenuIndex + 7) % 8;
                        menuChanged = true;
                    } else if (buttons & 8) {
                        if (slotMode == 1 || slotMode == 2) slotIndex = (slotIndex + 1) % 4;
                        else if (slotMode == 3) n64ControlRow = (n64ControlRow + 1) % 18;
                        else if (slotMode == 5) n64ControlRow = (n64ControlRow + 1) % 6;
                        else if (slotMode == 0) coreMenuIndex = (coreMenuIndex + 1) % 8;
                        menuChanged = true;
                    } else if (slotMode == 3 && (buttons & (16 | 32))) {
                        n64ControlPort = (n64ControlPort + (buttons & 32 ? 1 : 3)) % 4;
                        n64ControlRow = 0;
                        menuChanged = true;
                    } else if (buttons & 1) {
                        if (slotMode == 1 || slotMode == 2) {
                            const bool saving = slotMode == 1;
                            const bool queued = saving ?
                                core.requestSave(slotIndex, n64MenuThumbnail.data()) :
                                core.requestLoad(slotIndex);
                            bootLog(queued ? "n64_menu_state_queued" : "n64_menu_state_failed");
                            if (queued) {
                                n64MenuStateError = 0;
                                n64StateFeedback.begin(saving, slotIndex);
                            } else {
                                n64StateFeedback.begin(saving, slotIndex);
                                n64StateFeedback.complete(-1, SDL_GetTicks());
                                n64MenuStateError = -1;
                                slotMode = 0;
                            }
                            // Keep the current scanout while the CPU leaves the
                            // VI to save/restore. Do not submit UI graphics work
                            // concurrently with the engine's graphics producer.
                            // Completion redraws the menu and its result toast.
                            menuChanged = !queued;
                        } else if (slotMode == 3) {
                            const int device = mapDevice == 0 ? 0 : n64Devices[n64ControlPort];
                            if (device >= 0) {
                                n64MapCapture = true; n64MapArmed = false; n64CaptureMode = 1; n64MapUntil = SDL_GetTicks() + 5000;
                            }
                            menuChanged = true;
                        } else if (coreMenuIndex == 4) {
                            cheatPanel.open(library.sd_root, library.roms[activeRom].path, true);
                            slotMode = 9;
                            menuChanged = true;
                        } else if (coreMenuIndex == 0) {
                            closeMenu = true;
                        } else if (coreMenuIndex == 1 || coreMenuIndex == 2 ||
                                   coreMenuIndex == 3) {
                            slotMode = coreMenuIndex == 3 ? 5 : coreMenuIndex;
                            if (slotMode == 5) { optionsRom = activeRom; editedOptions.load(optionsPath(activeRom)); n64ControlRow = 0; }
                            slotIndex = 0;
                            menuChanged = true;
                        } else if (coreMenuIndex == 5) {
                            // RST-2: reinicio orquestado = stop + join + start con la misma ROM.
                            n64RestartPending = true;
                            closeMenu = true;
                            stopGame = true;
                        } else {
                            closeMenu = true;
                            stopGame = true;
                            n64ExitToSystem = coreMenuIndex == 7;
                        }
                    }
                    if (closeMenu) {
                        if (stopGame) {
                            N64MenuView loading{};
                            loading.page = n64RestartPending ? 10 : 4;
                            loading.output_mode = videoOutput;
                            const Color colors[3] = {kThemes[themeIndex].bgTop,
                                                     kThemes[themeIndex].bgBottom,
                                                     kThemes[themeIndex].accent};
                            uint8_t *dest[3] = {loading.background_top,
                                                loading.background, loading.accent};
                            for (int i = 0; i < 3; ++i) {
                                dest[i][0] = colors[i].r; dest[i][1] = colors[i].g;
                                dest[i][2] = colors[i].b; dest[i][3] = colors[i].a;
                            }
                            n64_video_menu_show(&loading);
                        } else n64_video_menu_hide();
                        n64MenuVisible = false;
                        n64StateFeedback.reset();
                        coreMenu = false;
                        slotMode = 0;
                        if (stopGame) {
                            core.requestStop();
                            bootLog("n64_menu_exit_requested");
                        } else bootLog("n64_menu_resumed");
                        core.resumeMenu();
                    } else if (menuChanged) {
                        N64MenuView view{};
                        view.selected = coreMenuIndex;
                        view.page = slotMode;
                        if (slotMode == 9) {
                            view.cheat_count = std::min(6, cheatPanel.count() - cheatPanel.first());
                            view.cheat_selected = cheatPanel.cursor - cheatPanel.first();
                            view.cheat_error = cheatPanel.error;
                            for (int i = 0; i < view.cheat_count; ++i)
                                std::snprintf(view.cheat_lines[i], sizeof(view.cheat_lines[i]), "%s",
                                              cheatPanel.label(cheatPanel.first() + i).c_str());
                        }
                        view.slot = slotIndex;
                        view.state_error = n64MenuStateError;
                        view.thumbnail_generation = n64ThumbnailGeneration;
                        std::snprintf(view.toast, sizeof(view.toast), "%s", (slotMode == 9 ? cheatPanel.notice : n64StateFeedback.message()).c_str());
                        view.control_port = n64ControlPort;
                        view.capture = n64MapCapture ? n64CaptureMode : 0;
                        view.map_device = mapDevice;
                        view.capture_seconds = n64MapCapture ? std::max(0, static_cast<int>(n64MapUntil - SDL_GetTicks() + 999) / 1000) : 0;
                        for (int action = 0; action < 18; ++action) {
                            const auto &spot = padSpots()[action];
                            view.pad_spots[action][0] = spot.x; view.pad_spots[action][1] = spot.y; view.pad_spots[action][2] = spot.r;
                        }
                        view.order_joined = n64OrderJoined; view.order_needed = n64OrderNeeded;
                        view.profile_slot = profileSlot;
                        view.connected_devices = core.connectedDevices();
                        for (int port = 0; port < 4; ++port) {
                            view.devices[port] = n64Devices[port];
                            const int d = n64Devices[port];
                            const std::string label = d == 0 ? "GamePad" : d > 0 ? "Mando externo " + std::to_string(d) : "Pulsa A para conectar";
                            std::snprintf(view.device_labels[port], sizeof(view.device_labels[port]), "%s", label.c_str());
                        }
                        std::snprintf(view.status, sizeof(view.status), "%s", profileStatus.c_str());
                        std::snprintf(view.rumble_label, sizeof(view.rumble_label), "Vibracion mando %d: %s", n64ControlPort + 1,
                            editedOptions.getInt("rumble." + std::to_string(n64ControlPort), generalCoreOptions.getInt("rumble." + std::to_string(n64ControlPort), 1, 0, 1), 0, 1) ? "Si" : "No");
                        std::snprintf(view.rom_title, sizeof(view.rom_title), "%s", library.roms[activeRom].title.c_str());
                        view.control_row = n64ControlRow;
                        const int device = mapDevice;
                        const ActionSources &mapping = device > 0 ? proMap : vpadMap;
                        for (int action = 0; action < 18; ++action) {
                            std::string value;
                            const uint32_t mask = mapping.sources[action];
                            for (int bit = 0; bit < 32; ++bit) {
                                const uint32_t source = 1u << bit;
                                if (!(mask & source)) continue;
                                if (!value.empty()) value += ", ";
                                value += maskLabel(source, device > 0 ? 1 : 0);
                            }
                            if (value.empty()) value = "Sin asignar";
                            const std::string line = std::string(retroName(action)) + " = " + value;
                            std::snprintf(view.control_lines[action],
                                          sizeof(view.control_lines[action]), "%s", line.c_str());
                        }
                        if (slotMode == 5) {
                            for (int port = 0; port < 4; ++port) {
                                const auto value = editedOptions.get("rumble." + std::to_string(port));
                                const std::string label = "Vibracion mando " + std::to_string(port + 1) + ": " + (value.empty() ? "General" : value == "1" ? "Si" : "No");
                                std::snprintf(view.control_lines[port], sizeof(view.control_lines[port]), "%s", label.c_str());
                            }
                            std::snprintf(view.control_lines[4], sizeof(view.control_lines[4]), "Controles");
                            std::snprintf(view.control_lines[5], sizeof(view.control_lines[5]), "Restablecer ajustes del juego");
                        }
                        for (int slot = 0; slot < 4; ++slot)
                            view.slot_thumbnails[slot] = n64HasSavedThumb[slot] ?
                                n64SavedThumbs[slot].data() : nullptr;
                        view.output_mode = videoOutput;
                        const Color colors[3] = {kThemes[themeIndex].bgTop,
                                                 kThemes[themeIndex].bgBottom,
                                                 kThemes[themeIndex].accent};
                        uint8_t *dest[3] = {view.background_top, view.background, view.accent};
                        for (int i = 0; i < 3; ++i) {
                            dest[i][0] = colors[i].r; dest[i][1] = colors[i].g;
                            dest[i][2] = colors[i].b; dest[i][3] = colors[i].a;
                        }
                        if (!n64_video_menu_show(&view)) {
                            bootLog("n64_menu_draw_failed");
                            n64_video_menu_hide();
                            n64MenuVisible = false;
                            coreMenu = false;
                            core.resumeMenu();
                        } else bootLog("n64_menu_drawn");
                    }
                }
                OSSleepTicks(OSMillisecondsToTicks(16));
                continue;
            }
            const int result = core.join();
            n64Running = false;
            n64MenuVisible = false;
            coreMenu = false;
            n64NeedsGx2Restore = true;
            if (n64RestartPending) {
                // RST-2: conservar la ROM y relanzar sin volver a la biblioteca.
                // El flujo n64LaunchPending repite releaseGx2ForN64 + startGame
                // con la misma ROM (ruta verificada de una segunda ROM).
                bootLog(("n64_session_finished_for_restart result=" + std::to_string(result)).c_str());
                n64LaunchPending = true;
            } else {
                inGame = false;
                core.unloadGame();
                activeRom = -1;
                OSEnableHomeButtonMenu(TRUE);
                restoreGlobalControls();
                bootLog(("n64_session_finished result=" + std::to_string(result)).c_str());
            }
        }
        if (n64NeedsGx2Restore && !restoreGx2AfterN64()) {
            bootLog("n64_gx2_restore_failed");
            break;
        }
        n64RestartPending = false;
        if (n64ExitToSystem) {
            n64ExitToSystem = false;
            bootLog("n64_menu_exit_application");
            SYSLaunchMenu();
        }
#endif

        const Color bg = kThemes[themeIndex].bgBottom;
        const Color bgTop = kThemes[themeIndex].bgTop;
        const Color accent = kThemes[themeIndex].accent;

        if (columns != lastColumns) {
            cardW = (gridW - gap * (columns - 1)) / columns;
            cardH = (gridH - gap * (rows - 1)) / rows;
            coverH = cardH * 0.62f;
            titleCache.clear();
            lastColumns = columns;
            scroll = 0;
        }

        if (g_downloadDone && !metaApplied) {
            uiStage(UiStage::Metadata);
            metaDev.clear();
            metaYear.clear();
            loadMetaMap(library.sd_root, RETROU_CORE_SYSTEM, "developer", metaDev, library);
            loadMetaMap(library.sd_root, RETROU_CORE_SYSTEM, "releaseyear", metaYear, library);
            GX2DrawDone();
            for (auto &entry : backdropCache)
                if (entry.second >= 0) destroyTexture(entry.second);
            backdropCache.clear();
            metaApplied = true;
        }
        const unsigned coverGeneration = g_coverGeneration.load();
        uiStage(UiStage::Cache);
        if (coverGeneration != seenCoverGeneration) {
            clearCoverCache();
            seenCoverGeneration = coverGeneration;
            bootLog("covers_refreshed");
        }

        setNearestFilter(videoFilter == 0);
        setGameCrt(crtFilter != 0);
#ifdef RETROU_VIDEO_FILTERS
        setGameFilters(gameSampling, gameFxaa != 0, gameSharpness);
#endif

        const int focusedRom = !visible.empty() && focused >= 0 &&
            focused < static_cast<int>(visible.size()) ? visible[focused] : -1;
        if (focused != lastFocused || focusedRom != lastFocusedRom) {
            lastFocused = focused;
            lastFocusedRom = focusedRom;
            focusedTick = SDL_GetTicks();
        }

        // Hot-plug: re-detect Pro Controllers when the connected set changes.
        uiStage(UiStage::Wpad);
        wpad_input_poll();
        core.pushWpadSamples(wpad_input_states()); // single poll per frame; the core reuses it
        bool controllerChanged = wpad_input_channels() != proChannels;
        for (int i = 0; i < 4 && !controllerChanged; ++i)
            if (slotChannels[i] >= 0 &&
                wpad_input_states()[slotChannels[i]].type != slotTypes[i])
                controllerChanged = true;
        if (controllerChanged) {
            refreshControllers();
        }

        VPADStatus vpad{};
        VPADReadError vpadError = VPAD_READ_NO_SAMPLES;
        uiStage(UiStage::Vpad);
        VPADRead(VPAD_CHAN_0, &vpad, 1, &vpadError);
        g_uiVpadError = vpadError; g_uiButtons = vpad.hold;
        uiStage(UiStage::Input);
        core.pushVpadSample(vpad, vpadError); // single read per frame; the core reuses it
        // CTRL-4: los mandos externos navegan la UI (botones + stick como D-Pad).
        uint32_t wpadTrigger = 0;
        int pressedADevice = vpadError == VPAD_READ_SUCCESS &&
            (vpad.trigger & VPAD_BUTTON_A) ? 0 : -1;
        const auto &wpadStates = wpad_input_states();
        for (int ch = 0; ch < 4; ++ch) {
            const uint32_t pressed = wpadNavBits(wpadStates[ch], wpadNavLastBits[ch]);
            wpadTrigger |= pressed;
            if (pressed & VPAD_BUTTON_A)
                for (int slot = 0; slot < 4; ++slot)
                    if (slotChannels[slot] == ch) pressedADevice = slot + 1;
        }
        g_uiButtons = vpad.hold | wpadTrigger;
        if (vpad.trigger || wpadTrigger) ++g_uiInputEvents;
        int openCoreMenuSource = vpadError == VPAD_READ_SUCCESS &&
            (vpad.trigger & VPAD_BUTTON_HOME) ? 0 : -1;
        // Atajo de emergencia: L + R + PLUS + MINUS abre el menu rapido
        // aunque HOME no llegue (por ejemplo en Cemu).
        constexpr uint32_t kVpadEmergencyCombo =
            VPAD_BUTTON_L | VPAD_BUTTON_R | VPAD_BUTTON_PLUS | VPAD_BUTTON_MINUS;
        constexpr uint32_t kWpadEmergencyCombo =
            WPAD_PRO_BUTTON_L | WPAD_PRO_BUTTON_R |
            WPAD_PRO_BUTTON_PLUS | WPAD_PRO_BUTTON_MINUS;
        if (vpadError == VPAD_READ_SUCCESS) {
            const bool comboHeld = (vpad.hold & kVpadEmergencyCombo) == kVpadEmergencyCombo;
            if (comboHeld && !vpadComboHeld && inGame) openCoreMenuSource = 5;
            vpadComboHeld = comboHeld;
        } else {
            vpadComboHeld = false;
        }
        for (int ch = 0; ch < 4; ++ch) {
            const WpadSnapshot &s = wpadStates[ch];
            const bool pro = s.type == WPAD_TYPE_PRO || s.type == WPAD_TYPE_CLASSIC;
            const uint32_t home = pro ? static_cast<uint32_t>(WPAD_PRO_BUTTON_HOME) :
                                        static_cast<uint32_t>(WPAD_BUTTON_HOME);
            const bool held = s.connected && (s.buttons & home);
            if (held && !wpadHomeHeld[ch])
                openCoreMenuSource = ch + 1;
            wpadHomeHeld[ch] = held;
            const bool comboHeld = s.connected && pro &&
                (s.buttons & kWpadEmergencyCombo) == kWpadEmergencyCombo;
            if (comboHeld && !wpadComboHeld[ch] && inGame) openCoreMenuSource = 5;
            wpadComboHeld[ch] = comboHeld;
        }
        uint32_t navTrigger = vpad.trigger | stickNavBits(vpad, lastStickDir) | wpadTrigger;
        // NAV-1: el touch del GamePad usa las mismas acciones que el mando.
        if (vpadError == VPAD_READ_SUCCESS) {
            VPADTouchData touch{};
            VPADGetTPCalibratedPointEx(VPAD_CHAN_0, VPAD_TP_1280X720,
                                       &touch, &vpad.tpNormal);
            const bool down = touch.touched != 0;
            if (down && !touchHeld && touch.validity == VPAD_VALID) {
                touchStartX = touchLastX = touch.x;
                touchStartY = touchLastY = touch.y;
                touchStartFocus = focused;
                touchMoved = false;
                libraryTouch = !inGame && !settingsOpen && !sidebarOpen && !searchActive &&
                               !mapMode && !orderMode;
                const float tx = touch.x, ty = touch.y;
#ifdef RETROU_N64_ENGINE
                if (romMenuIndex >= 0) {
                    libraryTouch = false;
                    if (!libraryCheatsOpen && tx >= 366 && tx < 914 && ty >= 322 && ty < 434) {
                        romMenuRow = ty >= 378;
                        navTrigger |= VPAD_BUTTON_A;
                    }
                    else if (!libraryCheatsOpen && (tx < 340 || tx >= 940 || ty < 238 || ty >= 506))
                        navTrigger |= VPAD_BUTTON_B;
                } else
#endif
                if (!libraryTouch) {
                if (romOptionsOpen) {
                    if (tx < 155 && ty < 85) navTrigger |= VPAD_BUTTON_B;
                    else if (tx >= 350 && ty >= 200 && ty < 535) { const auto rows = gameOptionRows();
                        optionsRow = std::min(static_cast<int>(rows.size()) - 1, std::max(0, optionsRow - 5) + static_cast<int>((ty - 200) / 53)); navTrigger |= VPAD_BUTTON_A; }
                } else if (tx < 155 && ty < 85 && (coreMenu || mapMode || orderMode || settingsOpen || sidebarOpen || searchActive)) {
                    navTrigger |= VPAD_BUTTON_B;
                } else if (inGame && coreMenu && !mapMode) {
                    if (slotMode != 0 && tx >= 315 && tx < 965 && ty >= 195 && ty < 555) {
                        slotIndex = std::min(3, static_cast<int>((ty - 195) / 88));
                        navTrigger |= VPAD_BUTTON_A;
                    } else if (slotMode == 0 && tx >= 390 && tx < 890 && ty >= 260 && ty < 568) {
                        coreMenuIndex = std::min(6, static_cast<int>((ty - 260) / 44));
                        navTrigger |= VPAD_BUTTON_A;
                    }
                } else if (mapMode && profileMode && tx >= 120 && tx < 930 && ty >= 190 && ty < 460) {
                    profileSlot = std::min(2, static_cast<int>((ty - 190) / 90));
                    navTrigger |= VPAD_BUTTON_A;
                } else if (mapMode && !profileMode && !mapCapture && tx >= 120 && tx < 930 && ty >= 100 && ty < 440) {
                    const int index = mapTop + static_cast<int>((ty - 100) / 64);
                    if (index < static_cast<int>(consoleActions().size())) {
                        mapRow = index;
                        navTrigger |= VPAD_BUTTON_A;
                    }
                } else if (searchActive && tx >= 150 && tx < 750 && ty >= 130 && ty < 538) {
                    const int col = static_cast<int>((tx - 150) / 100);
                    const int row = static_cast<int>((ty - 130) / 58);
                    const int key = row * 6 + col;
                    if (key < 39) { searchCursor = key; navTrigger |= VPAD_BUTTON_A; }
                } else if (settingsOpen && settingsSection == 2 && tx >= 70 && tx < 1210) {
                    const int portCount = controlPortCount();
                    if (ty >= 150 && ty < 430) {
                        if (portCount >= 2 || (tx >= 355 && tx < 905)) {
                            settingsItem = portCount == 1 ? 0 :
                                portCount >= 3 ? std::min(portCount - 1, static_cast<int>((tx - 70) / 295)) :
                                (tx < 640 ? 0 : 1);
                            selectedControlPort = settingsItem;
                            navTrigger |= VPAD_BUTTON_A;
                        }
#ifdef RETROU_N64_ENGINE
                    } else if (ty >= 540 && ty < 602) {
                        settingsItem = controlPortCount() + 2;
                        navTrigger |= VPAD_BUTTON_A;
#endif
                    } else if (ty >= 458 && ty < 524) {
                        settingsItem = (tx < 640 ? controlMapItem() : controlOrderItem());
                        navTrigger |= VPAD_BUTTON_A;
                    }
                } else if (settingsOpen && tx >= 36 && tx < 312 &&
                           ty >= 110 && ty < 670) {
                    if (settingsSection == -1) {
                        sectionCursor = std::min(6, static_cast<int>((ty - 110) / 80));
                        navTrigger |= VPAD_BUTTON_A;
                    } else {
                        sectionCursor = std::min(6, static_cast<int>((ty - 110) / 80));
                        settingsSection = sectionCursor;
                        settingsItem = 0;
                        if (settingsSection == 5 && !visible.empty()) openRomOptions(visible[focused]);
                        if (settingsSection == 6) enterSystemSection();
                    }
                } else if (settingsOpen && settingsSection >= 0 &&
                           tx >= 350 && tx < 1240 && ty >= 210 && ty < 625) {
                        int videoItems = defaultsRow + 1;
#ifdef RETROU_N64_ENGINE
                        videoItems = 9;
#endif
                        const int counts[] = {5, assetItemCount(), controlItemCount(), 5, videoItems, 1, 1};
                        settingsItem = std::min(counts[settingsSection] - 1,
                                                static_cast<int>((ty - 210) /
                                                    (settingsSection == 2 ? 60 : settingsSection == 1 ? assetRowStep() :
                                                     settingsSection == 4 ? 43 : 70)));
                        navTrigger |= settingsSection == 6 ||
                                      (settingsSection == 1 && settingsItem >= 3 && settingsItem <= 5)
                                          ? VPAD_BUTTON_A : VPAD_BUTTON_RIGHT;
                        if (settingsSection == 2 && settingsItem >= (hasSecondCorePort() ? 2 : 1))
                            navTrigger |= VPAD_BUTTON_A;
                } else if (sidebarOpen && tx >= 36 && tx < 350 && ty >= 140 && ty < 330) {
                    sidebarIndex = std::min(3, static_cast<int>((ty - 140) / 44));
                    navTrigger |= VPAD_BUTTON_A;
                }
                }
            }
            if (down && touch.validity != VPAD_VALID) libraryTouch = false;
            if (down && libraryTouch && touch.validity == VPAD_VALID) {
                touchLastX = touch.x;
                touchLastY = touch.y;
                touchMoved |= std::abs(touchLastX - touchStartX) > 24.0f ||
                              std::abs(touchLastY - touchStartY) > 24.0f;
            }
            if (!down && touchHeld && libraryTouch && !inGame && !settingsOpen &&
                !sidebarOpen && !searchActive && !mapMode && !orderMode) {
                // A small finger movement must not turn a tap on another
                // ROM into a launch of the previously selected neighbour.
                const float tx = touchMoved ? touchLastX : touchStartX;
                const float ty = touchMoved ? touchLastY : touchStartY;
                const int count = static_cast<int>(visible.size());
                auto selectTouchRom = [&](int index) {
                    if (index < 0 || index >= count) return;
                    if (index == focused && focused == touchStartFocus)
                        navTrigger |= VPAD_BUTTON_A;
                    else {
                        focused = index;
                        navBlip();
                    }
                };
                if (touchMoved) {
                    const float dx = tx - touchStartX, dy = ty - touchStartY;
                    if (count > 0 && touchStartY >= (viewMode == 0 ? gridY : 130.0f) && touchStartY < 600) {
                        int delta = 0;
                        if (viewMode == 2 && std::abs(dx) > 24.0f)
                            delta = dx < 0 ? 1 : -1;
                        else if (viewMode != 2 && std::abs(dy) > 24.0f) {
                            const float stride = viewMode == 0 ? cardH + gap : 90.0f;
                            const int steps = std::max(1, static_cast<int>(std::abs(dy) / stride));
                            delta = (dy < 0 ? steps : -steps) * (viewMode == 0 ? columns : 1);
                        }
                        focused = std::max(0, std::min(count - 1, focused + delta));
                        if (delta) navBlip();
                    }
                } else if (ty > 650) {
                    navTrigger |= tx < 500 ? VPAD_BUTTON_MINUS : VPAD_BUTTON_PLUS;
                } else if (multiSystemLibrary() && ty >= 54 && ty < 82 && tx >= 330 && tx < 1210) {
                    changeSystem(std::min(3, static_cast<int>((tx - 330) / 220)));
                } else if (viewMode != 0 && ty >= 75 && ty < 120 && tx >= 40 && tx < 1270) {
                    changeAlphaFilter(std::min(28, static_cast<int>((tx - 40) / 43)));
                } else if (viewMode == 1 && tx >= 500 && tx < 1230 && ty >= 142 && ty < 592) {
                    const int row = static_cast<int>((ty - 142) / 90);
                    if (ty < 142 + row * 90 + 78) selectTouchRom(scroll + row);
                } else if (viewMode == 2) {
                    const bool wide = std::string(RETROU_CORE_SYSTEM) == "snes" ||
                                      std::string(RETROU_CORE_SYSTEM) == "n64";
                    const float sideY = wide ? 230.0f : 185.0f;
                    const float sideH = wide ? 260.0f : 330.0f;
                    if (tx >= 295 && tx < 985 && ty >= 130 && ty < 580)
                        selectTouchRom(focused);
                    else if (ty >= sideY && ty < sideY + sideH) {
                        if (tx >= 40 && tx < (wide ? 310 : 270)) selectTouchRom(focused - 1);
                        else if (tx >= (wide ? 970 : 1010) && tx < 1240) selectTouchRom(focused + 1);
                    }
                } else if (viewMode == 0 && tx >= gridX && tx < gridX + gridW &&
                           ty >= gridY && ty < gridY + gridH) {
                    const int col = static_cast<int>((tx - gridX) / (cardW + gap));
                    const int row = static_cast<int>((ty - gridY) / (cardH + gap));
                    if (col < columns && row < rows && tx < gridX + col * (cardW + gap) + cardW &&
                        ty < gridY + row * (cardH + gap) + cardH)
                        selectTouchRom(scroll + row * columns + col);
                }
                libraryTouch = false;
            }
            touchHeld = down;
        }
        if (mapReturnToRomOptions && !mapMode && !orderMode && !settingsOpen && !romOptionsOpen) {
            mapReturnToRomOptions = false; romOptionsOpen = true;
            if (!inGame) { vpadMap = globalVpadMap; proMap = globalProMap; n64Devices = globalN64Devices; refreshControllers(); }
        }
#ifdef RETROU_NETPLAY
        {
            const bool netplayCancelEligible = netplayArmed && !inGame &&
                !settingsOpen && !sidebarOpen && !searchActive && !mapMode &&
                !orderMode && !netplayUiOpen && !netplayClientMenu &&
                !netplaySramDialogOpen && !netplayInviteOpen && !romOptionsOpen &&
                !retroCheatsOpen && retroMenuIndex < 0;
            bool anyXHeld = vpadError == VPAD_READ_SUCCESS &&
                            (vpad.hold & VPAD_BUTTON_X);
            for (int ch = 0; ch < 4 && !anyXHeld; ++ch) {
                const WpadSnapshot &s = wpadStates[ch];
                if (s.connected &&
                    (s.type == WPAD_TYPE_PRO || s.type == WPAD_TYPE_CLASSIC) &&
                    (s.buttons & WPAD_PRO_BUTTON_X)) {
                    anyXHeld = true;
                }
            }
            if (netplayCancelEligible && anyXHeld) {
                if (!netplayCancelHoldActive) {
                    netplayCancelHoldActive = true;
                    netplayCancelHoldCancelled = false;
                    netplayCancelHoldStart = SDL_GetTicks();
                }
                navTrigger &= ~VPAD_BUTTON_X;
                const Uint32 heldMs = SDL_GetTicks() - netplayCancelHoldStart;
                if (!netplayCancelHoldCancelled && heldMs >= 3000) {
                    netplayCancelHoldCancelled = true;
                    netplayCancelHoldActive = false;
                    netplayArmed = false;
                    netplayConfig.enabled = false;
                    netplayUiBanner.clear();
                    netplayNoticeBanner = "la partida en linea fue cancelada";
                    netplayNoticeUntil = SDL_GetTicks() + 3000;
                    navBlip();
                    bootLog(("netplay_ui_armed_cancel role=" + netplayConfig.role +
                             " method=hold_x_3s").c_str());
                }
            } else if (netplayCancelHoldActive) {
                const bool wasCancelled = netplayCancelHoldCancelled;
                const bool wasEligible = netplayCancelEligible;
                const Uint32 heldMs = SDL_GetTicks() - netplayCancelHoldStart;
                netplayCancelHoldActive = false;
                if (!anyXHeld && wasEligible && !wasCancelled && heldMs < 3000) {
                    /* Toque corto en X: conserva el menu de opciones de ROM. */
                    navTrigger |= VPAD_BUTTON_X;
                }
                if (!anyXHeld) {
                    netplayCancelHoldCancelled = false;
                }
            } else if (!anyXHeld) {
                netplayCancelHoldCancelled = false;
            }
        }
#endif
        if (vpadError == VPAD_READ_SUCCESS || !proChannels.empty()) {
#ifdef RETROU_NETPLAY
            bool netplayInputConsumed = false;
#ifdef RETROU_FBNEO
            if (fbneoKickMenuOpen) {
                netplayInputConsumed = true;
                const auto peers = fbneoKickPeers();
                if (navTrigger & (VPAD_BUTTON_A | VPAD_BUTTON_B)) {
                    if (navTrigger & VPAD_BUTTON_B || peers.empty()) {
                        fbneoKickMenuOpen = false;
                    } else {
                        const uint8_t target = peers[std::min<size_t>(fbneoKickIndex, peers.size() - 1)];
                        fbneoMulti.sendReject(target, "Expulsado por el host");
                        fbneoHandlePeerGone(target, true);
                        bootLog(("fbneo_multi_kick peer=" + std::to_string(target)).c_str());
                        fbneoKickMenuOpen = false;
                    }
                    navBlip();
                } else if ((navTrigger & VPAD_BUTTON_DOWN) && !peers.empty()) {
                    fbneoKickIndex = (fbneoKickIndex + 1) % (int)peers.size();
                } else if ((navTrigger & VPAD_BUTTON_UP) && !peers.empty()) {
                    fbneoKickIndex = (fbneoKickIndex + (int)peers.size() - 1) % (int)peers.size();
                }
            } else
#endif
            if (netplayInviteOpen) {
                netplayInputConsumed = true;
                if (navTrigger & (VPAD_BUTTON_A | VPAD_BUTTON_B)) {
                    netplayInviteOpen = false;
                    navBlip();
                }
            } else if (netplayClientMenu) {
                netplayInputConsumed = true;
                if (navTrigger & VPAD_BUTTON_DOWN) {
                    netplayClientMenuIndex = (netplayClientMenuIndex + 1) % 5;
                } else if (navTrigger & VPAD_BUTTON_UP) {
                    netplayClientMenuIndex = (netplayClientMenuIndex + 4) % 5;
                } else if (navTrigger & VPAD_BUTTON_A) {
                    if (netplayClientMenuIndex == 0) {
                        netplayClientMenu = false;
                        g_netplayClientMenuOpen = false;
                    } else if (netplayClientMenuIndex == 1) {
                        netplayInviteOpen = true;
                    } else if (netplayClientMenuIndex == 2) {
                        netplayClientMenu = false;
                        netplayClientMapReturn = true;
                        g_netplayClientMenuOpen = true;
                        mapMode = true;
                        mapDevice = 0;
                        profileMode = false;
                        mapRow = mapTop = mapCapture = 0;
                    } else if (netplayClientMenuIndex == 3) {
                        guestLeaveRoom();
                    } else {
                        guestExitGame();
                    }
                } else if (navTrigger & VPAD_BUTTON_B) {
                    netplayClientMenu = false;
                    g_netplayClientMenuOpen = false;
                }
            } else if (netplaySramDialogOpen) {
                netplayInputConsumed = true;
                if (navTrigger & (VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT)) {
                    netplayShareProgress = !netplayShareProgress;
                    navBlip();
                } else if (navTrigger & (VPAD_BUTTON_A | VPAD_BUTTON_B)) {
                    if (navTrigger & VPAD_BUTTON_B) netplayShareProgress = false;
                    netplaySramChosen = true;
                    netplaySramDialogOpen = false;
                    netplay_session_block_ready(&netplaySession, false);
                    bootLog(netplayShareProgress
                                ? "netplay_sram_choice mode=share_host"
                                : "netplay_sram_choice mode=separate");
                }
            } else if (netplayUiOpen) {
                netplayInputConsumed = true;
                if (netplayUiEditField >= 0) {
                    const int cols = 6;
                    const int total = kNetplayKbCharsLen + 2;
                    const bool editingRoomCode = netplayUiEditField == 0 && netplayConfig.retronet && netplayUiScreen == 2;
                    std::string *target = netplayUiEditField == 0 ? (editingRoomCode ? &netplayUiRoomCode : &netplayUiHost) :
                                          netplayUiEditField == 1 ? &netplayUiPort :
                                          netplayUiEditField == 2 ? &netplayUiPassword :
                                                                    &netplayUiUsername;
                    if (navTrigger & VPAD_BUTTON_B) {
                        if (!target->empty()) {
                            target->pop_back();
                            if (netplayUiEditField == 2) netplayUiKeepPassword = false;
                        } else {
                            if (netplayUiEditField == 3) commitNetplayUiUsername();
                            netplayUiEditField = -1;
                        }
                    } else if (navTrigger & (VPAD_BUTTON_X | VPAD_BUTTON_L)) {
                        if (netplayUiEditField == 3) commitNetplayUiUsername();
                        netplayUiEditField = -1;
                    } else if (navTrigger & VPAD_BUTTON_LEFT) {
                        netplayUiKeyCursor = (netplayUiKeyCursor + total - 1) % total;
                    } else if (navTrigger & VPAD_BUTTON_RIGHT) {
                        netplayUiKeyCursor = (netplayUiKeyCursor + 1) % total;
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        netplayUiKeyCursor = (netplayUiKeyCursor + total - cols) % total;
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        netplayUiKeyCursor = (netplayUiKeyCursor + cols) % total;
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        const size_t maxLen = netplayUiEditField == 0 ? (editingRoomCode ? 12 : 63) :
                                              netplayUiEditField == 1 ? 5 :
                                              netplayUiEditField == 2 ? 32 :
                                                                        NETPLAY_USERNAME_MAX;
                        if (netplayUiKeyCursor < kNetplayKbCharsLen) {
                            if (target->size() < maxLen) {
                                const char typed = kNetplayKbChars[netplayUiKeyCursor];
                                if (editingRoomCode) {
                                    if ((typed >= 'A' && typed <= 'Z') || (typed >= '0' && typed <= '9')) {
                                        *target += typed;
                                    }
                                } else {
                                    *target += typed;
                                    if (netplayUiEditField == 2) netplayUiKeepPassword = false;
                                }
                            }
                        } else if (netplayUiKeyCursor == kNetplayKbCharsLen) {
                            if (!target->empty()) {
                                target->pop_back();
                                if (netplayUiEditField == 2) netplayUiKeepPassword = false;
                            }
                        } else {
                            if (netplayUiEditField == 3) commitNetplayUiUsername();
                            netplayUiEditField = -1;
                        }
                    }
                } else if (netplayUiScreen == 0) {
                    const bool retroMenu = netplayConfig.retronet;
                    const int menuRows = retroMenu ? 5 : 4;
                    if (netplayUiRow >= menuRows) netplayUiRow = 0;
                    auto openDiagnostics = [&]() {
                        netplayUiScreen = 4;
                        netplayUiRow = 0;
                        netplayUiStatus.clear();
                        char ip[64];
                        const bool haveIp = netplay_local_ip(ip, sizeof(ip));
                        netplayLocalIp = haveIp ? std::string(ip)
                                                : std::string("No disponible");
                        if (!netplayActive) {
                            retrou::netplay_nat::Config diagConfig;
                            diagConfig.enabled = true;
                            diagConfig.local_ip = haveIp ? std::string(ip)
                                                         : std::string();
                            diagConfig.internal_port = netplayConfig.port;
                            netplayNatLastLog.clear();
                            netplayNatService.start(diagConfig);
                            bootLog(("netplay_nat_diag_start port=" +
                                     std::to_string(diagConfig.internal_port)).c_str());
                        }
                    };
                    if (navTrigger & VPAD_BUTTON_B) {
                        netplayUiOpen = false;
                        netplayArmed = false;
                        netplayConfig.enabled = false;
                        netplayUiBanner.clear();
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        netplayUiRow = (netplayUiRow + menuRows - 1) % menuRows;
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        netplayUiRow = (netplayUiRow + 1) % menuRows;
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        const int quickRow = retroMenu ? 1 : -1;
                        const int joinRow = retroMenu ? 2 : 1;
                        const int diagRow = retroMenu ? 3 : 2;
                        if (netplayUiRow == 0) {
                            netplayUiScreen = 1;
                            netplayUiRow = 0;
                            netplayUiPort = std::to_string(netplayConfig.port);
                            netplayUiRoomCode = netplayConfig.retronetRoomCode;
                            netplayUiPassword.clear();
                            netplayUiUsername = netplayConfig.username;
                            /* RetroNet necesita la contrasena en claro para el lobby:
                             * si se deja vacia, la sala personalizada no lleva contrasena. */
                            netplayUiKeepPassword = netplayConfig.hasPassword &&
                                                    !netplayConfig.retronet;
                            netplayUiRoomOpen = netplayConfig.retronetListed;
                            netplayUiStatus.clear();
                            char ip[64];
                            netplayLocalIp = netplay_local_ip(ip, sizeof(ip))
                                                 ? std::string(ip)
                                                 : std::string("No disponible");
                        } else if (quickRow >= 0 && netplayUiRow == quickRow) {
                            /* Partida rapida: salas abiertas del sistema actual y
                             * de la ROM seleccionada (hash de contenido). */
                            netplayQuickRooms.clear();
                            netplayQuickError.clear();
                            netplayQuickSystem.clear();
                            netplayQuickIndex = 0;
                            netplayQuickScroll = 0;
                            const int romIdx = netplaySelectedRom;
                            if (romIdx < 0 || romIdx >= static_cast<int>(library.roms.size())) {
                                netplayUiStatus = "Abre Partida online desde una ROM";
                            } else {
                                g_netplayProfileValues = preflightProfileForRom(romIdx);
                                buildNetplayFingerprintFor(romIdx);
                                if (!g_netplayFingerprintValid || g_netplayContentHash.empty()) {
                                    netplayUiStatus = "No se pudo calcular el hash de la ROM";
                                } else {
                                    netplayQuickSystem = retronetSystemForRom(romIdx);
                                    if (netplayQuickSystem.empty()) {
                                        netplayUiStatus = "No se pudo determinar el sistema de la ROM";
                                    } else if (netplay_retronet_search_start(
                                                   netplayConfig.retronetLobby.c_str(),
                                                   netplayQuickSystem.c_str(),
                                                   g_netplayContentHash.c_str())) {
                                        /* La consulta al lobby corre en su propio hilo;
                                         * el resultado se recoge en la pantalla 5. */
                                        netplayQuickSearchPending = true;
                                        netplayUiScreen = 5;
                                        netplayUiRow = 0;
                                        netplayUiStatus = "Buscando partidas abiertas...";
                                        bootLog(("netplay_quick_search_start system=" +
                                                 netplayQuickSystem +
                                                 " hash=" + g_netplayContentHash +
                                                 " lobby=" + netplayConfig.retronetLobby).c_str());
                                    } else {
                                        netplayUiStatus = "No se pudo iniciar la busqueda de partidas";
                                    }
                                }
                            }
                        } else if (netplayUiRow == joinRow) {
                            netplayUiScreen = 2;
                            netplayUiRow = 0;
                            netplayUiHost = netplayConfig.host;
                            netplayUiPort = std::to_string(netplayConfig.port);
                            netplayUiRoomCode = netplayConfig.retronetRoomCode;
                            netplayUiPassword.clear();
                            netplayUiKeepPassword = netplayConfig.hasPassword;
                            netplayUiUsername = netplayConfig.username;
                            netplayUiStatus.clear();
                        } else if (netplayUiRow == diagRow) {
                            openDiagnostics();
                        } else {
                            netplayUiOpen = false;
                            netplayArmed = false;
                            netplayConfig.enabled = false;
                            netplayUiBanner.clear();
                        }
                    }
                } else if (netplayUiScreen == 1) {
                    const bool retroCreate = netplayConfig.retronet;
                    if (navTrigger & VPAD_BUTTON_B) {
                        netplayUiScreen = 0;
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        netplayUiRow = (netplayUiRow + 5) % 6;
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        netplayUiRow = (netplayUiRow + 1) % 6;
                    } else if (navTrigger & (VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT)) {
                        if (netplayUiRow == 2) {
                            if (retroCreate) {
                                netplayUiRoomOpen = !netplayUiRoomOpen;
                                netplayUiStatus = netplayUiRoomOpen
                                    ? "Partida abierta: aparece en Partida rapida (sin contrasena)"
                                    : "Partida personalizada: oculta; contrasena opcional";
                                navBlip();
                            } else {
                                netplayUiStatus = "Maximo actual: 2 (host + invitado)";
                            }
                        }
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        if (netplayUiRow == 0) {
                            netplayUiEditField = 3;
                            netplayUiKeyCursor = 0;
                        } else if (netplayUiRow == 1) {
                            if (retroCreate && netplayUiRoomOpen) {
                                netplayUiStatus = "Las partidas abiertas no usan contrasena; cambia a Personalizada";
                            } else {
                                netplayUiEditField = 2;
                                netplayUiKeyCursor = 0;
                            }
                        } else if (netplayUiRow == 2) {
                            if (retroCreate) {
                                netplayUiRoomOpen = !netplayUiRoomOpen;
                                netplayUiStatus = netplayUiRoomOpen
                                    ? "Partida abierta: aparece en Partida rapida (sin contrasena)"
                                    : "Partida personalizada: oculta; contrasena opcional";
                                navBlip();
                            } else {
                                netplayUiStatus = "Maximo actual: 2 (host + invitado)";
                            }
                        } else if (netplayUiRow == 3) {
                            netplayUiScreen = 3;
                            netplayUiRow = 0;
                            netplayUiStatus.clear();
                        } else if (netplayUiRow == 4) {
                            const int port = std::atoi(netplayUiPort.c_str());
                            const bool useRetronet = netplayConfig.retronet;
                            const bool openRoom = useRetronet && netplayUiRoomOpen;
                            if (!useRetronet && (port <= 0 || port > 65535)) {
                                netplayUiStatus = "Puerto invalido (1-65535)";
                            } else {
                                commitNetplayUiUsername();
                                if (openRoom) {
                                    /* Partida abierta: visible en Partida rapida, sin contrasena. */
                                    netplayConfig.hasPassword = false;
                                    netplayConfig.passwordPlain.clear();
                                    memset(netplayConfig.passwordHash, 0, sizeof(netplayConfig.passwordHash));
                                } else if (!netplayUiPassword.empty()) {
                                    netplayConfig.hasPassword = netplay_identity::sha256Digest(
                                        netplayUiPassword.data(), netplayUiPassword.size(),
                                        netplayConfig.passwordHash);
                                    netplayConfig.passwordPlain = netplayUiPassword;
                                } else if (!netplayUiKeepPassword) {
                                    netplayConfig.hasPassword = false;
                                    netplayConfig.passwordPlain.clear();
                                    memset(netplayConfig.passwordHash, 0, sizeof(netplayConfig.passwordHash));
                                }
                                if (useRetronet && !openRoom && netplayConfig.hasPassword &&
                                    netplayConfig.passwordPlain.empty()) {
                                    netplayUiStatus = "Escribe la contrasena (o dejala vacia para sala personalizada sin contrasena)";
                                } else {
                                    netplayArmed = true;
                                    netplayConfig.enabled = false;
                                    netplayConfig.role = "host";
                                    setBootLogRole(true);
                                    netplayConfig.host = "127.0.0.1";
                                    if (!useRetronet) netplayConfig.port = port;
                                    netplayConfig.retronetListed = useRetronet ? openRoom : true;
                                    netplayInvitePassword = netplayConfig.hasPassword
                                                                ? netplayConfig.passwordPlain
                                                                : std::string();
                                    netplayConfig.kickAt = 0;
                                    netplayConfig.joinAt = 0;
                                    saveNetplayConfig(library.sd_root, netplayConfig);
                                    netplayUiOpen = false;
                                    netplayNoticeBanner.clear();
                                    netplayNoticeUntil = 0;
                                    netplayUiBanner = useRetronet
                                        ? (openRoom
                                            ? "Partida abierta configurada (host). Inicia el juego; aparecera en Partida rapida y en Invitar. Manten X 3 s para cancelar."
                                            : "Partida personalizada configurada (host). Inicia el juego y comparte el codigo de Invitar. Manten X 3 s para cancelar.")
                                        : "Sala creada (host). Elige un juego para iniciar. Manten X 3 s para cancelar.";
                                    bootLog(("netplay_ui_room_created port=" + std::to_string(netplayConfig.port) +
                                             " password=" + (netplayConfig.hasPassword ? "1" : "0") +
                                             " username=" + netplayConfig.username +
                                             " separate_save=" + (netplayConfig.separateSave ? "1" : "0") +
                                             " upnp=" + (netplayConfig.natEnabled ? "1" : "0") +
                                             " retronet=" + (useRetronet ? "1" : "0") +
                                             " listed=" + (openRoom ? "1" : "0") +
                                             " lobby=" + (useRetronet ? netplayConfig.retronetLobby : std::string("-"))).c_str());
                                }
                            }
                        } else {
                            netplayUiScreen = 0;
                        }
                    }
                } else if (netplayUiScreen == 3) {
#ifdef RETROU_RETRONET
                    const int advanceRows = 5;
                    const int rowOffset = 1;
#else
                    const int advanceRows = 4;
                    const int rowOffset = 0;
#endif
                    if (navTrigger & VPAD_BUTTON_B) {
                        netplayUiScreen = 1;
                        netplayUiRow = 3;
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        netplayUiRow = (netplayUiRow + advanceRows - 1) % advanceRows;
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        netplayUiRow = (netplayUiRow + 1) % advanceRows;
                    } else if ((navTrigger & (VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT)) ||
                               (navTrigger & VPAD_BUTTON_A)) {
                        const bool activate = (navTrigger & VPAD_BUTTON_A) != 0;
#ifdef RETROU_RETRONET
                        if (netplayUiRow == 0) {
                            netplayConfig.retronet = !netplayConfig.retronet;
                            netplayUiStatus = netplayConfig.retronet
                                ? "RetroNet: lobby + STUN + relay WebSocket"
                                : "Directo: TCP + UPnP/NAT-PMP";
                        } else
#endif
                        {
                            const int logical = netplayUiRow - rowOffset;
                            if (logical == 0) {
                                if (activate) {
                                    netplayUiEditField = 1;
                                    netplayUiKeyCursor = 0;
                                } else {
                                    int port = std::max(1, std::min(65535, std::atoi(netplayUiPort.c_str())));
                                    port += (navTrigger & VPAD_BUTTON_RIGHT) ? 1 : -1;
                                    port = std::max(1, std::min(65535, port));
                                    netplayUiPort = std::to_string(port);
                                }
                            } else if (logical == 1) {
                                netplayConfig.separateSave = !netplayConfig.separateSave;
                            } else if (logical == 2) {
                                netplayConfig.natEnabled = !netplayConfig.natEnabled;
                                netplayUiStatus = netplayConfig.natEnabled
                                                      ? "UPnP/NAT-PMP: se intentara al iniciar la sala"
                                                      : "UPnP/NAT-PMP: abre el puerto TCP manualmente";
                            } else {
                                netplayUiScreen = 1;
                                netplayUiRow = 3;
                            }
                        }
                    }
                } else if (netplayUiScreen == 5) {
                    /* Partida rapida: lista de salas abiertas del sistema/ROM. */
                    if (netplayQuickSearchPending) {
                        if (!netplay_retronet_search_pending()) {
                            netplay_room_info list[32];
                            char reason[200] = {};
                            const int count = netplay_retronet_search_finish(
                                list, 32, reason, sizeof(reason));
                            netplayQuickSearchPending = false;
                            if (count < 0) {
                                netplayQuickError = reason[0]
                                    ? reason : std::string("No se pudo consultar el lobby");
                                netplayUiStatus = netplayQuickError;
                            } else {
                                netplayQuickRooms.assign(list, list + count);
                                netplayQuickIndex = 0;
                                netplayQuickScroll = 0;
                                netplayUiStatus = count > 0
                                    ? std::string()
                                    : std::string("No hay partidas abiertas para esta ROM");
                            }
                            bootLog(("netplay_quick_search_done system=" +
                                     (netplayQuickSystem.empty()
                                          ? retronetSystemForRom(netplaySelectedRom)
                                          : netplayQuickSystem) +
                                     " hash=" + g_netplayContentHash +
                                     " rooms=" + std::to_string(count) +
                                     " reason=" + netplayQuickError).c_str());
                        }
                    } else if (navTrigger & VPAD_BUTTON_B) {
                        netplayUiScreen = 0;
                        netplayUiRow = 1;
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        if (!netplayQuickRooms.empty()) {
                            netplayQuickIndex = (netplayQuickIndex +
                                static_cast<int>(netplayQuickRooms.size()) - 1) %
                                static_cast<int>(netplayQuickRooms.size());
                            navBlip();
                        }
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        if (!netplayQuickRooms.empty()) {
                            netplayQuickIndex = (netplayQuickIndex + 1) %
                                static_cast<int>(netplayQuickRooms.size());
                            navBlip();
                        }
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        if (netplayQuickError.empty() && !netplayQuickRooms.empty() &&
                            netplayQuickIndex >= 0 &&
                            netplayQuickIndex < static_cast<int>(netplayQuickRooms.size())) {
                            const netplay_room_info &room = netplayQuickRooms[netplayQuickIndex];
                            const int romIdx = netplaySelectedRom;
                            if (romIdx < 0 || romIdx >= static_cast<int>(library.roms.size())) {
                                netplayUiStatus = "No hay ROM seleccionada para lanzar";
                            } else {
                                commitNetplayUiUsername();
                                netplayConfig.enabled = false;
                                netplayConfig.retronet = true;
                                netplayConfig.role = "guest";
                                setBootLogRole(false);
                                netplayConfig.retronetRoomCode = room.room_id;
                                netplayConfig.hasPassword = false;
                                netplayConfig.passwordPlain.clear();
                                memset(netplayConfig.passwordHash, 0,
                                       sizeof(netplayConfig.passwordHash));
                                netplayConfig.separateSave = true;
                                netplayConfig.kickAt = 0;
                                netplayConfig.joinAt = 0;
                                netplayInvitePassword.clear();
                                netplayArmed = true;
                                saveNetplayConfig(library.sd_root, netplayConfig);
                                netplayUiOpen = false;
                                netplayNoticeBanner.clear();
                                netplayNoticeUntil = 0;
                                netplayUiBanner.clear();
                                netplayPendingLaunchRom = romIdx;
                                bootLog(("netplay_quick_join code=" + std::string(room.room_id) +
                                         " system=" + std::string(room.system) +
                                         " hash=" + std::string(room.fingerprint) +
                                         " rom=" + library.roms[romIdx].path).c_str());
                            }
                        }
                    }
                } else if (netplayUiScreen == 4) {
                    if (navTrigger & (VPAD_BUTTON_B | VPAD_BUTTON_A)) {
                        netplayUiScreen = 0;
                        netplayUiRow = 0;
                        if (!netplayActive) {
                            netplayNatService.stop();
                            bootLog("netplay_nat_diag_stop");
                        }
                    }
                } else if (netplayConfig.retronet) {
                    // RetroNet: 0 usuario, 1 codigo de sala, 2 contrasena,
                    // 3 ultima sala, 4 conectar, 5 volver.
                    if (navTrigger & VPAD_BUTTON_B) {
                        netplayUiScreen = 0;
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        netplayUiRow = (netplayUiRow + 5) % 6;
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        netplayUiRow = (netplayUiRow + 1) % 6;
                    } else if (navTrigger & (VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT)) {
                        if (netplayUiRow == 3) {
                            netplayUiStatus = netplayConfig.retronetRoomCode.empty()
                                ? "No hay salas recientes"
                                : ("Ultima sala: " + netplayConfig.retronetRoomCode);
                        }
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        if (netplayUiRow == 0) {
                            netplayUiEditField = 3;
                            netplayUiKeyCursor = 0;
                        } else if (netplayUiRow == 1) {
                            netplayUiEditField = 0;
                            netplayUiKeyCursor = 0;
                        } else if (netplayUiRow == 2) {
                            netplayUiEditField = 2;
                            netplayUiKeyCursor = 0;
                        } else if (netplayUiRow == 3) {
                            if (!netplayConfig.retronetRoomCode.empty()) {
                                netplayUiRoomCode = netplayConfig.retronetRoomCode;
                                netplayUiStatus = "Ultima sala seleccionada";
                            } else {
                                netplayUiStatus = "No hay salas recientes";
                            }
                        } else if (netplayUiRow == 4) {
                            std::string code;
                            for (char c : netplayUiRoomCode) {
                                if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
                                if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) code += c;
                            }
                            if (code.size() < 4 || code.size() > 12) {
                                netplayUiStatus = "Codigo invalido (4-12 letras/numeros)";
                            } else {
                                commitNetplayUiUsername();
                                const std::string username = netplayUiUsername;
                                if (!netplayUiPassword.empty()) {
                                    netplayConfig.hasPassword = netplay_identity::sha256Digest(
                                        netplayUiPassword.data(), netplayUiPassword.size(),
                                        netplayConfig.passwordHash);
                                    netplayConfig.passwordPlain = netplayUiPassword;
                                } else if (!netplayUiKeepPassword) {
                                    netplayConfig.hasPassword = false;
                                    netplayConfig.passwordPlain.clear();
                                    memset(netplayConfig.passwordHash, 0, sizeof(netplayConfig.passwordHash));
                                }
                                if (netplayConfig.hasPassword && netplayConfig.passwordPlain.empty()) {
                                    netplayUiStatus = "Escribe la contrasena de la sala para RetroNet";
                                } else {
                                    netplayArmed = true;
                                    netplayConfig.enabled = false;
                                    netplayConfig.role = "guest";
                                    setBootLogRole(false);
                                    netplayConfig.retronetRoomCode = code;
                                    netplayConfig.separateSave = true;
                                    netplayConfig.username = username;
                                    netplayInvitePassword = netplayConfig.hasPassword
                                                                ? netplayConfig.passwordPlain
                                                                : std::string();
                                    netplayConfig.kickAt = 0;
                                    netplayConfig.joinAt = 0;
                                    saveNetplayConfig(library.sd_root, netplayConfig);
                                    netplayUiOpen = false;
                                    netplayNoticeBanner.clear();
                                    netplayNoticeUntil = 0;
                                    netplayUiBanner = "Sala RetroNet configurada (guest). Elige un juego para conectar. Manten X 3 s para cancelar.";
                                    bootLog(("netplay_ui_room_join mode=retronet code=" + code +
                                             " lobby=" + netplayConfig.retronetLobby +
                                             " password=" + (netplayConfig.hasPassword ? "1" : "0") +
                                             " username=" + username +
                                             " force_relay=" + (netplayConfig.retronetForceRelay ? "1" : "0")).c_str());
                                }
                            }
                        } else {
                            netplayUiScreen = 0;
                        }
                    }
                } else {
                    if (navTrigger & VPAD_BUTTON_B) {
                        netplayUiScreen = 0;
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        netplayUiRow = (netplayUiRow + 6) % 7;
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        netplayUiRow = (netplayUiRow + 1) % 7;
                    } else if (navTrigger & (VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT)) {
                        if (netplayUiRow == 2) {
                            int port = std::max(1, std::min(65535, std::atoi(netplayUiPort.c_str())));
                            port += (navTrigger & VPAD_BUTTON_RIGHT) ? 1 : -1;
                            port = std::max(1, std::min(65535, port));
                            netplayUiPort = std::to_string(port);
                        } else if (netplayUiRow == 4 && !netplayRecentRooms.empty()) {
                            netplayUiStatus = "Ultima sala: " + netplayRecentRooms.front();
                        }
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        if (netplayUiRow == 0) {
                            netplayUiEditField = 3;
                            netplayUiKeyCursor = 0;
                        } else if (netplayUiRow == 1) {
                            netplayUiEditField = 0;
                            netplayUiKeyCursor = 0;
                        } else if (netplayUiRow == 2) {
                            netplayUiEditField = 1;
                            netplayUiKeyCursor = 0;
                        } else if (netplayUiRow == 3) {
                            netplayUiEditField = 2;
                            netplayUiKeyCursor = 0;
                        } else if (netplayUiRow == 4) {
                            if (!netplayRecentRooms.empty()) {
                                const std::string &room = netplayRecentRooms.front();
                                const size_t colon = room.find_last_of(':');
                                if (colon != std::string::npos) {
                                    netplayUiHost = room.substr(0, colon);
                                    netplayUiPort = room.substr(colon + 1);
                                    netplayUiStatus = "Sala reciente seleccionada";
                                }
                            } else {
                                netplayUiStatus = "No hay salas recientes";
                            }
                        } else if (netplayUiRow == 5) {
                            const int port = std::atoi(netplayUiPort.c_str());
                            bool validHost = !netplayUiHost.empty() && netplayUiHost.size() <= 63 &&
                                netplayUiHost.find(' ') == std::string::npos;
                            for (char c : netplayUiHost) {
                                if (static_cast<unsigned char>(c) < 0x21 || c == '/') validHost = false;
                            }
                            if (!validHost) {
                                netplayUiStatus = "IP o host invalido";
                            } else if (port <= 0 || port > 65535) {
                                netplayUiStatus = "Puerto invalido (1-65535)";
                            } else {
                                commitNetplayUiUsername();
                                const std::string username = netplayUiUsername;
                                netplayArmed = true;
                                netplayConfig.enabled = false;
                                netplayConfig.role = "guest";
                                setBootLogRole(false);
                                netplayConfig.host = netplayUiHost;
                                netplayConfig.port = port;
                                netplayConfig.separateSave = true;
                                netplayConfig.username = username;
                                if (!netplayUiPassword.empty()) {
                                    netplayConfig.hasPassword = netplay_identity::sha256Digest(
                                        netplayUiPassword.data(), netplayUiPassword.size(),
                                        netplayConfig.passwordHash);
                                    netplayConfig.passwordPlain = netplayUiPassword;
                                } else if (!netplayUiKeepPassword) {
                                    netplayConfig.hasPassword = false;
                                    netplayConfig.passwordPlain.clear();
                                    memset(netplayConfig.passwordHash, 0, sizeof(netplayConfig.passwordHash));
                                }
                                netplayInvitePassword = netplayConfig.hasPassword
                                                            ? netplayConfig.passwordPlain
                                                            : std::string();
                                netplayConfig.kickAt = 0;
                                netplayConfig.joinAt = 0;
                                saveNetplayConfig(library.sd_root, netplayConfig);
                                addRecentNetplayRoom(library.sd_root, netplayRecentRooms,
                                                     netplayUiHost, port);
                                netplayUiOpen = false;
                                netplayNoticeBanner.clear();
                                netplayNoticeUntil = 0;
                                netplayUiBanner = "Sala configurada (guest). Elige un juego para conectar. Manten X 3 s para cancelar.";
                                bootLog(("netplay_ui_room_join host=" + netplayUiHost +
                                         " port=" + std::to_string(port) +
                                         " password=" + (netplayConfig.hasPassword ? "1" : "0") +
                                         " username=" + username).c_str());
                            }
                        } else {
                            netplayUiScreen = 0;
                        }
                    }
                }
            }
#endif
#ifndef RETROU_N64_ENGINE
            bool retroCheatConsumed = false;
            if (retroCheatsOpen) {
                retroCheatConsumed = true;
                retroCheatPanel.poll(SDL_GetTicks());
                if (navTrigger & (VPAD_BUTTON_B | VPAD_BUTTON_X)) {
                    retroCheatsOpen = false;
                } else if (navTrigger & VPAD_BUTTON_UP) {
                    retroCheatPanel.move(-1);
                } else if (navTrigger & VPAD_BUTTON_DOWN) {
                    retroCheatPanel.move(1);
                } else if (navTrigger & VPAD_BUTTON_A) {
#ifdef RETROU_NETPLAY
                    const bool guestOnline = inGame && netplayActive &&
                        netplaySessionActive &&
                        netplaySession.local_peer == NETPLAY_PEER_GUEST &&
                        netplaySession.ever_connected;
#else
                    const bool guestOnline = false;
#endif
                    if (guestOnline) {
#ifdef RETROU_NETPLAY
                        netplayErrorBanner =
                            "Solo el host cambia trucos en partida online";
                        netplayErrorUntil = SDL_GetTicks() + 4000;
#endif
                    } else {
                        retroCheatPanel.select(inGame, SDL_GetTicks());
                        if (inGame) {
                            applyRetroCheats();
#ifdef RETROU_NETPLAY
                            if (netplayActive && netplaySessionActive &&
                                netplaySession.local_peer == NETPLAY_PEER_HOST) {
                                buildNetplayFingerprint();
                                if (netplaySession.ever_connected &&
                                    (netplaySession.state == NETPLAY_SESSION_PLAYING ||
                                     netplaySession.state == NETPLAY_SESSION_PAUSED) &&
                                    netplay_session_send_profile_update(
                                        &netplaySession, &netplayCallbacks)) {
                                    bootLog("netplay_profile_update_sent");
                                }
                            }
#endif
                        }
                    }
                }
            }
#endif
#ifdef RETROU_NETPLAY
            if (netplayInputConsumed) {
            } else
#endif
#ifndef RETROU_N64_ENGINE
            if (retroCheatConsumed) {
            } else
#endif
            if (romOptionsOpen) {
                const auto rows = gameOptionRows();
                optionsRow = std::max(0, std::min(static_cast<int>(rows.size()) - 1, optionsRow));
                const auto &row = rows[optionsRow];
                if (navTrigger & VPAD_BUTTON_B) { romOptionsOpen = false; if (!inGame) { settingsOpen = true; settingsSection = -1; sectionCursor = 5; } }
                else if (navTrigger & VPAD_BUTTON_UP) optionsRow = (optionsRow + rows.size() - 1) % rows.size();
                else if (navTrigger & VPAD_BUTTON_DOWN) optionsRow = (optionsRow + 1) % rows.size();
                else if (navTrigger & (VPAD_BUTTON_A | VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT)) {
#ifdef RETROU_NETPLAY
                    const bool onlineRoom = netplayActive && netplaySessionActive &&
                                            netplaySession.ever_connected;
                    if (onlineRoom && row.key != "@controls") {
                        optionsStatus = "Opcion bloqueada durante una partida online";
                        bootLog(("netplay_option_blocked key=" + row.key).c_str());
                    } else
#endif
                    if (!row.values.empty()) {
                        const std::string current = editedOptions.get(row.key, row.values.front());
                        auto found = std::find(row.values.begin(), row.values.end(), current);
                        int index = found == row.values.end() ? 0 : found - row.values.begin();
                        index = (index + ((navTrigger & VPAD_BUTTON_LEFT) ? static_cast<int>(row.values.size()) - 1 : 1)) % row.values.size();
                        if (index == 0) editedOptions.erase(row.key); else editedOptions.set(row.key, row.values[index]);
                        optionsStatus = saveGameOptions(editedOptions, optionsRom) ? "Guardado. Se aplica al iniciar/reiniciar el juego." : "Error al guardar la configuracion. Ver log.";
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        if (row.key == "@engine") optionsStatus = "Motor automatico segun el sistema de la ROM";
                        else if (row.key == "@controls") {
                            loadRomMaps(optionsRom);
                            romOptionsOpen = false; mapReturnToRomOptions = true;
                            settingsOpen = true; settingsSection = 2; settingsItem = 0;
                            selectedControlPort = 0;
                            mapRow = mapTop = mapCapture = 0; profileMode = false;
                        } else if (row.key == "@reset") { editedOptions.reset(); editedOptions.set("map.format", "deltas"); optionsStatus = saveGameOptions(editedOptions, optionsRom) ? "Ajustes generales restaurados para este juego" : "Error al restablecer. Ver log."; }
                        else if (row.key == "@disk") optionsStatus = core.setDisk((core.diskIndex() + 1) % core.diskCount()) ? "Disco cambiado" : "No se pudo cambiar el disco";
                        else if (row.key == "@keyboard") { core.pulseButton(RETRO_DEVICE_ID_JOYPAD_SELECT); romOptionsOpen = false; coreMenu = false; waitingRelease = true; }
                        else if (row.key == "@restart") {
                            const int index = activeRom;
#ifdef RETROU_NETPLAY
                            stopNetplay();
#endif
                            core.unloadGame();
                            if (prepareRomOptions(index) && core.loadGame(library.roms[index].path, error)) {
#ifndef RETROU_N64_ENGINE
                                prepareRetroCheats(index);
#endif
#ifdef RETROU_NETPLAY
                                startNetplay();
#endif
                                coreMenu = false; romOptionsOpen = false; waitingRelease = true; optionsStatus.clear();
                            }
                            else {
#ifdef RETROU_NETPLAY
                                stopNetplay();
#endif
                                inGame = false; coreMenu = false; romOptionsOpen = false; activeRom = -1; restoreGlobalControls(); OSEnableHomeButtonMenu(TRUE);
                            }
                        }
                    }
                }
            } else if (inGame && !settingsOpen && !mapMode && !orderMode) {
                if (coreMenu) {
                    const auto menuItems = buildCoreMenuItems();
                    const int coreMenuItemCount = static_cast<int>(menuItems.size());
                    if (coreMenuIndex >= coreMenuItemCount) coreMenuIndex = 0;
                    const CoreMenuItem selectedItem = menuItems[coreMenuIndex];
#ifdef RETROU_NETPLAY
                    const bool npMenuHost = netplaySession.local_peer == NETPLAY_PEER_HOST;
                    const bool npHostRoom = netplayActive && netplaySessionActive && npMenuHost;
                    const bool npGuestRoom = netplayActive && netplaySessionActive &&
                                             !npMenuHost && netplaySession.ever_connected;
                    const bool npMenuRoom = npHostRoom || npGuestRoom;
#else
                    const bool npMenuHost = false;
                    const bool npHostRoom = false;
                    const bool npMenuRoom = false;
#endif
                    if (slotMode != 0) {
                        if (navTrigger & VPAD_BUTTON_DOWN) slotIndex = (slotIndex + 1) % 4;
                        else if (navTrigger & VPAD_BUTTON_UP) slotIndex = (slotIndex + 3) % 4;
                        else if (navTrigger & VPAD_BUTTON_B) slotMode = 0;
                        else if (navTrigger & VPAD_BUTTON_A) {
                            const bool saving = slotMode == 1;
#if defined(RETROU_NETPLAY)
                            if (npMenuRoom && !npMenuHost) {
                                netplayErrorBanner = "Solo el host guarda o carga estados online";
                                netplayErrorUntil = SDL_GetTicks() + 4000;
                                slotMode = 0;
                            } else
#endif
                            {
                            stateToast.begin(saving, slotIndex);
                            const bool ok = saving ? core.saveState(snapPath(slotIndex)) : core.loadState(snapPath(slotIndex));
                            if (saving && ok) {
                                saveFrameThumbnail(core, slotThumbPath(slotIndex));
                                refreshSlotThumbs();
                            }
#if defined(RETROU_NETPLAY)
                            if (ok && npMenuRoom && npMenuHost &&
                                netplaySession.ever_connected &&
                                netplay_peer_is_connected(netplayRemote) &&
                                netplaySession.state == NETPLAY_SESSION_PAUSED) {
                                const bool shared = netplay_session_share_state(
                                    &netplaySession, &netplayCallbacks,
                                    static_cast<uint8_t>(slotIndex),
                                    saving ? NETPLAY_SLOT_STATE_ACTION_SAVE
                                           : NETPLAY_SLOT_STATE_ACTION_LOAD);
                                bootLog((std::string("netplay_slot_share_request action=") +
                                         (saving ? "save" : "load") +
                                         " slot=" + std::to_string(slotIndex) +
                                         " ok=" + (shared ? "1" : "0")).c_str());
                            }
#endif
                            stateToast.complete(ok ? 1 : -1, SDL_GetTicks());
                            slotMode = 0;
                            }
                        }
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        coreMenuIndex = (coreMenuIndex + 1) % coreMenuItemCount;
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        coreMenuIndex = (coreMenuIndex + coreMenuItemCount - 1) % coreMenuItemCount;
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        if (selectedItem == CoreMenuItem::Continue) {
                            coreMenu = false;
                            core.setInputEnabled(false);
                            waitingRelease = true;
                        } else if (selectedItem == CoreMenuItem::Save) {
                            slotMode = 1;
                            slotIndex = 0;
                            refreshSlotThumbs();
                        } else if (selectedItem == CoreMenuItem::Load) {
                            slotMode = 2;
                            slotIndex = 0;
                            refreshSlotThumbs();
                        } else if (selectedItem == CoreMenuItem::Settings) {
                            openRomOptions(activeRom);
                            mapMode = false;
                            profileMode = false;
                            profileStatus.clear();
                            mapRow = 0;
                            mapTop = 0;
                            mapDevice = 0;
                            mapCapture = 0;
                        } else if (selectedItem == CoreMenuItem::Restart) {
#if defined(RETROU_NETPLAY)
                            if (npMenuRoom) {
                                netplayErrorBanner = "Reiniciar no esta disponible en partida online";
                                netplayErrorUntil = SDL_GetTicks() + 4000;
                                bootLog("netplay_restart_blocked");
                            } else
#endif
                            {
                            // RST-1: reinicio por recarga completa (patrón @restart).
                            beginFrame(kThemes[themeIndex].bgBottom);
                            text::drawText("Reiniciando...", 370.0f, 330.0f,
                                           28, Color{255, 255, 255, 255});
                            endFrame();
                            const int index = activeRom;
#ifdef RETROU_NETPLAY
                            stopNetplay();
#endif
                            core.unloadGame();
                            error.clear();
                            if (prepareRomOptions(index) && core.loadGame(library.roms[index].path, error)) {
#ifndef RETROU_N64_ENGINE
                                prepareRetroCheats(index);
#endif
#ifdef RETROU_NETPLAY
                                startNetplay();
#endif
                                coreMenu = false;
                                core.setInputEnabled(false);
                                waitingRelease = true;
                            } else {
                                bootLog("core_menu_restart_failed");
                                inGame = false;
                                coreMenu = false;
                                activeRom = -1;
                                restoreGlobalControls();
                                OSEnableHomeButtonMenu(TRUE);
                            }
                            }
#ifndef RETROU_N64_ENGINE
                        } else if (selectedItem == CoreMenuItem::Cheats) {
                            if (activeRom >= 0) {
                                const auto &rom = library.roms[activeRom];
                                retroCheatPanel.open(library.sd_root, rom.title,
                                                     rom.system, rom.platform, true);
                                retroCheatPanel.poll(SDL_GetTicks());
                                retroCheatsOpen = true;
                            }
#endif
#if !defined(RETROU_NETPLAY)
                        }
#endif
#if defined(RETROU_NETPLAY)
                        } else if (selectedItem == CoreMenuItem::Invite) {
                            netplayInviteOpen = true;
                        } else if (selectedItem == CoreMenuItem::Kick) {
                            bootLog("netplay_menu_kick");
#ifdef RETROU_FBNEO
                            if (fbneoMultiActive) {
                                fbneoKickMenuOpen = true;
                                fbneoKickIndex = 0;
                                coreMenu = false;
                                slotMode = 0;
                                core.setInputEnabled(false);
                                waitingRelease = true;
                            } else
#endif
                            kickHostGuest();
                            coreMenu = false;
                            slotMode = 0;
                            core.setInputEnabled(false);
                            waitingRelease = true;
                        } else if (selectedItem == CoreMenuItem::CloseRoom) {
                            bootLog("netplay_menu_close_room");
                            netplay_session_close(&netplaySession);
                            stopNetplay();
                            coreMenu = false;
                            slotMode = 0;
                            core.setInputEnabled(false);
                            waitingRelease = true;
                        } else if (selectedItem == CoreMenuItem::LeaveRoom) {
                            bootLog("netplay_menu_leave");
                            netplay_session_close(&netplaySession);
                            stopNetplay();
                            coreMenu = false;
                            slotMode = 0;
                            core.setInputEnabled(false);
                            waitingRelease = true;
                        }
#endif
                        else {
                            beginFrame(kThemes[themeIndex].bgBottom);
                            text::drawText("Volviendo a la biblioteca...", 370.0f, 330.0f,
                                           28, Color{255, 255, 255, 255});
                            endFrame();
#ifdef RETROU_NETPLAY
                            stopNetplay();
#endif
                            core.unloadGame();
                            inGame = false;
                            coreMenu = false;
                            activeRom = -1;
                            restoreGlobalControls();
                            OSEnableHomeButtonMenu(TRUE);
                            if (selectedItem == CoreMenuItem::CloseApp) SYSLaunchMenu();
                        }
                    } else if (navTrigger & VPAD_BUTTON_B) {
                        coreMenu = false;
                        core.setInputEnabled(false);
                        waitingRelease = true;
                    }
                } else {
                    if (openCoreMenuSource >= 0) {
#ifdef RETROU_NETPLAY
                        if (netplayActive && netplaySessionActive &&
                            netplaySession.local_peer == NETPLAY_PEER_GUEST &&
                            netplaySession.state == NETPLAY_SESSION_PLAYING) {
                            netplayClientMenu = true;
                            netplayClientMenuIndex = 0;
                            g_netplayClientMenuOpen = true;
                            bootLog("netplay_client_menu_opened");
                        } else
#endif
                        {
                        coreMenu = true;
                        coreMenuIndex = 0;
                        const std::string event = "core_menu_home_opened source=" +
                            (openCoreMenuSource == 0 ? std::string("gamepad") :
                             openCoreMenuSource == 5 ? std::string("emergency_combo") :
                             "wpad_ch" + std::to_string(openCoreMenuSource - 1));
                        bootLog(event.c_str());
                        }
                    }
                }
            } else if (mapMode) {
                // CTRL-3: editor estilo RetroU64. Filas = acciones del core;
                // A reemplaza (con intercambio), Y añade, X desasigna,
                // - reinicia el dispositivo, L/R cambia GamePad/Pro.
                const std::vector<int> acts = consoleActions();
                const int nRows = static_cast<int>(acts.size());
                constexpr int kMapShown = 4;
                ActionSources &m = mapOfDevice(mapDevice);
                if (profileMode) {
                    if (navTrigger & VPAD_BUTTON_B) {
                        profileMode = false;
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        profileSlot = (profileSlot + 2) % 3;
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        profileSlot = (profileSlot + 1) % 3;
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        if (loadActionProfile(controlProfilePath(library.sd_root, mapDevice, profileSlot), m)) {
                            persistControls();
                            applyControlMaps();
                            bootLog("control_profile_loaded");
                            profileStatus = "Perfil cargado";
                        } else {
                            bootLog("control_profile_load_failed");
                            profileStatus = "No se pudo cargar el perfil";
                        }
                    } else if (navTrigger & VPAD_BUTTON_Y) {
                        const bool saved = saveActionProfile(
                            controlProfilePath(library.sd_root, mapDevice, profileSlot), m);
                        bootLog(saved ? "control_profile_saved" : "control_profile_save_failed");
                        profileStatus = saved ? "Perfil guardado" : "No se pudo guardar el perfil";
                    }
                } else if (mapCapture) {
                    // Captura: cualquier mando del tipo editado puede pulsar
                    // (GamePad para device 0; cualquier Pro/Classic para 1).
                    uint32_t held = 0;
                    if (mapDevice == 0) {
                        if (vpadError == VPAD_READ_SUCCESS) {
                            held = (vpad.hold & 0x000fffffu) |
                stickSourceBits(vpad.leftStick.x, vpad.leftStick.y,
                                vpad.rightStick.x, vpad.rightStick.y);
                        }
                    } else {
                        const auto &wpadStates = wpad_input_states();
                        for (int ch = 0; ch < 4; ++ch) {
                            const WpadSnapshot &s = wpadStates[ch];
                            if (s.type != WPAD_TYPE_PRO && s.type != WPAD_TYPE_CLASSIC) continue;
                            held |= (s.buttons & (s.type == WPAD_TYPE_PRO ? 0x0003ffffu : 0x0000ffffu)) |
                                stickSourceBits(s.left_x / 32767.0f, s.left_y / 32767.0f,
                                                s.right_x / 32767.0f, s.right_y / 32767.0f);
                        }
                    }
                    const double nowS = SDL_GetTicks() / 1000.0;
                    if (!mapCaptureArmed && held == 0) {
                        mapCaptureArmed = true;
                    }
                    if (mapCaptureArmed && held != 0) {
                        // RetroU64: un solo botón (el más bajo de los pulsados).
                        const uint32_t one = held & (~held + 1);
                        const int row = acts[mapRow];
                        if (mapCapture == 2) {
                            // Y Add: comparte el botón con otras acciones.
                            m.sources[row] |= one;
                        } else {
                            // A Change: regla un-botón-una-acción con
                            // intercambio (la acción desplazada recibe los
                            // botones viejos de esta fila).
                            const uint32_t old = m.sources[row];
                            int displaced = -1;
                            for (int z = 0; z < kStoredActions; ++z) {
                                if (z != row && (m.sources[z] & one)) {
                                    m.sources[z] &= ~one;
                                    if (displaced < 0) displaced = z;
                                }
                            }
                            m.sources[row] = one;
                            if (displaced >= 0 && old != 0) m.sources[displaced] = old;
                        }
                        persistControls();
                        applyControlMaps();
                        navBlip();
                        mapCapture = 0;
                    } else if (nowS >= mapCaptureUntil) {
                        mapCapture = 0; // caducó sin pulsación
                    }
                } else {
                    if (navTrigger & VPAD_BUTTON_B) {
                        mapMode = false;
#ifdef RETROU_NETPLAY
                        if (netplayClientMapReturn) {
                            netplayClientMapReturn = false;
                            netplayClientMenu = true;
                            netplayClientMenuIndex = 0;
                        }
#endif
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        mapRow = (mapRow + nRows - 1) % nRows;
                        if (mapRow < mapTop) mapTop = mapRow;
                        if (mapRow >= mapTop + kMapShown) mapTop = mapRow - kMapShown + 1;
                        navBlip();
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        mapRow = (mapRow + 1) % nRows;
                        if (mapRow < mapTop) mapTop = mapRow;
                        if (mapRow >= mapTop + kMapShown) mapTop = mapRow - kMapShown + 1;
                        navBlip();
                    } else if (navTrigger & (VPAD_BUTTON_L | VPAD_BUTTON_R)) {
                        mapDevice = 1 - mapDevice;
                        mapRow = 0;
                        mapTop = 0;
                        navBlip();
                    } else if (navTrigger & VPAD_BUTTON_PLUS) {
                        profileMode = true;
                        profileSlot = 0;
                        profileStatus.clear();
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        mapCapture = 1;
                        mapCaptureUntil = SDL_GetTicks() / 1000.0 + 5.0;
                        mapCaptureArmed = false;
                        navBlip();
                    } else if (navTrigger & VPAD_BUTTON_Y) {
                        mapCapture = 2;
                        mapCaptureUntil = SDL_GetTicks() / 1000.0 + 5.0;
                        mapCaptureArmed = false;
                        navBlip();
                    } else if (navTrigger & VPAD_BUTTON_X) {
                        m.sources[acts[mapRow]] = 0;
                        persistControls();
                        applyControlMaps();
                        navBlip();
                    } else if (navTrigger & VPAD_BUTTON_MINUS) {
                        m = mapDevice == 0
                            ? defaultActionMap(kVpadButtons, kVpadBtnCount)
                            : defaultActionMap(kProButtons, kProBtnCount);
                        persistControls();
                        applyControlMaps();
                        navBlip();
                    }
                }
            } else if (orderMode) {
                bool anyA = vpadError == VPAD_READ_SUCCESS && (vpad.hold & VPAD_BUTTON_A);
                for (const WpadSnapshot &s : wpadStates) {
                    if (!s.connected) continue;
                    const uint32_t a = (s.type == WPAD_TYPE_PRO || s.type == WPAD_TYPE_CLASSIC)
                        ? static_cast<uint32_t>(WPAD_PRO_BUTTON_A)
                        : static_cast<uint32_t>(WPAD_BUTTON_A);
                    anyA |= (s.buttons & a) != 0;
                }
                if (navTrigger & VPAD_BUTTON_B) {
                    // B cancela el cambio de orden: restaura el original.
                    n64Devices = orderOriginalN64Devices;
                    refreshControllers();
                    bootLog("n64_controller_order_cancelled");
                    orderMode = false;
                } else if (navTrigger & VPAD_BUTTON_X) {
                    // X confirma el orden con los mandos ya asignados, aunque
                    // queden puertos sin pulsar A.
                    refreshControllers();
                    persistControls();
                    bootLog("n64_controller_order_confirmed_partial");
                    orderMode = false;
                } else if (!orderArmed) {
                    if (!anyA) orderArmed = true;
                } else if (anyA) {
                    int selected = -1;
                    selected = pressedADevice;

                    if (selected >= 0) {
                        bool accepted = true;
                        const bool alreadyChosen = std::find(n64Devices.begin(),
                            n64Devices.begin() + orderPort, selected) != n64Devices.begin() + orderPort;
                        if (alreadyChosen) {
                            accepted = false;
                            bootLog(("n64_controller_order_duplicate device=" +
                                     std::to_string(selected)).c_str());
                        } else {
                            n64Devices[orderPort] = selected;
                        }

                        if (accepted) {
                            if (!orderSingle) ++orderPort;
                            const int orderTarget = n64OrderTotal;

                            if (orderSingle || orderPort >= orderTarget) {
                                refreshControllers();
                                persistControls();
                                bootLog("controller_order_saved");
                                orderMode = false;
                            }
                        }
                        orderArmed = false;
                    }
                }
            } else if (settingsOpen) {
                const int sectionCount = 7;
                if (settingsSection == 6) {
                    // El estado llega del hilo del updater; reacciona a los
                    // cambios aunque el usuario no pulse ningún botón.
                    const auto updateState = updater.status().state;
                    if (updateState != updaterLastState) {
                        updaterLastState = updateState;
                        if (updateState == update::State::Complete) refreshUpdaterLocalVersion();
                        if (updateState != update::State::Available) updaterConfirm = false;
                        if (updateState == update::State::Checking || updateState == update::State::Downloading ||
                            updateState == update::State::Installing || updateState == update::State::Complete) {
                            updatePicking = false;
                            updateChoice = 0;
                        }
                    }
                }
                if (settingsSection == -1) {
                    if (navTrigger & VPAD_BUTTON_B) {
                        settingsOpen = false; // NAV-5: Ajustes -> biblioteca
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        sectionCursor = (sectionCursor + sectionCount - 1) % sectionCount;
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        sectionCursor = (sectionCursor + 1) % sectionCount;
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        settingsSection = sectionCursor;
                        settingsItem = 0;
                        if (settingsSection == 5 && !visible.empty()) openRomOptions(visible[focused]);
                        if (settingsSection == 6) enterSystemSection();
                    }
                } else {
                    if (settingsSection == 2) {
                        const int ports = controlPortCount();
                        const int orderItem = controlOrderItem();
                        const int mapItem = controlMapItem();
                        if (navTrigger & VPAD_BUTTON_B) {
                            if (mapReturnToRomOptions) settingsOpen = false;
                            else settingsSection = -1;
                        } else if (navTrigger & VPAD_BUTTON_LEFT) {
                            if (settingsItem < ports) settingsItem = (settingsItem + ports - 1) % ports;
                            else if (settingsItem == orderItem) settingsItem = mapItem;
                            selectedControlPort = settingsItem < ports ? settingsItem : selectedControlPort;
                        } else if (navTrigger & VPAD_BUTTON_RIGHT) {
                            if (settingsItem < ports) settingsItem = (settingsItem + 1) % ports;
                            else if (settingsItem == mapItem) settingsItem = orderItem;
                            selectedControlPort = settingsItem < ports ? settingsItem : selectedControlPort;
                        } else if (navTrigger & VPAD_BUTTON_DOWN) {
                            if (settingsItem < ports) settingsItem = settingsItem < (ports + 1) / 2 ? mapItem : orderItem;
                            else {
#ifdef RETROU_N64_ENGINE
                                settingsItem = ports + 2;
#endif
                            }
                        } else if (navTrigger & VPAD_BUTTON_UP) {
                            if (settingsItem >= ports) settingsItem = settingsItem == ports + 2 ? mapItem : selectedControlPort;
                        } else if (navTrigger & VPAD_BUTTON_A) {
#ifdef RETROU_N64_ENGINE
                            if (settingsItem == ports + 2) {
                                const auto key = "rumble." + std::to_string(selectedControlPort);
                                if (mapReturnToRomOptions) {
                                    const int old = editedOptions.getInt(key, generalCoreOptions.getInt(key, 1, 0, 1), 0, 1);
                                    editedOptions.set(key, old ? "0" : "1");
                                    saveGameOptions(editedOptions, optionsRom);
                                } else {
                                    const int old = generalCoreOptions.getInt(key, 1, 0, 1);
                                    generalCoreOptions.set(key, old ? "0" : "1");
                                    bootLog(generalCoreOptions.save(controlConfigDir(library.sd_root) + "/core-options.conf") ? "rumble_general_saved" : "rumble_general_save_failed");
                                }
                            } else
#endif
                            if (settingsItem < ports) {
                                if (pressedADevice >= 0) {
                                    int target = selectedControlPort;
                                    for (int port = 0; port < ports; ++port)
                                        if (n64Devices[port] == pressedADevice) target = port;
                                    if (n64Devices[target] != pressedADevice) {
                                        for (int port = 0; port < ports; ++port)
                                            if (n64Devices[port] < 0) { target = port; break; }
                                        n64Devices[target] = pressedADevice;
                                        persistControls();
                                        refreshControllers();
                                        bootLog(("n64_controller_assigned port=" + std::to_string(target + 1) +
                                                 " device=" + std::to_string(pressedADevice)).c_str());
                                    }
                                    selectedControlPort = settingsItem = target;
                                }
                            } else if (settingsItem == orderItem) {
                                orderSingle = false;
                                orderPort = 0;
                                orderArmed = false;
                                orderOriginalN64Devices = n64Devices;
                                n64OrderTotal = vpadError == VPAD_READ_SUCCESS ? 1 : 0;
                                for (int channel : slotChannels)
                                    if (channel >= 0) ++n64OrderTotal;
                                n64OrderTotal = std::min(n64OrderTotal, controlPortCount());
                                orderMode = n64OrderTotal > 0;
                                if (orderMode) {
                                    n64Devices.fill(-1);
                                    bootLog(("n64_controller_order_started total=" +
                                             std::to_string(n64OrderTotal)).c_str());
                                }
                            } else if (settingsItem == mapItem) {
                                if (n64Devices[selectedControlPort] >= 0) {
                                    mapMode = true;
                                    profileMode = false;
                                    profileStatus.clear();
                                    mapRow = mapTop = mapCapture = 0;
                                    mapDevice = n64Devices[selectedControlPort] == 0 ? 0 : 1;
                                }
                            }
                        }
                    } else if (settingsSection == 6) {
                        // Actualizador: menu de acciones, selector de apps y
                        // confirmacion con doble A para las instalaciones.
                        const auto st = updater.status();
                        const bool busyNow = st.state == update::State::Checking ||
                                             st.state == update::State::Downloading ||
                                             st.state == update::State::Installing;
                        const std::vector<int> actions = updaterActions();
                        if (updatePicking) {
                            const int rows = static_cast<int>(updatePicks.size());
                            if (navTrigger & VPAD_BUTTON_B) {
                                updatePicking = false;
                            } else if (navTrigger & VPAD_BUTTON_UP) {
                                updatePickRow = (updatePickRow + rows - 1) % rows;
                            } else if (navTrigger & VPAD_BUTTON_DOWN) {
                                updatePickRow = (updatePickRow + 1) % rows;
                            } else if (navTrigger & VPAD_BUTTON_A) {
                                if (updatePickRow != runningAppIndex)
                                    updatePicks[updatePickRow] = updatePicks[updatePickRow] ? 0 : 1;
                            } else if (navTrigger & VPAD_BUTTON_X) {
                                std::vector<update::AppRequest> selected;
                                for (int i = 0; i < rows; ++i) if (updatePicks[i]) {
                                    bool w = false, r = false;
                                    updaterInstalledFlags(i, w, r);
                                    if (!w && !r) w = true; // app nueva: WUHB (Aroma)
                                    update::AppRequest request;
                                    request.app = i; request.wuhb = w; request.rpx = r;
                                    selected.push_back(request);
                                }
                                if (selected.empty()) {
                                    bootLog("update_no_apps_selected");
                                } else {
                                    updatePicking = false;
                                    updaterConfirm = false;
                                    bootLog("update_apply_apps_started");
                                    updater.applyApps(selected);
                                }
                            }
                        } else if (busyNow) {
                            if (navTrigger & VPAD_BUTTON_X) {
                                updater.stop();
                                bootLog("update_cancelled");
                                updaterConfirm = false;
                            }
                        } else {
                            const int actionCount = static_cast<int>(actions.size());
                            if (updateChoice >= actionCount) updateChoice = 0;
                            if (updateChoice < 0) updateChoice = 0;
                            if (navTrigger & VPAD_BUTTON_B) {
                                if (updaterConfirm) updaterConfirm = false;
                                else settingsSection = -1;
                            } else if (navTrigger & VPAD_BUTTON_UP) {
                                updateChoice = (updateChoice + actionCount - 1) % actionCount;
                                updaterConfirm = false;
                            } else if (navTrigger & VPAD_BUTTON_DOWN) {
                                updateChoice = (updateChoice + 1) % actionCount;
                                updaterConfirm = false;
                            } else if (navTrigger & VPAD_BUTTON_A) {
                                const int action = actions[updateChoice];
                                if (action == 0) {
                                    updaterConfirm = false;
                                    updater.check();
                                } else if (action == 3) {
                                    updaterConfirm = false;
                                    updatePicking = true;
                                    updatePickRow = 0;
                                    const auto installed = update::installedApps(library.sd_root);
                                    for (int i = 0; i < static_cast<int>(updatePicks.size()); ++i) {
                                        updatePicks[i] = 0;
                                        if (i == runningAppIndex) continue; // en uso: se omite
                                        for (const auto &t : installed)
                                            if (t.app == i) updatePicks[i] = 1;
                                    }
                                } else if (!updaterConfirm) {
                                    updaterConfirm = true;
                                } else {
                                    updaterConfirm = false;
                                    if (action == 1) {
                                        bootLog("update_apply_started");
                                        updater.apply();
                                    } else {
                                        // Actualizar todo archivo por archivo: los formatos
                                        // que cada app tenga ya instalados.
                                        std::vector<update::AppRequest> all;
                                        for (int i = 0; i < static_cast<int>(updatePicks.size()); ++i) {
                                            bool w = false, r = false;
                                            updaterInstalledFlags(i, w, r);
                                            if (!w && !r) continue;
                                            update::AppRequest request;
                                            request.app = i; request.wuhb = w; request.rpx = r;
                                            all.push_back(request);
                                        }
                                        if (all.empty()) bootLog("update_no_installed_apps");
                                        else {
                                            bootLog("update_apply_apps_started");
                                            updater.applyApps(all);
                                        }
                                    }
                                }
                            }
                        }
                    } else
                    {
                    int itemCount = 1;
                    if (settingsSection == 0) itemCount = 5;
                    else if (settingsSection == 1) itemCount = assetItemCount();
                    else if (settingsSection == 2) itemCount = controlItemCount();
                    else if (settingsSection == 3) itemCount = 5;
                    else if (settingsSection == 4) {
#ifdef RETROU_N64_ENGINE
                        itemCount = 9;
#else
                        itemCount = defaultsRow + 1;
#endif
                    }

                    if (navTrigger & VPAD_BUTTON_B) {
                        if (settingsSection == 6 && updaterConfirm) updaterConfirm = false;
                        else settingsSection = -1; // NAV-5: sección -> raíz de Ajustes
                    } else if (navTrigger & VPAD_BUTTON_UP) {
                        settingsItem = (settingsItem + itemCount - 1) % itemCount;
                    } else if (navTrigger & VPAD_BUTTON_DOWN) {
                        settingsItem = (settingsItem + 1) % itemCount;
#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
                    } else if (settingsSection == 1 && (navTrigger & VPAD_BUTTON_X) && g_downloading) {
                        cancelAssetDownloads();
#endif
                    } else if (settingsSection == 6 && (navTrigger & VPAD_BUTTON_X)) {
                        const auto updateState = updater.status().state;
                        if (updateState == update::State::Checking ||
                            updateState == update::State::Downloading ||
                            updateState == update::State::Installing) {
                            updater.stop();
                            bootLog("update_cancelled");
                        }
                        updaterConfirm = false;
                    } else if (navTrigger & VPAD_BUTTON_A) {
                        if (settingsSection == 6) {
                            const auto updateState = updater.status().state;
                            const bool updateBusyNow = updateState == update::State::Checking ||
                                                       updateState == update::State::Downloading ||
                                                       updateState == update::State::Installing;
                            if (updateState == update::State::Available) {
                                if (updaterConfirm) {
                                    // Segunda pulsación: el usuario confirmó.
                                    updaterConfirm = false;
                                    bootLog("update_apply_started");
                                    updater.apply();
                                } else updaterConfirm = true;
                            } else if (!updateBusyNow) {
                                updaterConfirm = false;
                                updater.check();
                            }
                        } else if (settingsSection == 4 && settingsItem == crtRow) {
                            const int old = crtFilter;
                            crtFilter ^= 1;
                            if (!saveCrt()) { crtFilter = old; error = "No se pudo guardar el filtro CRT"; }
#ifdef RETROU_N64_ENGINE
                            applyPictureQuality();
#endif
                        } else if (settingsSection == 4 && settingsItem == defaultsRow) {
#ifdef RETROU_VIDEO_FILTERS
                            const auto oldEffects = screenEffects;
                            const int oldSampling = gameSampling, oldSharpness = gameSharpness, oldFxaa = gameFxaa;
                            gameSampling = gameSharpness = gameFxaa = 0;
                            if (!saveGameFilters()) {
                                screenEffects = oldEffects;
                                gameSampling = oldSampling; gameSharpness = oldSharpness; gameFxaa = oldFxaa;
                                error = "No se pudieron guardar los filtros";
                            }
#endif
#ifdef RETROU_N64_ENGINE
                            const auto oldQuality = pictureQuality;
                            const int oldSharp = sharpness, oldEdge = edgeFilter, oldFilter = outputFilter, oldAniso = anisotropy;
                            pictureQuality.set("sharpness", "2"); pictureQuality.set("edges", "2");
                            pictureQuality.set("filter", "0"); pictureQuality.set("anisotropy", "1");
                            if (pictureQuality.save(qualityPath)) {
                                sharpness = 2; edgeFilter = 2; outputFilter = 0; anisotropy = 1;
                            } else {
                                pictureQuality = oldQuality;
                                sharpness = oldSharp; edgeFilter = oldEdge; outputFilter = oldFilter; anisotropy = oldAniso;
                                error = "No se pudo guardar la configuración de imagen";
                            }
#endif
                            const int oldCrt = crtFilter; crtFilter = 0;
                            if (!saveCrt()) { crtFilter = oldCrt; error = "No se pudo guardar el filtro CRT"; }
#ifdef RETROU_N64_ENGINE
                            applyPictureQuality();
#endif
                        } else if (settingsSection == 0 && settingsItem == 3) {
                            dynamicBg = !dynamicBg;
                            saveViewOptions();
                        } else if (settingsSection == 1 && (settingsItem == 3 || settingsItem == 4)) {
                            std::vector<std::string> titles;
                            for (const auto &rom : library.roms) titles.push_back(romAssetTitle(rom));
                            startAssetDownload(library.sd_root, RETROU_CORE_SYSTEM, titles,
                                               settingsItem == 3, settingsItem == 4,
                                               downloadAllMode);
                            metaApplied = false;
                        }
#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
                        else if (settingsSection == 1 && settingsItem == 5) requestBios();
#elif defined(RETROU_N64_ENGINE)
                        else if (settingsSection == 1 && settingsItem == 5)
                            startAssetDownload(library.sd_root, RETROU_CORE_SYSTEM, {}, false, false, false, {}, false, true);
#endif
                    } else if ((navTrigger & VPAD_BUTTON_LEFT) || (navTrigger & VPAD_BUTTON_RIGHT)) {
                        const int dir = (navTrigger & VPAD_BUTTON_RIGHT) ? 1 : -1;
                        if (settingsSection == 0 && settingsItem == 0) {
                            themeIndex = (themeIndex + dir + 5) % 5;
                            saveThemeIndex(library.sd_root, themeIndex);
                        } else if (settingsSection == 0 && settingsItem == 1) {
                            columns = std::max(3, std::min(6, columns + dir));
                            saveAppSettings(library.sd_root, columns, showCovers, uiVolume, bgMusicOn, sfxOn, coreVolume);
                        } else if (settingsSection == 0 && settingsItem == 2) {
                            viewMode = (viewMode + dir + 3) % 3;
                            alphaFilter = viewMode != 0 && favoritesOnly ? 1 : 0;
                            focused = 0;
                            scroll = 0;
                            rebuildVisible();
                            saveViewOptions();
                        } else if (settingsSection == 0 && settingsItem == 3) {
                            dynamicBg = !dynamicBg;
                            saveViewOptions();
                        } else if (settingsSection == 0 && settingsItem == 4) {
                            backdropDelayIndex = (backdropDelayIndex + dir + 5) % 5;
                            saveViewOptions();
                        } else if (settingsSection == 1 && settingsItem == 0) {
                            showCovers = !showCovers;
                            saveAppSettings(library.sd_root, columns, showCovers, uiVolume, bgMusicOn, sfxOn, coreVolume);
                        } else if (settingsSection == 1 && settingsItem == 1) {
                            autoDownload = !autoDownload;
                            saveAutoDownload(library.sd_root, autoDownload);
                        } else if (settingsSection == 1 && settingsItem == 2) {
                            downloadAllMode = !downloadAllMode;
#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
                        } else if (settingsSection == 1 && settingsItem == 6) {
                            autoBios = !autoBios; biosOptions.set("auto", autoBios ? "1" : "0");
                            if (!biosOptions.save(biosOptionsPath)) error = "No se pudo guardar la descarga automatica de BIOS";
#endif
                        } else if (settingsSection == 3 && settingsItem == 0) {
                            uiVolume = std::max(0, std::min(100, uiVolume + dir * 10));
                            g_uiVolume = uiVolume;
                            saveAppSettings(library.sd_root, columns, showCovers, uiVolume, bgMusicOn, sfxOn, coreVolume);
                        } else if (settingsSection == 3 && settingsItem == 1) {
                            coreVolume = std::max(0, std::min(180, coreVolume + dir * 10));
                            core.setAudioOptions(coreVolume, 0);
                            saveAppSettings(library.sd_root, columns, showCovers, uiVolume, bgMusicOn, sfxOn, coreVolume);
                        } else if (settingsSection == 3 && settingsItem == 2) {
                            sfxOn = !sfxOn;
                            g_sfxOn = sfxOn;
                            saveAppSettings(library.sd_root, columns, showCovers, uiVolume, bgMusicOn, sfxOn, coreVolume);
                        } else if (settingsSection == 3 && settingsItem == 3) {
                            audioOutput.rateMode = (audioOutput.rateMode + dir + 3) % 3;
                            const bool saved = saveAudioOutputSettings(library.sd_root, audioOutput);
                            audioRestartRequired = audioOutput.rateMode != activeAudioOutput.rateMode ||
                                                   audioOutput.bufferMode != activeAudioOutput.bufferMode;
                            bootLog((std::string(saved ? "audio_config_saved" : "audio_config_save_failed") +
                                     " rate_mode=" + std::to_string(audioOutput.rateMode) +
                                     " buffer_mode=" + std::to_string(audioOutput.bufferMode)).c_str());
                        } else if (settingsSection == 3 && settingsItem == 4) {
                            audioOutput.bufferMode = (audioOutput.bufferMode + dir + 3) % 3;
                            const bool saved = saveAudioOutputSettings(library.sd_root, audioOutput);
                            audioRestartRequired = audioOutput.rateMode != activeAudioOutput.rateMode ||
                                                   audioOutput.bufferMode != activeAudioOutput.bufferMode;
                            bootLog((std::string(saved ? "audio_config_saved" : "audio_config_save_failed") +
                                     " rate_mode=" + std::to_string(audioOutput.rateMode) +
                                     " buffer_mode=" + std::to_string(audioOutput.bufferMode)).c_str());
#ifdef RETROU_VIDEO_FILTERS
                        } else if (settingsSection == 4 && settingsItem >= 3 && settingsItem < crtRow) {
                            const auto oldEffects = screenEffects;
                            const int oldSampling = gameSampling, oldSharpness = gameSharpness, oldFxaa = gameFxaa;
                            if (settingsItem == 3) gameSampling ^= 1;
                            if (settingsItem == 4) gameSharpness = (gameSharpness + dir + 4) % 4;
                            if (settingsItem == 5) gameFxaa ^= 1;
                            if (!saveGameFilters()) {
                                screenEffects = oldEffects;
                                gameSampling = oldSampling; gameSharpness = oldSharpness; gameFxaa = oldFxaa;
                                error = "No se pudieron guardar los filtros";
                            }
#endif
                        } else if (settingsSection == 4 && settingsItem == crtRow) {
                            const int old = crtFilter; crtFilter ^= 1;
                            if (!saveCrt()) { crtFilter = old; error = "No se pudo guardar el filtro CRT"; }
#ifdef RETROU_N64_ENGINE
                            applyPictureQuality();
#endif
#ifdef RETROU_N64_ENGINE
                        } else if (settingsSection == 4 && settingsItem >= 3 && settingsItem < crtRow) {
                            const int oldSharpness = sharpness, oldFilter = outputFilter, oldEdges = edgeFilter, oldAnisotropy = anisotropy;
                            if (settingsItem == 3) edgeFilter = (edgeFilter + dir + 4) % 4;
                            if (settingsItem == 4) sharpness = (sharpness + dir + 4) % 4;
                            if (settingsItem == 5) outputFilter ^= 1;
                            if (settingsItem == 6) anisotropy = (anisotropy + dir + 3) % 3;
                            pictureQuality.erase("resolution");
                            pictureQuality.set("sharpness", std::to_string(sharpness));
                            pictureQuality.set("filter", std::to_string(outputFilter));
                            pictureQuality.set("edges", std::to_string(edgeFilter));
                            pictureQuality.set("anisotropy", std::to_string(anisotropy));
                            if (!pictureQuality.save(qualityPath)) {
                                sharpness = oldSharpness; outputFilter = oldFilter; edgeFilter = oldEdges; anisotropy = oldAnisotropy;
                                error = "No se pudo guardar la configuración de imagen";
                            }
                            applyPictureQuality();
#endif
                        } else if (settingsSection == 4 && settingsItem == 0) {
                            videoAspect = (videoAspect + dir + 3) % 3;
                            saveVideoOptions(library.sd_root, videoAspect, videoScale, videoFilter, videoOutput);
                            core.setVideoOptions(videoAspect, videoScale, videoFilter);
                        } else if (settingsSection == 4 && settingsItem == 1) {
                            videoScale = (videoScale + dir + 3) % 3;
                            saveVideoOptions(library.sd_root, videoAspect, videoScale, videoFilter, videoOutput);
                            core.setVideoOptions(videoAspect, videoScale, videoFilter);
                        } else if (settingsSection == 4 && settingsItem == 2) {
                            videoOutput = (videoOutput + dir + 3) % 3;
                            saveVideoOptions(library.sd_root, videoAspect, videoScale, videoFilter, videoOutput);
                            setOutputMode(videoOutput);
                            bootLog(("video_output_changed system=" RETROU_CORE_SYSTEM " mode=" +
                                     std::to_string(videoOutput)).c_str());
                        } else if (settingsSection == 2 && settingsItem == 0) {
                            const int n = static_cast<int>(devOpts.size());
                            for (int step = 0; step < n; ++step) {
                                player1Device = (player1Device + dir + n) % n;
                                if (player1Device == 0 || slotChannels[player1Device - 1] >= 0)
                                    break;
                            }
                            persistControls();
                            refreshControllers();
                        } else if (settingsSection == 2 && settingsItem == 1 && hasSecondCorePort()) {
                            const int n = static_cast<int>(p2Opts.size());
                            for (int step = 0; step < n; ++step) {
                                player2Device = (player2Device + dir + n) % n;
                                if (player2Device <= 1 || slotChannels[player2Device - 2] >= 0)
                                    break;
                            }
                            persistControls();
                            refreshControllers();
                        }
                    }
                    }
                }
#ifdef RETROU_N64_ENGINE
            } else if (romMenuIndex >= 0) {
                cheatPanel.poll(SDL_GetTicks());
                if (libraryCheatsOpen) {
                    if (navTrigger & (VPAD_BUTTON_B | VPAD_BUTTON_X)) libraryCheatsOpen = false;
                    else if (navTrigger & VPAD_BUTTON_UP) cheatPanel.move(-1);
                    else if (navTrigger & VPAD_BUTTON_DOWN) cheatPanel.move(1);
                    else if (navTrigger & VPAD_BUTTON_A) cheatPanel.select(false, SDL_GetTicks());
                } else if (navTrigger & (VPAD_BUTTON_B | VPAD_BUTTON_X)) {
                    romMenuIndex = -1;
                } else if (navTrigger & (VPAD_BUTTON_UP | VPAD_BUTTON_DOWN)) {
                    romMenuRow ^= 1;
                } else if ((navTrigger & VPAD_BUTTON_A) && romMenuRow == 1) {
                    cheatPanel.open(library.sd_root, library.roms[romMenuIndex].path, false);
                    libraryCheatsOpen = true;
                } else if (navTrigger & VPAD_BUTTON_A) {
                    auto &rom = library.roms[romMenuIndex];
                    rom.favorite = !rom.favorite;
                    romMenuIndex = -1;
                    saveFavorites(library, RETROU_CORE_SYSTEM);
                    if (favoritesOnly || sortMode == 4 || (viewMode != 0 && alphaFilter == 1))
                        rebuildVisible();
                }
#endif
#ifndef RETROU_N64_ENGINE
            } else if (retroMenuIndex >= 0) {
                const int rows = 2
#ifdef RETROU_NETPLAY
                    + 1
#endif
                    ; // 0 favoritos, 1 trucos, 2 partida online
                if (navTrigger & (VPAD_BUTTON_B | VPAD_BUTTON_X)) {
                    retroMenuIndex = -1;
                } else if (navTrigger & (VPAD_BUTTON_UP | VPAD_BUTTON_DOWN)) {
                    retroMenuRow = (retroMenuRow +
                        ((navTrigger & VPAD_BUTTON_UP) ? rows - 1 : 1)) % rows;
                    navBlip();
                } else if (navTrigger & VPAD_BUTTON_A) {
                    if (retroMenuRow == 0) {
                        auto &rom = library.roms[retroMenuIndex];
                        rom.favorite = !rom.favorite;
                        retroMenuIndex = -1;
                        saveFavorites(library, RETROU_CORE_SYSTEM);
                        if (favoritesOnly || sortMode == 4 || (viewMode != 0 && alphaFilter == 1))
                            rebuildVisible();
                    } else if (retroMenuRow == 1) {
                        const auto &rom = library.roms[retroMenuIndex];
                        retroCheatPanel.open(library.sd_root, rom.title,
                                             rom.system, rom.platform, false);
                        retroCheatsOpen = true;
                    } else {
#ifdef RETROU_NETPLAY
                        netplaySelectedRom = retroMenuIndex;
                        retroMenuIndex = -1;
                        netplayUiOpen = true;
                        netplayUiScreen = 0;
                        netplayUiRow = 0;
                        netplayUiEditField = -1;
                        netplayUiStatus.clear();
                        netplayUiRoomOpen = netplayConfig.retronetListed;
                        netplayQuickRooms.clear();
                        netplayQuickError.clear();
                        netplayQuickIndex = 0;
                        netplayQuickScroll = 0;
                        netplayQuickSearchPending = false;
                        netplay_retronet_search_cancel();
                        loadNetplayRooms(library.sd_root, netplayRecentRooms);
#endif
                    }
                }
#endif
            } else if (searchActive) {
                if (navTrigger & VPAD_BUTTON_B) {
                    if (!searchQuery.empty()) searchQuery.pop_back();
                    else searchActive = false;
                    rebuildVisible();
                } else if (navTrigger & VPAD_BUTTON_X) {
                    searchActive = false;
                    rebuildVisible();
                } else if (navTrigger & VPAD_BUTTON_L) {
                    searchActive = false;
                    searchQuery.clear();
                    rebuildVisible();
                } else if (navTrigger & VPAD_BUTTON_LEFT) {
                    searchCursor = (searchCursor + 38) % 39;
                } else if (navTrigger & VPAD_BUTTON_RIGHT) {
                    searchCursor = (searchCursor + 1) % 39;
                } else if (navTrigger & VPAD_BUTTON_UP) {
                    searchCursor = (searchCursor + 33) % 39;
                } else if (navTrigger & VPAD_BUTTON_DOWN) {
                    searchCursor = (searchCursor + 6) % 39;
                } else if (navTrigger & VPAD_BUTTON_A) {
                    if (searchCursor < 36) {
                        searchQuery += kbChars[searchCursor];
                    } else if (searchCursor == 36) {
                        searchQuery += ' ';
                    } else if (searchCursor == 37) {
                        if (!searchQuery.empty()) searchQuery.pop_back();
                    } else {
                        searchActive = false;
                    }
                    rebuildVisible();
                }
            } else if (sidebarOpen) {
                if (navTrigger & VPAD_BUTTON_B) {
                    sidebarOpen = false;
                } else if (navTrigger & VPAD_BUTTON_DOWN) {
                    sidebarIndex = (sidebarIndex + 1) % 4;
                    navBlip();
                } else if (navTrigger & VPAD_BUTTON_UP) {
                    sidebarIndex = (sidebarIndex + 3) % 4;
                    navBlip();
                } else if (navTrigger & VPAD_BUTTON_A) {
                    if (sidebarIndex == 0) {
                        searchActive = true;
                        searchCursor = 0;
                    } else if (sidebarIndex == 1) {
                        sortMode = (sortMode + 1) % 5;
                        rebuildVisible();
                        navBlip();
                    } else if (sidebarIndex == 2) {
                        regionFilter = (regionFilter + 1) % 4;
                        rebuildVisible();
                    } else if (sidebarIndex == 3) {
                        favoritesOnly = !favoritesOnly;
                        focused = 0;
                        scroll = 0;
                        rebuildVisible();
                    }
                }
            } else {
                const int rc = static_cast<int>(visible.size());
                if (multiSystemLibrary() &&
                    ((navTrigger & (VPAD_BUTTON_ZL | VPAD_BUTTON_ZR)) ||
                     (viewMode == 0 && (navTrigger & (VPAD_BUTTON_L | VPAD_BUTTON_R))))) {
                    changeSystem(systemFilter + ((navTrigger & (VPAD_BUTTON_ZR | VPAD_BUTTON_R)) ? 1 : -1));
                } else if (multiSystemLibrary() && systemBarFocus) {
                    if (navTrigger & VPAD_BUTTON_LEFT) changeSystem(systemFilter - 1);
                    else if (navTrigger & VPAD_BUTTON_RIGHT) changeSystem(systemFilter + 1);
                    else if (navTrigger & (VPAD_BUTTON_DOWN | VPAD_BUTTON_A | VPAD_BUTTON_B)) systemBarFocus = false;
                } else if (multiSystemLibrary() && focused == 0 && (navTrigger & VPAD_BUTTON_UP)) {
                    systemBarFocus = true;
                }
                else if (navTrigger & VPAD_BUTTON_PLUS) {
#ifdef RETROU_ATARI_MULTI
                    if (!visible.empty() && !selectRomCore(visible[focused])) continue;
#endif
                    settingsOpen = true; settingsSection = -1; // Plus abre Ajustes
                } else if (viewMode == 0 && (navTrigger & VPAD_BUTTON_MINUS)) {
                    // NAV-3: Minus abre el sidebar, solo en la vista cards
                    // (lista/carrusel no tienen sidebar).
                    sidebarOpen = true;
                    sidebarIndex = 0;
                } else if (viewMode != 0 && (navTrigger & VPAD_BUTTON_MINUS)) {
                    searchActive = true;
                    searchCursor = 0;
                } else if (navTrigger & VPAD_BUTTON_Y) {
                    const int selectedRom = rc > 0 ? visible[focused] : -1;
                    viewMode = (viewMode + 1) % 3;
                    alphaFilter = viewMode != 0 && favoritesOnly ? 1 : 0;
                    rebuildVisible();
                    const auto selected = std::find(visible.begin(), visible.end(), selectedRom);
                    if (selected != visible.end()) focused = static_cast<int>(selected - visible.begin());
                    if (viewMode == 0)
                        scroll = std::max(0, focused / columns - (rows - 1)) * columns;
                    else if (viewMode == 1)
                        scroll = std::max(0, focused - 4);
                    saveViewOptions();
                    bootLog(("library_view_changed mode=" + std::to_string(viewMode)).c_str());
                    navBlip();
                } else if (viewMode != 0 && (navTrigger & (VPAD_BUTTON_L | VPAD_BUTTON_R))) {
                    changeAlphaFilter((alphaFilter + ((navTrigger & VPAD_BUTTON_R) ? 1 : 28)) % 29);
                } else if (rc > 0) {
                    if (navTrigger & VPAD_BUTTON_A) {
#ifdef RETROU_RETRONET
                        launchLibraryRom(visible[focused]);
#else
#ifdef RETROU_NETPLAY
                        netplayUiBanner.clear();
                        bool guestPreflightOk = true;
#ifdef RETROU_FBNEO
                        if (false) {
#else
                        if (netplayArmed && netplayConfig.role == "guest") {
#endif
                            beginFrame(kThemes[themeIndex].bgBottom);
                            text::drawText("Buscando sala...", 430.0f, 330.0f, 28,
                                           Color{255, 255, 255, 255});
                            endFrame();
                            std::string preflightReason;
                            guestPreflightOk = runGuestPreflight(
                                visible[focused], preflightReason);
                            if (!guestPreflightOk) {
                                netplayErrorBanner = preflightReason.empty()
                                                         ? std::string("Sala no encontrada o host no disponible")
                                                         : preflightReason;
                                netplayErrorUntil = SDL_GetTicks() + 8000;
                                bootLog(("netplay_preflight_failed host=" +
                                         netplayConfig.host + " port=" +
                                         std::to_string(netplayConfig.port) + " reason=" +
                                         preflightReason).c_str());
                            } else {
                                bootLog(("netplay_preflight_ok host=" +
                                         netplayConfig.host + " port=" +
                                         std::to_string(netplayConfig.port)).c_str());
                            }
                        }
                        if (guestPreflightOk) {
#endif
                        OSEnableHomeButtonMenu(FALSE);
                        beginFrame(kThemes[themeIndex].bgBottom);
                        text::drawText("Cargando juego...", 440.0f, 330.0f, 28,
                                       Color{255, 255, 255, 255});
                        endFrame();
                        error.clear();
                        uiStage(UiStage::LoadGame);
                        if (prepareRomOptions(visible[focused]) && core.loadGame(library.roms[visible[focused]].path, error)) {
                            activeRom = visible[focused];
                            player1Device = globalPlayer1;
                            player2Device = globalPlayer2;
                            loadRomMaps(activeRom);
                            player1Device = globalPlayer1;
                            player2Device = globalPlayer2;
                            bootLog(("core_ports_global p1=" + std::to_string(player1Device) +
                                     " p2=" + std::to_string(player2Device)).c_str());
                            refreshControllers();
                            inGame = true;
#ifndef RETROU_N64_ENGINE
                            prepareRetroCheats(activeRom);
#endif
#ifdef RETROU_NETPLAY
                            startNetplay();
#endif
                            slotMode = 0;
#ifdef RETROU_N64_ENGINE
                            n64LaunchPending = true;
#endif
                        } else { restoreGlobalControls(); OSEnableHomeButtonMenu(TRUE); }
#ifdef RETROU_NETPLAY
                        }
#endif
#endif
                    } else if (navTrigger & VPAD_BUTTON_X) {
#ifdef RETROU_N64_ENGINE
                        romMenuIndex = visible[focused];
                        romMenuRow = 0;
#else
                        retroMenuIndex = visible[focused];
                        retroMenuRow = 0;
#endif
                    } else if (viewMode == 1 &&
                               (navTrigger & (VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT))) {
                        const int pageStep = (navTrigger & VPAD_BUTTON_RIGHT) ? 5 : -5;
                        focused = std::max(0, std::min(rc - 1, focused + pageStep));
                        const int row = std::max(0, std::min(4, focused - scroll));
                        scroll = std::max(0, std::min(std::max(0, rc - 5), focused - row));
                        navBlip();
                    } else if (navTrigger & VPAD_BUTTON_RIGHT) {
                        focused = (focused + 1) % rc;
                        navBlip();
                    } else if (navTrigger & VPAD_BUTTON_LEFT) {
                        focused = (focused + rc - 1) % rc;
                        navBlip();
                    } else if (viewMode != 2 && (navTrigger & VPAD_BUTTON_DOWN)) {
                        focused = std::min(rc - 1, focused + (viewMode == 0 ? columns : 1));
                        navBlip();
                    } else if (viewMode != 2 && (navTrigger & VPAD_BUTTON_UP)) {
                        focused = std::max(0, focused - (viewMode == 0 ? columns : 1));
                        navBlip();
                    }
                    if (viewMode == 0) {
                        const int focusedRow = focused / columns;
                        int scrollRow = focusedRow - (rows - 1);
                        if (scrollRow < 0) scrollRow = 0;
                        scroll = scrollRow * columns;
                    } else if (viewMode == 1) {
                        if (focused < scroll) scroll = focused;
                        if (focused >= scroll + 5) scroll = focused - 4;
                    }
                }
            }
        }

#ifdef RETROU_RETRONET
        if (netplayPendingLaunchRom >= 0 && !inGame) {
            const int quickRom = netplayPendingLaunchRom;
            netplayPendingLaunchRom = -1;
            launchLibraryRom(quickRom);
        }
#endif

#ifdef RETROU_N64_ENGINE
        if (n64LaunchPending) {
            n64LaunchPending = false;
            // Session teardown enables the system HOME menu. Claim HOME for
            // RetroU again at every engine launch.
            OSEnableHomeButtonMenu(FALSE);
            bootLog("n64_home_menu_disabled_for_launch");
            releaseGx2ForN64();
            n64LastStartupStage = ~0u;
            cheatPanel.prepareLaunch(library.sd_root, library.roms[activeRom].path);
            if (core.startGame(library.sd_root)) {
                n64Running = true;
                bootLog(("n64_session_started rom=" + library.roms[activeRom].path).c_str());
                continue;
            }
            bootLog("n64_session_start_failed");
            n64NeedsGx2Restore = true;
            inGame = false;
            core.unloadGame();
            activeRom = -1;
            OSEnableHomeButtonMenu(TRUE);
            if (!restoreGx2AfterN64()) break;
        }
#endif
        if (!inGame || !coreMenu) stateToast.reset();
        else stateToast.tick(SDL_GetTicks());
        uiStage(UiStage::Audio);
        bool wpadReleased = true;
        for (const WpadSnapshot &s : wpadStates) wpadReleased &= !s.connected || s.buttons == 0;
        if (g_uiDevice && SDL_GetAudioDeviceStatus(g_uiDevice) == SDL_AUDIO_PAUSED)
            SDL_PauseAudioDevice(g_uiDevice, 0);
        if (waitingRelease && !coreMenu &&
            (vpadError != VPAD_READ_SUCCESS || vpad.hold == 0) && wpadReleased) {
            core.setInputEnabled(true);
            waitingRelease = false;
        }

#ifdef RETROU_NETPLAY
        if (netplayActive && netplaySessionActive) {
            const bool npHost = netplaySession.local_peer == NETPLAY_PEER_HOST;
            if (!npHost && netplayConfig.joinAt > 0 && !netplayJoinRequested &&
                netplaySession.state == NETPLAY_SESSION_PLAYING &&
                netplaySession.frame_count >= netplayConfig.joinAt) {
                if (netplay_session_send_join_request(&netplaySession, &netplayCallbacks)) {
                    netplayJoinRequested = true;
                    bootLog(("netplay_join_triggered frame=" +
                             std::to_string(netplaySession.frame_count)).c_str());
                }
            }
            if (npHost && netplayConfig.kickAt > 0 && !netplayKickSent &&
                netplaySession.ever_connected &&
                netplaySession.state == NETPLAY_SESSION_PLAYING &&
                netplaySession.frame_count >= netplayConfig.kickAt) {
                netplayKickSent = true;
                bootLog("netplay_kick_triggered");
                kickHostGuest();
            }
            if (coreMenu && !netplaySessionPaused) {
                netplay_session_pause(&netplaySession);
                netplaySessionPaused = true;
            } else if (!coreMenu && netplaySessionPaused) {
                if (!netplay_session_shared_state_pending(&netplaySession)) {
                    netplay_session_resume(&netplaySession);
                    netplaySessionPaused = false;
                }
            }
        }
#endif
        uiAudioTick(inGame && !coreMenu);
#ifdef RETROU_FBNEO
        g_gameplayActive.store(inGame && !coreMenu, std::memory_order_relaxed);
        core.setFrontendPaused(!inGame || coreMenu);
#endif
#ifdef RETROU_FBNEO
        if (inGame && fbneoMultiActive) {
            uiStage(UiStage::Core);
            fbneoMultiTick(coreMenu && fbneoMulti.isHost(), coreMenu);
#ifdef RETROU_RETRONET
            if (fbneoMultiActive) {
                netplay_retronet_publish_external(
                    fbneoMulti.retronetMode(),
                    fbneoMulti.retronetRoomCode().c_str(),
                    fbneoMulti.retronetPathKind().c_str(),
                    fbneoMulti.retronetError().c_str(),
                    fbneoMulti.retronetStatus().c_str());
            }
#endif
            if (fbneoReturnToLibrary) {
                fbneoReturnToLibrary = false;
                fbneoStopMulti();
                core.unloadGame();
                inGame = false;
                coreMenu = false;
                activeRom = -1;
                restoreGlobalControls();
                OSEnableHomeButtonMenu(TRUE);
                waitingRelease = false;
                bootLog("fbneo_multi_return_library");
            }
        } else
#endif
        if (inGame && !coreMenu) {
            uiStage(UiStage::Core);
            {
#ifdef RETROU_NETPLAY
            if (netplayActive && netplaySessionActive) {
                if (netplaySramDialogOpen) {
                    /* El guest elige modo de guardado antes de iniciar el handshake. */
                } else if (!netplay_session_frame(&netplaySession, &netplayCallbacks)) {
                    if (netplaySession.local_peer == NETPLAY_PEER_HOST) {
                        g_coreSubstage.store(102u, std::memory_order_relaxed);
                        handleHostPeerDrop();
                        if (netplayActive && netplaySessionActive)
                            netplay_session_frame(&netplaySession, &netplayCallbacks);
                    } else {
                        const bool kicked = netplaySession.remote_kicked;
                        if (kicked) {
                            bootLog("netplay_guest_kicked");
                        } else {
                            std::string reason = netplaySession.reject_reason;
                            if (reason.empty()) {
                                if (netplaySession.connection_lost)
                                    reason = "Se perdio la conexion con el servidor";
                                else if (netplaySession.remote_closed)
                                    reason = "La sala se cerro";
                                else
                                    reason = "Sesion de netplay terminada";
                            }
                            netplayErrorBanner = reason;
                            netplayErrorUntil = SDL_GetTicks() + 8000;
                            bootLog(("netplay_session_ended reason=" + reason).c_str());
                        }
                        stopNetplay();
                        if (kicked) {
                            netplayNoticeBanner = "has sido expulsado del servidor";
                            netplayNoticeUntil = SDL_GetTicks() + 8000;
                        }
                    }
                } else if (netplaySession.ever_connected &&
                           netplaySession.state == NETPLAY_SESSION_PLAYING &&
                           !netplaySession.host_handshake_phase &&
                           !netplayAnnouncedGuest) {
                    netplayAnnouncedGuest = true;
                    const std::string peerName = netplaySession.remote_username[0]
                                                     ? std::string(netplaySession.remote_username)
                                                     : std::string("Invitado");
                    if (netplaySession.local_peer == NETPLAY_PEER_HOST) {
                        netplayNoticeBanner = "<<" + peerName +
                                              ">> se ha conectado a la partida";
                        netplayNoticeUntil = SDL_GetTicks() + 6000;
                        bootLog(("netplay_guest_joined name=" + peerName).c_str());
                    } else {
                        const std::string localName = netplaySession.local_username[0]
                                                          ? std::string(netplaySession.local_username)
                                                          : std::string("Invitado");
                        bootLog(("netplay_guest_connected host=" + peerName +
                                 " name=" + localName).c_str());
                    }
                } else if (netplaySession.state == NETPLAY_SESSION_PLAYING) {
                    netplayEverPlayed = true;
                    const Uint32 npNow = SDL_GetTicks();
                    if (netplaySession.frame_count == (int)netplaySession.confirmed_count &&
                        npNow - netplayLastCheckpointTick >= 30000u) {
                        netplayLastCheckpointTick = npNow;
                        size_t sramSize = 0;
                        g_coreSubstage.store(103u, std::memory_order_relaxed);
                        const bool haveSram = core.copySramTo(
                            g_netplaySramBuffer, sizeof(g_netplaySramBuffer),
                            &sramSize);
                        if (haveSram && sramSize > 0) {
                            g_coreSubstage.store(104u, std::memory_order_relaxed);
                            const uint64_t h = netplay_persistence::hashBytes(
                                g_netplaySramBuffer, sramSize);
                            if (h != netplayLastSramHash) {
                                netplayLastSramHash = h;
                                if (onlineSramWriterStarted) {
                                    g_coreSubstage.store(105u, std::memory_order_relaxed);
                                    onlineSramWriter.submit(g_netplaySramBuffer,
                                                            sramSize);
                                }
                                g_coreSubstage.store(106u, std::memory_order_relaxed);
                                bootLog(("netplay_checkpoint bytes=" +
                                         std::to_string(sramSize) + " hash=" +
                                         std::to_string(h)).c_str());
                            }
                        }
                        g_coreSubstage.store(0u, std::memory_order_relaxed);
                    }
                }
            } else {
                core.runFrame();
            }
#else
            core.runFrame();
#endif
            }
        }

#ifdef RETROU_N64_ENGINE
        if (n64FirstFrameAfterRestore) bootLog("n64_first_frame_begin");
#endif
        uiStage(UiStage::Artwork);
        std::vector<image::ImageRequest> artwork;
        const bool libraryVisible = !inGame && !mapMode && !settingsOpen && !orderMode && !romOptionsOpen && !visible.empty();
        auto requestCover = [&](int index) {
            if (index < 0 || index >= static_cast<int>(visible.size())) return;
            const int rom = visible[index];
            if (coverCache.count(rom)) return;
            if (std::any_of(artwork.begin(), artwork.end(), [&](const image::ImageRequest &r) { return r.key == rom + 1; })) return;
            artwork.push_back({rom + 1, coverPath(library.sd_root, RETROU_CORE_SYSTEM, romAssetTitle(library.roms[rom])), 512, 640, true});
        };
        if (libraryVisible && showCovers) {
            requestCover(focused);
            if (viewMode == 0) for (int i = scroll; i < scroll + columns * rows; ++i) requestCover(i);
            else if (viewMode == 2) { requestCover(focused - 1); requestCover(focused + 1); }
        }
        if (libraryVisible && dynamicBg && !sidebarOpen && !searchActive &&
            SDL_GetTicks() - focusedTick >= static_cast<uint32_t>(std::max(150, backdropDelaysMs[backdropDelayIndex]))) {
            const int rom = visible[focused];
            if (!backdropCache.count(rom)) {
                auto path = coverPath(library.sd_root, RETROU_CORE_SYSTEM, romAssetTitle(library.roms[rom]));
                const auto slash = path.find("/thumbnails/");
                if (slash != std::string::npos) path.replace(slash, 12, "/backdrops/");
                artwork.push_back({-rom - 1, path, 64, 36, false});
            }
        }
        uiStage(UiStage::ArtworkRequest);
        artLoader.request(artwork);
        image::DecodedImage decoded;
        uiStage(UiStage::ArtworkReceive);
        if (artLoader.take(decoded)) {
            uiStage(UiStage::ArtworkUpload);
            Texture texture = decoded.pixels.empty() ? -1 : createTexture(decoded.width, decoded.height, decoded.pixels.data());
            uiStage(UiStage::ArtworkEvict);
            if (decoded.key > 0) {
                const int rom = decoded.key - 1;
                if (coverOrder.size() >= 48) {
                    GX2DrawDone();
                    const int old = coverOrder.front(); coverOrder.erase(coverOrder.begin());
                    const Texture value = coverCache[old];
                    if (value >= 0 && value != thumbTex) destroyTexture(value);
                    coverCache.erase(old);
                }
                coverCache[rom] = texture >= 0 ? texture : thumbTex;
                coverOrder.push_back(rom);
            } else {
                if (backdropCache.size() >= 8) {
                    GX2DrawDone(); auto old = backdropCache.begin();
                    if (old->second >= 0) destroyTexture(old->second);
                    backdropCache.erase(old);
                }
                backdropCache[-decoded.key - 1] = texture;
            }
        }
        uiStage(UiStage::BuildFrame);
        beginFrame(bg);
        drawGradient(0.0f, 0.0f, 1280.0f, 720.0f, bgTop, bg);

        if (dynamicBg && !inGame && !mapMode && !settingsOpen && !sidebarOpen && !searchActive &&
            !visible.empty() && SDL_GetTicks() - focusedTick >=
                static_cast<uint32_t>(backdropDelaysMs[backdropDelayIndex])) {
            Texture bd = getBackdrop(visible[focused]);
            if (bd >= 0) {
                drawTexture(bd, 0.0f, 0.0f, 1280.0f, 720.0f);
                drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{8, 11, 18, 170});
            }
        }

        if (inGame && !settingsOpen && !mapMode && !orderMode && !romOptionsOpen) {
            pendingUploadMs = 0;
            if (core.hasFrame()) {
                const bool rgb565 = core.pixelFormat() == RETRO_PIXEL_FORMAT_RGB565;
                bool uploadNeeded = frameTex < 0;
#ifndef RETROU_N64_ENGINE
                const uint64_t serial = core.frameSerial();
                uploadNeeded = uploadNeeded || serial != lastUploadedFrameSerial;
#endif
                if (uploadNeeded) {
                    const auto uploadStarted = SDL_GetPerformanceCounter();
                    frameTex = uploadFrame(frameTex, core.frameData(),
                                           static_cast<int>(core.frameWidth()),
                                           static_cast<int>(core.frameHeight()),
                                           static_cast<int>(core.framePitch()), rgb565);
                    pendingUploadMs = (SDL_GetPerformanceCounter() - uploadStarted) * 1000.0 /
                                      SDL_GetPerformanceFrequency();
#ifndef RETROU_N64_ENGINE
                    lastUploadedFrameSerial = serial;
#endif
                } else {
                    pendingUploadMs = 0;
                }
                if (frameTex >= 0) {
                    const float srcW = static_cast<float>(core.frameWidth());
                    const float srcH = static_cast<float>(core.frameHeight());
                    float aspect = (srcH > 0.0f) ? srcW / srcH : 1.0f;
                    if (videoAspect == 1) aspect = 4.0f / 3.0f;
                    else if (videoAspect == 2) aspect = 16.0f / 9.0f;
                    const float screenAspect = 1280.0f / 720.0f;
                    float dw = 1280.0f, dh = 720.0f;
                    if (videoScale == 0) {
                        if (aspect > screenAspect) dh = 1280.0f / aspect;
                        else dw = 720.0f * aspect;
                    } else if (videoScale == 1) {
                        const int sx = static_cast<int>(1280.0f / srcW);
                        const int sy = static_cast<int>(720.0f / srcH);
                        const int scale = std::max(1, std::min(sx, sy));
                        dw = srcW * scale;
                        dh = srcH * scale;
                    }
                    drawTexture(frameTex, (1280.0f - dw) * 0.5f, (720.0f - dh) * 0.5f, dw, dh);
                }
            }
            if (coreMenu) {
                drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{0, 0, 0, 170});
                if (slotMode != 0) {
                    drawRoundRect(290.0f, 110.0f, 700.0f, 500.0f, 18.0f, panel);
                    text::drawText(slotMode == 1 ? "Guardar estado" : "Cargar estado",
                                   330.0f, 138.0f, 26, white);
                    for (int i = 0; i < 4; ++i) {
                        const float y = 205.0f + i * 88.0f;
                        if (slotIndex == i) drawRoundRect(315.0f, y - 10.0f, 650.0f, 78.0f, 10.0f, Color{245, 217, 127, 40});
                        if (slotThumbs[i] >= 0) drawTexture(slotThumbs[i], 335.0f, y, 92.0f, 66.0f);
                        struct stat slotInfo{};
                        const bool occupied = stat(snapPath(i).c_str(), &slotInfo) == 0;
                        text::drawText(("Slot " + std::to_string(i + 1) +
                                        (occupied ? "" : "  · Vacío")).c_str(),
                                       455.0f, y + 18.0f, 20, slotIndex == i ? accent : muted);
                    }
                    text::drawText("A  Aceptar    B  Volver", 330.0f, 570.0f, 15, muted);
                } else {
                    const auto menuItems = buildCoreMenuItems();
                    drawRoundRect(390.0f, 130.0f, 500.0f, 520.0f, 18.0f, panel);
                    text::drawText("MENU", 430.0f, 176.0f, 26, white);
                    for (int i = 0; i < static_cast<int>(menuItems.size()); ++i) {
                        text::drawText(coreMenuItemLabel(menuItems[i]), 430.0f, 224.0f + i * 32.0f, 20,
                                       coreMenuIndex == i ? accent : muted);
                    }
                    text::drawText("A  Aceptar    B  Volver", 430.0f, 616.0f, 15, muted);
                }
            }
#ifndef RETROU_N64_ENGINE
            if (coreMenu && retroCheatsOpen) {
                drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{0, 0, 0, 150});
                drawRoundRect(286, 120, 708, 480, 18, Color{24, 32, 46, 255});
                text::drawText("Trucos", 320, 150, 25, white);
                for (int i = retroCheatPanel.first();
                     i < std::min(retroCheatPanel.count(), retroCheatPanel.first() + 6); ++i) {
                    auto label = text::fitText(retroCheatPanel.label(i).c_str(), 20, 620);
                    text::drawText(label.c_str(), 320, 210 + (i - retroCheatPanel.first()) * 44, 20,
                                   i == retroCheatPanel.cursor ? accent : muted);
                }
                text::drawText("A  SELECCIONAR    B  VOLVER", 320, 501, 16, muted);
                if (!retroCheatPanel.notice.empty()) {
                    drawRoundRect(310, 536, 660, 42, 10,
                                  retroCheatPanel.error ? Color{85, 25, 20, 245}
                                                        : Color{20, 60, 35, 245});
                    text::drawText(retroCheatPanel.notice.c_str(), 326, 546, 18, white);
                }
            }
#endif
        } else if (romOptionsOpen) {
            drawRoundRect(24, 88, 300, 560, 18, panel);
            drawRoundRect(340, 88, 916, 560, 18, cardPanel);
            text::drawText("Ajustes", 28, 18, 34, white);
            const char *sections[] = {"PERSONALIZAR", "ASSETS", "CONTROLES", "SONIDO", "VIDEO", "ESTE JUEGO"};
            if (!inGame) for (int i = 0; i < 6; ++i) text::drawText(sections[i], 46, 120 + i * 80, 19, i == 5 ? white : muted);
            else { text::drawText("ESTE JUEGO", 46, 125, 23, white); text::drawText("Configuracion de la ROM", 46, 170, 16, muted); }
            text::drawText(library.roms[optionsRom].title.substr(0, 60).c_str(), 370, 120, 23, white);
            text::drawText(editedOptions.empty() ? "Hereda ajustes generales" : "Excepciones de este juego", 370, 160, 17, accent);
            const auto rows = gameOptionRows();
            const int first = std::max(0, optionsRow - 5);
            for (int i = first; i < static_cast<int>(rows.size()) && i < first + 6; ++i) {
                const auto &row = rows[i]; std::string label = row.label;
                if (!row.values.empty()) {
                    const auto value = editedOptions.get(row.key, row.values.front());
                    auto selected = std::find(row.values.begin(), row.values.end(), value);
                    const size_t index = selected == row.values.end() ? 0 : selected - row.values.begin();
                    label += ": " + row.labels[index];
                }
                const float y = 215 + (i - first) * 53;
                if (i == optionsRow) drawRoundRect(356, y - 8, 884, 44, 8, Color{245, 217, 127, 40});
                text::drawText(label.substr(0, 79).c_str(), 370, y, 20, i == optionsRow ? white : muted);
            }
            text::drawText(optionsStatus.substr(0, 90).c_str(), 370, 565, 15, accent);
            text::drawText("A Elegir   IZQ/DER Cambiar   B Volver", 370, 615, 16, muted);
        } else if (mapMode) {
            // CTRL-3: editor de mapeo estilo RetroU64. Izquierda: acciones del
            // core (4 visibles, paginadas). Derecha: imagen del mando con el
            // resaltado verde de la acción seleccionada.
            const std::vector<int> acts = consoleActions();
            const int nRows = static_cast<int>(acts.size());
            constexpr int kMapShown = 4;
            const ActionSources &m = mapOfDevice(mapDevice);
            text::drawText("Mapear botones", 28.0f, 18.0f, 34, white);
            text::drawText((std::string("Dispositivo: ") +
                            (mapDevice == 0 ? "GamePad" : "Mando Pro / Classic") +
                            "    (L/R cambia)").c_str(), 28.0f, 62.0f, 16, muted);
            const float rowH = 64.0f;
            const float y0 = 110.0f;
            for (int i = 0; i < kMapShown && mapTop + i < nRows; ++i) {
                const int row = mapTop + i;
                const float y = y0 + i * rowH;
                const bool sel = row == mapRow;
                if (sel) drawRoundRect(40.0f, y - 8.0f, 900.0f, rowH, 10.0f,
                                       Color{245, 217, 127, 40});
                const int action = acts[row];
                std::string actionLabel = retroName(action);
#ifndef RETROU_N64_ENGINE
                if (inGame
#ifdef RETROU_ATARI_MULTI
                    && g_atariSystem == "atari2600"
#endif
                    && action < (std::string(RETROU_CORE_SYSTEM) == "atari2600" ? 16 : 12)) for (const auto &input : core.inputActions())
                    if (input.port == static_cast<unsigned>(selectedControlPort) && input.id == static_cast<unsigned>(action)) {
#ifdef RETROU_ATARI2600
                        if (input.description.rfind("Keypad ", 0) == 0) actionLabel = "Tecla " + input.description.substr(7);
#else
                        actionLabel = input.description;
#endif
                        break;
                    }
#endif
                text::drawText(text::fitText(actionLabel.c_str(), 23, 235).c_str(), 60.0f, y + 6.0f, 23, sel ? white : muted);
                text::drawText("=", 300.0f, y + 10.0f, 18, muted);
                // Valor: lista de fuentes físicas de la acción.
                uint32_t src = m.sources[action];
                std::string value;
                bool first = true;
                for (uint32_t bit = 1; bit; bit <<= 1) {
                    if (src & bit) {
                        if (!first) value += ", ";
                        value += maskLabel(bit, mapDevice);
                        first = false;
                    }
                }
                if (value.empty()) value = "Sin mapear";
                text::drawText(value.c_str(), 330.0f, y + 6.0f, 24,
                               value == "Sin mapear" ? Color{230, 180, 80, 255}
                                                     : (sel ? accent : muted));
            }
            // Imagen del mando con el resaltado de la acción seleccionada.
            const Texture pad = getPadTexture();
#ifdef RETROU_ATARI_MULTI
            if (g_atariSystem != "atari2600") {
                const int action = acts[mapRow];
                const bool keypad = g_atariSystem == "atari5200";
                const float x = 960, y = 172;
                drawRoundRect(x, y, 260, 320, 24, cardPanel);
                text::drawText(keypad ? "Atari 5200" : "Atari 7800", x + 38, y + 15, 22, white);
                auto button = [&](int id, float bx, float by, const char *label) {
                    drawRoundRect(bx, by, 50, 30, 8, action == id ? Color{64,230,96,220} : muted);
                    text::drawText(label, bx + 9, by + 5, 16, panel);
                };
                drawRoundRect(x + 100, y + 65, 60, 60, 30,
                    action >= 4 && action <= 7 ? Color{64,230,96,220} : muted);
                text::drawText("Stick L", x + 100, y + 130, 16, white);
                button(keypad ? 8 : 0, x + 12, y + 83, "1");
                button(keypad ? 0 : 8, x + 198, y + 83, "2");
                if (keypad) {
                    button(3, x + 45, y + 44, "Start");
                    button(2, x + 165, y + 44, "Pausa");
                    static const char *keys[] = {"1","2","3","4","5","6","7","8","9","*","0","#"};
                    static const int ids[] = {13,-1,12,-1,15,-1,14,-1,-1,1,11,9};
                    for (int k = 0; k < 12; ++k) button(action == 10 ? 10 : ids[k], x + 35 + (k%3)*68, y + 172 + (k/3)*34, keys[k]);
                    text::drawText("L: teclado en pantalla", x + 15, y + 333, 16, muted);
                    text::drawText("A: tecla; L: cerrar", x + 15, y + 357, 16, muted);
                } else {
                    text::drawText("D-Pad o stick: mover", x + 20, y + 185, 16, muted);
                    text::drawText(retroName(action), x + 20, y + 225, 18, accent);
                    if (action == 2 || action == 3 || action >= 9)
                        text::drawText("Interruptor de consola", x + 20, y + 265, 16, muted);
                }
            }
            if (pad >= 0 && g_atariSystem == "atari2600") {
#else
            if (pad >= 0) {
#endif
                const float padX = 930.0f, padY = 180.0f, padW = 320.0f;
                const float padH =
#ifdef RETROU_N64_ENGINE
                    padW * (469.0f / 610.0f);
#else
                    padW / 1.5f; // imágenes 1536x1024
#endif
                drawTexture(pad, padX, padY, padW, padH);
                std::vector<int> highlighted{acts[mapRow]};
#ifdef RETROU_FBNEO
                if (acts[mapRow] == 12) highlighted = {1, 9, 10};
                if (acts[mapRow] == 13) highlighted = {0, 8, 11};
#endif
                for (int highlightedAction : highlighted) {
                const PadSpot &sp = padSpots()[highlightedAction];
                if (sp.r > 0.0f) {
                    const float s =
#ifdef RETROU_N64_ENGINE
                        padW / 610.0f;
#else
                        padW / 1536.0f;
#endif
                    const float cx = padX + sp.x * s;
                    const float cy = padY + sp.y * s;
                    const float r = sp.r * s;
                    drawRoundRect(cx - r - 4.0f, cy - r - 4.0f, (r + 4.0f) * 2.0f,
                                  (r + 4.0f) * 2.0f, r + 4.0f, Color{20, 60, 30, 170});
                    drawRoundRect(cx - r, cy - r, r * 2.0f, r * 2.0f, r,
                                  Color{64, 230, 96, 170});
                }
                }
#ifdef RETROU_ATARI2600
                const int atariAction = acts[mapRow];
                if (atariAction == 2 || atariAction == 3 || atariAction >= 10)
                    text::drawText("Interruptor de la consola", padX, padY + padH + 18.0f, 16, muted);
#endif
#ifdef RETROU_N64_ENGINE
                // No señalar piezas visibles que no corresponden a estos gatillos.
                const int action = acts[mapRow];
                const char *hiddenButton = action == 2 ? "Z: gatillo detrás del stick"
                                         : action == 8 ? "L: gatillo superior izquierdo"
                                         : action == 9 ? "R: gatillo superior derecho"
                                                       : nullptr;
                if (hiddenButton)
                    text::drawText(hiddenButton, padX, padY + padH + 18.0f, 16, muted);
#endif
            }
            if (profileMode) {
                drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{10, 12, 16, 210});
                drawRoundRect(250.0f, 110.0f, 780.0f, 470.0f, 18.0f, panel);
                text::drawText((std::string("Perfiles: ") +
                                (mapDevice == 0 ? "GamePad" : "Pro / Classic")).c_str(),
                               290.0f, 145.0f, 28, white);
                for (int i = 0; i < 3; ++i) {
                    const float y = 210.0f + i * 90.0f;
                    if (profileSlot == i) drawRoundRect(280.0f, y - 12.0f, 720.0f, 65.0f,
                                                        10.0f, Color{245, 217, 127, 40});
                    struct stat info{};
                    const bool exists = stat(controlProfilePath(library.sd_root, mapDevice, i).c_str(),
                                             &info) == 0;
                    text::drawText(("Perfil " + std::to_string(i + 1) +
                                    (exists ? " · Guardado" : " · Vacío")).c_str(),
                                   310.0f, y, 22, profileSlot == i ? white : muted);
                }
                text::drawText("A  CARGAR    Y  GUARDAR    B  VOLVER",
                               290.0f, 525.0f, 16, accent);
                if (!profileStatus.empty())
                    text::drawText(profileStatus.c_str(), 700.0f, 525.0f, 16, white);
            } else if (mapCapture) {
                // Diálogo de captura con cuenta atrás (5 s), como RetroU64.
                drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{10, 12, 16, 170});
                drawRoundRect(340.0f, 272.0f, 600.0f, 176.0f, 14.0f,
                              Color{40, 44, 52, 255});
                const std::string prompt = mapCapture == 2
                    ? "Pulsa un botón para añadir a " + std::string(retroName(acts[mapRow]))
                    : "Pulsa un botón para " + std::string(retroName(acts[mapRow]));
                text::drawText(prompt.c_str(), 400.0f, 306.0f, 22, white);
                text::drawText("La captura admite GamePad o Pro/Classic según el dispositivo",
                               400.0f, 344.0f, 14, muted);
                const int left = std::max(0, static_cast<int>(mapCaptureUntil -
                                                              SDL_GetTicks() / 1000.0));
                text::drawText(std::to_string(left).c_str(), 620.0f, 376.0f, 40, accent);
            } else {
                text::drawText("A  CAMBIAR    Y  AÑADIR    X  DESASIGNAR    -  REINICIAR    "
                               "L/R  DISPOSITIVO    +  PERFILES    B  VOLVER", 28.0f, 688.0f, 14, muted);
            }
        } else if (orderMode) {
            text::drawText("Orden de mandos", 28.0f, 18.0f, 34, white);
            text::drawText(("Pulsa A en el mando para Mando " + std::to_string(orderPort + 1)).c_str(),
                           28.0f, 70.0f, 22, accent);
            const int count = controlPortCount();
            for (int i = 0; i < count; ++i) {
                const float x = count == 1 ? 370.0f :
                    count == 4 ? 40.0f + i * 310.0f : 80.0f + i * 580.0f;
                const float width = count == 4 ? 280.0f : 540.0f;
                drawRoundRect(x, 170.0f, width, 330.0f, 18.0f,
                              i == orderPort ? panel : cardPanel);
                text::drawText(("Mando " + std::to_string(i + 1)).c_str(),
                               x + 35.0f, 205.0f, 28, white);
                const int device = n64Devices[i];
                const auto *labels = &devOpts;
                const std::string label = i != orderPort && device >= 0 &&
                    device < static_cast<int>(labels->size())
                    ? (*labels)[device] : "Pulsa A para conectar";
                text::drawText(label.c_str(), x + 35.0f, 335.0f, 22,
                               i == orderPort ? accent : muted);
            }
            text::drawText("B  CANCELAR    X  CONFIRMAR ORDEN", 28.0f, 672.0f, 16, muted);
        } else if (settingsOpen) {
            if (settingsSection == 2) {
                // CTRL-10: los puertos son el foco de Controles; la asignación
                // sigue usando el mismo flujo y formato persistente.
                const int portCount = controlPortCount();
                const int orderItem = portCount;
                const int mapItem = orderItem + 1;
                drawRect(0.0f, 0.0f, 1280.0f, 720.0f, bg);
                text::drawText("Controles", 48.0f, 22.0f, 36, white);
                text::drawText("Elige un puerto y pulsa A en el mando que quieras asignar",
                               50.0f, 78.0f, 17, muted);
                for (int port = 0; port < portCount; ++port) {
                    const float x = portCount == 1 ? 355.0f :
                        portCount >= 3 ? 70.0f + port * 295.0f : 70.0f + port * 590.0f;
                    const float w = portCount >= 3 ? 255.0f : 550.0f;
                    const bool selected = selectedControlPort == port;
                    const int device = n64Devices[port];
                    const auto *labels = &devOpts;
                    const bool connected = device == 0 ? vpadError == VPAD_READ_SUCCESS :
                        device > 0 && device <= 4 && slotChannels[device - 1] >= 0;
                    if (selected)
                        drawRoundRect(x - 3.0f, 147.0f, w + 6.0f, 286.0f, 20.0f, white);
                    drawRoundRect(x, 150.0f, w, 280.0f, 18.0f, selected ? panel : cardPanel);
                    if (settingsItem == port) drawRoundRect(x, 424.0f, w, 5.0f, 2.0f, accent);
                    const std::string heading = "Mando " + std::to_string(port + 1);
                    text::drawText(heading.c_str(), x + 25.0f, 176.0f, 27, selected ? white : muted);
                    if (connected) {
                        // CTRL-IMG-1: ilustracion del tipo de mando realmente
                        // asignado (GamePad, Pro, Classic, Wii Remote o con Nunchuk).
                        int padKind = 0; // GamePad
                        if (device > 0 && device <= 4) {
                            switch (slotTypes[device - 1]) {
                                case WPAD_TYPE_PRO: padKind = 1; break;
                                case WPAD_TYPE_CLASSIC: padKind = 2; break;
                                case WPAD_TYPE_WIIMOTE: padKind = 3; break;
                                case WPAD_TYPE_NUNCHUK: padKind = 4; break;
                                default: padKind = 1; break;
                            }
                        }
                        const Texture icon = getControllerTexture(padKind);
                        if (icon >= 0) {
                            const float iconW = 160.0f, iconH = 100.0f;
                            drawTexture(icon, x + (w - iconW) * 0.5f, 222.0f, iconW, iconH);
                        }
                    }
                    const std::string deviceLabel = connected && device >= 0 &&
                        device < static_cast<int>(labels->size())
                        ? (*labels)[device] : "Pulsa A para conectar";
                    const std::string fitted = text::fitText(deviceLabel.c_str(), 21, w - 50.0f);
                    text::drawText(fitted.c_str(), x + 25.0f, 333.0f, 21,
                                   connected ? white : muted);
                    if (settingsItem == port)
                        text::drawText("A  ASIGNAR", x + 25.0f, 391.0f, 15, accent);
                }
                const int actionItems[2] = {mapItem, orderItem};
                const char *actionNames[2] = {"Mapear botones", "Cambiar orden"};
                for (int action = 0; action < 2; ++action) {
                    const float x = 70.0f + action * 590.0f;
                    const bool selected = settingsItem == actionItems[action];
                    drawRoundRect(x, 458.0f, 550.0f, 66.0f, 12.0f,
                                  selected ? panel : cardPanel);
                    text::drawText(actionNames[action], x + 26.0f, 474.0f, 22,
                                   selected ? white : muted);
                }
#ifdef RETROU_N64_ENGINE
                const std::string rumbleLabel = "Vibracion mando " + std::to_string(selectedControlPort + 1) + ": " +
                    ((mapReturnToRomOptions ? editedOptions.getInt("rumble." + std::to_string(selectedControlPort), generalCoreOptions.getInt("rumble." + std::to_string(selectedControlPort), 1, 0, 1), 0, 1) : generalCoreOptions.getInt("rumble." + std::to_string(selectedControlPort), 1, 0, 1)) ? "Si" : "No");
                drawRoundRect(70, 540, 1140, 60, 12, settingsItem == portCount + 2 ? panel : cardPanel);
                text::drawText(rumbleLabel.c_str(), 96, 554, 22, settingsItem == portCount + 2 ? white : muted);
#else
                text::drawText("HOME abre el menú rápido durante el juego", 92.0f, 558.0f, 17, muted);
#endif
                text::drawText("A  ELEGIR    IZQ/DER  CAMBIAR    B  ATRÁS", 50.0f, 679.0f, 15, muted);
            } else {
            const char *sections[] = {"PERSONALIZAR", "ASSETS", "CONTROLES", "SONIDO", "VÍDEO", "ESTE JUEGO", "SISTEMA"};
            const char *sectionHelp[] = {"Vistas, tema y fondo", "Portadas y datos", "Mandos y botones", "Volumen, salida y efectos", "Imagen del juego", "Opciones de la ROM seleccionada", "Actualización de RetroU"};
            const char *themeOpts[] = {"Gris", "Azul", "Verde", "Dorado", "Rosa"};
            const char *aspectOpts[] = {"Original", "4:3", "16:9"};
            const char *scaleOpts[] = {"Ajustar", "Entero", "Estirar"};
            drawRoundRect(24.0f, 88.0f, 300.0f, 560.0f, 18.0f, panel);
            drawRoundRect(340.0f, 88.0f, 916.0f, 560.0f, 18.0f, cardPanel);
            // Versión del sistema en la esquina inferior derecha del panel.
            text::drawText(("v" + std::string(retrou::update::buildVersion)).c_str(),
                           1120.0f, 622.0f, 15, muted);
            const int previewSection = settingsSection < 0 ? sectionCursor : settingsSection;
            text::drawText(sections[previewSection], 370.0f, 126.0f, 28, white);
            text::drawText(sectionHelp[previewSection], 370.0f, 174.0f, 18, muted);
            if (settingsSection != 2 && previewSection != 1 && previewSection != 6)
                text::drawText(settingsSection < 0 ? "A  Abrir sección" : "IZQ/DER  Cambiar valor",
                               370.0f, 615.0f, 15, accent);

            text::drawText("Ajustes", 28.0f, 18.0f, 34, white);
            for (int i = 0; i < 7; ++i) {
                const float y = 120.0f + i * 80.0f;
                const bool sel = i == previewSection;
                if (sel) drawRoundRect(36.0f, y - 8.0f, 276.0f, 48.0f, 10.0f,
                                       Color{245, 217, 127, 40});
                text::drawText(sections[i], 46.0f, y, 19, sel ? white : muted);
                text::drawText(sectionHelp[i], 46.0f, y + 25.0f, 13, muted);
            }

            if (settingsSection == -1) {
                text::drawText("Selecciona una sección para configurar RetroU.",
                               370.0f, 258.0f, 22, muted);
                text::drawText("A  ABRIR    B  BIBLIOTECA", 28.0f, 672.0f, 15, muted);
            } else {
                if (settingsSection == 0) {
                    const char *views[] = {"Cards", "Lista", "Carrusel"};
                    const std::string options[5] = {
                        "Tema: " + std::string(themeOpts[themeIndex]),
                        "Columnas: " + std::to_string(columns),
                        "Vista: " + std::string(views[viewMode]),
                        "Fondo dinámico: " + std::string(dynamicBg ? "Sí" : "No"),
                        "Aparición del fondo: " + std::to_string(backdropDelaysMs[backdropDelayIndex] / 1000) + " s"
                    };
                    for (int i = 0; i < 5; ++i) {
                        const float y = 220.0f + i * 70.0f;
                        if (settingsItem == i) drawRoundRect(356.0f, y - 8.0f, 884.0f, 44.0f, 8.0f, Color{245, 217, 127, 40});
                        text::drawText(options[i].c_str(), 370.0f, y, 22, settingsItem == i ? white : muted);
                        if (i == 3) {
                            drawRoundRect(1180.0f, y - 3.0f, 28.0f, 28.0f, 5.0f, dynamicBg ? accent : muted);
                            if (dynamicBg) text::drawText("✓", 1186.0f, y - 4.0f, 22, bg);
                        }
                    }
                } else if (settingsSection == 1) {
                    const char *labels[9] = {"Carátulas", "Auto-descarga", "Modo", "Descargar portadas (A)", "Descargar backdrops (A)", "Descargar BIOS faltantes (A)", "BIOS al iniciar"};
#ifdef RETROU_N64_ENGINE
                    labels[5] = "Actualizar perfiles gráficos (A)";
#endif
                    std::string vals[7] = {showCovers ? "Sí" : "No", autoDownload ? "Sí" : "No",
                                           downloadAllMode ? "Descargar todo" : "Solo faltantes", "", ""};
#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
                    vals[6] = autoBios ? "Sí" : "No";
#endif
                    for (int i = 0; i < assetItemCount(); ++i) {
                        const float y = 220.0f + i * assetRowStep();
                        if (settingsItem == i) drawRoundRect(356.0f, y - 8.0f, 884.0f, 44.0f, 8.0f, Color{245, 217, 127, 40});
                        std::string line = labels[i];
                        if (!vals[i].empty()) line += ": " + vals[i];
                        text::drawText(line.c_str(), 370.0f, y, 22, settingsItem == i ? white : muted);
                    }
                    if (g_downloading || (g_downloadDone && g_downloadTotal.load() > 0)) {
                        const int done = g_downloadProgress.load();
                        const int total = g_downloadTotal.load();
                        if (total > 0) {
                            drawRoundRect(370.0f, 590.0f, 700.0f, 16.0f, 8.0f, cardPanel);
                            drawRoundRect(370.0f, 590.0f, 700.0f * done / total, 16.0f, 8.0f, accent);
                            const std::string status = std::string(g_biosDownloading ? "BIOS " : g_downloading ? "Procesadas " :
                                "Última tanda: ") + std::to_string(done) + "/" +
                                std::to_string(total) + "  Fallos: " +
                                std::to_string(g_downloadFailures.load()) +
                                (g_downloadQueued.load() > 0 ? "  En cola: " +
                                 std::to_string(g_downloadQueued.load()) : "");
                            text::drawText(status.c_str(), 370.0f, 560.0f, 20, accent);
                        } else {
                            text::drawText(g_downloadQueued.load() > 0 ?
                                               "Actualizando datos; descarga en cola" :
                                               g_biosDownloading ? "Comprobando BIOS..." : "Actualizando datos; no faltan imágenes", 370.0f,
                                           560.0f, 20, accent);
                        }
                    }
#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
                    const std::string biosLine = biosStatus();
                    if (!biosLine.empty()) text::drawText(text::fitText(biosLine.c_str(), 16, 850).c_str(), 370, 615, 16, accent);
#endif
#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
                    if (g_downloading) text::drawText("X  CANCELAR DESCARGAS", 370, 643, 15, muted);
#endif
                } else if (settingsSection == 4) {
                    const char *labels[9] = {"Aspecto", "Escala", "Salida de pantalla",
                                             "Antialiasing FXAA", "Nitidez", "Escalado bilineal", "Filtrado anisotrópico", "Filtro CRT", "Por defecto"};
                    const char *outputOpts[3] = {"TV + GamePad", "Solo TV", "Solo GamePad"};
                    const char *vals[9] = {aspectOpts[videoAspect], scaleOpts[videoScale], outputOpts[videoOutput]};
                    int videoRows = defaultsRow + 1;
#ifdef RETROU_N64_ENGINE
                    const char *sharpnessNames[] = {"Desactivada", "Baja", "Media", "Alta"};
                    const char *edgeNames[] = {"Desactivado", "Suave", "Medio", "Alto"};
                    const char *anisoNames[] = {"Desactivado", "2×", "4×"};
                    vals[3] = edgeNames[edgeFilter];
                    vals[6] = anisoNames[anisotropy];
                    vals[4] = sharpnessNames[sharpness];
                    vals[5] = outputFilter ? "Activado" : "Desactivado";
                    videoRows = 9;
                    text::drawText("720p · Los filtros se aplican al abrir un juego", 370, 650, 16, muted);
#elif defined(RETROU_VIDEO_FILTERS)
                    const char *sharpnessNames[] = {"Desactivada", "Baja", "Media", "Alta"};
                    labels[3] = "Escalado"; vals[3] = gameSampling ? "Bilineal" : "Nítido";
                    labels[4] = "Nitidez"; vals[4] = sharpnessNames[gameSharpness];
                    labels[5] = "Antialiasing FXAA"; vals[5] = gameFxaa ? "Activado" : "Desactivado";
                    labels[6] = "Filtro CRT"; labels[7] = "Por defecto";
                    text::drawText("Filtros solo para el juego · IZQ/DER para cambiar", 370, 650, 16, muted);
#else
                    labels[3] = "Filtro CRT"; labels[4] = "Por defecto";
#endif
                    vals[crtRow] = crtFilter ? "Activado" : "Desactivado";
                    vals[defaultsRow] = "A  Restaurar filtros";
                    for (int i = 0; i < videoRows; ++i) {
                        const float y = 220.0f + i * 43.0f;
                        if (settingsItem == i) {
                            drawRoundRect(356.0f, y - 8.0f, 884.0f, 38.0f, 8.0f, Color{245, 217, 127, 40});
                        }
                        text::drawText((std::string(labels[i]) + ": " + vals[i]).c_str(),
                                       370.0f, y, 22, settingsItem == i ? white : muted);
                    }
                } else if (settingsSection == 3) {
                    const char *labels[5] = {"Sonido del menú", "Sonido del juego", "Efectos",
                                             "Frecuencia de salida", "Buffer de audio"};
                    const char *rates[3] = {"Auto", "32 000 Hz", "48 000 Hz"};
                    const char *buffers[3] = {"512 muestras", "1024 muestras", "2048 muestras"};
                    std::string vals[5] = {std::to_string(uiVolume), std::to_string(coreVolume),
                                           sfxOn ? "Sí" : "No", rates[audioOutput.rateMode],
                                           buffers[audioOutput.bufferMode]};
                    for (int i = 0; i < 5; ++i) {
                        const float y = 220.0f + i * 70.0f;
                        if (settingsItem == i) drawRoundRect(356.0f, y - 8.0f, 884.0f, 44.0f, 8.0f, Color{245, 217, 127, 40});
                        text::drawText((std::string(labels[i]) + ": " + vals[i]).c_str(), 370.0f, y, 22, settingsItem == i ? white : muted);
                    }
                    text::drawText(audioRestartRequired
                                       ? "Reinicia RetroU para aplicar la salida de audio"
                                       : "Auto: GBA 48 000 Hz; NES/SNES 32 000 Hz",
                                   370.0f, 578.0f, 16,
                                   audioRestartRequired ? accent : muted);
                    if (coreVolume > 100)
                        text::drawText("Volumen por encima del 100 %: puede recortar el sonido",
                                       370.0f, 606.0f, 15, accent);
                } else if (settingsSection == 6) {
                    // SISTEMA: actualizador estable. Red y disco en el hilo del
                    // Service; aquí solo se pinta el estado, el menú y el selector.
                    const update::Status updateStatus = updater.status();
                    const bool updateBusy = updateStatus.state == update::State::Checking ||
                                            updateStatus.state == update::State::Downloading ||
                                            updateStatus.state == update::State::Installing;
                    std::string stateText = "Sin comprobar";
                    if (updateStatus.state == update::State::Checking) stateText = "Buscando actualizaciones...";
                    else if (updateStatus.state == update::State::Available) stateText = "Actualización disponible";
                    else if (updateStatus.state == update::State::Current) stateText = "Ya tienes la versión más reciente";
                    else if (updateStatus.state == update::State::Downloading ||
                             updateStatus.state == update::State::Installing) stateText = updateStatus.message;
                    else if (updateStatus.state == update::State::Complete) stateText = "Actualización completa";
                    else if (updateStatus.state == update::State::Failed) stateText = "Falló la actualización";
                    text::drawText(("Versión instalada: " + updaterLocalVersion).c_str(),
                                   370.0f, 214.0f, 22, white);
                    if (!updateStatus.release.version.empty())
                        text::drawText(("Versión disponible: " + updateStatus.release.version).c_str(),
                                       370.0f, 246.0f, 22, white);
                    text::drawText(("Estado: " + stateText).substr(0, 90).c_str(),
                                   370.0f, 284.0f, 19, accent);
                    if (updatePicking) {
                        const auto installed = update::installedApps(library.sd_root);
                        for (int i = 0; i < static_cast<int>(updatePicks.size()); ++i) {
                            const float y = 322.0f + i * 33.0f;
                            const bool isInstalled = std::any_of(installed.begin(), installed.end(),
                                [i](const update::Installed &t) { return t.app == i; });
                            if (i == updatePickRow)
                                drawRoundRect(356.0f, y - 6.0f, 884.0f, 31.0f, 8.0f, Color{245, 217, 127, 40});
                            const std::string label = std::string(updatePicks[i] ? "[X] " : "[ ] ") +
                                update::apps()[i].name + (isInstalled ? "   · instalada" : "   · no instalada") +
                                (i == runningAppIndex ? "   (en uso, se omite)" : "");
                            text::drawText(label.c_str(), 370.0f, y, 20, i == updatePickRow ? white : muted);
                        }
                    } else {
                        const auto actions = updaterActions();
                        if (updateChoice >= static_cast<int>(actions.size())) updateChoice = 0;
                        if (!updateBusy) {
                            for (int i = 0; i < static_cast<int>(actions.size()); ++i) {
                                const float y = 328.0f + i * 40.0f;
                                if (i == updateChoice)
                                    drawRoundRect(356.0f, y - 8.0f, 884.0f, 38.0f, 8.0f, Color{245, 217, 127, 40});
                                text::drawText(updaterActionLabel(actions[i]).c_str(), 370.0f, y, 21,
                                               i == updateChoice ? white : muted);
                            }
                        }
                        if (updateBusy && updateStatus.total > 0) {
                            const uint64_t done = std::min(updateStatus.done, updateStatus.total);
                            drawRoundRect(370.0f, 340.0f, 700.0f, 16.0f, 8.0f, cardPanel);
                            drawRoundRect(370.0f, 340.0f,
                                          700.0f * static_cast<float>(done) / static_cast<float>(updateStatus.total),
                                          16.0f, 8.0f, accent);
                            if (updateStatus.state != update::State::Installing) {
                                const std::string detail = std::to_string(done * 100 / updateStatus.total) + " %  ·  " +
                                    std::to_string(done / 1048576) + " / " +
                                    std::to_string(updateStatus.total / 1048576) + " MiB";
                                text::drawText(detail.c_str(), 370.0f, 366.0f, 18, muted);
                            }
                        }
                        if (!updateStatus.message.empty() && !updateBusy && updateStatus.state != update::State::Checking)
                            text::drawText(updateStatus.message.substr(0, 95).c_str(), 370.0f, 520.0f, 16,
                                           updateStatus.state == update::State::Failed ? accent : muted);
                    }
                    const char *updateHint = updateBusy ? "X  CANCELAR"
                        : updatePicking ? "A  MARCAR    X  INSTALAR    B  VOLVER"
                        : updaterConfirm ? "A  CONFIRMA    B  CANCELA" : "A  ACEPTAR    B  ATRÁS";
                    text::drawText(updateHint, 370.0f, 548.0f, 15, muted);
                    text::drawText(updatePicking ? (runningAppIndex >= 0
                                                       ? "La app en uso se omite. Las nuevas se instalan en WUHB (Aroma)."
                                                       : "Las apps no instaladas se instalan en WUHB (Aroma).")
                                                 : "Solo versiones estables; tus partidas y ajustes no cambian.",
                                   370.0f, 584.0f, 15, muted);
                } else {
                    text::drawText("Pendiente", 370.0f, 220.0f, 22, muted);
                }
                text::drawText(settingsSection == 6 ? (updatePicking ? "A  MARCAR    X  INSTALAR    B  VOLVER"
                                                                      : "A  ACCIÓN    X  CANCELAR    B  ATRÁS")
                                                    : "IZQ/DER  CAMBIAR    B  ATRÁS",
                               28.0f, 672.0f, 15, muted);
            }
            }
        } else {
            text::drawText("Biblioteca", 28.0f, 18.0f, 34, white);
            if (!visible.empty()) {
                const std::string &full = library.roms[visible[focused]].title;
                if (getTitle(visible[focused]).size() < full.size()) {
                    text::drawText(full.c_str(), 400.0f, 26.0f, 20, muted);
                }
            }

            auto drawAlphaBar = [&]() {
                for (int item = 0; item < 29; ++item) {
                    const float x = 40.0f + item * 43.0f;
                    if (item == 1) {
                        drawStar(x + 8.0f, 91.0f, 9.0f, 4.0f,
                                 item == alphaFilter ? accent : muted);
                        continue;
                    }
                    char single[2] = {static_cast<char>('A' + item - 3), 0};
                    const char *label = item == 0 ? "All" : item == 2 ? "#" : single;
                    text::drawText(label, x, 82.0f, 15,
                                   item == alphaFilter ? accent : muted);
                }
            };
            const int cells = columns * rows;
            if (visible.empty()) {
                if (viewMode != 0) drawAlphaBar();
                text::drawText("Sin ROMs", 100.0f, 340.0f, 24, white);
            } else if (viewMode == 0) {
                for (int i = 0; i < cells; ++i) {
                    const int idx = scroll + i;
                    if (idx >= static_cast<int>(visible.size())) break;
                    const int romIndex = visible[idx];
                    const int col = i % columns, row = i / columns;
                    const float x = gridX + col * (cardW + gap);
                    const float y = gridY + row * (cardH + gap);
                    const bool sel = idx == focused;
                    // UI-1 (corregido): bordes superiores rectos, base redondeada.
                    drawRoundRect(x - 3.0f, y - 3.0f, cardW + 6.0f, cardH + 6.0f, 15.0f,
                                  sel ? accent : Color{255, 255, 255, 44});
                    drawRect(x - 3.0f, y - 3.0f, cardW + 6.0f, 15.0f,
                             sel ? accent : Color{255, 255, 255, 44});
                    drawRoundRect(x, y, cardW, cardH, 12.0f, cardPanel);
                    drawRect(x, y, cardW, 12.0f, cardPanel);
                    if (showCovers) {
    #ifdef RETROU_FBNEO
                    drawTextureContain(getCover(romIndex), x + 2.0f, y + 2.0f, cardW - 4.0f, coverH - 2.0f);
#else
                    drawTextureCover(getCover(romIndex), x + 2.0f, y + 2.0f, cardW - 4.0f, coverH - 2.0f);
#endif
                    }
                    drawRoundRect(x + 2.0f, y + coverH, cardW - 4.0f, cardH - coverH - 2.0f, 10.0f, cardFooter);
                    text::drawText(getTitle(romIndex).c_str(),
                                   x + 12.0f, y + coverH + 12.0f, 15, white);
                    {
                        const std::string &title = library.roms[romIndex].title;
                        std::string meta;
#ifdef RETROU_ATARI_MULTI
                        meta = platformLabel(library.roms[romIndex].platform);
#endif
                        const bool hasSource = library.roms[romIndex].platform != "neocd";
                        auto dit = hasSource ? metaDev.find(library.roms[romIndex].system == "atari" ? romAssetTitle(library.roms[romIndex]) : title) : metaDev.end();
                        if (dit != metaDev.end()) { if (!meta.empty()) meta += "  "; meta += dit->second; }
                        std::string yr;
                        auto yit = hasSource ? metaYear.find(library.roms[romIndex].system == "atari" ? romAssetTitle(library.roms[romIndex]) : title) : metaYear.end();
                        if (yit != metaYear.end()) yr = yit->second;
                        if (yr.empty()) yr = titleYear(title);
                        if (!yr.empty()) {
                            if (!meta.empty()) meta += "  ";
                            meta += yr;
                        }
                        if (meta.empty()) {
                            static const char *regionNames[] = {"", "USA", "EUR", "JAP"};
                            const int r = detectRegion(title);
                            if (r >= 1 && r <= 3) meta = regionNames[r];
                        }
#ifdef RETROU_FBNEO
                        meta = platformLabel(library.roms[romIndex].platform) + (meta.empty() ? "" : " - " + meta);
#endif
                        text::drawText(meta.c_str(), x + 12.0f, y + coverH + 34.0f, 12, muted);
                    }
                    if (library.roms[romIndex].favorite) {
                        drawStar(x + cardW - 18.0f, y + 18.0f, 9.0f, 4.0f, gold);
                    }
                }
            } else if (viewMode == 1) {
                drawAlphaBar();
                const bool horizontalCover = std::string(RETROU_CORE_SYSTEM) == "n64";
                drawRoundRect(42.0f, horizontalCover ? 200.0f : 130.0f,
                              425.0f, horizontalCover ? 300.0f : 470.0f, 16.0f, panel);
                const int selected = visible[focused];
                if (showCovers) {
                    if (horizontalCover)
                        drawTextureContain(getCover(selected), 60.0f, 215.0f, 389.0f, 270.0f);
#if defined(RETROU_FBNEO)
                    else drawTextureContain(getCover(selected), 75.0f, 150.0f, 355.0f, 430.0f);
#else
                    else drawTextureCover(getCover(selected), 75.0f, 160.0f, 355.0f, 380.0f);
#endif
                }
                if (library.roms[selected].favorite)
                    drawStar(441.0f, horizontalCover ? 231.0f : 161.0f, 12.0f, 5.0f, gold);
                for (int i = 0; i < 5 && scroll + i < static_cast<int>(visible.size()); ++i) {
                    const int index = scroll + i;
                    const float y = 142.0f + i * 90.0f;
                    const bool selectedRow = index == focused;
                    drawRoundRect(500.0f, y, 730.0f, 78.0f, 12.0f,
                                  selectedRow ? Color{245, 217, 127, 60} : cardPanel);
                    const std::string &title = library.roms[visible[index]].title;
                    text::drawText(text::fitText(title.c_str(), 22, 670.0f).c_str(),
                                   522.0f, y + 12.0f, 22, selectedRow ? white : muted);
                    const auto &rowRom = library.roms[visible[index]];
                    const std::string rowMeta = multiSystemLibrary() ? platformLabel(rowRom.platform) : titleYear(title);
                    text::drawText(rowMeta.c_str(), 522.0f, y + 46.0f, 14, muted);
                    if (library.roms[visible[index]].favorite)
                        drawStar(1195.0f, y + 25.0f, 12.0f, 5.0f, gold);
                }
            } else {
                drawAlphaBar();
                const int count = static_cast<int>(visible.size());
                const bool nesCarousel = std::string(RETROU_CORE_SYSTEM) == "nes";
                const bool wideCarousel = std::string(RETROU_CORE_SYSTEM) == "snes" ||
                                          std::string(RETROU_CORE_SYSTEM) == "n64";
                const float sideX = 40.0f;
                const float sideY = wideCarousel ? 230.0f : 185.0f;
                const float sideW = wideCarousel ? 270.0f : 230.0f;
                const float sideH = wideCarousel ? 260.0f : 330.0f;
                const float rightX = wideCarousel ? 970.0f : 1010.0f;
                if (focused > 0 && showCovers) {
                    const Texture cover = getCover(visible[focused - 1]);
                    if (nesCarousel || wideCarousel
#ifdef RETROU_FBNEO
                        || true
#endif
                    ) drawTextureContain(cover, sideX, sideY, sideW, sideH);
                    else drawTextureCover(cover, sideX, sideY, sideW, sideH);
                }
                if (focused + 1 < count && showCovers) {
                    const Texture cover = getCover(visible[focused + 1]);
                    if (nesCarousel || wideCarousel
#ifdef RETROU_FBNEO
                        || true
#endif
                    ) drawTextureContain(cover, rightX, sideY, sideW, sideH);
                    else drawTextureCover(cover, rightX, sideY, sideW, sideH);
                }
                drawRoundRect(295.0f, 130.0f, 690.0f, 450.0f, 20.0f, panel);
                if (showCovers) {
                    const Texture cover = getCover(visible[focused]);
                    if (nesCarousel)
                        drawTextureContain(cover, 438.0f, 143.0f, 404.0f, 424.0f);
#ifdef RETROU_FBNEO
                    else
                        drawTextureContain(cover, 308.0f, 143.0f, 664.0f, 424.0f);
#else
                    else if (wideCarousel)
                        drawTextureContain(cover, 308.0f, 143.0f, 664.0f, 424.0f);
                    else drawTextureCover(cover, 308.0f, 143.0f, 664.0f, 424.0f);
#endif
                }
                if (library.roms[visible[focused]].favorite)
                    drawStar(950.0f, 162.0f, 13.0f, 5.5f, gold);
                drawRoundRect(300.0f, 590.0f, 680.0f, 64.0f, 12.0f, cardPanel);
                text::drawText(text::fitText(library.roms[visible[focused]].title.c_str(), 24, 630.0f).c_str(),
                               325.0f, 605.0f, 24, white);
#ifdef RETROU_FBNEO
                text::drawText(platformLabel(library.roms[visible[focused]].platform), 325, 640, 13, muted);
#endif
                text::drawText((std::to_string(focused + 1) + " / " + std::to_string(count) + " juegos").c_str(),
                               1020.0f, 610.0f, 17, muted);
            }
            if (sidebarOpen) {
                drawRoundRect(24.0f, 88.0f, 300.0f, 560.0f, 18.0f, panel);
                text::drawText("FILTRAR Y ORGANIZAR", 44.0f, 106.0f, 16, muted);

                const char *regionNames[] = {"Todas", "USA", "Europa", "Japón"};
                const char *sortNames[] = {"Nombre", "Región", "Año", "Desarrollador", "Favoritos"};
                std::string labels[4] = {
                    "Buscar",
                    std::string("Ordenar por: ") + sortNames[sortMode],
                    std::string("Región: ") + regionNames[regionFilter],
                    std::string("Favoritos: ") + (favoritesOnly ? "Sí" : "No"),
                };
                for (int i = 0; i < 4; ++i) {
                    const float y = 150.0f + i * 44.0f;
                    if (i == sidebarIndex) {
                        drawRoundRect(36.0f, y - 8.0f, 276.0f, 34.0f, 8.0f, Color{245, 217, 127, 40});
                    }
                    text::drawText(labels[i].c_str(), 50.0f, y, 15, (i == sidebarIndex) ? white : muted);
                }
            }
            if (sidebarOpen) {
                text::drawText("A  SELECCIONAR    B  CERRAR", 28.0f, 672.0f, 15, muted);
            } else {
                text::drawText(viewMode == 0
#ifdef RETROU_N64_ENGINE
                                   ? "A  JUGAR    X  OPCIONES    Y  VISTA    -  FILTROS    +  AJUSTES"
                                   : "A  JUGAR    X  OPCIONES    Y  VISTA    -  BUSCAR    +  AJUSTES",
#else
                                   ? "A  JUGAR    X  OPCIONES    Y  VISTA    -  FILTROS    +  AJUSTES"
                                   : "A  JUGAR    X  OPCIONES    Y  VISTA    -  BUSCAR    +  AJUSTES",
#endif
                               28.0f, 672.0f, 15, muted);
            }

#ifdef RETROU_N64_ENGINE
            if (romMenuIndex >= 0) {
                const auto &rom = library.roms[romMenuIndex];
                drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{0, 0, 0, 150});
                if (libraryCheatsOpen) {
                    drawRoundRect(286, 120, 708, 480, 18, Color{24, 32, 46, 255});
                    text::drawText("Trucos", 320, 150, 25, white);
                    for (int i = cheatPanel.first(); i < std::min(cheatPanel.count(), cheatPanel.first() + 6); ++i) {
                        auto label = text::fitText(cheatPanel.label(i).c_str(), 20, 620);
                        text::drawText(label.c_str(), 320, 210 + (i - cheatPanel.first()) * 44, 20,
                                       i == cheatPanel.cursor ? accent : muted);
                    }
                    text::drawText("A  SELECCIONAR    B  VOLVER", 320, 501, 16, muted);
                    if (!cheatPanel.notice.empty()) {
                        drawRoundRect(310, 536, 660, 42, 10,
                                      cheatPanel.error ? Color{85, 25, 20, 245} : Color{20, 60, 35, 245});
                        text::drawText(cheatPanel.notice.c_str(), 326, 546, 18, white);
                    }
                } else {
                drawRoundRect(340.0f, 238.0f, 600.0f, 268.0f, 18.0f, Color{24, 32, 46, 255});
                text::drawText("Opciones de la ROM", 370.0f, 263.0f, 25, white);
                drawRoundRect(366.0f, 322.0f + romMenuRow * 56, 548.0f, 56.0f, 8.0f, Color{245, 217, 127, 40});
                text::drawText(rom.favorite ? "Quitar de favoritos" : "Añadir a favoritos", 389.0f, 338.0f, 22, white);
                text::drawText("Trucos", 389.0f, 394.0f, 22, white);
                text::drawText("A  SELECCIONAR    B  VOLVER", 370.0f, 462.0f, 16, muted);
                }
            }
#endif
#ifndef RETROU_N64_ENGINE
            if (retroMenuIndex >= 0) {
                drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{0, 0, 0, 150});
                if (retroCheatsOpen) {
                    drawRoundRect(286, 120, 708, 480, 18, Color{24, 32, 46, 255});
                    text::drawText("Trucos", 320, 150, 25, white);
                    for (int i = retroCheatPanel.first();
                         i < std::min(retroCheatPanel.count(), retroCheatPanel.first() + 6); ++i) {
                        auto label = text::fitText(retroCheatPanel.label(i).c_str(), 20, 620);
                        text::drawText(label.c_str(), 320, 210 + (i - retroCheatPanel.first()) * 44, 20,
                                       i == retroCheatPanel.cursor ? accent : muted);
                    }
                    text::drawText("A  SELECCIONAR    B  VOLVER", 320, 501, 16, muted);
                    if (!retroCheatPanel.notice.empty()) {
                        drawRoundRect(310, 536, 660, 42, 10,
                                      retroCheatPanel.error ? Color{85, 25, 20, 245}
                                                            : Color{20, 60, 35, 245});
                        text::drawText(retroCheatPanel.notice.c_str(), 326, 546, 18, white);
                    }
                } else {
                const auto &rom = library.roms[retroMenuIndex];
                drawRoundRect(340.0f, 214.0f, 600.0f, 340.0f, 18.0f, Color{24, 32, 46, 255});
                text::drawText("Opciones de la ROM", 370.0f, 240.0f, 25, white);
                drawRoundRect(366.0f, 296.0f + retroMenuRow * 56, 548.0f, 56.0f, 8.0f, Color{245, 217, 127, 40});
                text::drawText(rom.favorite ? "Quitar de favoritos" : "Añadir a favoritos", 389.0f, 312.0f, 22,
                               retroMenuRow == 0 ? white : muted);
                text::drawText("Trucos", 389.0f, 368.0f, 22,
                               retroMenuRow == 1 ? white : muted);
#ifdef RETROU_NETPLAY
                text::drawText("Partida online", 389.0f, 424.0f, 22,
                               retroMenuRow == 2 ? white : muted);
#endif
                text::drawText("A  SELECCIONAR    B  VOLVER", 370.0f, 516.0f, 16, muted);
                }
            }
#endif

            if (searchActive) {
                drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{0, 0, 0, 180});
                text::drawText(searchQuery.empty() ? "Buscar..." : searchQuery.c_str(),
                               200.0f, 60.0f, 24, white);
                const float kbX = 150.0f, kbY = 130.0f, keyW = 90.0f, keyH = 48.0f, gap = 10.0f;
                for (int i = 0; i < 39; ++i) {
                    const int row = i / 6, col = i % 6;
                    const float x = kbX + col * (keyW + gap);
                    const float y = kbY + row * (keyH + gap);
                    const bool sel = i == searchCursor;
                    drawRoundRect(x, y, keyW, keyH, 8.0f, sel ? accent : cardPanel);
                    char single[2] = {0, 0};
                    const char *lbl;
                    if (i < 36) { single[0] = kbChars[i]; lbl = single; }
                    else if (i == 36) lbl = "ESP";
                    else if (i == 37) lbl = "BORR";
                    else lbl = "OK";
                    text::drawText(lbl, x + 14.0f, y + 13.0f, 16, sel ? white : muted);
                }
                text::drawText("A  TECLA    B  BORRAR / SALIR    X  ACEPTAR    L  CANCELAR",
                               200.0f, 580.0f, 15, muted);
            }
        }

#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
        if (g_biosDownloading && error.empty() && !inGame && !settingsOpen && !romOptionsOpen && !mapMode)
            text::drawText(biosStatus().substr(0, 100).c_str(), 28, 646, 15, accent);
#endif
        if (!error.empty() && !inGame && !settingsOpen && !romOptionsOpen && !mapMode)
            text::drawText(error.substr(0, 115).c_str(), 28, 646, 15, accent);
        if (multiSystemLibrary() && !inGame && !settingsOpen && !romOptionsOpen && !mapMode && !orderMode && !searchActive) {
#ifdef RETROU_ATARI_MULTI
            const char *categories[] = {"Todos", "2600 / Stella", "5200 / a5200", "7800 / ProSystem"};
#elif defined(RETROU_FBNEO)
            const char *categories[] = {"Todos", "Neo Geo / Arcade", "Pocket", "CPS"};
#else
            const char *categories[] = {"Todos", "GB", "GBC", "GBA"};
#endif
            for (int i = 0; i < 4; ++i) {
                const float x = 330 + i * 220;
                if (i == systemFilter) drawRoundRect(x, 52, 200, 29, 8, systemBarFocus ? accent : panel);
                text::drawText(categories[i], x + 12, 56, 17, i == systemFilter ? white : muted);
            }
            text::drawText("ZL/ZR Sistema", 28, 57, 15, muted);
        }
        bool scanNotice = library.name_conflicts || library.name_failures;
#ifdef RETROU_FBNEO
        scanNotice = scanNotice || library.omitted;
#endif
        bool biosBusy = false;
#if defined(RETROU_FBNEO) || defined(RETROU_MSX)
        biosBusy = g_biosDownloading;
#endif
        if (scanNotice && !inGame && !settingsOpen && !romOptionsOpen &&
            !mapMode && !orderMode && !searchActive && error.empty() && !biosBusy) {
            const Uint32 now = SDL_GetTicks();
            if (!scanToastStarted) { scanToastStarted = true; scanToastStartedAt = now; }
            if (Uint32(now - scanToastStartedAt) < 7000) {
                drawRoundRect(190, 562, 900, 76, 12, Color{70,48,20,245});
                const std::string notice = library.name_conflicts ? "Nombres duplicados: corrigelos manualmente en la SD." :
                    library.name_failures ? "Algunos nombres requieren correccion manual en la SD." :
                    "Se omitieron " + std::to_string(library.omitted) + " juegos de la biblioteca.";
                text::drawText(text::fitText(notice.c_str(), 19, 850).c_str(), 215, 573, 19, white);
                text::drawText("Archivos omitidos. Detalle en retrou/logs/" RETROU_CORE_SYSTEM "/retrou_scan.log", 215, 604, 17, white);
            }
        }
        if (inGame && coreMenu && !stateToast.message().empty()) {
            drawRoundRect(280, 618, 720, 48, 12,
                          stateToast.error() ? Color{85,25,20,245} : Color{20,60,35,245});
            text::drawText(text::fitText(stateToast.message().c_str(), 19, 670).c_str(), 305, 631, 19, white);
        }
#ifdef RETROU_NETPLAY
        if (netplayClientMenu) {
            drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{0, 0, 0, 120});
            drawRoundRect(420.0f, 190.0f, 440.0f, 390.0f, 18.0f, panel);
            text::drawText("MENU ONLINE", 460.0f, 218.0f, 24, white);
            const char *clientItems[5] = {"Continuar", "Invitar", "Mapear controles",
                                          "Abandonar sala", "Salir del juego"};
            for (int i = 0; i < 5; ++i) {
                text::drawText(clientItems[i], 460.0f, 278.0f + i * 48.0f, 21,
                               netplayClientMenuIndex == i ? accent : muted);
            }
            text::drawText("Entrada neutral mientras el menu esta abierto",
                           460.0f, 512.0f, 14, muted);
            text::drawText("A  Aceptar    B  Cerrar", 460.0f, 538.0f, 14, muted);
        }
        if (inGame && !settingsOpen && !mapMode && !orderMode &&
            !romOptionsOpen && netplayActive && netplaySessionActive) {
            const netplay_session_state nps = netplay_session_get_state(&netplaySession);
            if (coreMenu || netplayClientMenu) {
                const unsigned playerCount =
                    (netplaySession.ever_connected &&
                     !netplaySession.host_handshake_phase) ? 2u : 1u;
                char hud[160];
                std::snprintf(hud, sizeof(hud),
                              "Netplay  Ping %u ms  Retardo %d  Jugadores %u/2",
                              netplaySession.last_rtt_valid
                                  ? (unsigned)netplaySession.last_rtt_ms
                                  : 0u,
                              netplaySession.input_delay,
                              playerCount);
                drawRoundRect(20.0f, 18.0f, 410.0f, 34.0f, 10.0f,
                              Color{20, 26, 38, 220});
                text::drawText(hud, 32.0f, 27.0f, 15, white);
            }
            const char *npText = nullptr;
            if (!netplaySramDialogOpen) {
                if (nps == NETPLAY_SESSION_CONNECTING) npText = "Conectando...";
                else if (nps == NETPLAY_SESSION_SYNCING) npText = "Sincronizando...";
                else if (nps == NETPLAY_SESSION_PAUSED) npText = "Juego en pausa";
            }
            if (npText) {
                const int textWidth = text::measureText(npText, 22);
                drawRoundRect(640.0f - 170.0f, 62.0f, 340.0f, 48.0f, 12.0f,
                              Color{20, 26, 38, 225});
                text::drawText(npText, 640.0f - textWidth * 0.5f, 75.0f, 22, white);
            }
        }
#ifdef RETROU_FBNEO
        if (fbneoKickMenuOpen) {
            drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{0, 0, 0, 190});
            drawRoundRect(300.0f, 150.0f, 680.0f, 420.0f, 18.0f, panel);
            text::drawText("Expulsar invitado", 340.0f, 180.0f, 28, white);
            const auto peers = fbneoKickPeers();
            if (peers.empty()) {
                text::drawText("No hay invitados conectados", 340.0f, 250.0f, 20, muted);
            }
            for (size_t i = 0; i < peers.size() && i < 5; ++i) {
                const uint8_t p = peers[i];
                const float y = 240.0f + i * 58.0f;
                if ((int)i == fbneoKickIndex)
                    drawRoundRect(330.0f, y - 8.0f, 620.0f, 50.0f, 10.0f, Color{245, 217, 127, 60});
                const std::string primary = fbneoPeerNames[p].empty() ? std::string("Invitado") : fbneoPeerNames[p];
                const int slots = fbneoMulti.ownership().ownedCount(p);
                std::string label = primary;
                if (slots > 1) {
                    for (int k = 1; k < slots; ++k)
                        label += " | " + retrou::netplay_room::formatPeerSlotName(primary, k);
                }
                text::drawText(text::fitText(label.c_str(), 20, 580.0f).c_str(),
                               350.0f, y, 20, (int)i == fbneoKickIndex ? white : muted);
            }
            text::drawText("A  EXPULSAR    B  CANCELAR", 340.0f, 520.0f, 16, accent);
        }
#endif
        if (netplayInviteOpen) {
            drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{0, 0, 0, 190});
            drawRoundRect(260.0f, 130.0f, 760.0f, 470.0f, 18.0f, panel);
            text::drawText("Invitar a la partida", 300.0f, 160.0f, 28, white);
#ifdef RETROU_FBNEO
            const bool inviteHost = fbneoMultiActive ? fbneoMulti.isHost()
                                                     : (netplaySession.local_peer == NETPLAY_PEER_HOST);
#else
            const bool inviteHost = netplaySession.local_peer == NETPLAY_PEER_HOST;
#endif
            const std::string invitePass = netplayConfig.hasPassword
                ? (netplayInvitePassword.empty()
                       ? std::string("(definida en netplay.conf)")
                       : netplayInvitePassword)
                : std::string("(sin contrasena)");
            const std::string passLine = "Contrasena: " + invitePass;
            bool inviteRetronet = false;
#ifdef RETROU_RETRONET
            inviteRetronet = netplay_retronet_is_active() || netplayConfig.retronet;
#endif
            if (inviteRetronet) {
                const bool live = netplay_retronet_is_active();
                std::string code = live ? std::string(netplay_retronet_room_code()) : std::string();
                if (code.empty()) {
                    code = inviteHost ? std::string("(creando sala...)")
                                      : netplayConfig.retronetRoomCode;
                }
                const std::string pathKind = live ? std::string(netplay_retronet_path())
                                                  : std::string("none");
                const std::string statusText = live ? std::string(netplay_retronet_status())
                                                    : std::string("Iniciando...");
                std::string pathLine;
                if (!inviteHost) {
                    pathLine = "Sala RetroNet: " + netplayConfig.retronetRoomCode;
                } else if (pathKind == "direct") {
                    pathLine = "Ruta: directa (UDP)";
                } else if (pathKind == "relay") {
                    pathLine = "Ruta: relay WebSocket";
                } else {
                    pathLine = "Ruta: esperando invitado";
                }
                const std::string codeLine = "Codigo RetroNet: " + code;
                const std::string statusLine = "Estado: " +
                    (statusText.empty() ? std::string("-") : statusText);
                drawRoundRect(300.0f, 224.0f, 680.0f, 60.0f, 10.0f, cardPanel);
                text::drawText(text::fitText(codeLine.c_str(), 30, 640.0f).c_str(),
                               326.0f, 236.0f, 30, accent);
                drawRoundRect(300.0f, 296.0f, 680.0f, 50.0f, 10.0f, cardPanel);
                text::drawText(text::fitText(pathLine.c_str(), 21, 640.0f).c_str(),
                               326.0f, 309.0f, 21, white);
                drawRoundRect(300.0f, 358.0f, 680.0f, 50.0f, 10.0f, cardPanel);
                text::drawText(text::fitText(passLine.c_str(), 21, 640.0f).c_str(),
                               326.0f, 371.0f, 21, white);
                text::drawText(text::fitText(statusLine.c_str(), 18, 680.0f).c_str(),
                               300.0f, 424.0f, 18, muted);
                std::string errorLine = live ? std::string(netplay_retronet_error()) : std::string();
                if (!errorLine.empty()) {
                    errorLine = "Error: " + errorLine;
                    text::drawText(text::fitText(errorLine.c_str(), 16, 680.0f).c_str(),
                                   300.0f, 452.0f, 16, accent);
                }
                text::drawText(inviteHost
                                   ? (netplayConfig.retronetListed
                                          ? "Sala abierta: aparece en Partida rapida; o comparte el codigo."
                                          : "Sala personalizada: comparte el codigo (y contrasena si tiene).")
                                   : "Codigo de la sala del host; ya puedes jugar.",
                               300.0f, 490.0f, 16, muted);
                text::drawText(("Lobby: " + netplayConfig.retronetLobby).c_str(),
                               300.0f, 512.0f, 13, muted);
            } else {
            const auto inviteNat = netplayNatService.status();
            const bool natMapped = inviteHost &&
                inviteNat.state == retrou::netplay_nat::State::Mapped &&
                !inviteNat.external_ip.empty();
            const std::string inviteIp = inviteHost
                ? (natMapped ? inviteNat.external_ip
                             : (netplayLocalIp.empty() ? std::string("No disponible")
                                                       : netplayLocalIp))
                : netplayConfig.host;
            const std::string ipLine = std::string(natMapped ? "IP publica: " : "IP: ") +
                                       inviteIp;
            const int invitePort = (inviteHost && inviteNat.external_port > 0)
                                       ? inviteNat.external_port
                                       : netplayConfig.port;
            const std::string portLine = std::string(natMapped ? "Puerto externo: "
                                                               : "Puerto: ") +
                                         std::to_string(invitePort);
            const std::string passLine = "Contrasena: " + invitePass;
            drawRoundRect(300.0f, 224.0f, 680.0f, 56.0f, 10.0f, cardPanel);
            text::drawText(ipLine.c_str(), 326.0f, 242.0f, 24, white);
            drawRoundRect(300.0f, 292.0f, 680.0f, 56.0f, 10.0f, cardPanel);
            text::drawText(portLine.c_str(), 326.0f, 310.0f, 24, white);
            drawRoundRect(300.0f, 360.0f, 680.0f, 56.0f, 10.0f, cardPanel);
            text::drawText(passLine.c_str(), 326.0f, 378.0f, 22, white);
            if (inviteHost) {
#ifdef RETROU_FBNEO
                const std::string maxLine = "Maximo de jugadores: " +
                    std::to_string(fbneoMultiTotalPlayers) + " (segun el driver)";
                text::drawText(maxLine.c_str(), 300.0f, 432.0f, 17, muted);
#else
                text::drawText("Maximo de jugadores: 2 (host + invitado)",
                               300.0f, 432.0f, 17, muted);
#endif
            }
            else
                text::drawText("Sala del host: comparte estos datos para invitar",
                               300.0f, 432.0f, 17, muted);
            if (inviteHost) {
                std::string natLine;
                if (natMapped) {
                    natLine = std::string("UPnP/NAT-PMP: ") +
                              retrou::netplay_nat::methodLabel(inviteNat.method) +
                              " (" + retrou::netplay_nat::stateLabel(inviteNat.state) + ")";
                } else if (!netplayConfig.natEnabled) {
                    natLine = "UPnP/NAT-PMP desactivado; abre TCP " +
                              std::to_string(netplayConfig.port) + " en el router";
                } else if (inviteNat.state == retrou::netplay_nat::State::Failed) {
                    natLine = "UPnP/NAT-PMP no disponible; abre TCP " +
                              std::to_string(netplayConfig.port) + " en el router";
                } else {
                    natLine = std::string("UPnP/NAT-PMP: ") +
                              retrou::netplay_nat::stateLabel(inviteNat.state);
                }
                if (natLine.size() > 64) natLine = natLine.substr(0, 61) + "...";
                text::drawText(natLine.c_str(), 300.0f, 464.0f, 16,
                               natMapped ? accent : muted);
                if (natMapped && !netplayLocalIp.empty())
                    text::drawText(("IP local: " + netplayLocalIp).c_str(),
                                   300.0f, 488.0f, 15, muted);
            }
            }
            text::drawText("A / B  CERRAR", 300.0f, 552.0f, 16, accent);
        }
        if (netplaySramDialogOpen) {
            drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{0, 0, 0, 175});
            drawRoundRect(220.0f, 150.0f, 840.0f, 420.0f, 18.0f, panel);
            text::drawText("Partida online: guardado", 260.0f, 180.0f, 28, white);
            struct stat localInfo{};
            const bool localHasSave = !g_netplayLocalSramPath.empty() &&
                stat(g_netplayLocalSramPath.c_str(), &localInfo) == 0 &&
                localInfo.st_size > 0;
            text::drawText(localHasSave
                               ? "Tu SRAM local tiene datos. Elige como guardar esta partida."
                               : "Tu SRAM local esta vacia. Elige como guardar esta partida.",
                           260.0f, 226.0f, 19, muted);
            drawRoundRect(260.0f, 280.0f, 360.0f, 150.0f, 14.0f,
                          netplayShareProgress ? Color{245, 217, 127, 45} : cardPanel);
            text::drawText("Compartir progreso del host", 284.0f, 300.0f, 21,
                           netplayShareProgress ? white : muted);
            text::drawText("Se respalda tu SRAM local (3 copias)", 284.0f, 338.0f, 16, muted);
            text::drawText("y al terminar se guarda el avance", 284.0f, 364.0f, 16, muted);
            text::drawText("de la sala en la partida local.", 284.0f, 390.0f, 16, muted);
            drawRoundRect(660.0f, 280.0f, 360.0f, 150.0f, 14.0f,
                          netplayShareProgress ? cardPanel : Color{245, 217, 127, 45});
            text::drawText("Guardar aparte", 684.0f, 300.0f, 21,
                           netplayShareProgress ? muted : white);
            text::drawText("Tu SRAM local queda intacta;", 684.0f, 338.0f, 16, muted);
            text::drawText("la sala guarda su propio progreso", 684.0f, 364.0f, 16, muted);
            text::drawText("en el directorio online.", 684.0f, 390.0f, 16, muted);
            text::drawText("IZQ/DER  ELEGIR    A  CONFIRMAR    B  GUARDAR APARTE",
                           260.0f, 500.0f, 16, accent);
        }
        if (netplayUiOpen) {
            drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{0, 0, 0, 185});
            drawRoundRect(140.0f, 64.0f, 1000.0f, 592.0f, 20.0f, panel);
            const char *netplayTitle = netplayUiScreen == 4 ? "Diagnostico de red"
                                      : netplayUiScreen == 5 ? "Partida rapida"
                                                             : "Partida online";
            text::drawText(netplayTitle, 180.0f, 92.0f, 30, white);
            if (netplayUiScreen == 0) {
                const char *itemsNet[5] = {"Crear sala", "Partida rapida",
                                           "Partida personalizada",
                                           "Diagnostico de red", "Salir"};
                const char *itemsTcp[4] = {"Crear sala", "Unirse a sala",
                                           "Diagnostico de red", "Salir"};
                const bool retroMenu = netplayConfig.retronet;
                const int itemCount = retroMenu ? 5 : 4;
                for (int i = 0; i < itemCount; ++i) {
                    const float y = 190.0f + i * 76.0f;
                    if (netplayUiRow == i) drawRoundRect(190.0f, y - 12.0f, 900.0f, 58.0f, 12.0f,
                                                        Color{245, 217, 127, 40});
                    text::drawText(retroMenu ? itemsNet[i] : itemsTcp[i], 230.0f, y, 25,
                                   netplayUiRow == i ? white : muted);
                }
                text::drawText("A  ELEGIR    B  VOLVER", 180.0f, 600.0f, 16, muted);
            } else if (netplayUiScreen == 1) {
                const bool openRoom = netplayConfig.retronet && netplayUiRoomOpen;
                const std::string passwordText = openRoom
                    ? std::string("(sin contrasena: sala abierta)")
                    : (!netplayUiPassword.empty()
                           ? std::string(netplayUiPassword.size(), '*')
                           : (netplayUiKeepPassword ? "(configurada)" : "(sin contrasena)"));
                const std::string info = netplayConfig.retronet
                    ? std::string("Conexion: RetroNet (lobby + STUN + relay)")
                    : ("IP: " +
                       (netplayLocalIp.empty() ? std::string("No disponible") : netplayLocalIp) +
                       "    Puerto: " + netplayUiPort);
                text::drawText(info.c_str(), 230.0f, 140.0f, 19, accent);
                const std::string roomTypeText = netplayConfig.retronet
                    ? (netplayUiRoomOpen
                           ? std::string("Tipo: Abierta (visible en Partida rapida)")
                           : std::string("Tipo: Personalizada (privada, solo codigo)"))
                    : std::string("Maximo de jugadores: 2 (host + invitado)");
                std::string rows[6] = {
                    "Usuario: " + netplayUiUsername,
                    "Contrasena: " + passwordText,
                    roomTypeText,
                    "Avanzadas...",
                    "Iniciar sala",
                    "Volver"};
                for (int i = 0; i < 6; ++i) {
                    const float y = 180.0f + i * 51.0f;
                    if (netplayUiRow == i) drawRoundRect(190.0f, y - 9.0f, 900.0f, 43.0f, 10.0f,
                                                        Color{245, 217, 127, 40});
                    const bool dim = (i == 1 && openRoom);
                    text::drawText(rows[i].c_str(), 230.0f, y, 21,
                                   netplayUiRow == i ? white : (dim ? Color{150, 158, 172, 255} : muted));
                }
                if (netplayConfig.retronet) {
                    text::drawText(netplayUiRoomOpen
                                       ? "Abierta: cualquiera con esta ROM puede unirse por Partida rapida."
                                       : "Personalizada: oculta del listado; se entra con el codigo.",
                                   230.0f, 494.0f, 15, muted);
                    text::drawText(netplayUiRoomOpen
                                       ? "Las partidas abiertas no llevan contrasena."
                                       : "La contrasena es opcional; si la dejas vacia solo se necesita el codigo.",
                                   230.0f, 516.0f, 15, muted);
                    text::drawText("El codigo aparece en Invitar al iniciar la partida.",
                                   230.0f, 538.0f, 15, muted);
                    const std::string lobbyLine = "Lobby: " + netplayConfig.retronetLobby;
                    text::drawText(text::fitText(lobbyLine.c_str(), 13, 900.0f).c_str(),
                                   230.0f, 566.0f, 13, muted);
                } else {
                text::drawText("La IP y el puerto se detectan automaticamente.", 230.0f, 494.0f, 16, muted);
                text::drawText(netplayConfig.natEnabled
                                   ? "UPnP/NAT-PMP se intentara al iniciar la partida."
                                   : "UPnP/NAT-PMP desactivado.",
                               230.0f, 518.0f, 16, muted);
                text::drawText(netplayConfig.natEnabled
                                   ? "Si falla, abre el puerto TCP en el router."
                                   : "Abre el puerto TCP en el router manualmente.",
                               230.0f, 540.0f, 16, muted);
                text::drawText("Aviso: compartir tu IP expone la conexion en la red.", 230.0f, 566.0f, 16, accent);
                }
                text::drawText("A  EDITAR/ELEGIR    B  VOLVER", 190.0f, 624.0f, 15, muted);
            } else if (netplayUiScreen == 3) {
#ifdef RETROU_RETRONET
                const int advanceRows = 5;
                const int rowOffset = 1;
#else
                const int advanceRows = 4;
                const int rowOffset = 0;
#endif
                std::string rows[5];
#ifdef RETROU_RETRONET
                rows[0] = std::string("Conexion: ") +
                          (netplayConfig.retronet ? "RetroNet (lobby + relay)" : "Directa (TCP)");
#endif
                rows[rowOffset + 0] = "Puerto: " + netplayUiPort;
                rows[rowOffset + 1] = std::string("Partida aparte: ") + (netplayConfig.separateSave ? "Si" : "No");
                rows[rowOffset + 2] = std::string("UPnP/NAT-PMP: ") + (netplayConfig.natEnabled ? "Si" : "No");
                rows[rowOffset + 3] = "Volver";
                for (int i = 0; i < advanceRows; ++i) {
                    const float y = 210.0f + i * 64.0f;
                    if (netplayUiRow == i) drawRoundRect(190.0f, y - 10.0f, 900.0f, 52.0f, 10.0f,
                                                        Color{245, 217, 127, 40});
                    text::drawText(rows[i].c_str(), 230.0f, y, 23, netplayUiRow == i ? white : muted);
                }
                text::drawText("Avanzadas", 180.0f, 142.0f, 21, accent);
                text::drawText("A  EDITAR/ELEGIR    IZQ/DER  CAMBIAR    B  VOLVER",
                               190.0f, 618.0f, 15, muted);
            } else if (netplayUiScreen == 5) {
                const int totalRooms = static_cast<int>(netplayQuickRooms.size());
                std::string gameLabel = "(selecciona una ROM)";
                if (netplaySelectedRom >= 0 &&
                    netplaySelectedRom < static_cast<int>(library.roms.size())) {
                    gameLabel = library.roms[netplaySelectedRom].title;
                }
                const std::string sub = std::string("Salas abiertas de ") + RETROU_CORE_LABEL +
                                        " para: " + gameLabel;
                text::drawText(text::fitText(sub.c_str(), 17, 900.0f).c_str(),
                               230.0f, 134.0f, 17, accent);
                if (netplayQuickSearchPending) {
                    text::drawText("Buscando partidas abiertas...", 230.0f, 250.0f, 24, white);
                    text::drawText("Consultando el lobby RetroNet...", 230.0f, 296.0f, 16, muted);
                } else if (totalRooms == 0) {
                    const std::string msg = !netplayQuickError.empty()
                        ? ("Error: " + netplayQuickError)
                        : std::string("No hay partidas abiertas para este juego.");
                    text::drawText(text::fitText(msg.c_str(), 22, 900.0f).c_str(),
                                   230.0f, 250.0f, 22, white);
                    text::drawText("Crea una sala en modo Abierta e inicia el juego para que aparezca aqui.",
                                   230.0f, 296.0f, 16, muted);
                } else {
                    if (netplayQuickIndex < 0) netplayQuickIndex = 0;
                    if (netplayQuickIndex >= totalRooms) netplayQuickIndex = totalRooms - 1;
                    if (netplayQuickIndex < netplayQuickScroll) netplayQuickScroll = netplayQuickIndex;
                    if (netplayQuickIndex >= netplayQuickScroll + 6)
                        netplayQuickScroll = netplayQuickIndex - 5;
                    if (netplayQuickScroll < 0) netplayQuickScroll = 0;
                    const int first = netplayQuickScroll;
                    const int last = std::min(totalRooms, first + 6);
                    for (int i = first; i < last; ++i) {
                        const netplay_room_info &room = netplayQuickRooms[i];
                        const float y = 176.0f + (i - first) * 64.0f;
                        const bool selected = i == netplayQuickIndex;
                        drawRoundRect(190.0f, y - 10.0f, 900.0f, 56.0f, 10.0f,
                                      selected ? Color{245, 217, 127, 40} : cardPanel);
                        std::string title = std::string(room.room_id) + "  " +
                                            (room.game[0] ? std::string(room.game) : std::string("(sin titulo)"));
                        text::drawText(text::fitText(title.c_str(), 20, 840.0f).c_str(),
                                       214.0f, y, 20, selected ? white : muted);
                        std::string detail = std::string("Host: ") +
                                             (room.host_name[0] ? std::string(room.host_name) : std::string("-")) +
                                             "   Jugadores: " + std::to_string(room.players) +
                                             "/" + std::to_string(room.max_players) +
                                             "   Sistema: " + room.system;
                        text::drawText(text::fitText(detail.c_str(), 15, 840.0f).c_str(),
                                       214.0f, y + 24.0f, 15, muted);
                    }
                    if (totalRooms > 6) {
                        text::drawText(("Mostrando " + std::to_string(first + 1) + "-" +
                                        std::to_string(last) + " de " + std::to_string(totalRooms)).c_str(),
                                       230.0f, 566.0f, 15, muted);
                    }
                }
                text::drawText(netplayQuickSearchPending
                                   ? "Espera a que termine la busqueda..."
                                   : "A  UNIRSE Y JUGAR    B  VOLVER",
                               190.0f, 618.0f, 15, muted);
            } else if (netplayUiScreen == 4) {
                const auto nat = netplayNatService.status();
                const std::string localIp = netplayLocalIp.empty()
                                                ? std::string("No disponible")
                                                : netplayLocalIp;
                std::string lines[10];
                int accentLine = 3;
                if (netplayConfig.retronet) {
                    lines[0] = "Conexion: RetroNet (lobby + STUN + relay WS)";
                    std::string lobbyText = netplayConfig.retronetLobby;
                    if (lobbyText.size() > 70) lobbyText = lobbyText.substr(0, 67) + "...";
                    lines[1] = "Lobby: " + lobbyText;
                    const std::string room = netplay_retronet_is_active()
                        ? std::string(netplay_retronet_room_code()) : std::string();
                    lines[2] = std::string("Codigo de sala: ") +
                               (room.empty()
                                    ? (netplayConfig.role == "guest"
                                           ? netplayConfig.retronetRoomCode
                                           : std::string("(se genera al iniciar)"))
                                    : room);
                    lines[3] = std::string("Estado: ") +
                               (netplay_retronet_is_active()
                                    ? netplay_retronet_status()
                                    : (netplayConfig.role == "guest" ? "En espera de partida"
                                                                     : "En espera de partida"));
                    const std::string path = netplay_retronet_is_active()
                        ? std::string(netplay_retronet_path()) : std::string("none");
                    lines[4] = std::string("Ruta: ") +
                               (path == "direct" ? "directa (UDP)"
                                                 : (path == "relay" ? "relay WebSocket"
                                                                    : "sin conexion"));
                    std::string err = netplay_retronet_is_active()
                        ? std::string(netplay_retronet_error()) : std::string();
                    if (err.size() > 80) err = err.substr(0, 77) + "...";
                    lines[5] = "Error: " + (err.empty() ? std::string("-") : err);
                    lines[6] = std::string("Sala: ") +
                               (netplayConfig.role == "host"
                                    ? (netplayConfig.retronetListed
                                           ? "Abierta (Partida rapida)"
                                           : "Personalizada (oculta)")
                                    : (netplay_retronet_is_active()
                                           ? "Invitado (codigo)"
                                           : "Invitado"));
                    if (netplayConfig.retronetForceRelay) {
                        lines[6] += " (forzar relay)";
                    }
                    if (netplaySessionActive && netplaySession.last_rtt_valid) {
                        lines[7] = "Sesion: ping " +
                                   std::to_string((unsigned)netplaySession.last_rtt_ms) +
                                   " ms, retardo " +
                                   std::to_string(netplaySession.input_delay) + " frames";
                    } else {
                        lines[7] = "Sesion: " +
                                   std::string(netplayActive ? "activa" : "sin partida");
                    }
                    lines[8] = "Abierta: Partida rapida. Personalizada: codigo.";
                    lines[9] = "No requiere abrir puertos; UPnP solo en modo TCP.";
                    accentLine = 3;
                } else {
                lines[0] = "IP local: " + localIp;
                lines[1] = "Puerto TCP: " + std::to_string(netplayConfig.port);
                lines[2] = std::string("Ajuste al crear sala: ") +
                           (netplayConfig.natEnabled ? "Activado" : "Desactivado");
                lines[3] = std::string("Estado: ") +
                           retrou::netplay_nat::stateLabel(nat.state) +
                           " (" + retrou::netplay_nat::methodLabel(nat.method) + ")";
                lines[4] = "Router/gateway: " +
                           (nat.router.empty() ? std::string("-") : nat.router);
                lines[5] = "IP publica: " +
                           (nat.external_ip.empty() ? std::string("No disponible")
                                                    : nat.external_ip);
                lines[6] = "Puerto externo: " +
                           (nat.external_port > 0 ? std::to_string(nat.external_port)
                                                  : std::string("-"));
                std::string msg = nat.message.empty() ? std::string("-") : nat.message;
                if (msg.size() > 86) msg = msg.substr(0, 83) + "...";
                lines[7] = "Mensaje: " + msg;
                if (netplayActive && netplaySessionActive &&
                    nat.state == retrou::netplay_nat::State::Idle) {
                    lines[7] += " (inicia sala host para probar)";
                }
                if (netplaySessionActive && netplaySession.last_rtt_valid) {
                    lines[8] = "Sesion: ping " +
                               std::to_string((unsigned)netplaySession.last_rtt_ms) +
                               " ms, retardo " +
                               std::to_string(netplaySession.input_delay) + " frames";
                } else {
                    lines[8] = "Sesion: " +
                               std::string(netplayActive ? "activa" : "sin partida");
                }
                lines[9] = "El invitado externo usa IP publica y puerto externo.";
                }
                (void)accentLine;
                for (int i = 0; i < 10; ++i) {
                    text::drawText(lines[i].c_str(), 230.0f, 148.0f + i * 38.0f, 19,
                                   i == 3 ? accent : white);
                }
                text::drawText("Si UPnP/NAT-PMP falla, abre el puerto TCP en el router.",
                               230.0f, 548.0f, 16, muted);
                text::drawText("CGNAT o NAT doble pueden impedir la apertura automatica.",
                               230.0f, 574.0f, 16, muted);
                text::drawText("A / B  VOLVER", 190.0f, 618.0f, 15, muted);
            } else {
                const std::string passwordText = !netplayUiPassword.empty()
                    ? std::string(netplayUiPassword.size(), '*')
                    : (netplayUiKeepPassword ? "(configurada)" : "(sin contrasena)");
                const std::string lastRoom = netplayRecentRooms.empty()
                    ? "(ninguna)" : netplayRecentRooms.front();
                if (netplayConfig.retronet) {
                    const std::string lastCode = netplayConfig.retronetRoomCode.empty()
                        ? std::string("(ninguna)") : netplayConfig.retronetRoomCode;
                    std::string rows[6] = {
                        "Usuario: " + (netplayUiUsername.empty() ? std::string("Invitado") : netplayUiUsername),
                        "Codigo de sala: " + netplayUiRoomCode,
                        "Contrasena: " + passwordText,
                        "Ultima sala: " + lastCode,
                        "Unirse",
                        "Volver"};
                    for (int i = 0; i < 6; ++i) {
                        const float y = 158.0f + i * 52.0f;
                        if (netplayUiRow == i) drawRoundRect(190.0f, y - 10.0f, 900.0f, 44.0f, 10.0f,
                                                            Color{245, 217, 127, 40});
                        text::drawText(rows[i].c_str(), 230.0f, y, 21, netplayUiRow == i ? white : muted);
                    }
                    text::drawText("Partida personalizada: usa el codigo que te compartio el host.",
                                   230.0f, 470.0f, 15, muted);
                    const std::string lobbyLine = "Lobby: " + netplayConfig.retronetLobby;
                    text::drawText(text::fitText(lobbyLine.c_str(), 13, 900.0f).c_str(),
                                   230.0f, 490.0f, 13, muted);
                } else {
                std::string rows[7] = {
                    "Usuario: " + (netplayUiUsername.empty() ? std::string("Invitado") : netplayUiUsername),
                    "IP / host: " + netplayUiHost,
                    "Puerto: " + netplayUiPort,
                    "Contrasena: " + passwordText,
                    "Ultima sala: " + lastRoom,
                    "Conectar",
                    "Volver"};
                for (int i = 0; i < 7; ++i) {
                    const float y = 158.0f + i * 52.0f;
                    if (netplayUiRow == i) drawRoundRect(190.0f, y - 10.0f, 900.0f, 44.0f, 10.0f,
                                                        Color{245, 217, 127, 40});
                    text::drawText(rows[i].c_str(), 230.0f, y, 21, netplayUiRow == i ? white : muted);
                }
                }
                text::drawText("A  EDITAR/ELEGIR    IZQ/DER  CAMBIAR    B  VOLVER",
                               190.0f, 618.0f, 15, muted);
            }
            if (!netplayUiStatus.empty()) {
                text::drawText(netplayUiStatus.c_str(), 230.0f, 590.0f, 17, accent);
            }
            if (netplayUiEditField >= 0) {
                drawRect(0.0f, 0.0f, 1280.0f, 720.0f, Color{0, 0, 0, 170});
                drawRoundRect(150.0f, 90.0f, 980.0f, 560.0f, 18.0f, panel);
                const bool kbRoomCode = netplayUiEditField == 0 && netplayConfig.retronet && netplayUiScreen == 2;
                const char *fieldLabel = netplayUiEditField == 0 ? (kbRoomCode ? "Codigo de sala" : "IP / host") :
                                         netplayUiEditField == 1 ? "Puerto" :
                                         netplayUiEditField == 2 ? "Contrasena" : "Usuario";
                text::drawText(fieldLabel, 190.0f, 114.0f, 24, white);
                const std::string value = netplayUiEditField == 0 ? (kbRoomCode ? netplayUiRoomCode : netplayUiHost) :
                                          netplayUiEditField == 1 ? netplayUiPort :
                                          netplayUiEditField == 2 ? netplayUiPassword :
                                                                    netplayUiUsername;
                text::drawText(value.empty() ? "_" : value.c_str(), 190.0f, 152.0f, 23, accent);
                const float keyW = 100.0f, keyH = 44.0f, gap = 10.0f;
                const float kbX = 190.0f, kbY = 196.0f;
                const int total = kNetplayKbCharsLen + 2;
                for (int i = 0; i < total; ++i) {
                    const int row = i / 6, col = i % 6;
                    const float x = kbX + col * (keyW + gap);
                    const float y = kbY + row * (keyH + gap);
                    drawRoundRect(x, y, keyW, keyH, 8.0f,
                                  i == netplayUiKeyCursor ? accent : cardPanel);
                    char single[2] = {0, 0};
                    const char *lbl;
                    if (i < kNetplayKbCharsLen) {
                        single[0] = kNetplayKbChars[i];
                        lbl = kNetplayKbChars[i] == ' ' ? "ESP" : single;
                    } else if (i == kNetplayKbCharsLen) {
                        lbl = "BORR";
                    } else {
                        lbl = "OK";
                    }
                    text::drawText(lbl, x + 14.0f, y + 12.0f, 16,
                                   i == netplayUiKeyCursor ? white : muted);
                }
                text::drawText("A  TECLA    B  BORRAR / SALIR    X  ACEPTAR    L  CANCELAR",
                               190.0f, 600.0f, 15, muted);
            }
        }
        if (!netplayUiBanner.empty() && !netplayUiOpen && !inGame) {
            drawRoundRect(190.0f, 636.0f, 900.0f, 40.0f, 10.0f, Color{20, 60, 35, 235});
            if (netplayCancelHoldActive) {
                const Uint32 heldMs = SDL_GetTicks() - netplayCancelHoldStart;
                const float progress = std::min(1.0f,
                    static_cast<float>(std::min<Uint32>(heldMs, 3000u)) / 3000.0f);
                if (progress > 0.0f) {
                    drawRoundRect(190.0f, 636.0f, 900.0f * progress, 40.0f, 10.0f,
                                  Color{245, 217, 127, 80});
                }
                const unsigned percent = static_cast<unsigned>(progress * 100.0f);
                char holdText[96];
                std::snprintf(holdText, sizeof(holdText),
                              "Cancelando partida online... %u%%", percent);
                text::drawText(holdText, 210.0f, 646.0f, 17, white);
            } else {
                text::drawText(netplayUiBanner.c_str(), 210.0f, 646.0f, 17, white);
            }
        }
        if (!netplayErrorBanner.empty()) {
            if (SDL_GetTicks() < netplayErrorUntil) {
                drawRoundRect(140.0f, 640.0f, 1000.0f, 48.0f, 10.0f,
                              Color{85, 25, 20, 240});
                text::drawText(("Netplay: " + netplayErrorBanner).c_str(),
                               160.0f, 652.0f, 18, white);
            } else {
                netplayErrorBanner.clear();
            }
        }
        if (!netplayNoticeBanner.empty()) {
            if (SDL_GetTicks() < netplayNoticeUntil) {
                drawRoundRect(140.0f, 588.0f, 1000.0f, 46.0f, 10.0f,
                              Color{20, 60, 35, 240});
                text::drawText(netplayNoticeBanner.c_str(),
                               160.0f, 600.0f, 18, white);
            } else {
                netplayNoticeBanner.clear();
            }
        }
#endif
        uiStage(UiStage::Present);
#ifdef RETROU_FBNEO
        const auto presentationStarted = SDL_GetPerformanceCounter();
#endif
        const auto uiPresentStarted = SDL_GetPerformanceCounter();
        endFrame();
        if (inGame && !coreMenu && !settingsOpen && !mapMode && !orderMode && !romOptionsOpen) {
            uiPerfTick(pendingUploadMs,
                       (SDL_GetPerformanceCounter() - uiPresentStarted) * 1000.0 /
                           SDL_GetPerformanceFrequency());
        } else {
            flushGameplayPerf();
        }
#ifdef RETROU_FBNEO
        if (inGame && !coreMenu) {
            const auto finished = SDL_GetPerformanceCounter();
            const double msPerTick = 1000.0 / SDL_GetPerformanceFrequency();
            core.noteFrontendFrame((finished - frontendFrameStarted) * msPerTick,
                                   (finished - presentationStarted) * msPerTick);
        }
#endif
        ++g_uiFrames;
#ifdef RETROU_N64_ENGINE
        if (n64FirstFrameAfterRestore) {
            bootLog("n64_first_frame_done");
            n64FirstFrameAfterRestore = false;
        }
#endif

    }

    uiStage(UiStage::Shutdown);
    flushGameplayPerf();
    artLoader.stop();
#ifdef RETROU_N64_ENGINE
    cheatPanel.stopDownloads();
#ifndef RETROU_N64_ENGINE
    retroCheatPanel.stopDownloads();
#endif
#endif
    stopAssetDownload();
    if (g_uiDevice) {
        SDL_PauseAudioDevice(g_uiDevice, 1);
        SDL_ClearQueuedAudio(g_uiDevice);
    }
    bootLog("main_exit_clean");
    bootLog("procui_shutdown_begin");
    uiWatchdog.stop();
    ProcUIShutdown();
    bootLog("procui_shutdown_end");
#ifdef RETROU_NETPLAY
    stopNetplay();
#endif
#ifndef RETROU_N64_ENGINE
    core.unload();
#endif
    shutdownUnicodeRomPaths();
    return 0;
}
