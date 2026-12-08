#include "pathcheck/analyze.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace styxmtr::pathcheck {

namespace {

double db10(double x) {
    return 10.0 * std::log10(std::max(x, 1e-30));
}

// Index of the largest value under the mask (zero elsewhere), like
// np.argmax(np.where(maske, spek, 0.0)).
std::size_t maskedArgmax(const DVec& spek, const std::vector<bool>& maske) {
    std::size_t best = 0;
    double bestValue = maske.empty() || !maske[0] ? 0.0 : spek[0];
    for (std::size_t i = 1; i < spek.size(); ++i) {
        const double v = maske[i] ? spek[i] : 0.0;
        if (v > bestValue) {
            bestValue = v;
            best = i;
        }
    }
    return best;
}

long pyModLong(long a, long n) {
    long r = a % n;
    return r < 0 ? r + n : r;
}

// Welch average of the power, and the number of segments.
std::pair<DVec, int> welchPower(const DVec& z, std::size_t nperseg) {
    const DVec window = hanning(nperseg);
    DVec acc(nperseg / 2 + 1, 0.0);
    int k = 0;
    for (std::size_t a = 0; a + nperseg <= z.size(); a += nperseg / 2) {
        DVec seg(nperseg);
        for (std::size_t i = 0; i < nperseg; ++i) {
            seg[i] = z[a + i] * window[i];
        }
        const CDVec f = dsp::rfft(seg);
        for (std::size_t i = 0; i < f.size(); ++i) {
            acc[i] += std::norm(f[i]);
        }
        ++k;
    }
    if (k == 0) {
        throw std::invalid_argument("Segment kuerzer als ein Welch-Abschnitt");
    }
    for (double& v : acc) {
        v /= double(k);
    }
    return {acc, k};
}

} // namespace

DVec Transfer::errorDb() const {
    if (power) {
        return powerError;
    }
    DVec out(coherence.size());
    for (std::size_t i = 0; i < coherence.size(); ++i) {
        const double g2 = std::clamp(coherence[i], 1e-6, 1.0);
        const double rel = std::sqrt((1.0 - g2) / (2.0 * double(std::max(segments, 1)) * g2));
        out[i] = 20.0 * std::log10(1.0 + rel);
    }
    return out;
}

Transfer transferH1(const DVec& x, const DVec& y, double rateHz, std::size_t nperseg) {
    const std::size_t schritt = nperseg / 2;
    const DVec window = hanning(nperseg);
    const std::size_t bins = nperseg / 2 + 1;
    DVec sxx(bins, 0.0);
    DVec syy(bins, 0.0);
    CDVec sxy(bins, cd(0.0, 0.0));
    int count = 0;
    const std::size_t len = std::min(x.size(), y.size());
    DVec sx(nperseg);
    DVec sy(nperseg);
    for (std::size_t a = 0; a + nperseg <= len; a += schritt) {
        for (std::size_t i = 0; i < nperseg; ++i) {
            sx[i] = x[a + i] * window[i];
            sy[i] = y[a + i] * window[i];
        }
        const CDVec fx = dsp::rfft(sx);
        const CDVec fy = dsp::rfft(sy);
        for (std::size_t i = 0; i < bins; ++i) {
            sxx[i] += std::norm(fx[i]);
            syy[i] += std::norm(fy[i]);
            sxy[i] += std::conj(fx[i]) * fy[i];
        }
        ++count;
    }
    if (count == 0) {
        throw std::invalid_argument("Segment kuerzer als ein Welch-Abschnitt");
    }
    Transfer tr;
    tr.freqs = rfftfreq(nperseg, 1.0 / rateHz);
    tr.h.resize(bins);
    tr.coherence.resize(bins);
    for (std::size_t i = 0; i < bins; ++i) {
        tr.h[i] = sxy[i] / std::max(sxx[i], 1e-30);
        tr.coherence[i] = std::norm(sxy[i]) / std::max(sxx[i] * syy[i], 1e-30);
    }
    tr.segments = count;
    return tr;
}

Transfer transferPower(const DVec& x, const DVec& y, const DVec& yNoise, double rateHz, std::size_t nperseg,
                       std::size_t smoothBins) {
    auto [pxx, k] = welchPower(x, nperseg);
    auto [pyy, ky] = welchPower(y, nperseg);
    auto [pnn, kn] = welchPower(yNoise, nperseg);
    (void)ky;
    if (smoothBins > 1) {
        const DVec kern(smoothBins, 1.0 / double(smoothBins));
        pxx = convolveSame(pxx, kern);
        pyy = convolveSame(pyy, kern);
        pnn = convolveSame(pnn, kern);
    }
    Transfer tr;
    tr.power = true;
    tr.freqs = rfftfreq(nperseg, 1.0 / rateHz);
    tr.segments = k;
    const std::size_t bins = pxx.size();
    tr.h.resize(bins);
    tr.coherence.resize(bins);
    tr.powerError.resize(bins);
    for (std::size_t i = 0; i < bins; ++i) {
        const double nutz = pyy[i] - pnn[i];
        tr.h[i] = std::sqrt(std::max(nutz, 0.0) / std::max(pxx[i], 1e-30));
        const double snr = std::max(nutz, 1e-30) / std::max(pnn[i], 1e-30);
        tr.coherence[i] = snr / (1.0 + snr);
        const double rel = std::sqrt(pyy[i] * pyy[i] / double(k) + pnn[i] * pnn[i] / double(kn)) /
                           std::max(nutz, 1e-30) / std::sqrt(double(std::max<std::size_t>(smoothBins, 1)));
        tr.powerError[i] = 10.0 * std::log10(1.0 + std::min(rel, 1e6));
    }
    return tr;
}

Response response(const Transfer& tr, std::array<double, 2> bandHz, double refHz, double minCoherence,
                  double maxErrorDb) {
    const DVec& f = tr.freqs;
    const std::size_t n = f.size();
    DVec betrag(n);
    for (std::size_t i = 0; i < n; ++i) {
        betrag[i] = std::abs(tr.h[i]);
    }
    const double ref = interp(refHz, f, betrag);
    Response r;
    r.freqs = f;
    r.levelDb.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double q = betrag[i] / std::max(ref, 1e-30);
        r.levelDb[i] = db10(q * q);
    }
    const double df = f[1] - f[0];
    if (tr.power) {
        r.groupDelayMs.assign(n, std::nan(""));
    } else {
        DVec phase(n);
        for (std::size_t i = 0; i < n; ++i) {
            phase[i] = std::arg(tr.h[i]);
        }
        DVec gd = gradient(unwrap(phase), df);
        for (double& v : gd) {
            v = -v / (2 * kPi) * 1e3;
        }
        r.groupDelayMs = movingAverageSame(gd, std::size_t(std::max(1, int(50.0 / df))));
    }
    const DVec err = tr.errorDb();
    r.valid.assign(n, false);
    double abw = -1.0;
    double gdMin = std::numeric_limits<double>::infinity();
    double gdMax = -std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < n; ++i) {
        const bool imBand = f[i] >= bandHz[0] && f[i] <= bandHz[1];
        const bool reliable = tr.coherence[i] >= minCoherence || err[i] <= maxErrorDb;
        r.valid[i] = imBand && (reliable || r.levelDb[i] < -kStopbandDb);
        if (!r.valid[i]) {
            continue;
        }
        abw = std::max(abw, std::abs(r.levelDb[i]));
        if (r.levelDb[i] >= -kStopbandDb && std::isfinite(r.groupDelayMs[i])) {
            gdMin = std::min(gdMin, r.groupDelayMs[i]);
            gdMax = std::max(gdMax, r.groupDelayMs[i]);
        }
    }
    r.amplitudeDevDb = abw >= 0.0 ? abw : std::nan("");
    r.groupDelayRippleMs = gdMax >= gdMin ? gdMax - gdMin : std::nan("");
    std::size_t iRef = 0;
    for (std::size_t i = 1; i < n; ++i) {
        if (std::abs(f[i] - refHz) < std::abs(f[iRef] - refHz)) {
            iRef = i;
        }
    }
    for (std::size_t i = iRef; i-- > 0;) {
        if (r.levelDb[i] < -3.0) {
            r.edgeLowHz = f[i];
            break;
        }
    }
    for (std::size_t i = iRef; i < n; ++i) {
        if (r.levelDb[i] < -3.0) {
            r.edgeHighHz = f[i];
            break;
        }
    }
    return r;
}

DVec shiftFrequency(const DVec& y, double rateHz, double shiftHz) {
    const std::size_t n = y.size();
    CDVec in(n);
    for (std::size_t i = 0; i < n; ++i) {
        in[i] = y[i];
    }
    CDVec spek = dsp::fft(in, n);
    DVec h(n, 0.0);
    if (n > 0) {
        h[0] = 1.0;
    }
    if (n % 2 == 0) {
        if (n > 0) {
            h[n / 2] = 1.0;
        }
        for (std::size_t i = 1; i < n / 2; ++i) {
            h[i] = 2.0;
        }
    } else {
        for (std::size_t i = 1; i < (n + 1) / 2; ++i) {
            h[i] = 2.0;
        }
    }
    for (std::size_t i = 0; i < n; ++i) {
        spek[i] *= h[i];
    }
    const CDVec analytisch = dsp::ifft(spek);
    DVec out(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = double(i) / rateHz;
        out[i] = std::real(analytisch[i] * std::exp(cd(0.0, 2 * kPi * shiftHz * t)));
    }
    return out;
}

double farinaThd(const DVec& x, const DVec& y, double rateHz, double f1, double f2, double durationS,
                 std::array<double, 2> bandHz, int orders) {
    const std::size_t n = pow2AtLeast(double(2 * std::max(x.size(), y.size())));
    const CDVec fx = rfftN(x, n);
    const DVec f = rfftfreq(n, 1.0 / rateHz);
    // Soft edges over a third of an octave: a hard edge rings into the windows
    // of the harmonics.
    const double rand = 1.0 / 3.0;
    double maxPow = 0.0;
    for (const cd& v : fx) {
        maxPow = std::max(maxPow, std::norm(v));
    }
    const double reg = maxPow * 1e-6;
    const CDVec fy = rfftN(y, n);
    CDVec prod(fx.size());
    for (std::size_t i = 0; i < fx.size(); ++i) {
        const double oktave = std::log2(std::max(f[i], 1e-9));
        const double unten = std::clamp((oktave - std::log2(f1)) / rand, 0.0, 1.0);
        const double oben = std::clamp((std::log2(f2) - oktave) / rand, 0.0, 1.0);
        const double window = (0.5 - 0.5 * std::cos(kPi * unten)) * (0.5 - 0.5 * std::cos(kPi * oben));
        const cd inv = window * std::conj(fx[i]) / (std::norm(fx[i]) + reg);
        prod[i] = fy[i] * inv;
    }
    const DVec h = dsp::irfft(prod, n);
    const double bigL = durationS / std::log(f2 / f1);
    const auto width = std::size_t(0.05 * rateHz);
    const auto vorne = long(0.005 * rateHz);
    auto stueck = [&](double mitte) {
        const long i = pyModLong(dsp::pyRound(mitte), long(n));
        DVec s(width);
        for (std::size_t j = 0; j < width; ++j) {
            s[j] = h[std::size_t(pyModLong(i - vorne + long(j), long(n)))];
        }
        return s;
    };
    const std::size_t m = std::size_t(1) << 14;
    const DVec fh = rfftfreq(m, 1.0 / rateHz);
    auto magnitude = [&](const DVec& s) {
        const CDVec z = rfftN(s, m);
        DVec a(z.size());
        for (std::size_t i = 0; i < z.size(); ++i) {
            a[i] = std::abs(z[i]);
        }
        return a;
    };
    const DVec h1 = magnitude(stueck(0.0));
    DVec summe(fh.size(), 0.0);
    for (int k = 2; k < orders + 2; ++k) {
        const DVec spek = magnitude(stueck(-bigL * std::log(double(k)) * rateHz));
        for (std::size_t i = 0; i < fh.size(); ++i) {
            const double v = interp(fh[i] * double(k), fh, spek, spek.front(), 0.0);
            summe[i] += v * v;
        }
    }
    double best = -1.0;
    for (std::size_t i = 0; i < fh.size(); ++i) {
        const bool inBand = fh[i] >= std::max(bandHz[0], f1) && fh[i] * 2 <= bandHz[1];
        if (!inBand) {
            continue;
        }
        best = std::max(best, 100.0 * std::sqrt(summe[i]) / std::max(h1[i], 1e-30));
    }
    return best >= 0.0 ? best : std::nan("");
}

std::pair<double, double> tonePeak(const DVec& y, double rateHz, double nearHz, double spanHz) {
    const std::size_t n = pow2AtLeast(double(y.size()), 2);
    const DVec window = hanning(y.size());
    DVec yw(y.size());
    for (std::size_t i = 0; i < y.size(); ++i) {
        yw[i] = y[i] * window[i];
    }
    const CDVec z = rfftN(yw, n);
    DVec spek(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        spek[i] = std::abs(z[i]);
    }
    const DVec f = rfftfreq(n, 1.0 / rateHz);
    std::vector<bool> maske(f.size());
    for (std::size_t i = 0; i < f.size(); ++i) {
        maske[i] = std::abs(f[i] - nearHz) <= spanHz;
    }
    const std::size_t i = maskedArgmax(spek, maske);
    double fein = 0.0;
    if (i > 0 && i + 1 < spek.size()) {
        const double a = std::log(std::max(spek[i - 1], 1e-30));
        const double b = std::log(std::max(spek[i], 1e-30));
        const double c = std::log(std::max(spek[i + 1], 1e-30));
        const double nenner = a - 2 * b + c;
        if (nenner != 0.0) {
            fein = 0.5 * (a - c) / nenner;
        }
    }
    const double amplitude = 2.0 * spek[i] / sum(window);
    return {f[i] + fein * rateHz / double(n), 20 * std::log10(std::max(amplitude, 1e-30))};
}

double toneProminenceDb(const DVec& y, double rateHz, double nearHz, double spanHz) {
    const std::size_t n = pow2AtLeast(double(y.size()), 2);
    const DVec window = hanning(y.size());
    DVec yw(y.size());
    for (std::size_t i = 0; i < y.size(); ++i) {
        yw[i] = y[i] * window[i];
    }
    const CDVec z = rfftN(yw, n);
    DVec spek(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        spek[i] = std::norm(z[i]);
    }
    const DVec f = rfftfreq(n, 1.0 / rateHz);
    std::vector<bool> maske(f.size());
    for (std::size_t i = 0; i < f.size(); ++i) {
        maske[i] = std::abs(f[i] - nearHz) <= spanHz;
    }
    const std::size_t i = maskedArgmax(spek, maske);
    DVec umfeld;
    for (std::size_t j = 0; j < f.size(); ++j) {
        if (maske[j] && std::abs(f[j] - f[i]) > 5.0) {
            umfeld.push_back(spek[j]);
        }
    }
    if (umfeld.empty()) {
        return std::numeric_limits<double>::infinity();
    }
    return 10.0 * std::log10(std::max(spek[i], 1e-30) / std::max(median(umfeld), 1e-30));
}

std::map<std::string, double> imd3(const DVec& y, double rateHz, double f1, double f2, std::array<double, 2> bandHz) {
    const double p1 = tonePeak(y, rateHz, f1).second;
    const double p2 = tonePeak(y, rateHz, f2).second;
    const double bezug = 0.5 * (p1 + p2);
    std::map<std::string, double> out{{"tone_db", bezug}};
    double worst = -std::numeric_limits<double>::infinity();
    bool any = false;
    const std::pair<const char*, double> products[] = {{"low", std::abs(2 * f1 - f2)}, {"high", 2 * f2 - f1}};
    for (const auto& [name, f] : products) {
        const double p = tonePeak(y, rateHz, f, 5.0).second;
        out[std::string(name) + "_hz"] = f;
        out[std::string(name) + "_db"] = p - bezug;
        if (bandHz[0] <= f && f <= bandHz[1]) {
            worst = std::max(worst, p - bezug);
            any = true;
        }
    }
    out["imd3_db"] = any ? worst : std::nan("");
    return out;
}

double rmsDb(const DVec& y) {
    DVec sq(y);
    for (double& v : sq) {
        v *= v;
    }
    return 10 * std::log10(std::max(sq.empty() ? 0.0 : mean(sq), 1e-30));
}

Linearity linearity(const DVec& y, double rateHz, const DVec& levelsDb, double stepS) {
    const auto n = std::size_t(dsp::pyRound(stepS * rateHz));
    Linearity li;
    li.inDb = levelsDb;
    DVec diff;
    for (std::size_t k = 0; k < levelsDb.size(); ++k) {
        const std::size_t a = k * n + std::size_t(0.2 * double(n));
        const std::size_t b = k * n + std::size_t(0.8 * double(n));
        li.outDb.push_back(rmsDb(slice(y, a, b)) + 3.0103); // RMS -> sine peak
        diff.push_back(li.outDb.back() - levelsDb[k]);
    }
    if (levelsDb.empty()) {
        li.deviationDb = li.compressionTopDb = std::nan("");
        return li;
    }
    const double versatz = median(diff);
    double worst = 0.0;
    for (double d : diff) {
        worst = std::max(worst, std::abs(d - versatz));
    }
    li.deviationDb = worst;
    li.compressionTopDb = diff.back() - versatz;
    return li;
}

} // namespace styxmtr::pathcheck
