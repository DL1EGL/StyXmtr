// The memory receivers' audio outside the speaker: to a sound card of their own,
// normally a virtual audio cable, and to their TCI server (Settings > Darstellung >
// Memory-Receiver).
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "app/aux_feed.h"
#include "app/audio_out.h"
#include "app/rig_client.h"

namespace styxmtr::app {

// Per receiver one thread that fetches the audio and hands it to everyone who wants
// it, since the rig gives out every sample once. It runs as long as the receiver is on
// and somebody wants its audio, and knows nothing of the speaker: AF gain, AF Mute, the
// speaker button of the receiver and the data modes of the main receiver leave it alone.
// GUI thread only.
class AuxCables {
public:
    static constexpr std::size_t kSlots = AuxTaps::kSlots;
    struct Want {
        std::string device;  // sound card, empty = none
        bool listener = false; // the listener wants the audio
    };
    using Wanted = std::array<Want, kSlots>;
    // Gets every block of a slot in its reading thread; must not wait.
    using Listener = std::function<void(std::size_t slot, const std::string& pcm)>;

    ~AuxCables() { stop(); }

    // Before the first sync().
    void setListener(Listener listener) { listener_ = std::move(listener); }
    // Opens what is new, closes what is gone or changed, leaves the rest running.
    // `network`: larger reserve and polling, as for the speaker.
    void sync(RigClient& client, const Wanted& wanted, bool nullDevice, bool network);
    // Before the rig closes: the threads read from it.
    void stop();

    // For the speaker, which may play the same receiver.
    AuxTaps& taps() { return taps_; }
    // Null while the slot has no sound card.
    const AudioOut* output(std::size_t slot) const { return slots_.at(slot).output.get(); }
    // Whether the slot is being read here.
    bool reading(std::size_t slot) const { return slots_.at(slot).reader.joinable(); }

private:
    struct Slot {
        AuxTap cable; // to the output's feed thread
        std::unique_ptr<AudioOut> output;
        std::thread reader;
        std::atomic<bool> stopping{false};
    };

    void openOutput(std::size_t slot, const std::string& device, bool nullDevice, bool network);
    void closeOutput(Slot& slot);
    void startReader(RigClient& client, std::size_t slot, bool network);
    void stopReader(std::size_t slot);

    Listener listener_;
    AuxTaps taps_;
    std::array<Slot, kSlots> slots_;
};

} // namespace styxmtr::app
