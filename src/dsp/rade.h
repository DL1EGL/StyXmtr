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

#include <atomic>
#include <chrono>
#include <cmath>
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
    // V2 only: how far the catching aid has moved the reception, 0 without a
    // jump. Already contained in freqOffsetHz.
    double catchHz = 0.0;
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

// Catching aid for V2. Beyond +/-31 Hz V2 does not lock and only says which way
// the signal is off (Status::mistune). One jump of 60 Hz that way brings anything
// up to about +/-90 Hz into range: 60 rather than the carrier spacing of 62.5 Hz,
// because that leaves room at +/-32 Hz, where 62.5 Hz lands on the edge again.
// If nothing locks after the jump, it goes back and waits until the signal is
// gone or the receiver was tuned. The jump ends with the over: a station on the
// other side would otherwise lie beyond 94 Hz, where V2 locks onto a wrong
// carrier. Only decides, RadeRx does the shifting.
class CatchAid {
public:
    static constexpr double kStepHz = 60.0;
    // One block of `seconds` with the decoder's state after it (overEnded: an
    // end-of-over frame was in it); returns the shift of the received audio in
    // Hz from the next block on.
    double step(double seconds, bool sync, int mistune, bool overEnded = false);
    // The receiver was tuned by this much, from any thread: a new jump is
    // allowed, and beyond one step it is another signal, so a jump ends.
    void retuned(double hz) { (std::abs(hz) > kStepHz ? movedAway_ : retuned_) = true; }
    void reset();
    double shiftHz() const { return shiftHz_; }

private:
    enum class State { Idle, Trying, Locked, Spent };
    void enter(State state, double shiftHz);

    State state_ = State::Idle;
    double shiftHz_ = 0.0;
    double inStateS_ = 0.0;
    double settleS_ = 0.0;   // the hint still belongs to the shift before
    double hintS_ = 0.0;     // how long the same hint has been there
    double quietS_ = 0.0;    // without sync (Locked) or without a hint (Spent)
    int hint_ = 0;
    std::atomic<bool> retuned_{false};
    std::atomic<bool> movedAway_{false};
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
    // V2 only: the catching aid, off at first. V1 ignores it.
    void setCatch(bool on);
    void retuned(double hz) { catch_.retuned(hz); }
    int version() const { return version_; }
    double frameS() const { return rade::frameS(version_); }

private:
    static void onText(void* rt, const char* text, int length, void* self);
    void feedText(); // under mutex_
    FVec shifted(const FVec& modem); // under mutex_

    int version_;
    void* handle_ = nullptr;
    void* text_ = nullptr; // rade_text_t, V2 only
    std::string callsign_;
    int callsignCount_ = 0;
    bool catchOn_ = false;
    CatchAid catch_;
    int catchEoo_ = 0; // end-of-over frames counted so far
    FVec hilbertPast_; // the last input samples, for the Hilbert transform
    double shiftPhase_ = 0.0;
    std::mutex mutex_;
};

class RadeReceiver {
public:
    explicit RadeReceiver(int audioRateHz = 48'000, int version = 1);

    // One block of the chain (48 kHz); returns the same length.
    FVec operator()(const FVec& audio);
    Status status() { return rx_.status(); }
    void setCatch(bool on) { rx_.setCatch(on); }
    void retuned(double hz) { rx_.retuned(hz); }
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
