#include "device/joint_ptt.h"

#include <exception>
#include <utility>

namespace styxmtr::device {

JointPtt::JointPtt(std::shared_ptr<PttSwitch> relays, bool borrowed, std::unique_ptr<PttSwitch> pin)
    : relays_(std::move(relays)), borrowed_(borrowed), pin_(std::move(pin)) {}

JointPtt::~JointPtt() {
    close();
}

void JointPtt::release() {
    std::exception_ptr failure;
    for (PttSwitch* part : {static_cast<PttSwitch*>(pin_.get()), relays_.get()}) {
        try {
            part->set(false);
        } catch (...) {
            if (!failure) {
                failure = std::current_exception();
            }
        }
    }
    if (failure) {
        std::rethrow_exception(failure);
    }
}

void JointPtt::set(bool keyed) {
    if (keyed) {
        key({});
    } else {
        release();
    }
}

bool JointPtt::key(const std::function<bool()>& wanted) {
    try {
        if (!relays_->key(wanted)) {
            return false;
        }
        pin_->set(true);
    } catch (...) {
        const std::exception_ptr why = std::current_exception();
        try {
            release();
        } catch (const std::exception&) {
            // The first error is the one that counts.
        }
        std::rethrow_exception(why);
    }
    // The pin answers over SSH, at worst after seconds: the PTT may be up again.
    if (wanted && !wanted()) {
        release();
        return false;
    }
    return true;
}

double JointPtt::leadS() const {
    return relays_->leadS();
}

void JointPtt::test(double seconds, const std::string& module) {
    relays_->test(seconds, module);
}

void JointPtt::setConnected(bool connected) {
    relays_->setConnected(connected);
}

std::optional<bool> JointPtt::keyedAtDevice() {
    const std::optional<bool> pin = pin_->keyedAtDevice();
    const std::optional<bool> relays = relays_->keyedAtDevice();
    if (pin.value_or(false) || relays.value_or(false)) {
        return true;
    }
    return pin && relays ? std::optional<bool>(false) : std::nullopt;
}

std::string JointPtt::describe() const {
    return pin_->describe() + " und " + relays_->describe();
}

void JointPtt::close() {
    pin_->close();
    if (!borrowed_) {
        relays_->close();
    }
}

} // namespace styxmtr::device
