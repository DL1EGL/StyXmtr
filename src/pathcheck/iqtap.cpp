#include "pathcheck/iqtap.h"

#include <algorithm>

namespace styxmtr::pathcheck {

namespace {

double side(const std::string& mode) {
    return mode.rfind("USB", 0) == 0 || mode.rfind("usb", 0) == 0 ? 1.0 : -1.0;
}

} // namespace

IqTap::IqTap(double rateHz, std::map<std::string, double> centresHz)
    : rate_(rateHz), factor_(std::size_t(std::max(1L, dsp::pyRound(rateHz / kTapRateHz)))),
      outRate_(rateHz / double(factor_)), centres_(std::move(centresHz)) {
    for (const auto& [name, hz] : centres_) {
        (void)hz;
        chunks_[name];
    }
}

void IqTap::feed(const dsp::CVec& iq) {
    if (iq.empty()) {
        return;
    }
    CDVec x(rest_);
    x.reserve(rest_.size() + iq.size());
    for (const dsp::cf& v : iq) {
        x.emplace_back(double(v.real()), double(v.imag()));
    }
    const std::size_t nutz = (x.size() / factor_) * factor_;
    rest_.assign(x.begin() + std::ptrdiff_t(nutz), x.end());
    if (nutz == 0) {
        return;
    }
    for (const auto& [name, mitte] : centres_) {
        CDVec& out = chunks_[name];
        for (std::size_t blk = 0; blk < nutz; blk += factor_) {
            cd acc(0.0, 0.0);
            for (std::size_t i = blk; i < blk + factor_; ++i) {
                const double t = double(n_ + std::int64_t(i)) / rate_;
                acc += x[i] * std::exp(cd(0.0, -2.0 * kPi * mitte * t));
            }
            const cd m = acc / double(factor_);
            // Stored as complex64, as in Python.
            out.emplace_back(double(float(m.real())), double(float(m.imag())));
        }
    }
    n_ += std::int64_t(nutz);
}

CDVec IqTap::stream(const std::string& name) const {
    const auto it = chunks_.find(name);
    return it == chunks_.end() ? CDVec{} : it->second;
}

double lineDb(const CDVec& x, double rateHz, double atHz, double spanHz) {
    const std::size_t n = pow2AtLeast(double(std::max<std::size_t>(x.size(), 2)), 1);
    const DVec window = hanning(x.size());
    CDVec xw(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        xw[i] = x[i] * window[i];
    }
    const CDVec z = dsp::fft(xw, n);
    const double ws = sum(window);
    const DVec f = dsp::npy::fftfreq(n, 1.0 / rateHz);
    double best = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        if (std::abs(f[i] - atHz) <= spanHz) {
            best = std::max(best, std::abs(z[i]) / ws);
        }
    }
    return 20 * std::log10(std::max(best, 1e-15));
}

std::pair<std::size_t, std::size_t> findToneWindow(const CDVec& x, double rateHz, double atHz, double seconds) {
    DVec y(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double t = double(i) / rateHz;
        y[i] = std::abs(x[i] * std::exp(cd(0.0, -2.0 * kPi * atHz * t)));
    }
    const auto breit = std::size_t(std::max(1L, dsp::pyRound(0.02 * rateHz)));
    const DVec huelle = movingAverageSame(y, breit);
    const auto n = std::size_t(dsp::pyRound(seconds * rateHz));
    if (n >= huelle.size()) {
        return {0, huelle.size()};
    }
    double s = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        s += huelle[i];
    }
    double best = s;
    std::size_t a = 0;
    for (std::size_t i = 1; i + n <= huelle.size(); ++i) {
        s += huelle[i + n - 1] - huelle[i - 1];
        if (s > best) {
            best = s;
            a = i;
        }
    }
    return {a, a + n};
}

IqMeasure measureIq(const IqTap& tap, const std::string& mode, double pilotHz, double pilotS) {
    const double seite = side(mode);
    const CDVec traeger = tap.stream("carrier");
    const double rate = tap.outRateHz();
    const auto [a, b] = findToneWindow(traeger, rate, seite * pilotHz, pilotS);
    const auto rand = std::size_t(0.2 * double(b - a));
    const CDVec stueck(traeger.begin() + std::ptrdiff_t(a + rand), traeger.begin() + std::ptrdiff_t(b - rand));
    const CDVec image = tap.stream("image");
    const std::size_t ia = std::min(a + rand, image.size());
    const std::size_t ib = std::min(std::max(ia, b - rand), image.size());
    const CDVec spiegel(image.begin() + std::ptrdiff_t(ia), image.begin() + std::ptrdiff_t(ib));
    IqMeasure m;
    m.wantedDb = lineDb(stueck, rate, seite * pilotHz);
    m.carrierDb = lineDb(stueck, rate, 0.0);
    m.sidebandDb = lineDb(stueck, rate, -seite * pilotHz);
    m.imageDb = lineDb(spiegel, rate, 0.0);
    return m;
}

std::map<std::string, double> tapCentres(double carrierBbHz, const std::string& mode, double pilotHz) {
    const double seite = side(mode);
    return {{"carrier", carrierBbHz}, {"image", -(carrierBbHz + seite * pilotHz)}};
}

} // namespace styxmtr::pathcheck
