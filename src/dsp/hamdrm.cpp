#include "dsp/hamdrm.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <utility>

#include "dect2/hfdig/hfdig_hamdrm.h"

namespace styxmtr::dsp::hamdrm {

namespace {

constexpr int kModemRate = 8'000;
// The signal ends at 2850 Hz plus the tuning error. What folds back from above
// 4 kHz lands above 3 kHz as long as the filter is down at 5 kHz.
constexpr double kPassHz = 3'100.0;
constexpr double kStopHz = 4'900.0;
constexpr std::size_t kNameMax = 80;

double besselI0(double x) {
    double sum = 1.0;
    double term = 1.0;
    for (int k = 1; k < 50; ++k) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }
    return sum;
}

// The decoder takes the distance to the nearest point for the noise. With many points a
// wrong one is always near, so a weak signal reads far too good: with 64-QAM 8 dB read
// 14. Measured with white noise in mode A (23 Dec 2026): S/N in 3 kHz against reading.
// Modes B and E read up to 1 dB less, so they come out a little too low, never too high.
double trueSnrDb(int qam, double reading) {
    constexpr std::array<double, 12> kTrue = {0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 24};
    constexpr std::array<double, 12> kRead4 = {1.5, 3.2, 4.4, 6.0, 7.8, 9.7, 11.6, 13.6, 15.5, 17.4, 19.3, 22.8};
    constexpr std::array<double, 12> kRead16 = {2.7, 6.0, 7.6, 8.8, 9.9, 11.0, 12.3, 13.8, 15.6, 17.5, 19.5, 23.2};
    constexpr std::array<double, 12> kRead64 = {6.0, 8.0, 10.5, 12.4, 14.0, 15.3, 16.2, 17.0, 17.8, 18.7, 20.1, 23.6};
    const std::array<double, 12>& read = qam == 64 ? kRead64 : qam == 16 ? kRead16 : kRead4;
    if (reading <= read.front()) {
        return kTrue.front();
    }
    for (std::size_t i = 1; i < read.size(); ++i) {
        if (reading < read[i]) {
            return kTrue[i - 1] + (kTrue[i] - kTrue[i - 1]) * (reading - read[i - 1]) / (read[i] - read[i - 1]);
        }
    }
    return kTrue.back() + reading - read.back();
}

// Rational resampling down to 8 kHz with one exact set of taps per phase.
class ToModemRate {
public:
    explicit ToModemRate(double rateHz) {
        const long rate = std::lround(rateHz);
        if (!(rateHz >= kModemRate) || rateHz > 768'000.0 || std::abs(rateHz - double(rate)) > 1e-6) {
            throw std::invalid_argument("HamDRM: unsupported audio rate");
        }
        const long common = std::gcd(rate, long(kModemRate));
        up_ = int(kModemRate / common);
        down_ = int(rate / common);
        if (up_ > 640) {
            throw std::invalid_argument("HamDRM: unsupported audio rate");
        }
        if (up_ == 1 && down_ == 1) {
            return;
        }
        constexpr double beta = 5.65; // 60 dB
        taps_ = int(std::ceil(3.7 * double(rate) / (kStopHz - kPassHz))) + 1;
        const double cutoff = 0.5 * (kPassHz + kStopHz) / double(rate);
        const double half = 0.5 * taps_;
        kernel_.resize(std::size_t(up_) * std::size_t(taps_));
        for (int p = 0; p < up_; ++p) {
            double sum = 0.0;
            float* row = &kernel_[std::size_t(p) * std::size_t(taps_)];
            for (int k = 0; k < taps_; ++k) {
                const double t = k + 1 - half - double(p) / up_;
                const double r = t / half;
                const double window = besselI0(beta * std::sqrt(std::max(0.0, 1.0 - r * r)));
                const double sinc = t == 0.0 ? 2.0 * cutoff : std::sin(2.0 * kPi * cutoff * t) / (kPi * t);
                row[k] = float(sinc * window);
                sum += double(row[k]);
            }
            for (int k = 0; k < taps_; ++k) {
                row[k] = float(double(row[k]) / sum);
            }
        }
        reset();
    }

    void reset() {
        history_.assign(std::size_t(std::max(0, taps_ - 1)), 0.0F);
        at_ = 0;
        phase_ = 0;
    }

    const FVec& operator()(const float* x, std::size_t n) {
        out_.clear();
        if (taps_ == 0) {
            out_.assign(x, x + n);
            return out_;
        }
        history_.insert(history_.end(), x, x + n);
        while (at_ + std::size_t(taps_) <= history_.size()) {
            const float* row = &kernel_[std::size_t(phase_) * std::size_t(taps_)];
            const float* in = &history_[at_];
            float sum = 0.0F;
            for (int k = 0; k < taps_; ++k) {
                sum += row[k] * in[k];
            }
            out_.push_back(sum);
            phase_ += down_;
            at_ += std::size_t(phase_ / up_);
            phase_ %= up_;
        }
        const std::size_t used = std::min(at_, history_.size());
        history_.erase(history_.begin(), history_.begin() + std::ptrdiff_t(used));
        at_ -= used;
        return out_;
    }

private:
    int up_ = 1;
    int down_ = 1;
    int taps_ = 0; // 0 = already at the modem rate
    int phase_ = 0;
    std::size_t at_ = 0;
    FVec kernel_;
    FVec history_;
    FVec out_;
};

} // namespace

std::string safeFileName(const std::string& name) {
    std::string out;
    for (const char c : name) {
        const bool plain = c >= 32 && c < 127 && std::string("<>:\"/\\|?*").find(c) == std::string::npos;
        out += plain ? c : '_';
    }
    if (out.size() > kNameMax) {
        // Keep the extension.
        const std::size_t dot = out.rfind('.');
        const std::string ext = dot != std::string::npos && out.size() - dot <= 8 ? out.substr(dot) : std::string();
        out = out.substr(0, kNameMax - ext.size()) + ext;
    }
    const auto trim = [](char c) { return c == '.' || c == ' '; };
    while (!out.empty() && trim(out.back())) {
        out.pop_back();
    }
    out.erase(out.begin(), std::find_if_not(out.begin(), out.end(), trim));
    if (out.empty()) {
        return "hamdrm";
    }
    std::string stem = out.substr(0, out.find('.'));
    while (!stem.empty() && stem.back() == ' ') {
        stem.pop_back();
    }
    for (char& c : stem) {
        c = c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
    }
    const bool numbered = stem.size() == 4 && (stem.rfind("COM", 0) == 0 || stem.rfind("LPT", 0) == 0) &&
                          stem[3] >= '0' && stem[3] <= '9';
    if (numbered || stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL") {
        out = "_" + out;
    }
    return out;
}

struct Receiver::Impl {
    explicit Impl(double rateHz) : resample(rateHz) {}

    void deliver() {
        dect2::HfdigHamdrmTelemetry t;
        decoder.telemetry(t);
        // Newest first; several can complete within one block.
        for (auto it = t.history.rbegin(); it != t.history.rend(); ++it) {
            const dect2::HamdrmFile& f = **it;
            if (f.id <= lastId) {
                continue;
            }
            lastId = f.id;
            if (callback) {
                callback({f.id, safeFileName(f.name), f.callsign, f.mime, f.transmissions, f.data});
            }
        }
    }

    ToModemRate resample;
    dect2::HfdigHamdrm decoder;
    std::function<void(const File&)> callback;
    std::uint64_t lastId = 0;
};

Receiver::Receiver(double rateHz) : impl_(std::make_unique<Impl>(rateHz)) {}
Receiver::~Receiver() = default;

void Receiver::feed(const float* samples, std::size_t count) {
    // In short pieces, so that no more files complete at once than the decoder keeps.
    constexpr std::size_t kPiece = 4'096;
    for (std::size_t at = 0; at < count; at += kPiece) {
        const FVec& x = impl_->resample(samples + at, std::min(kPiece, count - at));
        if (!x.empty()) {
            impl_->decoder.feedAudio(x.data(), x.size());
            impl_->deliver();
        }
    }
}

void Receiver::reset() {
    impl_->resample.reset();
    impl_->decoder.reset();
}

Status Receiver::status() const {
    dect2::HfdigHamdrmTelemetry t;
    impl_->decoder.telemetry(t);
    Status s;
    s.framesOk = t.framesOk;
    s.framesBad = t.framesBad;
    // Speech and noise can pass the synchronisation for a moment. It counts as a
    // signal once the parameters were read, which are protected by a checksum.
    if (t.occ < 0) {
        return s;
    }
    s.state = t.state == 1 ? Status::State::Receiving : t.state == 2 ? Status::State::Ended : Status::State::Searching;
    if (t.mode >= 0) {
        s.mode = dect2::hamdrmModeName(t.mode)[0];
    }
    s.bandwidthKhz = dect2::hamdrmOccupancyKhz(t.occ);
    if (t.qam >= 0) {
        s.qam = dect2::hamdrmQam(t.qam);
    }
    s.highProtection = t.prot == 0;
    s.snrDb = trueSnrDb(s.qam, double(t.snrDb));
    s.offsetHz = t.offsetHz;
    if (t.haveFile) {
        s.name = t.name.empty() ? std::string() : safeFileName(t.name);
        s.callsign = t.callsign;
        s.segmentsTotal = t.segTotal;
        s.segmentsReceived = t.segHave;
        s.missing = t.missing;
        s.fileDone = t.fileDone;
        s.transportId = t.transportId;
    }
    return s;
}

Progress Receiver::progress() const {
    Progress p;
    impl_->decoder.partial(p.segments, p.start);
    return p;
}

namespace {

Gap gapFrom(const dect2::HamdrmGap& from) {
    Gap gap;
    if (from.mode < 0 || from.occ < 0 || from.qam < 0) {
        return gap;
    }
    gap.transportId = from.transportId;
    gap.segmentBytes = from.segmentBytes;
    gap.segmentsTotal = from.segTotal;
    gap.name = from.name.empty() ? std::string() : safeFileName(from.name);
    gap.missing = from.missing;
    gap.mode = dect2::hamdrmModeName(from.mode)[0];
    gap.bandwidthKhz = dect2::hamdrmOccupancyKhz(from.occ);
    gap.qam = dect2::hamdrmQam(from.qam);
    gap.highProtection = from.prot == 0;
    return gap;
}

} // namespace

Gap Receiver::gap() const {
    dect2::HamdrmGap from;
    return impl_->decoder.gap(from) ? gapFrom(from) : Gap();
}

std::vector<Gap> Receiver::gaps() const {
    std::vector<Gap> out;
    for (const dect2::HamdrmGap& from : impl_->decoder.gaps()) {
        if (Gap gap = gapFrom(from); !gap.missing.empty()) {
            out.push_back(std::move(gap));
        }
    }
    return out;
}

void Receiver::onFile(std::function<void(const File&)> callback) {
    impl_->callback = std::move(callback);
}

} // namespace styxmtr::dsp::hamdrm
