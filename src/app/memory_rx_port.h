// The rig access of the TCI server of one memory receiver (Settings > Darstellung >
// Memory-Receiver): it sees and tunes only this receiver and cannot transmit.
#pragma once

#include "app/rigctld.h"

#include <memory>

namespace styxmtr::app {

class Radio;

// `slot`: MR number - 1. `radio` must outlive the returned object.
std::unique_ptr<rigctld::RigPort> makeMemoryRxPort(Radio& radio, int slot);

} // namespace styxmtr::app
