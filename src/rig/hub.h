// One rig, many views: StyXmtr holds the device and
// opens its port, LogRunner connects to it (process = "net").
//
// To its client, every view is an entirely ordinary rig. Underneath
// there is a single real rig; the views share it like this:
//
// - Waterfall: every view receives every pass in its own sink.
// - Audio: every view opens its own reader (PlutoRig keeps one buffer per
//   reader), none takes anything away from another.
// - PTT: whoever pressed it last owns it. Releasing, the emergency stop
//   of a silent wire protocol connection and the end of a session only take
//   effect for the owner: a session that leaves does not take the PTT from another.
//   TX audio from views that do not own the PTT is dropped while
//   someone else is transmitting; otherwise two microphones would mix.
// - Every view opens (on the real rig it has no effect if it is
//   already open); only the first one (the application's) closes.
#pragma once

#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "rig/rig.h"

namespace styxmtr::rig {

class RigHub : public std::enable_shared_from_this<RigHub> {
public:
    // The real rig is created here, with the sink that distributes to everyone.
    static std::shared_ptr<RigHub> create(const wire::Value& config, bool allowTx, bool forceFake = false);

    // One view. `primary`: the application's view; only it closes the device.
    // `allowTx`: whether this view may key the transmitter (allow_tx of its client).
    std::shared_ptr<Rig> attach(SweepSink sink, std::string who, bool allowTx, bool primary = false);
    int views() const;
    // The view that currently owns the PTT (0 = none), and its name.
    std::string pttOwner() const;

private:
    friend class HubView;
    friend class HubAudio;
    RigHub() = default;

    void publish(const wire::Value& sweep);
    void detach(int id);

    std::shared_ptr<Rig> rig_;
    mutable std::mutex mutex_;
    std::map<int, std::pair<SweepSink, std::string>> views_;
    int nextId_ = 1;
    int owner_ = 0; // under mutex_
};

} // namespace styxmtr::rig
