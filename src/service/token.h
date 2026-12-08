// The service key: whoever knows it may transmit.
#pragma once

#include <string>
#include <utility>

namespace styxmtr::token {

// Reads the key from `path`; if missing, creates one (32 hex characters,
// readable by the owner only). Returns the key and whether it is new.
std::pair<std::string, bool> loadOrCreate(const std::string& path);

// Constant-time comparison, regardless of where the first difference is.
bool equalConstantTime(const std::string& a, const std::string& b);

} // namespace styxmtr::token
