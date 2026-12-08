// Lock between a stream thread (readRx/writeTx) and the channel switch
// (switchRxPort/switchTxPort), with priority for the switch.
//
// The stream thread holds the lock for a whole block and takes it again right
// afterwards. Without priority, the switch from another thread only got in after
// up to 1.7 s (seen in a log, RX1 -> RX2) and held the rig lock all that time:
// processing stalled, the audio dropped out. With priority the switch waits at
// most for the running block.
#pragma once

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

namespace styxmtr::device {

class SwitchGate {
public:
    // For one block of the stream thread: gives a waiting switch priority,
    // then the lock belongs to the block.
    std::unique_lock<std::timed_mutex> enterBlock() {
        while (wanted_.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return std::unique_lock<std::timed_mutex>(mutex_);
    }

    // For the switch: registers it and waits at most timeout for the lock.
    // owns_lock() tells whether it succeeded.
    std::unique_lock<std::timed_mutex> claim(std::chrono::milliseconds timeout) {
        wanted_ = true;
        std::unique_lock<std::timed_mutex> lock(mutex_, std::defer_lock);
        static_cast<void>(lock.try_lock_for(timeout));
        wanted_ = false;
        return lock;
    }

private:
    std::timed_mutex mutex_;
    std::atomic<bool> wanted_{false};
};

} // namespace styxmtr::device
