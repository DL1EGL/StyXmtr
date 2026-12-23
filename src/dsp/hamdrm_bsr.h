// HAMDRM: the request for missing segments ("Bad Segment Report"), a small text file
// that travels as bsr.bin like a picture. One entry per line:
//
//   transport ID of the picture, "H_OK", bytes per segment, the missing numbers, -99
//
// Two kinds are on the air. One lists every number and names the file and its mode
// after the -99, the other shortens runs: "5, -1, 9" is 5 to 9. We write the first:
// QSSTV reads both, and it is the one QSSTV offers for EasyPal. We read both. No Qt.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "dsp/hamdrm_tx.h"

namespace styxmtr::dsp::hamdrm {

inline constexpr const char* kRequestName = "bsr.bin";

struct Request {
    int transportId = 0;
    int segmentBytes = 0;
    std::vector<int> missing; // from 0, ascending, each once
    std::string name;         // of the file; empty if it does not say
};

std::vector<std::uint8_t> writeRequest(const Request& request, const TxFormat& format);

// Nothing if it is no request. The content comes from the air: sizes are bounded.
std::optional<Request> readRequest(const std::vector<std::uint8_t>& data);

} // namespace styxmtr::dsp::hamdrm
