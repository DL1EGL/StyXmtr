// The memory receivers' own audio outputs: each receiver may have a sound card
// of its own, normally a virtual audio cable to another program (Settings >
// Darstellung > Memory-Receiver).
#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string>

#include "app/aux_feed.h"
#include "app/audio_out.h"
#include "app/rig_client.h"

namespace styxmtr::app {

// One AudioOut per receiver with a cable. It runs as long as the receiver is on
// and knows nothing of the speaker: AF gain, AF Mute, the speaker button of the
// receiver and the data modes of the main receiver leave it alone.
// GUI thread only.
class AuxCables {
public:
    static constexpr std::size_t kSlots = AuxTaps::kSlots;
    using Wanted = std::array<std::string, kSlots>; // sound card per slot, empty = none

    ~AuxCables() { stop(); }

    // Opens what is new, closes what is gone or changed, leaves the rest running.
    // `network`: larger reserve and polling, as for the speaker.
    void sync(RigClient& client, const Wanted& wanted, bool nullDevice, bool network);
    // Before the rig closes: the feed threads read from it.
    void stop();

    // For the speaker, which may play the same receiver.
    AuxTaps& taps() { return taps_; }
    // Null while the slot has no output.
    const AudioOut* output(std::size_t slot) const { return outputs_.at(slot).get(); }

private:
    void close(std::size_t slot);

    AuxTaps taps_;
    std::array<std::unique_ptr<AudioOut>, kSlots> outputs_;
};

} // namespace styxmtr::app
