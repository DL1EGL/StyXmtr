// Generates the test signal sequence: deterministic, at 48 kHz, as float32.
// Port of plutotrx/pathcheck/generator.py (the Python predecessor in the
// AdalmPluto project).
//
// One deliberate difference: the noise segment comes from our own random
// generator (SplitMix64 and Box-Muller), not from numpy's PCG64. It is the same
// on all systems, but not the same noise as in Python. The cross-check against
// Python therefore passes the Python noise in via `overrides`.
#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "pathcheck/numeric.h"
#include "pathcheck/profile.h"

namespace styxmtr::pathcheck {

struct Segment {
    std::string name;
    std::size_t start = 0;
    std::size_t stop = 0;
};

struct TestSignal {
    FVec audio;
    double rateHz = 48'000.0;
    std::vector<Segment> segments;
    std::vector<std::string> notes; // what is missing, and why

    // Raises std::out_of_range if the segment does not exist.
    const Segment& segment(const std::string& name) const;
    bool has(const std::string& name) const;
};

DVec chirp(const Sequence& seq);
DVec logSweep(const Sequence& seq);
DVec bandNoise(const Sequence& seq);
DVec tone(double hz, double dbfs, double seconds, double rateHz);
DVec stairLevels(const Sequence& seq);

// Whether a segment is a speech sample ("speech" or "speech_<language>").
bool isSpeech(const std::string& segment);
// The speech samples for sequence.speechWav: (segment name, file). "eingebaut"
// (built-in) is the bundled German sample (":/pathcheck/sprache_de.wav").
std::vector<std::pair<std::string, std::string>> speechFiles(const std::string& name);
// Reads a 16-bit WAV (the first channel if there are several); the rate must match.
DVec readSpeech(const std::string& path, double rateHz);

// Assembles the sequence. `overrides` replaces a segment with ready-made values
// (cross-check against Python), `trailer` is appended after the second chirp.
TestSignal build(const Sequence& seq, const std::map<std::string, DVec>& overrides = {},
                 const std::vector<std::pair<std::string, DVec>>& trailer = {});

// 32-Bit-Float-WAV, mono.
void writeWav(const std::string& path, const DVec& audio, double rateHz);
void writeWav(const std::string& path, const FVec& audio, double rateHz);

} // namespace styxmtr::pathcheck
