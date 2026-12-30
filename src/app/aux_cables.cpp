#include "app/aux_cables.h"

#include <chrono>
#include <exception>
#include <utility>

#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "plutotrx.audio";
// Over the network the answer of a waiting call would hold up the other calls of
// the session, so there the slot is asked at this interval without waiting.
constexpr auto kNetworkPoll = std::chrono::milliseconds(60);
constexpr auto kRetry = std::chrono::milliseconds(200);
constexpr double kWaitS = 0.1;

} // namespace

void AuxCables::sync(RigClient& client, const Wanted& wanted, bool nullDevice, bool network) {
    // Close first: a cable may move from one receiver to another.
    for (std::size_t i = 0; i < kSlots; ++i) {
        if (slots_[i].output && slots_[i].output->wantedDevice() != wanted[i].device) {
            closeOutput(slots_[i]);
        }
    }
    for (std::size_t i = 0; i < kSlots; ++i) {
        if (!slots_[i].output && !wanted[i].device.empty()) {
            openOutput(i, wanted[i].device, nullDevice, network);
        }
        const bool needed = slots_[i].output || wanted[i].listener;
        if (needed && !reading(i)) {
            startReader(client, i, network);
        } else if (!needed && reading(i)) {
            stopReader(i);
        }
    }
}

void AuxCables::openOutput(std::size_t index, const std::string& device, bool nullDevice, bool network) {
    Slot& slot = slots_[index];
    AudioOut::Source source = [&cable = slot.cable](double timeoutS) { return cable.wait(timeoutS); };
    auto output = std::make_unique<AudioOut>(std::move(source), nullDevice, network ? 300 : 120, network ? 1500 : 500,
                                             device);
    // Never on the system default instead: that is usually the speaker.
    output->setDeviceRequired(true);
    slot.cable.setActive(true);
    try {
        output->start();
        slot.output = std::move(output);
    } catch (const std::exception& error) {
        slot.cable.setActive(false);
        log::warning(kLog, "Memory-Receiver MR" + std::to_string(index + 1) + ": " + error.what());
    }
}

void AuxCables::closeOutput(Slot& slot) {
    slot.output.reset(); // joins the feed thread
    slot.cable.setActive(false);
}

void AuxCables::startReader(RigClient& client, std::size_t index, bool network) {
    Slot& slot = slots_[index];
    slot.stopping = false;
    taps_[index].setActive(true);
    slot.reader = std::thread([this, &client, &slot, index, network] {
        threads::nameCurrentThread("plutotrx-mr");
        threads::setPriority(threads::Priority::Stream);
        while (!slot.stopping) {
            if (network) {
                std::this_thread::sleep_for(kNetworkPoll);
            }
            std::string pcm;
            try {
                const wire::Value answer = client.call("aux_read_audio", {wire::Value::integer(std::int64_t(index)),
                                                                          wire::Value::number(network ? 0.0 : kWaitS)});
                if (answer.kind() == wire::Value::Kind::Bytes) {
                    pcm = answer.asString();
                }
            } catch (const std::exception&) {
                // The connection is gone: silence until the user interface closes it.
                std::this_thread::sleep_for(kRetry);
            }
            if (pcm.empty()) {
                continue;
            }
            taps_[index].push(pcm);
            slot.cable.push(pcm);
            if (listener_) {
                listener_(index, pcm);
            }
        }
    });
}

void AuxCables::stopReader(std::size_t index) {
    slots_[index].stopping = true;
    if (slots_[index].reader.joinable()) {
        slots_[index].reader.join();
    }
    taps_[index].setActive(false);
}

void AuxCables::stop() {
    for (std::size_t i = 0; i < kSlots; ++i) {
        closeOutput(slots_[i]);
        stopReader(i);
    }
}

} // namespace styxmtr::app
