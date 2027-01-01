// Where the signal of each digital mode has to lie in the audio so that its decoder
// catches it: the edges of a signal that is exactly on frequency, and how far off it
// may be. For the guide lines of the fine tuning view. Measured with the decoders; the
// tests hold every reach against them (tst_dsp, tst_hamdrm, tst_datalink).
#pragma once

namespace styxmtr::dsp {

struct CatchRange {
    double lowHz;
    double highHz;
    double reachHz; // either way
};

inline constexpr CatchRange kCatchRade1{720.0, 2'230.0, 50.0};
inline constexpr CatchRange kCatchRade2{1'040.0, 1'950.0, 30.0};
// RADE V2 with its catching aid (CatchAid in rade.h).
inline constexpr double kCatchRade2AidHz = 85.0;
// Modes A and B with 2.5 kHz. The lower edge is the same with 2.3 kHz, the upper one
// lies up to 350 Hz lower. Mode E reaches further.
inline constexpr CatchRange kCatchHamdrm{350.0, 2'830.0, 140.0};
inline constexpr CatchRange kCatchDatalink{290.0, 2'810.0, 320.0};

} // namespace styxmtr::dsp
