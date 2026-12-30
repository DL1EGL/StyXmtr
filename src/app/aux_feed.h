// The speaker's share of the memory receive windows (DESIGN.md K24).
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <mutex>
#include <string>
#include <utility>

#include "app/rig_client.h"
#include "wire/value.h"

namespace styxmtr::app {

// A copy of a slot's audio for one of its consumers while AuxCables reads the slot: the
// rig hands out every sample once. push() from the reading thread, take() or wait() from
// the consumer's. Holds nothing while inactive.
class AuxTap {
public:
    static constexpr std::size_t kMaxBytes = 48'000; // 0.5 s at 16 bit

    bool active() const { return active_; }
    void setActive(bool active) {
        std::lock_guard lock(mutex_);
        active_ = active;
        buffer_.clear();
    }
    void push(const std::string& pcm) {
        {
            std::lock_guard lock(mutex_);
            if (!active_) {
                return;
            }
            buffer_ += pcm;
            if (buffer_.size() > kMaxBytes) {
                buffer_.erase(0, buffer_.size() - kMaxBytes);
            }
        }
        arrived_.notify_one();
    }
    // Appends to `into` what came since the last call.
    void take(std::string& into) {
        std::lock_guard lock(mutex_);
        into += buffer_;
        buffer_.clear();
    }
    // The same for a consumer without a rhythm of its own: waits at most `timeoutS`.
    std::string wait(double timeoutS) {
        std::unique_lock lock(mutex_);
        arrived_.wait_for(lock, std::chrono::duration<double>(timeoutS), [this] { return !buffer_.empty(); });
        return std::exchange(buffer_, std::string());
    }

private:
    std::mutex mutex_;
    std::condition_variable arrived_;
    std::atomic<bool> active_{false};
    std::string buffer_;
};

struct AuxTaps {
    static constexpr std::size_t kSlots = 8; // as many as rig::AuxReceivers
    std::array<AuxTap, kSlots> slots;
    AuxTap& operator[](std::size_t slot) { return slots[slot]; }
};

// While a memory receive window is heard: the speaker gets its audio instead
// of the main receiver's, block by block in the same length. The auxiliary
// receiver keeps up to 2 s that nobody fetched; that backlog is dropped on
// switching over, then playback starts once one and a half blocks are there
// (again after running dry).
// Both come from the same IQ stream at 48 kHz, so the reserve stays.
// Feed thread of the speaker only.
class AuxFeed {
public:
    // `taps`: where the slots that AuxCables reads leave their audio.
    explicit AuxFeed(AuxTaps* taps = nullptr) : taps_(taps) {}

    std::string replace(RigClient& client, int slot, std::string pcm) {
        if (slot != slot_) {
            slot_ = slot;
            buffer_.clear();
            primed_ = false;
            if (slot >= 0) {
                fetch(client); // the backlog
                buffer_.clear();
            }
        }
        if (slot < 0 || pcm.empty()) {
            return pcm;
        }
        fetch(client);
        if (buffer_.size() > kMaxBytes) {
            buffer_.erase(0, buffer_.size() - kMaxBytes);
        }
        // The tap is filled in the rhythm of its reader: a larger reserve.
        const std::size_t reserve = pcm.size() * 3 / 2 + (tapped() ? kTapReserveBytes : 0);
        if (!primed_ && buffer_.size() < reserve) {
            std::fill(pcm.begin(), pcm.end(), '\0');
            return pcm;
        }
        primed_ = true;
        const std::size_t n = std::min(buffer_.size(), pcm.size());
        std::copy_n(buffer_.begin(), n, pcm.begin());
        std::fill(pcm.begin() + std::ptrdiff_t(n), pcm.end(), '\0');
        buffer_.erase(0, n);
        if (n < pcm.size()) {
            primed_ = false; // ran dry: build the reserve up again
        }
        return pcm;
    }

private:
    static constexpr std::size_t kMaxBytes = 48'000; // 0.5 s at 16 bit
    static constexpr std::size_t kTapReserveBytes = 9'600; // 0.1 s

    bool tapped() const {
        return taps_ != nullptr && slot_ >= 0 && std::size_t(slot_) < AuxTaps::kSlots &&
               (*taps_)[std::size_t(slot_)].active();
    }

    void fetch(RigClient& client) {
        if (tapped()) {
            (*taps_)[std::size_t(slot_)].take(buffer_);
            return;
        }
        try {
            const wire::Value pcm = client.call("aux_read_audio",
                                                {wire::Value::integer(slot_), wire::Value::number(0.0)});
            if (pcm.kind() == wire::Value::Kind::Bytes) {
                buffer_ += pcm.asString();
            }
        } catch (const std::exception&) {
            // Closed meanwhile or the connection is gone: silence until the
            // user interface switches back.
        }
    }

    AuxTaps* taps_;
    int slot_ = -1;
    std::string buffer_;
    bool primed_ = false;
};

} // namespace styxmtr::app
