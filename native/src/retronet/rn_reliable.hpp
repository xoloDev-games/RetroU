/*
 * rn_reliable.hpp - Capa fiable ordenada sobre los DATA de RetroNet.
 *
 * Cada mensaje de aplicacion se trocea en fragmentos (uno o varios por
 * datagrama RN DATA). Cabecera de 16 bytes big-endian:
 *   0 version=1 | 1 type (1=DATA, 2=ACK) | 2 flags (bit0 FIRST, bit1 LAST) | 3 reservado
 *   4..7 seq (fragmento) | 8..11 ackSeq | 12..15 ackBits
 * ACK acumulativo + bitmap de 32 bits; los DATA llevan ACK piggyback.
 * Reenvio con RTO exponencial acotado. Sin dependencias de sockets (testeable).
 */

#ifndef RETROU_RETRONET_RELIABLE_HPP
#define RETROU_RETRONET_RELIABLE_HPP

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <vector>

#include "rn_protocol.hpp"

namespace retrou {
namespace retronet {

constexpr size_t kReliableHeaderSize = 16;
constexpr uint8_t kReliableVersion = 1;
constexpr uint8_t kReliableTypeData = 1;
constexpr uint8_t kReliableTypeAck = 2;
constexpr uint8_t kReliableFlagFirst = 0x01;
constexpr uint8_t kReliableFlagLast = 0x02;

struct ReliableConfig {
    /* Tamano maximo del datagrama fiable completo (cabecera + payload), <= kMaxPayloadSize. */
    size_t mtu = 1200;
    /* Fragmentos en vuelo sin confirmar (1..32; el bitmap de ACK cubre 32). */
    size_t window = 32;
    int rtoMs = 200;
    int maxRtoMs = 1000;
    size_t maxMessageSize = 256 * 1024;
    size_t maxQueuedFragments = 256;
};

struct ReliableStats {
    uint64_t datagramsSent = 0;
    uint64_t retransmits = 0;
    uint64_t datagramsReceived = 0;
    uint64_t duplicates = 0;
    uint64_t outOfOrder = 0;
    uint64_t dropped = 0;
    uint64_t messagesQueued = 0;
    uint64_t messagesDelivered = 0;
};

class ReliableEndpoint {
public:
    using SendCallback = std::function<void(const uint8_t *data, size_t len)>;

    explicit ReliableEndpoint(const ReliableConfig &config = ReliableConfig());

    void setSendCallback(SendCallback callback);
    bool sendMessage(const uint8_t *data, size_t len);
    void onDatagram(const uint8_t *data, size_t len);
    void update(uint64_t nowMs);
    bool pollMessage(std::vector<uint8_t> &out);

    size_t inflightCount() const { return sentCount_; }
    size_t queuedOutgoing() const { return out_.size(); }
    size_t pendingMessages() const { return delivered_.size(); }
    const ReliableStats &stats() const { return stats_; }
    const ReliableConfig &config() const { return config_; }

private:
    struct OutFragment {
        uint32_t seq = 0;
        uint8_t flags = 0;
        std::vector<uint8_t> payload;
        bool sent = false;
        uint64_t lastSentMs = 0;
        uint32_t retries = 0;
    };
    struct StoredFragment {
        uint8_t flags = 0;
        std::vector<uint8_t> payload;
    };

    void buildDataPacket(const OutFragment &fragment, uint64_t nowMs, bool isRetransmit);
    void sendAckOnly();
    void processAck(uint32_t ackSeq, uint32_t ackBits);
    void deliverFragment(uint8_t flags, const std::vector<uint8_t> &payload);
    int rtoFor(uint32_t retries) const;

    ReliableConfig config_;
    SendCallback send_;
    uint32_t nextSeq_ = 1;
    std::deque<OutFragment> out_;
    size_t sentCount_ = 0;

    uint32_t ackSeq_ = 0;
    uint32_t ackBits_ = 0;
    bool ackDirty_ = false;
    std::map<uint32_t, StoredFragment> stored_;

    bool reassemblyActive_ = false;
    std::vector<uint8_t> reassembly_;
    std::deque<std::vector<uint8_t>> delivered_;
    ReliableStats stats_;
};

} /* namespace retronet */
} /* namespace retrou */

#endif /* RETROU_RETRONET_RELIABLE_HPP */
