#include "dsp/rade.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <numbers>

#include "base/dynlib.h"
#include "core/exe_dir.h"
#include "rade_text.h"

#ifndef _WIN32
#include <unistd.h>
#endif

namespace styxmtr::dsp::rade {

namespace {

namespace fs = std::filesystem;

struct Api {
    int (*version)() = nullptr;
    int (*modemRate)() = nullptr;
    int (*speechRate)() = nullptr;
    void* (*txOpenMode)(int) = nullptr;
    void (*txClose)(void*) = nullptr;
    void (*txReset)(void*) = nullptr;
    int (*txMaxOut)(const void*, int) = nullptr;
    int (*txEooSamples)(const void*) = nullptr;
    int (*txSpeech)(void*, const short*, int, float*, int) = nullptr;
    int (*txFinish)(void*, float*, int) = nullptr;
    void* (*rxOpenMode)(int) = nullptr;
    void (*rxClose)(void*) = nullptr;
    void (*rxReset)(void*) = nullptr;
    int (*rxProcess)(void*, const float*, int, float*, int) = nullptr;
    int (*rxStatus)(void*, float*, float*, int*) = nullptr;
    int (*rxMistune)(void*) = nullptr;
    float (*rxClockPpm)(void*) = nullptr;
    void (*txSetText)(void*, const float*, int) = nullptr;
    int (*rxTakeSymbols)(void*, float*, int) = nullptr;
};

#ifdef _WIN32
const char* const kLibName = "rade_speech.dll";
#elif defined(__APPLE__)
const char* const kLibName = "rade_speech.dylib";
#else
const char* const kLibName = "rade_speech.so";
#endif

std::vector<fs::path> candidates() {
    std::vector<fs::path> out;
    if (const char* custom = std::getenv("PLUTOTRX_RADE_LIB")) {
        out.emplace_back(custom);
    }
    const fs::path here = core::exeDir();
    if (!here.empty()) {
        out.push_back(here / kLibName);
        out.push_back(here / "native" / kLibName);
#ifdef __APPLE__
        out.push_back(here.parent_path() / "Frameworks" / kLibName); // inside the .app bundle
#endif
    }
    // The installed LogRunner ships the library.
#ifdef _WIN32
    out.emplace_back(fs::path("C:/Program Files/LogRunner/_internal/plutotrx/native") / kLibName);
#else
    if (const char* home = std::getenv("HOME")) {
        out.push_back(fs::path(home) / "Programme/LogRunner/_internal/plutotrx/native" / kLibName);
    }
#endif
#ifdef STYXMTR_RADE_DEV_DIR
    out.push_back(fs::path(STYXMTR_RADE_DEV_DIR) / kLibName);
#endif
    return out;
}

using dynlib::symbol;

template <typename T>
bool bind(void* lib, T& target, const char* name) {
    target = reinterpret_cast<T>(symbol(lib, name));
    return target != nullptr;
}

struct Loaded {
    Api api;
    std::string path;
    std::string error;
};

// Once per process; a failure is remembered.
const Loaded& loaded() {
    static const Loaded result = [] {
        Loaded out;
        std::string reasons;
        for (const fs::path& place : candidates()) {
            std::error_code ec;
            if (!fs::is_regular_file(place, ec)) {
                reasons += (reasons.empty() ? "" : "; ") + place.string() + ": fehlt";
                continue;
            }
            void* lib = dynlib::open(place);
            if (lib == nullptr) {
                reasons += (reasons.empty() ? "" : "; ") + place.string() + ": nicht ladbar";
                continue;
            }
            Api a;
            const bool ok = bind(lib, a.version, "rs_version") && bind(lib, a.modemRate, "rs_modem_rate") &&
                            bind(lib, a.speechRate, "rs_speech_rate") && bind(lib, a.txOpenMode, "rs_tx_open_mode") &&
                            bind(lib, a.txClose, "rs_tx_close") && bind(lib, a.txReset, "rs_tx_reset") &&
                            bind(lib, a.txMaxOut, "rs_tx_max_out") && bind(lib, a.txEooSamples, "rs_tx_eoo_samples") &&
                            bind(lib, a.txSpeech, "rs_tx_speech") && bind(lib, a.txFinish, "rs_tx_finish") &&
                            bind(lib, a.rxOpenMode, "rs_rx_open_mode") && bind(lib, a.rxClose, "rs_rx_close") &&
                            bind(lib, a.rxReset, "rs_rx_reset") && bind(lib, a.rxProcess, "rs_rx_process") &&
                            bind(lib, a.rxStatus, "rs_rx_status") && bind(lib, a.rxMistune, "rs_rx_mistune") &&
                            bind(lib, a.rxClockPpm, "rs_rx_clock_ppm") && bind(lib, a.txSetText, "rs_tx_set_text") &&
                            bind(lib, a.rxTakeSymbols, "rs_rx_take_symbols");
            if (!ok) {
                reasons += (reasons.empty() ? "" : "; ") + place.string() + ": Funktionen fehlen";
                continue;
            }
            if (a.version() != kApiVersion) {
                reasons += (reasons.empty() ? "" : "; ") + place.string() + ": Schnittstelle " +
                           std::to_string(a.version()) + ", erwartet " + std::to_string(kApiVersion);
                continue;
            }
            if (a.modemRate() != kModemRateHz || a.speechRate() != kSpeechRateHz) {
                reasons += (reasons.empty() ? "" : "; ") + place.string() + ": unerwartete Abtastraten";
                continue;
            }
            out.api = a;
            out.path = place.string();
            return out; // the library stays loaded as long as the process runs
        }
        out.error = "RADE-Bibliothek nicht gefunden: " + reasons;
        return out;
    }();
    return result;
}

const Api& api() {
    const Loaded& l = loaded();
    if (!l.error.empty()) {
        throw Unavailable(l.error);
    }
    return l.api;
}

} // namespace

double frameS(int version) {
    if (version == 1) {
        return 0.120;
    }
    if (version == 2) {
        return 0.040;
    }
    throw std::invalid_argument("RADE V" + std::to_string(version) + " gibt es nicht");
}

bool available() {
    return loaded().error.empty();
}

std::string unavailableReason() {
    return loaded().error;
}

std::string libraryPath() {
    return loaded().path;
}

// -- Transmitter -------------------------------------------------------------------

RadeTx::RadeTx(int version) : version_(version) {
    rade::frameS(version); // throws for an unknown version
    handle_ = api().txOpenMode(version);
    if (handle_ == nullptr) {
        throw Unavailable("rs_tx_open_mode(" + std::to_string(version) + ") ist fehlgeschlagen");
    }
}

RadeTx::~RadeTx() {
    if (handle_ != nullptr) {
        api().txClose(handle_);
    }
}

FVec RadeTx::speech(const std::vector<std::int16_t>& pcm) {
    std::lock_guard lock(mutex_);
    if (handle_ == nullptr || pcm.empty()) {
        return {};
    }
    const int room = api().txMaxOut(handle_, int(pcm.size()));
    FVec out(std::size_t(std::max(room, 0)), 0.0f);
    const int n = api().txSpeech(handle_, pcm.data(), int(pcm.size()), out.data(), room);
    out.resize(std::size_t(std::max(n, 0)));
    return out;
}

FVec RadeTx::finish() {
    std::lock_guard lock(mutex_);
    if (handle_ == nullptr) {
        return {};
    }
    const int room = api().txEooSamples(handle_);
    FVec out(std::size_t(std::max(room, 0)), 0.0f);
    const int n = api().txFinish(handle_, out.data(), room);
    out.resize(std::size_t(std::max(n, 0)));
    return out;
}

void RadeTx::reset() {
    std::lock_guard lock(mutex_);
    if (handle_ != nullptr) {
        api().txReset(handle_);
    }
}

void RadeTx::setCallsign(const std::string& callsign) {
    if (version_ != 2) {
        return;
    }
    // FreeDV's encoder makes the cycle of LDPC blocks (112 symbols each, 1 to
    // 4 blocks); 12 blocks' worth is a whole number of cycles for any of them.
    constexpr int kCycle = 112 * 12;
    std::vector<float> symbols;
    if (!callsign.empty()) {
        rade_text_t text = rade_text_create();
        rade_text_generate_tx_string(text, callsign.c_str(), int(callsign.size()));
        symbols.resize(kCycle);
        for (float& s : symbols) {
            s = rade_text_tx_next_symbol(text);
        }
        rade_text_destroy(text);
    }
    std::lock_guard lock(mutex_);
    if (handle_ != nullptr) {
        api().txSetText(handle_, symbols.data(), int(symbols.size()));
    }
}

// -- Catching aid ------------------------------------------------------------------

namespace {

constexpr double kCatchHintS = 0.3;    // the hint has to stand this long
constexpr double kCatchTryS = 3.0;     // to lock after the jump
constexpr double kCatchReleaseS = 2.0; // without sync until the jump is taken back
constexpr double kCatchSettleS = 2.5;  // the library holds its hint for about 2 s
constexpr double kCatchGoneS = 1.0;    // without a hint the signal counts as gone

constexpr int kHilbertHalf = 31; // 63 taps at 8 kHz, flat over the carriers (1 to 2 kHz)

// Odd-length Hilbert transformer, Hamming window; every other tap is zero.
const std::array<float, 2 * kHilbertHalf + 1>& hilbertTaps() {
    static const auto taps = [] {
        std::array<float, 2 * kHilbertHalf + 1> h{};
        for (int k = -kHilbertHalf; k <= kHilbertHalf; ++k) {
            if (k % 2 != 0) {
                const double window = 0.54 + 0.46 * std::cos(std::numbers::pi * k / (kHilbertHalf + 1));
                h[std::size_t(k + kHilbertHalf)] = float(2.0 / (std::numbers::pi * k) * window);
            }
        }
        return h;
    }();
    return taps;
}

} // namespace

void CatchAid::enter(State state, double shiftHz) {
    settleS_ = shiftHz != shiftHz_ && hint_ != 0 ? kCatchSettleS : settleS_;
    state_ = state;
    shiftHz_ = shiftHz;
    inStateS_ = 0.0;
    hintS_ = 0.0;
    quietS_ = 0.0;
}

void CatchAid::reset() {
    enter(State::Idle, 0.0);
    settleS_ = 0.0;
    hint_ = 0;
    retuned_ = false;
    movedAway_ = false;
}

double CatchAid::step(double seconds, bool sync, int mistune, bool overEnded) {
    const int hint = sync ? 0 : mistune;
    hintS_ = hint != 0 && hint == hint_ ? hintS_ + seconds : 0.0;
    hint_ = hint;
    inStateS_ += seconds;
    settleS_ = std::max(0.0, settleS_ - seconds);
    const bool stands = hint != 0 && hintS_ >= kCatchHintS;
    const bool retuned = retuned_.exchange(false);
    if (movedAway_.exchange(false)) {
        enter(State::Idle, 0.0);
        return shiftHz_;
    }
    switch (state_) {
    case State::Idle:
        if (stands && settleS_ <= 0.0) {
            enter(State::Trying, -hint * kStepHz);
        }
        break;
    case State::Trying:
        if (sync) {
            enter(State::Locked, shiftHz_);
        } else if (inStateS_ >= kCatchTryS) {
            enter(State::Spent, 0.0);
        }
        break;
    case State::Locked:
        quietS_ = sync ? 0.0 : quietS_ + seconds;
        // A hint back towards the shift: the next station is on frequency, or
        // the operator has tuned to this one.
        if (overEnded || quietS_ >= kCatchReleaseS || (stands && hint * shiftHz_ > 0.0)) {
            enter(State::Idle, 0.0);
        }
        break;
    case State::Spent:
        quietS_ = hint == 0 ? quietS_ + seconds : 0.0;
        if (sync || retuned || quietS_ >= kCatchGoneS) {
            enter(State::Idle, 0.0);
        }
        break;
    }
    return shiftHz_;
}

// -- Receiver ----------------------------------------------------------------------

RadeRx::RadeRx(int version) : version_(version) {
    rade::frameS(version);
    handle_ = api().rxOpenMode(version);
    if (handle_ == nullptr) {
        throw Unavailable("rs_rx_open_mode(" + std::to_string(version) + ") ist fehlgeschlagen");
    }
    if (version == 2) {
        text_ = rade_text_create();
        rade_text_set_rx_callback(text_, &RadeRx::onText, this);
    }
}

RadeRx::~RadeRx() {
    if (text_ != nullptr) {
        rade_text_destroy(text_);
    }
    if (handle_ != nullptr) {
        api().rxClose(handle_);
    }
}

// Called from rade_text_rx_symbol() inside feedText(), so under mutex_.
void RadeRx::onText(void* /*rt*/, const char* text, int length, void* self) {
    auto* rx = static_cast<RadeRx*>(self);
    rx->callsign_.assign(text, std::size_t(std::max(length, 0)));
    ++rx->callsignCount_;
}

// The data symbols of the frames just decoded into FreeDV's text decoder;
// NAN where sync was lost, which voids its place in the cycle.
void RadeRx::feedText() {
    if (text_ == nullptr) {
        return;
    }
    float symbols[256];
    for (;;) {
        const int n = api().rxTakeSymbols(handle_, symbols, 256);
        for (int i = 0; i < n; ++i) {
            if (std::isnan(symbols[i])) {
                rade_text_rx_reset(text_);
            } else {
                rade_text_rx_symbol(text_, symbols[i]);
            }
        }
        if (n < 256) {
            return;
        }
    }
}

// The modem tone moved by the catching aid. The decoder takes a real signal, so
// the shift needs the quadrature from a Hilbert transform. Without a shift the
// samples pass unchanged; the delay of the transform then only changes at a
// jump, when nothing is locked anyway.
FVec RadeRx::shifted(const FVec& modem) {
    const std::size_t past = hilbertPast_.size();
    FVec x = hilbertPast_;
    x.insert(x.end(), modem.begin(), modem.end());
    const double shiftHz = catch_.shiftHz();
    FVec out = modem;
    if (shiftHz != 0.0) {
        const auto& taps = hilbertTaps();
        const double turn = 2.0 * std::numbers::pi * shiftHz / kModemRateHz;
        for (std::size_t i = 0; i < modem.size(); ++i) {
            const std::size_t newest = past + i;
            float quadrature = 0.0f;
            for (std::size_t k = 0; k < taps.size(); k += 2) { // the odd distances from the middle
                quadrature += taps[k] * x[newest - k];
            }
            shiftPhase_ += turn;
            out[i] = float(double(x[newest - kHilbertHalf]) * std::cos(shiftPhase_) -
                           double(quadrature) * std::sin(shiftPhase_));
        }
        shiftPhase_ = std::remainder(shiftPhase_, 2.0 * std::numbers::pi);
    }
    hilbertPast_.assign(x.end() - std::ptrdiff_t(past), x.end());
    return out;
}

void RadeRx::setCatch(bool on) {
    std::lock_guard lock(mutex_);
    on = on && version_ == 2;
    if (on != catchOn_) {
        catchOn_ = on;
        catch_.reset();
        hilbertPast_.assign(std::size_t(2 * kHilbertHalf), 0.0f);
    }
}

// At most two speech samples per modem sample, plus one frame of reserve.
FVec RadeRx::process(const FVec& modem) {
    const int room = 2 * int(modem.size()) + 2 * int(0.120 * kSpeechRateHz);
    FVec out(std::size_t(room), 0.0f);
    std::lock_guard lock(mutex_);
    if (handle_ == nullptr) {
        return {};
    }
    const FVec moved = catchOn_ ? shifted(modem) : FVec();
    const FVec& in = catchOn_ ? moved : modem;
    const int n = api().rxProcess(handle_, in.data(), int(in.size()), out.data(), room);
    out.resize(std::size_t(std::max(n, 0)));
    if (catchOn_) {
        int eoo = 0;
        const bool sync = api().rxStatus(handle_, nullptr, nullptr, &eoo) != 0;
        catch_.step(double(modem.size()) / kModemRateHz, sync, api().rxMistune(handle_), eoo != catchEoo_);
        catchEoo_ = eoo;
    }
    feedText();
    return out;
}

Status RadeRx::status() {
    float offset = 0.0f;
    float snr = 0.0f;
    int eoo = 0;
    std::lock_guard lock(mutex_);
    if (handle_ == nullptr) {
        return {};
    }
    const int sync = api().rxStatus(handle_, &offset, &snr, &eoo);
    // The station's real offset, with the jump of the catching aid.
    const double catchHz = -catch_.shiftHz();
    return {sync != 0,
            sync != 0 ? double(offset) + catchHz : 0.0,
            double(snr),
            eoo,
            api().rxMistune(handle_),
            double(api().rxClockPpm(handle_)),
            callsign_,
            callsignCount_,
            catchHz};
}

void RadeRx::reset() {
    std::lock_guard lock(mutex_);
    if (handle_ != nullptr) {
        api().rxReset(handle_);
    }
    if (text_ != nullptr) {
        rade_text_rx_reset(text_);
    }
    callsign_.clear();
    callsignCount_ = 0;
    catch_.reset();
    std::fill(hilbertPast_.begin(), hilbertPast_.end(), 0.0f);
}

// -- In the receive chain ----------------------------------------------------------

namespace {

constexpr double kRxCutoffHz = 3'000.0;
constexpr double kSpeechSignalHz = 7'000.0;
constexpr double kRxFifoS = 1.0;

Fir makeDown(int audioRateHz) {
    const int factor = audioRateHz / kModemRateHz;
    const double next = double(audioRateHz) / factor;
    const double transition = next / 2.0 - kRxCutoffHz;
    return Fir(lowpass(kRxCutoffHz, double(audioRateHz), windowTaps(transition, double(audioRateHz))), factor);
}

} // namespace

RadeReceiver::RadeReceiver(int audioRateHz, int version)
    : audioRate_(audioRateHz), rx_(version), down_(makeDown(audioRateHz)),
      up_(double(kSpeechRateHz), audioRateHz / kSpeechRateHz, kSpeechSignalHz),
      prefill_(std::size_t(pyRound(rx_.frameS() * audioRateHz))),
      maxSamples_(std::size_t(pyRound(kRxFifoS * audioRateHz))) {
    if (audioRateHz % kModemRateHz != 0 || audioRateHz % kSpeechRateHz != 0) {
        throw std::invalid_argument(std::to_string(audioRateHz) + " Hz passen nicht ganzzahlig zu 8000 und 16000 Hz");
    }
}

FVec RadeReceiver::operator()(const FVec& audio) {
    std::lock_guard lock(mutex_);
    return process(audio);
}

// As many samples out as in: output starts only once one frame beyond the
// requested block is ready; after a gap it waits again.
FVec RadeReceiver::process(const FVec& audio) {
    const std::size_t n = audio.size();
    if (n == 0) {
        return {};
    }
    const auto now = std::chrono::steady_clock::now();
    if (lastCall_ != std::chrono::steady_clock::time_point{}) {
        timing_.longestPauseMs = std::max(timing_.longestPauseMs,
                                          std::chrono::duration<double, std::milli>(now - lastCall_).count());
    }
    lastCall_ = now;
    timing_.minBlock = timing_.blocks == 0 ? n : std::min(timing_.minBlock, n);
    timing_.maxBlock = std::max(timing_.maxBlock, n);
    ++timing_.blocks;
    CVec in(n);
    for (std::size_t i = 0; i < n; ++i) {
        in[i] = cf(audio[i], 0.0f);
    }
    const CVec narrow = down_(in);
    FVec modem(narrow.size());
    for (std::size_t i = 0; i < narrow.size(); ++i) {
        modem[i] = narrow[i].real();
    }
    const FVec speech = modem.empty() ? FVec() : rx_.process(modem);
    if (!speech.empty()) {
        CVec s(speech.size());
        for (std::size_t i = 0; i < speech.size(); ++i) {
            s[i] = cf(speech[i], 0.0f);
        }
        const CVec up = up_(s);
        for (const cf& v : up) {
            fifo_.push_back(v.real());
        }
        if (fifo_.size() > maxSamples_) {
            fifo_.erase(fifo_.begin(), fifo_.begin() + std::ptrdiff_t(fifo_.size() - maxSamples_));
        }
    }
    if (!primed_) {
        if (fifo_.size() < prefill_ + n) {
            return FVec(n, 0.0f);
        }
        primed_ = true;
    }
    FVec chunk(n, 0.0f);
    const std::size_t take = std::min(n, fifo_.size());
    std::copy(fifo_.begin(), fifo_.begin() + std::ptrdiff_t(take), chunk.begin());
    fifo_.erase(fifo_.begin(), fifo_.begin() + std::ptrdiff_t(take));
    if (take < n) {
        primed_ = false;
        if (rx_.status().sync) {
            ++gaps_;
        }
    }
    return chunk;
}

RadeReceiver::Timing RadeReceiver::takeTiming() {
    std::lock_guard lock(mutex_);
    Timing out = timing_;
    out.fifoMs = 1000.0 * double(fifo_.size()) / double(audioRate_);
    out.gaps = gaps_;
    timing_ = {};
    return out;
}

void RadeReceiver::reset() {
    std::lock_guard lock(mutex_);
    rx_.reset();
    down_.reset();
    up_.reset();
    fifo_.clear();
    primed_ = false;
}

} // namespace styxmtr::dsp::rade
