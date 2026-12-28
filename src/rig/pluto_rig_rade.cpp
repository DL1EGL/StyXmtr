// RADE in the rig: receiver in the chain, transmitter before the hand-over of the
// TX audio, end of over with end-of-over frame. Port of
// plutotrx/rig_parts/rade.py (the Python predecessor in the AdalmPluto project).
#include "rig/pluto_rig.h"

#include <chrono>
#include <cmath>

#include "rig/pluto_rig_util.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::rig {

namespace {

constexpr double kEndOverMaxS = 2.0;
constexpr double kEndOverPollS = 0.02;
constexpr int kAudioRateHz = 48'000;
constexpr int kHandoverRateHz = 16'000;

bool voiceMode(const std::string& mode) {
    return mode == "RADE" || mode == "RADE2";
}

int versionOf(const std::string& mode) {
    return mode == "RADE2" ? 2 : 1;
}

std::string toPcm(const dsp::FVec& values) {
    std::string pcm(values.size() * 2, '\0');
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto v = static_cast<std::int16_t>(std::clamp(double(values[i]), -1.0, 1.0) * 32767.0);
        pcm[2 * i] = char(v & 0xFF);
        pcm[2 * i + 1] = char((v >> 8) & 0xFF);
    }
    return pcm;
}

} // namespace

// Whether the mode works: RADE only with the library.
void PlutoRig::radeCheck(const std::string& mode) {
    if (!voiceMode(mode)) {
        return;
    }
    if (!dsp::rade::available()) {
        throw refused("RADE ist hier nicht verfügbar: " + dsp::rade::unavailableReason());
    }
}

// Creates (or discards) receiver and transmitter for the mode, attaches the receiver
// to the chain; under mutex_.
void PlutoRig::radeApply() {
    std::lock_guard lock(mutex_);
    std::lock_guard chainLock(chainMutex_);
    const bool active = voiceMode(mode_) && dsp::rade::available();
    if (active) {
        const int version = versionOf(mode_);
        if (radeRx_ && radeRx_->version() != version) {
            radeRx_.reset();
        }
        if (radeTx_ && radeTx_->version() != version) {
            radeTx_.reset();
        }
        if (!radeRx_) {
            radeRx_ = std::make_shared<dsp::rade::RadeReceiver>(kAudioRateHz, version);
        }
        if (!radeTx_) {
            radeTx_ = std::make_shared<dsp::rade::RadeTx>(version);
            // V2 sends the station's callsign along, as FreeDV 3.0 does; the
            // program puts it into the configuration when connecting.
            const wire::Value& callsign = config_.values().get("rade_callsign");
            if (callsign.kind() == wire::Value::Kind::String) {
                radeTx_->setCallsign(callsign.asString());
            }
        }
        radeRx_->setCatch(radeCatch_);
        radeRx_->reset();
    }
    if (chain_) {
        if (active) {
            chain_->setVoiceDecoder([rx = radeRx_](const dsp::FVec& audio) { return (*rx)(audio); });
        } else {
            chain_->setVoiceDecoder({});
        }
    }
    radePrefill(false);
}

// Pre-fill of the hand-over: in RADE one frame more, at the end of an over none.
void PlutoRig::radePrefill(bool ending) {
    double base = txPrefillBaseS_;
    if (voiceMode(mode_)) {
        const double frame = dsp::rade::frameS(versionOf(mode_));
        base = ending ? 0.0 : base + frame;
    }
    txFeed_.setPrefill(base);
}

// Speech through the encoder, the modem tone into the hand-over. Nothing if
// not in RADE (then the audio takes the usual path).
std::optional<std::int64_t> PlutoRig::radeSubmit(const std::string& pcm, int rateHz) {
    std::shared_ptr<dsp::rade::RadeTx> encoder;
    {
        std::lock_guard lock(mutex_);
        if (!voiceMode(mode_) || !radeTx_) {
            return std::nullopt;
        }
        encoder = radeTx_;
    }
    if (rateHz != dsp::rade::kSpeechRateHz) {
        throw valueError("RADE braucht Sprache mit " + std::to_string(dsp::rade::kSpeechRateHz) + " Hz, nicht " +
                         std::to_string(rateHz) + " Hz");
    }
    std::vector<std::int16_t> values(pcm.size() / 2);
    for (std::size_t i = 0; i < values.size(); ++i) {
        values[i] = static_cast<std::int16_t>(static_cast<std::uint16_t>(
            static_cast<unsigned char>(pcm[2 * i]) | (static_cast<unsigned char>(pcm[2 * i + 1]) << 8U)));
    }
    const std::int64_t accepted = std::int64_t(values.size()) * (kAudioRateHz / kHandoverRateHz);
    bool ending = false;
    {
        std::lock_guard lock(radeMutex_);
        ending = radeEnding_;
    }
    if (!txOn_ || ending) {
        return accepted;
    }
    const dsp::FVec modem = encoder->speech(values);
    if (!modem.empty()) {
        txFeed_.submit(toPcm(modem), dsp::rade::kModemRateHz);
    }
    return accepted;
}

// New over: discard what has been started in the encoder.
void PlutoRig::radeNewOver() {
    std::lock_guard lock(mutex_);
    if (voiceMode(mode_) && radeTx_) {
        radeTx_->reset();
        radePrefill(false);
    }
}

// Ends the over: remainder and end-of-over frame into the hand-over; the PTT drops
// when they are out. True if the ending is running.
bool PlutoRig::radeEndOver() {
    std::shared_ptr<dsp::rade::RadeTx> encoder;
    std::uint64_t generation = 0;
    {
        std::lock_guard lock(mutex_);
        {
            std::lock_guard r(radeMutex_);
            if (radeEnding_) {
                return true;
            }
        }
        if (!voiceMode(mode_) || !radeTx_ || !txOn_) {
            return false;
        }
        encoder = radeTx_;
        {
            std::lock_guard r(radeMutex_);
            radeEnding_ = true;
            generation = ++radeGeneration_;
        }
        radePrefill(true);
    }
    const dsp::FVec tail = encoder->finish();
    if (!tail.empty()) {
        txFeed_.submit(toPcm(tail), dsp::rade::kModemRateHz);
    }
    if (radeEndThread_.joinable()) {
        radeEndThread_.join();
    }
    // What is still inside the Pluto after the hand-over.
    const double inFlight = txInFlightS();
    radeEndThread_ = std::thread([this, generation, inFlight] {
        threads::nameCurrentThread("plutotrx-rade-eoo");
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::duration<double>(kEndOverMaxS);
        std::unique_lock lock(radeMutex_);
        const auto cancelled = [&] { return radeGeneration_ != generation || stopping_; };
        while (txFeed_.pending() > 0 && std::chrono::steady_clock::now() < deadline) {
            if (radeWake_.wait_for(lock, std::chrono::duration<double>(kEndOverPollS), cancelled)) {
                return;
            }
        }
        if (radeWake_.wait_for(lock, std::chrono::duration<double>(inFlight), cancelled)) {
            return;
        }
        radeEnding_ = false;
        lock.unlock();
        try {
            pttOff();
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("RADE-Durchgangsende: ") + error.what());
        }
    });
    return true;
}

void PlutoRig::radeCancelEnd() {
    {
        std::lock_guard lock(radeMutex_);
        radeEnding_ = false;
        ++radeGeneration_;
    }
    radeWake_.notify_all();
}

void PlutoRig::setRadeCatch(bool on) {
    std::lock_guard lock(mutex_);
    radeCatch_ = on;
    if (radeRx_) {
        radeRx_->setCatch(on);
    }
}

Value PlutoRig::radeStatus() {
    std::shared_ptr<dsp::rade::RadeReceiver> receiver;
    double streamS = 0.0;
    {
        std::lock_guard lock(mutex_);
        if (!voiceMode(mode_) || !radeRx_) {
            Value out = Value::map();
            out.set("active", Value::boolean(false));
            return out;
        }
        receiver = radeRx_;
        // Diagnostics (RADE on the Mac locked 12 s too late): how far the chain has
        // computed in the receive stream, in seconds since opening.
        streamS = rateHz_ > 0.0 ? double(iqIndex_) / rateHz_ : 0.0;
    }
    const dsp::rade::Status st = receiver->status();
    const dsp::rade::RadeReceiver::Timing timing = receiver->takeTiming();
    Value out = Value::map();
    out.set("active", Value::boolean(true));
    // Diagnostics: speech dropouts and how the blocks arrived since
    // the last query.
    out.set("gaps", Value::integer(timing.gaps));
    out.set("blocks", Value::integer(timing.blocks));
    out.set("block_min", Value::integer(std::int64_t(timing.minBlock)));
    out.set("block_max", Value::integer(std::int64_t(timing.maxBlock)));
    out.set("longest_pause_ms", Value::number(std::nearbyint(timing.longestPauseMs * 10.0) / 10.0));
    out.set("fifo_ms", Value::number(std::nearbyint(timing.fifoMs * 10.0) / 10.0));
    out.set("version", Value::integer(receiver->version()));
    out.set("sync", Value::boolean(st.sync));
    out.set("freq_offset_hz", Value::number(std::nearbyint(st.freqOffsetHz * 10.0) / 10.0));
    out.set("snr_db", Value::number(std::nearbyint(st.snrDb * 10.0) / 10.0));
    out.set("eoo_count", Value::integer(st.eooCount));
    out.set("mistune", Value::integer(st.mistune));
    out.set("catch_hz", Value::number(st.catchHz));
    out.set("clock_ppm", Value::number(std::nearbyint(st.clockPpm * 10.0) / 10.0));
    out.set("callsign", Value::string(st.callsign));
    out.set("callsign_count", Value::number(st.callsignCount));
    out.set("stream_s", Value::number(std::nearbyint(streamS * 1000.0) / 1000.0));
    return out;
}

void PlutoRig::radeClose() {
    radeCancelEnd();
    std::lock_guard chainLock(chainMutex_);
    if (chain_) {
        chain_->setVoiceDecoder({});
    }
    radeRx_.reset();
    radeTx_.reset();
}

} // namespace styxmtr::rig
