#include "device/synth_backend.h"

#include <cmath>
#include <numbers>

#include "core/qo100.h"

namespace styxmtr::device {

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kReferenceRms = 0.01;

// Fixed random sequence per signal and position, without state across blocks.
std::uint64_t splitmix(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27U)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31U);
}

std::uint64_t signalSeed(const SynthSignal& signal) {
    return std::hash<std::string>{}(signal.kind) ^ static_cast<std::uint64_t>(std::llround(signal.downlinkHz));
}

} // namespace

std::vector<SynthSignal> beaconSignals(double middleSnrDb, bool includeUpper, bool includeMultimedia) {
    const auto& b = qo100::beacons();
    std::vector<SynthSignal> out;
    SynthSignal lower;
    lower.downlinkHz = b[0].downlinkHz;
    lower.snrDb = 22.0;
    lower.kind = "cw";
    lower.keyingHz = 2.0;
    out.push_back(lower);
    SynthSignal middle;
    middle.downlinkHz = b[1].downlinkHz;
    middle.snrDb = middleSnrDb;
    middle.kind = "manchester";
    middle.symbolRateHz = 400.0;
    out.push_back(middle);
    if (includeMultimedia) {
        SynthSignal mm;
        mm.downlinkHz = b[2].downlinkHz;
        mm.snrDb = 18.0;
        mm.kind = "psk8";
        mm.symbolRateHz = 2400.0;
        out.push_back(mm);
    }
    if (includeUpper) {
        SynthSignal upper;
        upper.downlinkHz = b[3].downlinkHz;
        upper.snrDb = 15.0;
        upper.kind = "cw";
        out.push_back(upper);
    }
    return out;
}

SynthBackend::SynthBackend(std::vector<SynthSignal> signals, double noiseRms, bool realtime, double lnbLoHz,
                           std::uint32_t seed)
    : signals_(std::move(signals)), noiseRms_(noiseRms), realtime_(realtime), lnbLoHz_(lnbLoHz), rng_(seed) {
    // Like the fake in Python: the factory default rate, as read on the device.
    set(kPhy, "sampling_frequency", "voltage0", false, "2083333");
    set(kPhy, "sampling_frequency", "voltage0", true, "2083333");
    set(kPhy, "gain_control_mode", "voltage0", false, "manual");
    set(kPhy, "hardwaregain", "voltage0", false, "40.000000 dB");
    set(kPhy, "hardwaregain", "voltage0", true, "-89.750000 dB");
    set(kPhy, "frequency", "altvoltage0", true, "739750000");
}

std::vector<std::complex<double>> SynthBackend::envelope(const SynthSignal& signal, std::int64_t start,
                                                         std::size_t samples, double rate) {
    std::vector<std::complex<double>> out(samples, 1.0);
    const std::uint64_t seed = signalSeed(signal);
    for (std::size_t i = 0; i < samples; ++i) {
        const double t = double(start + static_cast<std::int64_t>(i)) / rate;
        if (signal.kind == "carrier") {
            continue;
        }
        if (signal.kind == "cw") {
            if (signal.keyingHz > 0.0) {
                out[i] = std::sin(2.0 * kPi * signal.keyingHz * t) > 0.0 ? 1.0 : 0.0;
            }
        } else if (signal.kind == "manchester") {
            const double position = t * 2.0 * signal.symbolRateHz;
            const auto chip = static_cast<std::int64_t>(std::floor(position));
            const std::int64_t bit = chip / 2;
            const double sign = (splitmix(seed ^ static_cast<std::uint64_t>(bit)) & 1U) ? -1.0 : 1.0;
            const double shape = std::sqrt(2.0) * std::sin(kPi * (position - double(chip)));
            out[i] = sign * (chip % 2 == 0 ? 1.0 : -1.0) * shape;
        } else if (signal.kind == "psk8" || signal.kind == "bpsk") {
            const auto index = static_cast<std::int64_t>(std::floor(t * signal.symbolRateHz));
            const std::uint64_t pick = splitmix(seed ^ static_cast<std::uint64_t>(index));
            if (signal.kind == "bpsk") {
                out[i] = (pick & 1U) ? -1.0 : 1.0;
            } else {
                out[i] = std::polar(1.0, 2.0 * kPi * double(pick % 8U) / 8.0);
            }
        } else if (signal.kind == "ssb_usb" || signal.kind == "ssb_lsb") {
            double audio = 0.0;
            double quad = 0.0;
            for (double tone : signal.tonesHz) {
                audio += std::sin(2.0 * kPi * tone * t);
                quad += -std::cos(2.0 * kPi * tone * t);
            }
            const double n = std::max<double>(1.0, double(signal.tonesHz.size()));
            const double sign = signal.kind == "ssb_usb" ? 1.0 : -1.0;
            out[i] = std::complex<double>(audio / n, sign * quad / n);
        } else {
            throw std::invalid_argument("unbekannte Signalart: '" + signal.kind + "'");
        }
    }
    return out;
}

Samples SynthBackend::synth(std::int64_t start, std::size_t samples) {
    const double rate = rxPlan_.sampleRateHz > 0 ? rxPlan_.sampleRateHz : sampleRateHz(false);
    const double lo = rxLoHz_.load();
    std::vector<std::complex<double>> out(samples);
    if (noiseRms_ > 0.0) {
        // Only here: normal_distribution requires a spread > 0.
        std::normal_distribution<double> normal(0.0, noiseRms_ / std::sqrt(2.0));
        for (auto& v : out) {
            v = {normal(rng_), normal(rng_)};
        }
    }
    const double reference = noiseRms_ > 0.0 ? noiseRms_ : kReferenceRms;
    for (const SynthSignal& signal : signals_) {
        // Below 10 GHz the signal arrives without LNB (direct bands).
        const double offset = signal.downlinkHz - (signal.downlinkHz < 10e9 ? 0.0 : lnbLoHz_) - lo;
        if (std::abs(offset) > rate / 2.0) {
            continue;
        }
        const double amp = reference * std::pow(10.0, signal.snrDb / 20.0);
        const auto env = envelope(signal, start, samples, rate);
        const double step = 2.0 * kPi * offset / rate;
        for (std::size_t i = 0; i < samples; ++i) {
            // The phase from the absolute position, so it stays continuous across blocks.
            const double phase = std::fmod(step * double(start + static_cast<std::int64_t>(i)), 2.0 * kPi);
            out[i] += amp * env[i] * std::polar(1.0, phase);
        }
    }
    // The transponder loopback: TX samples at their RX position, moved from the
    // TX LO through the transponder and the LNB to the RX LO.
    std::vector<std::pair<std::int64_t, Samples>> echoes;
    double gain = 0.0;
    double shift = 0.0;
    {
        std::lock_guard lock(mutex_);
        gain = echoGain_;
        if (gain > 0.0) {
            shift = txPlan_.loHz + qo100::kTransponderShift + echoErrorHz_ - lnbLoHz_ - lo;
            const auto end = start + static_cast<std::int64_t>(samples);
            std::erase_if(echo_, [&](const auto& e) {
                return e.first + static_cast<std::int64_t>(e.second.size()) < start - 1'000'000;
            });
            for (const auto& e : echo_) {
                if (e.first < end && e.first + static_cast<std::int64_t>(e.second.size()) > start) {
                    echoes.push_back(e);
                }
            }
        }
    }
    for (const auto& [at, chunk] : echoes) {
        if (std::abs(shift) > rate / 2.0) {
            break;
        }
        const double step = 2.0 * kPi * shift / rate;
        for (std::size_t i = 0; i < chunk.size(); ++i) {
            const std::int64_t pos = at + static_cast<std::int64_t>(i);
            if (pos < start || pos >= start + static_cast<std::int64_t>(samples)) {
                continue;
            }
            const double phase = std::fmod(step * double(pos), 2.0 * kPi);
            const std::complex<double> v(chunk[i].real(), chunk[i].imag());
            out[static_cast<std::size_t>(pos - start)] += gain * v * std::polar(1.0, phase);
        }
    }
    Samples result(samples);
    for (std::size_t i = 0; i < samples; ++i) {
        result[i] = {static_cast<float>(out[i].real()), static_cast<float>(out[i].imag())};
    }
    return result;
}

void SynthBackend::setTransponderEcho(double gain, double delayS, double errorHz) {
    std::lock_guard lock(mutex_);
    echoGain_ = gain;
    echoDelayS_ = delayS;
    echoErrorHz_ = errorHz;
    echo_.clear();
}

void SynthBackend::writeAttr(const std::string& dev, const std::string& attr, const std::string& value,
                             const std::string& ch, bool out) {
    MemoryBackend::writeAttr(dev, attr, value, ch, out);
    if (dev == kPhy && attr == "frequency" && ch == kRxLoChannel && out) {
        rxLoHz_ = std::stod(value);
    }
}

void SynthBackend::startRx(const StreamPlan& plan) {
    // As on the device: the plan sets LO and bandwidth, the rate stays what was
    // negotiated.
    setLoHz(plan.loHz, false);
    std::lock_guard lock(mutex_);
    rxPlan_ = plan;
    rxRunning_ = true;
    pos_ = 0;
    rxStats_ = {};
    rxT0_ = std::chrono::steady_clock::now();
    rxDue_ = rxT0_;
}

Samples SynthBackend::readRx() {
    std::int64_t start = 0;
    std::size_t samples = 0;
    {
        std::unique_lock lock(mutex_);
        if (!rxRunning_) {
            throw DeviceError("RX läuft nicht");
        }
        samples = static_cast<std::size_t>(rxPlan_.bufferSamples);
        if (realtime_) {
            rxDue_ += std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                std::chrono::duration<double>(rxPlan_.secondsPerBuffer()));
            wake_.wait_until(lock, rxDue_, [this] { return !rxRunning_; });
            if (!rxRunning_) {
                throw DeviceError("RX läuft nicht");
            }
        }
        start = pos_;
        pos_ += static_cast<std::int64_t>(samples);
    }
    Samples block = synth(start, samples);
    std::lock_guard lock(mutex_);
    rxStats_.buffers += 1;
    rxStats_.samples += static_cast<std::int64_t>(samples);
    rxStats_.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - rxT0_).count();
    return block;
}

void SynthBackend::stopRx() {
    std::lock_guard lock(mutex_);
    rxRunning_ = false;
    wake_.notify_all();
}

StreamStats SynthBackend::rxStats() {
    std::lock_guard lock(mutex_);
    return rxStats_;
}

void SynthBackend::startTx(const StreamPlan& plan) {
    setLoHz(plan.loHz, true);
    std::lock_guard lock(mutex_);
    txPlan_ = plan;
    txRunning_ = true;
    txStats_ = {};
    txDue_ = std::chrono::steady_clock::now();
}

void SynthBackend::writeTx(const Samples& samples) {
    std::unique_lock lock(mutex_);
    if (!txRunning_) {
        throw DeviceError("TX läuft nicht");
    }
    // Accept at the sample clock like the device; otherwise the TX thread spins idle.
    txDue_ += std::chrono::duration_cast<std::chrono::steady_clock::duration>(
        std::chrono::duration<double>(double(samples.size()) / txPlan_.sampleRateHz));
    wake_.wait_until(lock, txDue_, [this] { return !txRunning_; });
    txStats_.buffers += 1;
    txStats_.samples += static_cast<std::int64_t>(samples.size());
    if (echoGain_ > 0.0 && rxRunning_ && rxPlan_.sampleRateHz == txPlan_.sampleRateHz) {
        // These samples went out over the last block duration, up to txDue_.
        const double sentS = std::chrono::duration<double>(txDue_ - rxT0_).count() -
                             double(samples.size()) / txPlan_.sampleRateHz;
        echo_.emplace_back(static_cast<std::int64_t>(std::llround((sentS + echoDelayS_) * rxPlan_.sampleRateHz)),
                           samples);
    }
    lock.unlock();
    if (txTap) {
        txTap(samples);
    }
}

void SynthBackend::stopTx() {
    std::lock_guard lock(mutex_);
    txRunning_ = false;
    wake_.notify_all();
}

StreamStats SynthBackend::txStats() {
    std::lock_guard lock(mutex_);
    return txStats_;
}

} // namespace styxmtr::device
