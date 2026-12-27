// Mic NR: removes background noise from the microphone signal: keyboard clatter,
// fans, room noise, like the filters in video-conferencing tools. Above all, the VOX
// should no longer trigger on it.
//
// The work is done by GTCRN (Xiaobin Rong, MIT, ICASSP 2024), a small network for
// speech at 16 kHz, as the streaming model gtcrn_simple.onnx: per step one spectrum
// (FFT 512, hop 256, square-root Hann) and what the network remembers of the earlier
// steps. dsp/gtcrn.h computes it, without any library.
//
// Measured (synthetic clatter): in speech pauses the 95 % value goes from
// -15.7 to -43.2 dBFS, speech is 0.5 to 0.9 dB quieter; per 16 ms step 0.04 ms
// on the PC.
#pragma once

#include <cstddef>
#include <vector>

#include "dsp/gtcrn.h"
#include "dsp/types.h"

namespace styxmtr::dsp::mic_nr {

inline constexpr int kRateHz = 16'000;
inline constexpr std::size_t kFft = 512;
inline constexpr std::size_t kHop = 256;
inline constexpr std::size_t kBins = kFft / 2 + 1;
// Output lags the input by one step inside the network (window minus hop) plus one
// step of reserve, so that blocks of any length (20 ms = 320) always return the same
// number of samples. 512 samples = 32 ms.
inline constexpr std::size_t kDelaySamples = (kFft - kHop) + kHop;

// How much of the skipped audio process() catches up on after skip(). Measured with
// speech, level against a filter that ran all along: speech that begins after the
// resume at most 0.6 dB quieter; resumed in the middle of a word, the first 100 ms
// are 1 to 1.5 dB quieter in one of twenty cases, without the catching up 15 to 20 dB.
// More history costs more time at the resume (15 steps here).
inline constexpr std::size_t kWarmUpSamples = 3840; // 240 ms

class MicDenoiser {
public:
    // model: the contents of gtcrn_simple.onnx. Throws std::runtime_error if it is
    // damaged.
    explicit MicDenoiser(const std::vector<char>& model);

    // Values -1..1 at 16 kHz, in place; the output lags by kDelaySamples. Output
    // has the same length as the input.
    // After skip(), process() first catches up on the skipped kWarmUpSamples.
    void process(FVec& audio);
    // Instead of process() while nobody needs the result: only remembers the last
    // kWarmUpSamples and leaves the audio alone. The network does not run.
    void skip(const FVec& audio);
    // Like skip(), but the audio comes back unfiltered and kDelaySamples late, as if
    // from process(): switching between the two neither repeats nor drops anything.
    void skipDelayed(FVec& audio);
    // Resets everything (network buffers, window, reserve, remembered audio).
    void reset();

private:
    void step(); // one step of kHop samples from pending_ to ready_

    Gtcrn net_;
    DVec window_;
    DVec frame_;   // the last kFft input samples
    DVec overlap_; // output overlap
    FVec pending_; // input, not yet a whole step
    FVec ready_;   // finished output
    FVec skipped_; // the end of what skip() was given
    bool paused_ = false; // skip() came last
};

} // namespace styxmtr::dsp::mic_nr
