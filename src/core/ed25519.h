// Verifies Ed25519 signatures (RFC 8032), used for the registration keys.
// Verification only: keys are issued with LogRunner's ed25519.py at the issuer;
// the secret key never enters this program.
//
// Structure follows TweetNaCl (public domain): field elements as 16 digits of
// 16 bits. The constants (d, sqrt(-1), base point) are computed on first use
// instead of being copied in.
#pragma once

#include <cstdint>
#include <string>

namespace styxmtr::ed25519 {

// true if `signature` (64 bytes) is the signature of `message` for the
// public key `publicKey` (32 bytes).
bool verify(const std::string& publicKey, const std::string& message, const std::string& signature);

} // namespace styxmtr::ed25519
