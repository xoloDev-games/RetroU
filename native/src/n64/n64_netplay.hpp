#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "netplay_multi_session.hpp"
#include "netplay_room.hpp"

namespace retrou {
namespace n64_netplay {

struct Options {
    bool enabled = false;
    bool host = true;
    std::string hostIp;
    int port = 54321;
    std::string username = "Invitado";
    bool hasPassword = false;
    std::string password;
    uint8_t fingerprint[16] = {};
    uint8_t auth[32] = {};
    int maxPlayers = 4;
    int localPorts = 1;
    std::string onlineSaveDir;
    std::string localIp;
    std::string publicIp;
    int externalPort = 0;
    std::string logPath;
};

enum class ViResult { Play, LoadState, Stop };

class Session {
public:
    void configure(const Options &options);
    bool start(int localPorts);
    void stop();

    bool active() const { return active_.load(); }
    bool isHost() const { return host_; }
    bool shouldStop() const { return stopEngine_.load(); }
    bool ended() const { return ended_.load(); }
    bool returnToLibrary() const { return returnToLibrary_.load(); }
    bool wasKicked() const { return kicked_.load(); }
    std::string endMessage() const;
    std::string inviteText() const;
    std::string statusLine() const;
    std::vector<std::pair<int, std::string>> peerList() const;
    void requestKick(int peer);
    void requestCloseRoom();
    void requestLeaveRoom();
    void requestStop();
    void setNetworkInfo(const std::string &localIp, const std::string &publicIp, int externalPort);

    ViResult onVi(uint32_t ports[4], const uint32_t localPorts[4], uint32_t vi);
    void afterStateRestored();
    bool takePendingState(std::vector<uint8_t> &out);
    void menuPaused(bool paused);
    void pollPaused();

private:
    void logLine(const std::string &line);
    void setEnded(const std::string &message, bool kick = false, bool stopEngine = true);
    void clearState();
    bool localSlotList(std::vector<int> &out) const;
    int ownedCount(uint8_t peer) const;
    bool rebalance(int newPeer, uint8_t *newMaskOut);
    bool handleHostPauseWait();
    void processHostMessages();
    void processGuestMessages();
    void refreshStatus();
    ViResult hostOnVi(uint32_t ports[4], const uint32_t localPorts[4]);
    ViResult guestOnVi(uint32_t ports[4], const uint32_t localPorts[4]);
    bool hostSyncWait(uint8_t peer);
    void removePeer(uint8_t peer, const char *reason);
    void noteRemap();

    Options opt_;
    std::string logPath_;
    retrou::netplay_multi_session::Session session_;
    bool host_ = false;
    bool configured_ = false;
    bool networkStarted_ = false;
    bool socketAcquired_ = false;
    std::atomic<bool> active_{false};
    std::atomic<bool> ended_{false};
    std::atomic<bool> returnToLibrary_{false};
    std::atomic<bool> kicked_{false};
    std::atomic<bool> stopEngine_{false};
    std::atomic<bool> closeRequested_{false};
    std::atomic<bool> leaveRequested_{false};
    std::atomic<int> pendingKick_{-1};
    mutable std::mutex mutex_;
    std::string endMessage_;
    std::string inviteText_;
    std::string statusLine_;
    std::vector<std::pair<int, std::string>> peerLabels_;

    int maxPlayers_ = 4;
    int delay_ = 3;
    int localPorts_ = 1;
    uint8_t owners_[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    bool peerKnown_[6] = {false, false, false, false, false, false};
    int peerPorts_[6] = {0, 0, 0, 0, 0, 0};
    int spectatorPeer_ = -1;
    std::string peerNames_[6];
    std::vector<int> localSlots_;
    uint32_t frame_ = 0;
    bool guestWelcome_ = false;
    bool guestReady_ = false;
    bool guestStateRequested_ = false;
    uint32_t guestStateFrame_ = 0;
    std::vector<uint8_t> pendingState_;
    std::map<uint32_t, std::array<uint32_t, 6>> hostLocal_;
    std::map<uint32_t, std::array<uint32_t, 6>> guestInputs_;
    std::map<uint32_t, uint8_t> guestSeen_;
    std::map<uint8_t, uint32_t> guestJoinFrame_;
    std::map<uint32_t, uint32_t> localHashes_;
    std::map<uint32_t, uint32_t> remoteHashes_;
    bool syncing_ = false;
    uint8_t syncPeer_ = 0;
    std::deque<uint8_t> syncQueue_;
    bool capturePending_ = false;
    uint32_t syncFrame_ = 0;
    std::vector<uint8_t> syncData_;
    std::vector<uint8_t> captureBuffer_;
    size_t syncOffset_ = 0;
    bool syncStartSent_ = false;
    bool syncEndSent_ = false;
    uint32_t syncStartTick_ = 0;
    bool menuPaused_ = false;
    bool localPausedSent_ = false;
    std::set<uint8_t> remotePausedPeers_;
    bool hostPausedByGuest_ = false;
    bool guestPausedByHost_ = false;
    int lastSentPorts_ = -1;
};

} // namespace n64_netplay
} // namespace retrou
