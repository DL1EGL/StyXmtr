#include "app/aux_cables.h"

#include <chrono>
#include <exception>
#include <thread>
#include <utility>

#include "base/log.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "plutotrx.audio";
// Over the network the answer of a waiting call would hold up the other calls of
// the session, so there the slot is asked at this interval without waiting.
constexpr auto kNetworkPoll = std::chrono::milliseconds(60);
constexpr auto kRetry = std::chrono::milliseconds(200);

AudioOut::Source sourceOf(RigClient& client, AuxTap& tap, std::size_t slot, bool network) {
    return [&client, &tap, slot, network](double timeoutS) {
        if (network) {
            std::this_thread::sleep_for(kNetworkPoll);
        }
        std::string pcm;
        try {
            const wire::Value answer = client.call("aux_read_audio", {wire::Value::integer(std::int64_t(slot)),
                                                                      wire::Value::number(network ? 0.0 : timeoutS)});
            if (answer.kind() == wire::Value::Kind::Bytes) {
                pcm = answer.asString();
            }
        } catch (const std::exception&) {
            // The connection is gone: silence until the user interface closes it.
            std::this_thread::sleep_for(kRetry);
        }
        tap.push(pcm);
        return pcm;
    };
}

} // namespace

void AuxCables::sync(RigClient& client, const Wanted& wanted, bool nullDevice, bool network) {
    // Close first: a cable may move from one receiver to another.
    for (std::size_t slot = 0; slot < kSlots; ++slot) {
        if (outputs_[slot] && outputs_[slot]->wantedDevice() != wanted[slot]) {
            close(slot);
        }
    }
    for (std::size_t slot = 0; slot < kSlots; ++slot) {
        if (outputs_[slot] || wanted[slot].empty()) {
            continue;
        }
        auto output = std::make_unique<AudioOut>(sourceOf(client, taps_[slot], slot, network), nullDevice,
                                                 network ? 300 : 120, network ? 1500 : 500, wanted[slot]);
        // Never on the system default instead: that is usually the speaker.
        output->setDeviceRequired(true);
        taps_[slot].setActive(true);
        try {
            output->start();
            outputs_[slot] = std::move(output);
        } catch (const std::exception& error) {
            taps_[slot].setActive(false);
            log::warning(kLog, "Memory-Receiver MR" + std::to_string(slot + 1) + ": " + error.what());
        }
    }
}

void AuxCables::close(std::size_t slot) {
    outputs_[slot].reset(); // joins the feed thread
    taps_[slot].setActive(false);
}

void AuxCables::stop() {
    for (std::size_t slot = 0; slot < kSlots; ++slot) {
        close(slot);
    }
}

} // namespace styxmtr::app
