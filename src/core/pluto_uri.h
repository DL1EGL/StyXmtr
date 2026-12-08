// The address of the Pluto as libiio expects it. A pure text function, used by
// the configuration (core::Config) and by the device layer (IioBackend).
#pragma once

#include <string>

namespace styxmtr::core {

// An address without a scheme ("192.168.178.20", "pluto.local") gets "ip:"
// in front; otherwise libiio 0.x rejects it with ENOSYS ("Function not
// implemented", reported by a user).
std::string normalizePlutoUri(const std::string& uri);

} // namespace styxmtr::core
