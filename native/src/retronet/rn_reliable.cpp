#include "rn_reliable.hpp"

#include <algorithm>
#include <cstring>

namespace retrou {
namespace retronet {

ReliableEndpoint::ReliableEndpoint(const ReliableConfig &config) : config_(config) {
    if (config_.mtu < kReliableHeaderSize + 1) config_.mtu = kReliableHeaderSize + 1;
    if (config_.mtu > kMaxPayloadSize) config_.mtu = kMaxPayloadSize;
    if (config_.window < 1) config_.window = 1;
    if (config_.window > 32) config_.window = 32;
    if (config_.rtoMs < 20) config_.rtoMs = 20;
    if (config_.maxRtoMs < config_.rtoMs) config_.maxRtoMs = config_.rtoMs;
    if (config_.maxMessageSize < 1) config_.maxMessageSize = 1;
    if (config_.maxQueuedFragments < 1) config_.maxQueuedFragments = 1;
}

void ReliableEndpoint::setSendCallback(SendCallback callback) {
    send_ = std::move(callback);
}

int ReliableEndpoint::rtoFor(uint32_t retries) const {
    const uint32_t shift = std::min<uint32_t>(retries, 4);
    int64_t value = int64_t(config_.rtoMs) << shift;
    if (value > config_.maxRtoMs) value = config_.maxRtoMs;
    return int(value);
}

bool ReliableEndpoint::sendMessage(const uint8_t *data, size_t len) {
    if (len > config_.maxMessageSize) return false;
    if (len > 0 && !data) return false;
    const size_t maxFragment = config_.mtu - kReliableHeaderSize;
    const size_t fragmentCount = (len == 0) ? 1 : (len + maxFragment - 1) / maxFragment;
    if (out_.size() + fragmentCount > config_.maxQueuedFragments) return false;

    size_t offset = 0;
    for (size_t i = 0; i < fragmentCount; ++i) {
        OutFragment fragment;
        fragment.seq = nextSeq_++;
        const size_t remaining = len - offset;
        const size_t chunk = std::min(remaining, maxFragment);
        fragment.payload.assign(data + offset, data + offset + chunk);
        offset += chunk;
        if (i == 0) fragment.flags |= kReliableFlagFirst;
        if (i + 1 == fragmentCount) fragment.flags |= kReliableFlagLast;
        out_.push_back(std::move(fragment));
    }
    stats_.messagesQueued += 1;
    return true;
}

void ReliableEndpoint::buildDataPacket(const OutFragment &fragment, uint64_t nowMs, bool isRetransmit) {
    std::vector<uint8_t> datagram(kReliableHeaderSize + fragment.payload.size(), 0);
    datagram[0] = kReliableVersion;
    datagram[1] = kReliableTypeData;
    datagram[2] = fragment.flags;
    writeU32(datagram.data() + 4, fragment.seq);
    writeU32(datagram.data() + 8, ackSeq_);
    writeU32(datagram.data() + 12, ackBits_);
    if (!fragment.payload.empty()) {
        std::memcpy(datagram.data() + kReliableHeaderSize, fragment.payload.data(), fragment.payload.size());
    }
    if (send_) send_(datagram.data(), datagram.size());
    stats_.datagramsSent += 1;
    if (isRetransmit) stats_.retransmits += 1;
    (void)nowMs;
}

void ReliableEndpoint::sendAckOnly() {
    uint8_t datagram[kReliableHeaderSize] = {};
    datagram[0] = kReliableVersion;
    datagram[1] = kReliableTypeAck;
    writeU32(datagram + 8, ackSeq_);
    writeU32(datagram + 12, ackBits_);
    if (send_) send_(datagram, sizeof(datagram));
    stats_.datagramsSent += 1;
}

void ReliableEndpoint::processAck(uint32_t ackSeq, uint32_t ackBits) {
    if (ackSeq == 0) return;
    for (auto it = out_.begin(); it != out_.end();) {
        bool acked = it->seq <= ackSeq;
        if (!acked && it->seq > ackSeq) {
            const uint32_t delta = it->seq - ackSeq - 1;
            if (delta < 32) acked = ((ackBits >> delta) & 1u) != 0;
        }
        if (acked) {
            if (it->sent && sentCount_ > 0) sentCount_ -= 1;
            it = out_.erase(it);
        } else {
            ++it;
        }
    }
}

void ReliableEndpoint::deliverFragment(uint8_t flags, const std::vector<uint8_t> &payload) {
    const bool first = (flags & kReliableFlagFirst) != 0;
    const bool last = (flags & kReliableFlagLast) != 0;

    if (first) {
        if (reassemblyActive_) stats_.dropped += 1; /* mensaje anterior incompleto */
        reassembly_.clear();
        reassemblyActive_ = true;
    }
    if (!reassemblyActive_) {
        stats_.dropped += 1; /* fragmento huerfano */
        return;
    }
    if (reassembly_.size() + payload.size() > config_.maxMessageSize) {
        stats_.dropped += 1;
        reassembly_.clear();
        reassemblyActive_ = false;
        return;
    }
    reassembly_.insert(reassembly_.end(), payload.begin(), payload.end());
    if (last) {
        delivered_.push_back(std::move(reassembly_));
        reassembly_.clear();
        reassemblyActive_ = false;
        stats_.messagesDelivered += 1;
    }
}

void ReliableEndpoint::onDatagram(const uint8_t *data, size_t len) {
    stats_.datagramsReceived += 1;
    if (!data || len < kReliableHeaderSize || len > config_.mtu) {
        stats_.dropped += 1;
        return;
    }
    if (data[0] != kReliableVersion) {
        stats_.dropped += 1;
        return;
    }
    const uint8_t type = data[1];
    const uint32_t ackSeq = readU32(data + 8);
    const uint32_t ackBits = readU32(data + 12);

    if (type == kReliableTypeAck) {
        if (len != kReliableHeaderSize) {
            stats_.dropped += 1;
            return;
        }
        processAck(ackSeq, ackBits);
        return;
    }
    if (type != kReliableTypeData) {
        stats_.dropped += 1;
        return;
    }

    processAck(ackSeq, ackBits);

    const uint8_t flags = data[2];
    const uint32_t seq = readU32(data + 4);
    if (seq == 0) {
        stats_.dropped += 1;
        return;
    }
    if (seq <= ackSeq_) {
        stats_.duplicates += 1;
        ackDirty_ = true;
        return;
    }
    const uint32_t delta = seq - ackSeq_ - 1;
    if (delta >= 32) {
        stats_.dropped += 1; /* fuera de la ventana del bitmap */
        return;
    }
    if ((ackBits_ >> delta) & 1u) {
        stats_.duplicates += 1;
        ackDirty_ = true;
        return;
    }
    if (delta > 0) stats_.outOfOrder += 1;

    ackBits_ |= (1u << delta);
    StoredFragment stored;
    stored.flags = flags;
    stored.payload.assign(data + kReliableHeaderSize, data + len);
    stored_.emplace(seq, std::move(stored));
    ackDirty_ = true;

    /* Entregar en orden todos los fragmentos contiguos disponibles. */
    for (;;) {
        const uint32_t next = ackSeq_ + 1;
        auto it = stored_.find(next);
        if (it == stored_.end()) break;
        StoredFragment fragment = std::move(it->second);
        stored_.erase(it);
        ackSeq_ = next;
        ackBits_ >>= 1;
        deliverFragment(fragment.flags, fragment.payload);
    }
}

void ReliableEndpoint::update(uint64_t nowMs) {
    bool sentData = false;
    for (OutFragment &fragment : out_) {
        if (!fragment.sent) {
            if (sentCount_ >= config_.window) break;
            fragment.sent = true;
            fragment.lastSentMs = nowMs;
            fragment.retries = 0;
            sentCount_ += 1;
            buildDataPacket(fragment, nowMs, false);
            sentData = true;
        } else if (nowMs >= fragment.lastSentMs + uint64_t(rtoFor(fragment.retries))) {
            fragment.lastSentMs = nowMs;
            fragment.retries += 1;
            buildDataPacket(fragment, nowMs, true);
            sentData = true;
        }
    }
    if (sentData) ackDirty_ = false; /* el ultimo DATA ya llevo el ACK actual */
    if (ackDirty_) {
        sendAckOnly();
        ackDirty_ = false;
    }
}

bool ReliableEndpoint::pollMessage(std::vector<uint8_t> &out) {
    if (delivered_.empty()) return false;
    out = std::move(delivered_.front());
    delivered_.pop_front();
    return true;
}

} /* namespace retronet */
} /* namespace retrou */
