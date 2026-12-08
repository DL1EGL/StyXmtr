// The fake lives in src/device (the synthetic transponder builds on it);
// the tests still address it under this name.
#pragma once

#include "device/memory_backend.h"

namespace styxmtr::testing {

using device::DeviceError;
using device::MemoryBackend;

} // namespace styxmtr::testing
