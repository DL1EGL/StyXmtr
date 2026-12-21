// RADE V1 and V2, the digital voice mode of FreeDV. Port of plutotrx/dsp/rade.py
// (the Python predecessor in the AdalmPluto project).
//
// The computation runs in the library rade_speech (AdalmPluto/native/rade:
// rade_c from FreeDV, BSD-2, plus FARGAN/LPCNet from Opus). It is loaded at
// runtime like libiio; if it is missing, RADE cannot be selected. Search order:
// PLUTOTRX_RADE_LIB, next to the program, in the installed LogRunner, in the
// AdalmPluto development folder.
//
// * RadeTx - speech 16 kHz (int16) in, modem tone 8 kHz out, in whole frames.
// * RadeRx - modem tone 8 kHz in, speech 16 kHz out.
// * RadeReceiver - for the receive chain: 48 kHz modem tone in, the same amount of
//   48 kHz speech out (silence as long as nothing is locked).
#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

#include "dsp/filters.h"
#include "dsp/types.h"
#include "dsp/upconv.h"

namespace styxmtr::dsp::rade {

inline constexpr int kApiVersion = 4;
inline constexpr int kModemRateHz = 8'000;
inline constexpr int kSpeechRateHz = 16'000;

// Frame length of the version (1: 120 ms, 2: 40 ms); throws for any other.
double frameS(int version);

class Unavailable : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Whether RADE works here, and if not, why (empty = works).
bool available();
std::string unavailableReason();
// The library found (empty if none).
std::string libraryPath();

struct Status {
    bool sync = false;
    double freqOffsetHz = 0.0;
    double snrDb = 0.0;
    int eooCount = 0;
    // V2 only: +1 if the signal sits too high in audio frequency, -1 if too
    // low (beyond the +/-31 Hz V2 corrects, up to about +/-94 Hz), 0 otherwise.
    int mistune = 0;
    // V2 only: receiver sample clock against the transmitter, settles after ~30 s.
    double clockPpm = 0.0;
    // V2 only: the callsign last received (FreeDV's rade_text), empty until one
    // was decoded; stays after the over until reset().
    std::string callsign;
    // How often a callsign was decoded since reset(): once per transmitted cycle.
    int callsignCount = 0;
};

class RadeTx {
public:
    explicit RadeTx(int version = 1); // throws Unavailable
    ~RadeTx();
    RadeTx(const RadeTx&) = delete;
    RadeTx& operator=(const RadeTx&) = delete;

    // Speech in; out comes whatever whole frames are complete.
    FVec speech(const std::vector<std::int16_t>& pcm);
    // End the over: the started frame and the closing frame (End of Over).
    FVec finish();
    void reset();
    // V2 only: the callsign sent along, one bit per frame, as FreeDV 3.0 does
    // (0-9, A-Z and /, up to 32 characters; empty sends none). V1: ignored.
    void setCallsign(const std::string& callsign);
    int version() const { return version_; }
    double frameS() const { return rade::frameS(version_); }

private:
    int version_;
    void* handle_ = nullptr;
    std::mutex mutex_;
};

class RadeRx {
public:
    explicit RadeRx(int version = 1);
    ~RadeRx();
    RadeRx(const RadeRx&) = delete;
    RadeRx& operator=(const RadeRx&) = delete;

    FVec process(const FVec& modem);
    Status status();
    void reset();
    int version() const { return version_; }
    double frameS() const { return rade::frameS(version_); }

private:
    static void onText(void* rt, const char* text, int length, void* self);
    void feedText(); // under mutex_

    int version_;
    void* handle_ = nullptr;
    void* text_ = nullptr; // rade_text_t, V2 only
    std::string callsign_;
    int callsignCount_ = 0;
    std::mutex mutex_;
};

class RadeReceiver {
public:
    explicit RadeReceiver(int audioRateHz = 48'000, int version = 1);

    // One block of the chain (48 kHz); returns the same length.
    FVec operator()(const FVec& audio);
    Status status() { return rx_.status(); }
    void reset();
    int version() const { return rx_.version(); }
    std::int64_t gaps() const { return gaps_; }

    // How the blocks arrive (diagnostics: delivery pauses, block sizes),
    // since the last fetch.
    struct Timing {
        std::int64_t blocks = 0;
        std::size_t minBlock = 0;
        std::size_t maxBlock = 0;
        double longestPauseMs = 0.0;
        double fifoMs = 0.0;
        std::int64_t gaps = 0; // since the start, not since the last fetch
    };
    Timing takeTiming();

private:
    FVec process(const FVec& audio);

    int audioRate_;
    RadeRx rx_;
    Fir down_;            // 48 -> 8 kHz, cutoff 3 kHz (like resample.Decimator)
    Interpolator up_;     // 16 -> 48 kHz, passband 7 kHz
    std::size_t prefill_;
    std::size_t maxSamples_;
    FVec fifo_;
    bool primed_ = false;
    std::int64_t gaps_ = 0;
    Timing timing_;
    std::chrono::steady_clock::time_point lastCall_{};
    std::mutex mutex_;
};

} // namespace styxmtr::dsp::rade
