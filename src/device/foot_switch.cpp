#include "device/foot_switch.h"

#include <utility>

namespace styxmtr::device {

FootSwitchLogic::FootSwitchLogic(std::function<bool(bool)> setPtt, std::function<bool()> tx)
    : setPtt_(std::move(setPtt)), tx_(std::move(tx)) {}

void FootSwitchLogic::setMode(Mode mode) {
    if (mode != mode_) {
        mode_ = mode;
        release();
    }
}

void FootSwitchLogic::setInverted(bool inverted) {
    if (inverted != inverted_) {
        inverted_ = inverted;
        release();
    }
}

void FootSwitchLogic::release() {
    armed_ = false;
    pressed_ = false;
    stable_.reset();
    candidate_.reset();
    unkey();
}

void FootSwitchLogic::unkey() {
    if (keyed_) {
        keyed_ = false;
        setPtt_(false);
    }
}

void FootSwitchLogic::update(std::optional<bool> line, Clock::time_point now) {
    if (!line) {
        if (present_) {
            present_ = false;
            release();
        }
        return;
    }
    if (!present_) {
        present_ = true;
        armed_ = false;
        stable_.reset();
        candidate_.reset();
    }
    const bool down = *line != inverted_;
    if (candidate_ != down) {
        candidate_ = down;
        candidateSince_ = now;
    } else if (now - candidateSince_ >= kDebounce && stable_ != down) {
        stable_ = down;
        pressed_ = down;
        if (!armed_) {
            armed_ = !down; // released first, then the next press counts
        } else {
            edge(down, now);
        }
    }
    if (keyed_ && maxKeyed_.count() > 0 && now - keyedSince_ >= maxKeyed_) {
        unkey();
        timedOut_ = true;
    }
}

void FootSwitchLogic::edge(bool down, Clock::time_point now) {
    if (mode_ == Mode::Hold) {
        if (down) {
            timedOut_ = false;
            if (setPtt_(true)) {
                keyed_ = true;
                keyedSince_ = now;
            }
        } else {
            unkey();
        }
        return;
    }
    if (!down) {
        return;
    }
    // Latching: judged by the rig, not by our own flag.
    if (tx_()) {
        keyed_ = false;
        setPtt_(false);
    } else if (setPtt_(true)) {
        keyed_ = true;
        keyedSince_ = now;
        timedOut_ = false;
    }
}

} // namespace styxmtr::device
