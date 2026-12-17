// The Pluto's reference clock as the AD9361 driver sees it (xo_correction).
//
// Every frequency the Pluto makes, receive LO, transmit LO and sample rate,
// is derived from this one value. A correction written into it stays in the
// Pluto until it loses power, whichever program wrote it. Here it is expressed
// in ppm against the nominal clock, the way operators know it.
#pragma once

#include <cmath>
#include <optional>

namespace styxmtr::core::xo {

// The crystal on the ADALM-Pluto and the Pluto+.
inline constexpr double kPlutoXoHz = 40e6;

// The range an operator may enter. Beyond it the clock is not corrected but
// wrong, and the transmitter could land outside the band.
inline constexpr double kPpmLimit = 100.0;

// With the internal crystal the nominal clock is 40 MHz. An external reference
// may have another frequency (10 MHz is common): its nominal value is the
// value read, rounded to whole MHz, which a correction of at most 100 ppm
// cannot move.
inline double nominalHz(double xoHz, std::optional<bool> external) {
    if (external.value_or(false) && std::isfinite(xoHz) && xoHz >= 1e6) {
        return std::round(xoHz / 1e6) * 1e6;
    }
    return kPlutoXoHz;
}

inline double ppmOf(double xoHz, double nominal) {
    return (xoHz / nominal - 1.0) * 1e6;
}

// The driver takes whole Hertz: at 40 MHz one step is 0.025 ppm.
inline double hzFor(double ppm, double nominal) {
    return std::round(nominal * (1.0 + ppm / 1e6));
}

inline bool ppmAllowed(double ppm) {
    return std::isfinite(ppm) && std::abs(ppm) <= kPpmLimit;
}

} // namespace styxmtr::core::xo
