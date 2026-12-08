#include "dsp/notch.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>

#include "dsp/filters.h"

namespace styxmtr::dsp {

namespace {

constexpr std::size_t kFrame = 8192;
constexpr int kHop = 2048;
constexpr int kMaxNotches = 3;
constexpr double kThresholdDb = 15.0;
constexpr double kNarrowDb = 12.0;
constexpr double kNarrowHz = 25.0;
constexpr double kHoldS = 0.5;
constexpr double kAnchorHz = 3.0;
constexpr double kTrackHz = 6.0;
constexpr double kFollow = 0.3;
constexpr double kReleaseS = 0.4;
constexpr double kWidthHz = 30.0;
constexpr double kRampS = 0.03;
constexpr double kEdgeMarginHz = 40.0;

double median(std::vector<double> values) {
    const std::size_t n = values.size();
    std::sort(values.begin(), values.end());
    return n % 2 ? values[n / 2] : (values[n / 2 - 1] + values[n / 2]) / 2.0;
}

} // namespace

AutoNotch::AutoNotch(double rateHz)
    : rate_(rateHz), buf_(kFrame, cd(0.0, 0.0)), window_(hanning(static_cast<int>(kFrame))),
      r_(1.0 - kPi * kWidthHz / rateHz), hold_(std::max(1, static_cast<int>(std::ceil(kHoldS * rateHz / kHop)))),
      release_(std::max(1, static_cast<int>(std::ceil(kReleaseS * rateHz / kHop)))),
      ramp_(1.0 / std::max(1.0, kRampS * rateHz)) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    freqs_.resize(kFrame);
    for (std::size_t i = 0; i < kFrame; ++i) {
        freqs_[i] = (double(i) - double(kFrame / 2)) * rate_ / double(kFrame);
    }
}

void AutoNotch::setEnabled(bool on) {
    if (on && !enabled_) {
        std::fill(buf_.begin(), buf_.end(), cd(0.0, 0.0));
        since_ = 0;
        notches_.erase(std::remove_if(notches_.begin(), notches_.end(), [](const Notch& n) { return n.depth <= 0.0; }),
                       notches_.end());
    }
    enabled_ = on;
}

void AutoNotch::setBand(double lowHz, double highHz) {
    if (!(lowHz < highHz)) {
        throw std::invalid_argument("der Durchlass braucht unten < oben");
    }
    band_ = {lowHz, highHz};
}

std::vector<double> AutoNotch::notchesHz() const {
    std::vector<double> out;
    for (const Notch& n : notches_) {
        if (n.active) {
            out.push_back(std::nearbyint(n.freqHz * 10.0) / 10.0);
        }
    }
    return out;
}

void AutoNotch::reset() {
    std::fill(buf_.begin(), buf_.end(), cd(0.0, 0.0));
    since_ = 0;
    notches_.clear();
}

CVec AutoNotch::operator()(const CVec& z) {
    if (z.empty()) {
        return {};
    }
    if (!enabled_ && notches_.empty()) {
        return z;
    }
    CDVec x(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        x[i] = cd(z[i].real(), z[i].imag());
    }
    CDVec out(x.size());
    std::size_t pos = 0;
    while (pos < x.size()) {
        const std::size_t n = std::min(x.size() - pos, static_cast<std::size_t>(kHop - since_));
        const CDVec seg(x.begin() + static_cast<std::ptrdiff_t>(pos), x.begin() + static_cast<std::ptrdiff_t>(pos + n));
        const CDVec y = apply(seg);
        std::copy(y.begin(), y.end(), out.begin() + static_cast<std::ptrdiff_t>(pos));
        buf_.erase(buf_.begin(), buf_.begin() + static_cast<std::ptrdiff_t>(n));
        buf_.insert(buf_.end(), seg.begin(), seg.end());
        since_ += static_cast<int>(n);
        pos += n;
        if (since_ >= kHop) {
            since_ = 0;
            if (enabled_) {
                analyse();
            } else {
                for (Notch& notch : notches_) {
                    notch.active = false;
                }
            }
        }
    }
    notches_.erase(std::remove_if(notches_.begin(), notches_.end(),
                                  [this](const Notch& n) { return !(n.active || n.depth > 0.0 || enabled_); }),
                   notches_.end());
    CVec result(out.size());
    for (std::size_t i = 0; i < out.size(); ++i) {
        result[i] = cf(static_cast<float>(out[i].real()), static_cast<float>(out[i].imag()));
    }
    return result;
}

CDVec AutoNotch::apply(const CDVec& x) {
    CDVec y = x;
    for (Notch& notch : notches_) {
        const CDVec filtered = filter(notch, y);
        const double target = notch.active ? 1.0 : 0.0;
        if (notch.depth == target && target == 0.0) {
            continue;
        }
        double last = notch.depth;
        for (std::size_t i = 0; i < y.size(); ++i) {
            const double step = double(i + 1) * ramp_;
            const double d = target > notch.depth ? std::min(notch.depth + step, target)
                                                  : std::max(notch.depth - step, target);
            y[i] = y[i] + d * (filtered[i] - y[i]);
            last = d;
        }
        notch.depth = y.empty() ? notch.depth : last;
    }
    return y;
}

CDVec AutoNotch::filter(Notch& notch, const CDVec& x) const {
    const cd a = std::exp(cd(0.0, 2.0 * kPi * notch.freqHz / rate_));
    const cd p = r_ * a;
    CDVec y = x;
    for (int k = 0; k < kSections; ++k) {
        CDVec v(y.size());
        cd previousX = notch.xPrev[static_cast<std::size_t>(k)];
        for (std::size_t i = 0; i < y.size(); ++i) {
            v[i] = y[i] - a * previousX;
            previousX = y[i];
        }
        notch.xPrev[static_cast<std::size_t>(k)] = y.back();
        cd previousY = notch.yPrev[static_cast<std::size_t>(k)];
        for (std::size_t i = 0; i < v.size(); ++i) {
            previousY = p * previousY + v[i];
            y[i] = previousY;
        }
        notch.yPrev[static_cast<std::size_t>(k)] = previousY;
    }
    return y;
}

std::vector<double> AutoNotch::candidates() const {
    CDVec frame(kFrame);
    for (std::size_t i = 0; i < kFrame; ++i) {
        frame[i] = buf_[i] * window_[i];
    }
    const CDVec spectrum = fft(frame, kFrame);
    DVec power(kFrame);
    for (std::size_t i = 0; i < kFrame; ++i) {
        power[i] = std::norm(spectrum[(i + kFrame / 2) % kFrame]); // fftshift
    }
    const double low = band_.first + kEdgeMarginHz;
    const double high = band_.second - kEdgeMarginHz;
    const auto i0 = static_cast<std::size_t>(std::lower_bound(freqs_.begin(), freqs_.end(), low) - freqs_.begin());
    const auto i1 = static_cast<std::size_t>(std::lower_bound(freqs_.begin(), freqs_.end(), high) - freqs_.begin());
    if (i1 < i0 + 8) {
        return {};
    }
    const double floor = median(
        DVec(power.begin() + static_cast<std::ptrdiff_t>(i0), power.begin() + static_cast<std::ptrdiff_t>(i1)));
    if (floor <= 0.0) {
        return {};
    }
    const double df = rate_ / double(kFrame);
    const auto nb = static_cast<std::size_t>(std::max(2L, pyRound(kNarrowHz / df)));
    const double threshold = floor * std::pow(10.0, kThresholdDb / 10.0);
    const double narrow = std::pow(10.0, -kNarrowDb / 10.0);
    std::vector<std::pair<double, double>> found;
    for (std::size_t i = i0 + 1; i + 1 < i1; ++i) {
        if (!(power[i] > threshold && power[i] >= power[i - 1] && power[i] > power[i + 1])) {
            continue;
        }
        if (i < nb || i + nb >= power.size()) {
            continue;
        }
        const double peak = power[i];
        if (std::max(power[i - nb], power[i + nb]) > peak * narrow) {
            continue;
        }
        const double la = std::log(power[i - 1] + 1e-300);
        const double lb = std::log(power[i] + 1e-300);
        const double lc = std::log(power[i + 1] + 1e-300);
        const double den = la - 2.0 * lb + lc;
        const double delta = den < 0.0 ? 0.5 * (la - lc) / den : 0.0;
        found.emplace_back(peak, freqs_[i] + delta * df);
    }
    // Python: found.sort(reverse=True), i.e. by power, ties broken by frequency
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a > b; });
    std::vector<double> out;
    for (std::size_t i = 0; i < found.size() && i < 2 * kMaxNotches; ++i) {
        out.push_back(found[i].second);
    }
    return out;
}

int AutoNotch::activeCount() const {
    return static_cast<int>(std::count_if(notches_.begin(), notches_.end(), [](const Notch& n) { return n.active; }));
}

void AutoNotch::hit(Notch& notch, double hz) {
    notch.misses = 0;
    if (notch.active) {
        notch.freqHz += kFollow * (hz - notch.freqHz);
        return;
    }
    if (notch.hits == 0 || std::abs(hz - notch.anchorHz) > kAnchorHz) {
        notch.anchorHz = hz;
        notch.hits = 0;
    }
    notch.freqHz = hz;
    ++notch.hits;
    if (notch.hits >= hold_ && activeCount() < kMaxNotches) {
        notch.active = true;
    }
}

void AutoNotch::analyse() {
    std::vector<double> free = candidates();
    for (Notch& notch : notches_) {
        std::optional<std::size_t> best;
        double bestDistance = 0.0;
        for (std::size_t i = 0; i < free.size(); ++i) {
            const double distance = std::abs(free[i] - notch.freqHz);
            if (!best || distance < bestDistance) {
                best = i;
                bestDistance = distance;
            }
        }
        if (!best || bestDistance > kTrackHz) {
            ++notch.misses;
            if (!notch.active || notch.misses >= release_) {
                notch.active = false;
                notch.hits = 0;
            }
            continue;
        }
        const double nearest = free[*best];
        free.erase(free.begin() + static_cast<std::ptrdiff_t>(*best));
        hit(notch, nearest);
    }
    notches_.erase(std::remove_if(notches_.begin(), notches_.end(),
                                  [](const Notch& n) { return !(n.hits > 0 || n.active || n.depth > 0.0); }),
                   notches_.end());
    for (double f : free) {
        if (notches_.size() >= 2 * kMaxNotches) {
            break;
        }
        Notch fresh;
        fresh.freqHz = f;
        fresh.anchorHz = f;
        notches_.push_back(fresh);
    }
}

} // namespace styxmtr::dsp
