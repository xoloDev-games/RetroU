#include "n64_session.hpp"

#include "n64_engine.h"
#include "n64_states.h"
#include "report.h"

#include <coreinit/codegen.h>
#include <coreinit/core.h>
#include <coreinit/time.h>
#include <sys/stat.h>
#include <algorithm>

N64Session::N64Session() = default;

void N64Session::applyRumbleSettings()
{
    for (int p = 0; p < 4; ++p) {
        const int allowed = rumbleAllowed_[p].load() ? 1 : 0;
        if (appliedRumble_[p] == allowed) continue;
        input_.setRumbleAllowed(p, allowed != 0);
        n64_engine_set_rumble(p, allowed);
        appliedRumble_[p] = allowed;
    }
}

N64Session::~N64Session()
{
    if (started_) {
        requestStop();
        join();
    }
}

bool N64Session::assign(int port, int device)
{
    if (started_ || port < 0 || port >= 4 || device < -1 || device > 4)
        return false;
    input_.assign(port, device);
    return true;
}

bool N64Session::setChannel(int slot, int channel)
{
    if (started_ || slot < 0 || slot >= 4 || channel < -1 || channel >= 4)
        return false;
    input_.setChannel(slot, channel);
    return true;
}

bool N64Session::setMap(int type, const input_map &map)
{
    if (type < 0 || type >= INPUT_TYPES) return false;
    if (started_) {
        if (!menuPaused_) return false;
        std::lock_guard<std::mutex> lock(mapMutex_);
        pendingMaps_[type] = map; pendingMapMask_ |= 1u << type;
        return true;
    }
    input_.setMap(type, map);
    return true;
}

void N64Session::setDevices(const std::array<int, 4> &devices)
{
    if (!started_ || !menuPaused_) return;
    std::lock_guard<std::mutex> lock(mapMutex_);
    pendingDevices_ = devices; devicesPending_ = true;
}

void N64Session::applyPendingMaps()
{
    std::lock_guard<std::mutex> lock(mapMutex_);
    for (int type = 0; type < INPUT_TYPES; ++type)
        if (pendingMapMask_ & (1u << type)) input_.setMap(type, pendingMaps_[type]);
    pendingMapMask_ = 0;
    if (devicesPending_) {
        input_.stopRumble();
        for (int port = 0; port < 4; ++port) input_.assign(port, pendingDevices_[port]);
        devicesPending_ = false;
    }
}

bool N64Session::start(const std::string &romPath, const std::string &mount)
{
    if (started_ || romPath.empty() || mount.empty() || !prepareN64Paths(mount, paths_)) return false;
    if (netplayOptions_.enabled) {
        if (!netplayOptions_.onlineSaveDir.empty()) {
            mkdir(netplayOptions_.onlineSaveDir.c_str(), 0777);
            paths_.saves = netplayOptions_.onlineSaveDir;
        }
        if (netplayOptions_.logPath.empty())
            netplayOptions_.logPath = paths_.logs + "/retrou_rpx.log";
        netplay_.configure(netplayOptions_);
        if (!netplay_.start(input_.assignedPortCount())) {
            netplay_.stop();
            return false;
        }
    }
    netplayLoadIssued_ = false;
    stateBusy_ = false; stateAwaiting_ = false;
    startupStage_ = 0;
    resumeCount_ = -1;
    romPath_ = romPath;
    pendingSave_ = pendingLoad_ = -1;
    stateResult_ = 0;
    stopRequested_ = false;
    menuPaused_ = false;
    menuRequest_ = 0;
    suppressConfirm_ = false;
    traceLastRaw_ = traceLastPort_ = 0;
    traceCount_ = 0;
    menuButtons_ = 0; menuDevice_ = -1; connectedDevices_ = 0; devicesPending_ = false;
    const uint32_t codegenCore = OSGetCodegenCore();
    if (!OSCreateThread(&thread_, threadMain, 0, this,
                        stack_ + sizeof(stack_), sizeof(stack_), 16,
                        static_cast<OSThreadAttributes>(1u << codegenCore)))
        return false;
    started_ = true;
    OSSetThreadName(&thread_, "RetroU64 CPU");
    resumeCount_ = OSResumeThread(&thread_);
    return true;
}

void N64Session::requestStop()
{
    if (!started_) return;
    if (netplayOptions_.enabled && netplay_.active()) {
        netplay_.requestStop();
        return;
    }
    stopRequested_ = true;
    menuPaused_ = false;
    n64_engine_request_stop();
}

bool N64Session::requestSave(int slot, const uint16_t *thumbnail)
{
    if (!started_ || slot < 0 || slot >= 4)
        return false;
    bool idle = false;
    if (!stateBusy_.compare_exchange_strong(idle, true)) return false;
    stateResult_ = 0;
    if (thumbnail) std::copy(thumbnail, thumbnail + pendingThumbnail_.size(),
                             pendingThumbnail_.begin());
    else pendingThumbnail_.fill(0);
    pendingSave_ = slot;
    return true;
}

bool N64Session::requestLoad(int slot)
{
    if (!started_ || slot < 0 || slot >= 4)
        return false;
    bool idle = false;
    if (!stateBusy_.compare_exchange_strong(idle, true)) return false;
    stateResult_ = 0;
    pendingLoad_ = slot;
    return true;
}

bool N64Session::readStateThumbnail(int slot, uint16_t *pixels) const
{
    return started_ && n64_states_read_thumb(slot, pixels) != 0;
}

bool N64Session::finished() const
{
    return started_ && OSIsThreadTerminated(const_cast<OSThread *>(&thread_));
}

int N64Session::join()
{
    if (!started_) return -1;
    int result = -1;
    OSJoinThread(&thread_, &result);
    started_ = false;
    if (netplayOptions_.enabled) netplay_.stop();
    input_.stopRumble();
    return result;
}

int N64Session::threadMain(int, void *argv)
{
    auto *session = static_cast<N64Session *>(argv);
    session->appliedRumble_.fill(-1);
    session->applyRumbleSettings();
    session->startupStage_ = 1;
    N64EngineHost host{};
    host.on_vi = onVi;
    host.on_rumble = onRumble;
    host.on_stage = onStage;
    host.user = session;
    const auto &paths = session->paths_;
    const N64EnginePaths enginePaths{paths.mount.c_str(), paths.config.c_str(), paths.saves.c_str(),
                                     paths.states.c_str(), paths.shaders.c_str(), paths.logs.c_str()};
    return n64_engine_play(session->romPath_.c_str(), &enginePaths, &host);
}

void N64Session::onStage(void *user, unsigned stage)
{
    static_cast<N64Session *>(user)->startupStage_ = stage;
}

void N64Session::processStateRequests()
{
    const int save = pendingSave_.exchange(-1);
    const int load = pendingLoad_.exchange(-1);
    if (save >= 0 || load >= 0) {
        const int queued = save >= 0 ? n64_states_request_save(save, pendingThumbnail_.data()) : n64_states_request_load(load);
        stateAwaiting_ = queued == 0;
        if (queued < 0) { stateResult_ = queued; stateBusy_ = false; }
    }
    // An old completed result must never acknowledge a newly queued request.
    if (stateAwaiting_) {
        const int result = n64_states_result();
        if (result) { stateAwaiting_ = false; stateBusy_ = false; stateResult_ = result; }
    }
}

int N64Session::onVi(void *user, unsigned vi, uint32_t ports[4])
{
    auto *session = static_cast<N64Session *>(user);
    session->applyRumbleSettings();
    uint32_t localPorts[4] = {0, 0, 0, 0};
    session->input_.poll(localPorts, session->suppressConfirm_);
    const uint32_t raw = session->input_.gamepadButtons();
#ifdef RETROU_PROFILE_AUTORUN
    if (!session->menuPaused_.load())
        n64_profile_mark_button((raw & VPAD_BUTTON_A) != 0);
#endif
    if (vi == 1 || (session->traceCount_ < 32 &&
        (raw != session->traceLastRaw_ || localPorts[0] != session->traceLastPort_))) {
        report_line("N64 input VI=%u raw=%08X port1=%08X paused=%d suppress=%d",
                    vi, raw, localPorts[0], session->menuPaused_.load(),
                    session->suppressConfirm_);
        if (vi != 1) ++session->traceCount_;
        session->traceLastRaw_ = raw;
        session->traceLastPort_ = localPorts[0];
    }
    const bool homePressed = session->input_.homePressed();
    if (session->suppressConfirm_ && !session->input_.menuConfirmHeld())
        session->suppressConfirm_ = false;
    session->input_.menuPressed(); // keep held buttons from becoming menu presses
    const bool netplayActive = session->netplayOptions_.enabled && session->netplay_.active();
    if (homePressed && !session->menuPaused_) {
        session->menuRequest_ = 1;
        session->menuPaused_ = true;
        session->input_.stopRumble();
        if (netplayActive) session->netplay_.menuPaused(true);
    }
    bool enteredMenu = false;
    if (session->menuPaused_) {
        enteredMenu = true;
        for (int port = 0; port < 4; ++port) ports[port] = 0;
        while (session->menuPaused_ && !session->stopRequested_) {
            session->applyRumbleSettings();
            session->applyPendingMaps();
            uint32_t menuPorts[4]{};
            session->input_.poll(menuPorts);
            for (int port = 0; port < 4; ++port) session->physical_[port] = session->input_.physicalSources(port);
            if (session->input_.homePressed()) session->menuButtons_.fetch_or(64);
            const auto buttons = session->input_.menuPressed();
            const int device = session->input_.pressedADevice();
            if (device >= 0) session->menuDevice_ = device;
            session->connectedDevices_ = session->input_.connectedDevices();
            for (int i = 0; i < 5; ++i) session->devicePhysical_[i] = session->input_.deviceSources(i);
            session->menuButtons_.fetch_or(buttons);
            if (netplayActive) {
                session->netplay_.pollPaused();
                if (session->netplay_.shouldStop() || session->netplay_.ended()) {
                    session->menuPaused_ = false;
                    break;
                }
            } else {
                session->processStateRequests();
                if (n64_states_save_pending() || n64_states_load_pending()) {
                    // Retain menuPaused while Not64 reaches its dispatcher/stop boundary.
                    return 0;
                }
            }
            OSSleepTicks(OSMillisecondsToTicks(16));
        }
        if (netplayActive) session->netplay_.menuPaused(false);
        if (session->stopRequested_) return 1;
        if (session->netplay_.ended() || session->netplay_.shouldStop()) return 1;
        if (enteredMenu) {
            // Only the VI that returns from the menu drops the dismissing input.
            session->suppressConfirm_ = session->input_.menuConfirmHeld();
            session->traceCount_ = 0;
            session->traceLastRaw_ = session->traceLastPort_ = 0;
            report_line("N64 input: menu reanudado; captura de 32 cambios activada");
            if (!netplayActive) {
                for (int port = 0; port < 4; ++port) ports[port] = 0;
                session->processStateRequests();
                return session->stopRequested_ ? 1 : 0;
            }
            // Online: el VI actual se procesa con la red ya reanudada.
            session->input_.poll(localPorts, session->suppressConfirm_);
        }
    }
    if (session->netplayOptions_.enabled && session->netplay_.active()) {
        if (session->netplayLoadIssued_) {
            session->netplayLoadIssued_ = false;
            session->netplay_.afterStateRestored();
        }
        const auto result = session->netplay_.onVi(ports, localPorts, vi);
        if (result == retrou::n64_netplay::ViResult::LoadState) {
            std::vector<uint8_t> state;
            if (session->netplay_.takePendingState(state) && !state.empty() &&
                n64_states_request_load_memory(state.data(),
                                               static_cast<unsigned>(state.size())) == 0) {
                session->netplayLoadIssued_ = true;
                return 0;
            }
            session->netplay_.requestStop();
            return 1;
        }
        if (result == retrou::n64_netplay::ViResult::Stop) return 1;
        if (session->netplay_.shouldStop() || session->netplay_.ended()) return 1;
        return session->stopRequested_ ? 1 : 0;
    }
    for (int port = 0; port < 4; ++port)
        ports[port] = (enteredMenu || session->menuPaused_) ? 0 : localPorts[port];
    session->processStateRequests();
    return session->stopRequested_ ? 1 : 0;
}

void N64Session::onRumble(void *user, int port, int enabled)
{
    auto *session = static_cast<N64Session *>(user);
    session->input_.rumble(port, enabled != 0 && !session->menuPaused_ && !session->stopRequested_);
}
