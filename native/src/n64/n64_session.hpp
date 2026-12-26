#pragma once

#include "n64_input.hpp"
#include "n64_data_paths.hpp"
#include "n64_netplay.hpp"

#include <atomic>
#include <array>
#include <coreinit/thread.h>
#include <cstdint>
#include <string>
#include <mutex>

// The RetroU frontend keeps ProcUI on its main thread while the N64 engine
// owns GX2 on its graphics thread. Call start only after releasing RetroU GX2.
class N64Session {
public:
    N64Session();
    ~N64Session();

    N64Session(const N64Session &) = delete;
    N64Session &operator=(const N64Session &) = delete;

    // Configure ports before start; the input bridge polls hot-plug on each VI.
    bool assign(int port, int device);
    bool setChannel(int slot, int channel);
    bool setMap(int type, const input_map &map);
    bool start(const std::string &romPath, const std::string &root);
    void requestStop();
    void configureNetplay(const retrou::n64_netplay::Options &options) { netplayOptions_ = options; }
    bool netplayActive() const { return netplay_.active(); }
    bool netplayHost() const { return netplay_.isHost(); }
    bool netplayEnded() const { return netplay_.ended(); }
    bool netplayReturnToLibrary() const { return netplay_.returnToLibrary(); }
    bool netplayKicked() const { return netplay_.wasKicked(); }
    std::string netplayEndMessage() const { return netplay_.endMessage(); }
    std::string netplayInviteText() const { return netplay_.inviteText(); }
    std::string netplayStatusLine() const { return netplay_.statusLine(); }
    std::vector<std::pair<int, std::string>> netplayPeerList() const { return netplay_.peerList(); }
    void netplayKick(int peer) { netplay_.requestKick(peer); }
    void netplayCloseRoom() { netplay_.requestCloseRoom(); }
    void netplayLeaveRoom() { netplay_.requestLeaveRoom(); }
    void netplayRequestStop() { netplay_.requestStop(); }
    void netplayUpdateNetworkInfo(const std::string &localIp, const std::string &publicIp, int externalPort)
    {
        netplay_.setNetworkInfo(localIp, publicIp, externalPort);
    }
    uint32_t physicalSources(int port) const { return port >= 0 && port < 4 ? physical_[port].load() : 0; }
    void setRumbleSettings(const std::array<bool, 4> &allowed) {
        for (unsigned p = 0; p < 4; ++p) rumbleAllowed_[p].store(allowed[p]);
    }
    int takeMenuRequest() { return menuRequest_.exchange(0); } // 0: none; 1..5: device
    uint32_t takeMenuButtons() { return menuButtons_.exchange(0); }
    int takeMenuDevice() { return menuDevice_.exchange(-1); }
    unsigned connectedDevices() const { return connectedDevices_.load(); }
    uint32_t deviceSources(int device) const { return device >= 0 && device < 5 ? devicePhysical_[device].load() : 0; }
    void setDevices(const std::array<int, 4> &devices);
    bool menuPaused() const { return menuPaused_.load(); }
    void resumeMenu() { menuPaused_ = false; }
    bool requestSave(int slot, const uint16_t *thumbnail);
    bool requestLoad(int slot);
    unsigned startupStage() const { return startupStage_.load(); }
    int resumeCount() const { return resumeCount_; }
    bool finished() const;
    int join();
    int stateResult() const { return stateResult_.load(); }
    bool readStateThumbnail(int slot, uint16_t *pixels) const;

private:
    static int threadMain(int argc, void *argv);
    static int onVi(void *user, unsigned vi, uint32_t ports[4]);
    static void onRumble(void *user, int port, int enabled);

    static void onStage(void *user, unsigned stage);
    std::atomic<unsigned> startupStage_{0};
    int resumeCount_ = -1;
    N64InputBridge input_;
    std::array<std::atomic<uint32_t>, 4> physical_{};
    std::array<std::atomic<uint32_t>, 5> devicePhysical_{};
    std::atomic<int> menuDevice_{-1};
    std::atomic<unsigned> connectedDevices_{0};
    std::array<int, 4> pendingDevices_{};
    bool devicesPending_ = false;
    std::mutex mapMutex_;
    std::array<input_map, INPUT_TYPES> pendingMaps_{};
    unsigned pendingMapMask_ = 0;
    void applyPendingMaps();
    std::array<std::atomic<bool>, 4> rumbleAllowed_{};
    std::array<int, 4> appliedRumble_{{-1, -1, -1, -1}};
    void applyRumbleSettings();
    OSThread thread_{};
    alignas(16) uint8_t stack_[1024 * 1024]{};
    std::string romPath_;
    N64DataPaths paths_;
    std::atomic<int> pendingSave_{-1};
    std::array<uint16_t, 160 * 120> pendingThumbnail_{};
    std::atomic<int> pendingLoad_{-1};
    std::atomic<int> stateResult_{0};
    std::atomic<bool> stateBusy_{false};
    bool stateAwaiting_ = false; // emulation thread only
    void processStateRequests();
    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> menuPaused_{false};
    std::atomic<int> menuRequest_{0};
    bool suppressConfirm_ = false;
    uint32_t traceLastRaw_ = 0;
    uint32_t traceLastPort_ = 0;
    int traceCount_ = 0;
    std::atomic<uint32_t> menuButtons_{0};
    bool started_ = false;
    retrou::n64_netplay::Options netplayOptions_;
    retrou::n64_netplay::Session netplay_;
    bool netplayLoadIssued_ = false;
};
