// The rig access for rigctld, MIDI, the console, the foot switch and the CW
// inputs: everything goes through Radio, as if operated by hand.
#pragma once

#include "app/rigctld.h"

#include <memory>

namespace styxmtr::app {

class Radio;

// Creates the access for `radio` and connects it to its frequency and state
// signals. `radio` must outlive the returned object.
std::unique_ptr<rigctld::RigPort> makeRigctldPort(Radio& radio);

} // namespace styxmtr::app
