// HamDRM (digital SSTV), the transmitting side: a file becomes the audio of one
// whole transmission, in the format of QSSTV and EasyPal. Made in one go before
// anything is keyed, so that no load on the computer tears a hole into it, and so
// that length and level are known beforehand. No Qt. Thread safe: no shared state.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp::hamdrm {

struct TxFormat {
    char mode = 'A';            // 'A', 'B', 'E'
    double bandwidthKhz = 2.5;  // 2.3 or 2.5
    int qam = 4;                // 4, 16, 64
    bool highProtection = false;
    int reedSolomon = 0;        // 0 none, 1 to 4: RS1 to RS4
};

struct TxFile {
    // Name with extension as the other station sees it; the picture's extension is
    // what tells it the format. Characters outside plain ASCII become "_".
    std::string name;
    std::string callsign; // the first nine characters go out
    std::vector<std::uint8_t> data;
    int transportId = -1; // -1: from the name, like QSSTV; requests count 0 to 2
};

struct Transmission {
    FVec audio;             // -1..1 at kTxRateHz, the highest envelope peak at kTxPeak
    double seconds = 0.0;   // with the silence at both ends
    int segments = 0;       // of the file, with Reed-Solomon
    int segmentBytes = 0;
    int transportId = 0;
    double crestDb = 0.0;   // envelope of the SSB signal: peak over mean
};

inline constexpr int kTxRateHz = 16'000; // like the microphone path
inline constexpr double kTxPeak = 0.891; // -1 dBFS
// The peaks stand about 11 dB above the mean. They are flattened to roughly this
// height, which gives 2 to 3 dB more mean power at the same peak. Measured
// (23 Dec 2026): 4-QAM keeps an S/N of 29 dB, 16-QAM 35 dB, 64-QAM 37 dB.
double crestLimitDb(int qam);
inline constexpr double kTxLeadS = 0.4;  // silence while the rig keys
inline constexpr double kTxTailS = 0.2;

// How many segments a file of that size becomes.
int txSegments(const TxFormat& format, std::size_t bytes);

// How long it takes, without making the audio. `bytes`: size of the file.
double txSeconds(const TxFormat& format, const std::string& name, std::size_t bytes, const std::vector<int>& only = {});

// `only`: send just these segments again (numbers from 0), empty = the whole file.
// Throws std::invalid_argument for an empty file, one that is too large, or a
// format that does not exist.
Transmission transmission(const TxFormat& format, const TxFile& file, const std::vector<int>& only = {});

} // namespace styxmtr::dsp::hamdrm
