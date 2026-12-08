#include "pathcheck/speech.h"

#include <algorithm>
#include <limits>

namespace styxmtr::pathcheck {

namespace {

constexpr double kFloorDb = 45.0;
constexpr double kFrameS = 0.032;
constexpr double kHopS = 0.016;
constexpr std::size_t kBands = 24;
constexpr std::size_t kPatchFrames = 20;
constexpr double kMaxShiftS = 0.064;
constexpr double kFineHopS = 0.001;
constexpr double kActiveDb = 30.0;

// Bands x frames, row-major.
struct Spec {
    std::size_t bands = 0;
    std::size_t frames = 0;
    DVec data;
    double& at(std::size_t b, std::size_t f) { return data[b * frames + f]; }
    double at(std::size_t b, std::size_t f) const { return data[b * frames + f]; }
};

double erb(double f) {
    return 21.4 * std::log10(1.0 + 0.00437 * f);
}

double erbInv(double e) {
    return (std::pow(10.0, e / 21.4) - 1.0) / 0.00437;
}

struct Band {
    std::size_t lo = 0; // first bin with non-zero weight
    DVec weights;
};

// Triangles, evenly spaced on the ERB scale.
std::pair<std::vector<Band>, DVec> filterbank(const DVec& freqs, std::array<double, 2> bandHz, std::size_t bands) {
    const DVec e = linspace(erb(bandHz[0]), erb(bandHz[1]), bands + 2);
    DVec kanten(e.size());
    for (std::size_t i = 0; i < e.size(); ++i) {
        kanten[i] = erbInv(e[i]);
    }
    std::vector<Band> out(bands);
    for (std::size_t k = 0; k < bands; ++k) {
        const double lo = kanten[k];
        const double mi = kanten[k + 1];
        const double hi = kanten[k + 2];
        DVec w(freqs.size(), 0.0);
        bool any = false;
        for (std::size_t i = 0; i < freqs.size(); ++i) {
            const double auf = (freqs[i] - lo) / std::max(mi - lo, 1e-9);
            const double ab = (hi - freqs[i]) / std::max(hi - mi, 1e-9);
            w[i] = std::max(std::min(auf, ab), 0.0);
            any = any || w[i] != 0.0;
        }
        if (!any) { // narrower than one bin: take the nearest one
            std::size_t best = 0;
            for (std::size_t i = 1; i < freqs.size(); ++i) {
                if (std::abs(freqs[i] - mi) < std::abs(freqs[best] - mi)) {
                    best = i;
                }
            }
            w[best] = 1.0;
        }
        std::size_t first = 0;
        while (first < w.size() && w[first] == 0.0) {
            ++first;
        }
        std::size_t last = w.size();
        while (last > first && w[last - 1] == 0.0) {
            --last;
        }
        out[k].lo = first;
        out[k].weights.assign(w.begin() + std::ptrdiff_t(first), w.begin() + std::ptrdiff_t(last));
    }
    return {out, slice(kanten, 1, kanten.size() - 1)};
}

std::pair<Spec, DVec> spectrogram(DVec x, double rateHz, std::array<double, 2> bandHz, double hopS) {
    const auto n = std::size_t(dsp::pyRound(kFrameS * rateHz));
    const auto hop = std::size_t(dsp::pyRound(hopS * rateHz));
    if (x.size() < n) {
        x.resize(n, 0.0);
    }
    const std::size_t k = 1 + (x.size() - n) / hop;
    const DVec window = hanning(n);
    auto [bank, mitten] = filterbank(rfftfreq(n, 1.0 / rateHz), bandHz, kBands);
    Spec s;
    s.bands = kBands;
    s.frames = k;
    s.data.assign(kBands * k, 0.0);
    DVec frame(n);
    DVec power(n / 2 + 1);
    for (std::size_t j = 0; j < k; ++j) {
        for (std::size_t i = 0; i < n; ++i) {
            frame[i] = x[j * hop + i] * window[i];
        }
        const CDVec z = dsp::rfft(frame);
        for (std::size_t i = 0; i < z.size(); ++i) {
            power[i] = std::norm(z[i]);
        }
        for (std::size_t b = 0; b < kBands; ++b) {
            double acc = 0.0;
            const Band& band = bank[b];
            for (std::size_t i = 0; i < band.weights.size(); ++i) {
                acc += power[band.lo + i] * band.weights[i];
            }
            s.at(b, j) = acc;
        }
    }
    return {s, mitten};
}

using Mat = std::vector<DVec>; // rows = bands

// 3x3 Gaussian (sigma 0.5) as in ViSQOL, edges mirrored (np.pad "reflect").
Mat gauss3x3(const Mat& a) {
    const std::size_t rows = a.size();
    const std::size_t cols = rows ? a[0].size() : 0;
    double g[3];
    double gs = 0.0;
    for (int i = 0; i < 3; ++i) {
        const double t = double(i - 1) / 0.5;
        g[i] = std::exp(-0.5 * t * t);
        gs += g[i];
    }
    for (double& v : g) {
        v /= gs;
    }
    auto refl = [](long i, std::size_t n) -> std::size_t {
        if (n == 1) {
            return 0;
        }
        if (i < 0) {
            return std::size_t(-i);
        }
        if (i >= long(n)) {
            return std::size_t(2 * long(n) - 2 - i);
        }
        return std::size_t(i);
    };
    Mat z(rows, DVec(cols));
    for (std::size_t r = 0; r < rows; ++r) {
        for (std::size_t c = 0; c < cols; ++c) {
            z[r][c] = g[0] * a[refl(long(r) - 1, rows)][c] + g[1] * a[r][c] + g[2] * a[refl(long(r) + 1, rows)][c];
        }
    }
    Mat out(rows, DVec(cols));
    for (std::size_t r = 0; r < rows; ++r) {
        for (std::size_t c = 0; c < cols; ++c) {
            out[r][c] = g[0] * z[r][refl(long(c) - 1, cols)] + g[1] * z[r][c] + g[2] * z[r][refl(long(c) + 1, cols)];
        }
    }
    return out;
}

Mat apply(const Mat& a, const Mat& b, double (*op)(double, double)) {
    Mat out(a.size(), DVec(a.empty() ? 0 : a[0].size()));
    for (std::size_t r = 0; r < a.size(); ++r) {
        for (std::size_t c = 0; c < a[r].size(); ++c) {
            out[r][c] = op(a[r][c], b[r][c]);
        }
    }
    return out;
}

// NSIM per point, averaged per band (row).
DVec nsimRowMeans(const Mat& r, const Mat& d, double dynamicDb = kFloorDb) {
    const double c1 = (0.01 * dynamicDb) * (0.01 * dynamicDb);
    const double c3 = (0.03 * dynamicDb) * (0.03 * dynamicDb) / 2.0;
    const auto mul = [](double x, double y) { return x * y; };
    const Mat mr = gauss3x3(r);
    const Mat md = gauss3x3(d);
    const Mat rr = gauss3x3(apply(r, r, mul));
    const Mat dd = gauss3x3(apply(d, d, mul));
    const Mat rd = gauss3x3(apply(r, d, mul));
    DVec out(r.size(), 0.0);
    for (std::size_t i = 0; i < r.size(); ++i) {
        DVec row(r[i].size());
        for (std::size_t j = 0; j < r[i].size(); ++j) {
            const double vr = std::max(rr[i][j] - mr[i][j] * mr[i][j], 0.0);
            const double vd = std::max(dd[i][j] - md[i][j] * md[i][j], 0.0);
            const double krd = rd[i][j] - mr[i][j] * md[i][j];
            const double intens = (2.0 * mr[i][j] * md[i][j] + c1) / (mr[i][j] * mr[i][j] + md[i][j] * md[i][j] + c1);
            const double struk = (krd + c3) / (std::sqrt(vr) * std::sqrt(vd) + c3);
            row[j] = intens * struk;
        }
        out[i] = mean(row);
    }
    return out;
}

double db(double p) {
    return 10.0 * std::log10(std::max(p, 1e-30));
}

DVec squared(const DVec& x) {
    DVec s(x);
    for (double& v : s) {
        v *= v;
    }
    return s;
}

} // namespace

DVec bandLimit(const DVec& x, double rateHz, std::array<double, 2> bandHz) {
    if (x.empty()) {
        return {};
    }
    CDVec z = dsp::rfft(x);
    const DVec f = rfftfreq(x.size(), 1.0 / rateHz);
    for (std::size_t i = 0; i < z.size(); ++i) {
        if (f[i] < bandHz[0] || f[i] > bandHz[1]) {
            z[i] = 0.0;
        }
    }
    return dsp::irfft(z, x.size());
}

SpeechNote speechNote(const DVec& refIn, const DVec& degIn, double rateHz, std::array<double, 2> bandHz) {
    const DVec ref = bandLimit(refIn, rateHz, bandHz);
    const DVec deg = bandLimit(degIn, rateHz, bandHz);
    auto [pr, mitten] = spectrogram(ref, rateHz, bandHz, kHopS);
    const auto fein = std::size_t(dsp::pyRound(kHopS / kFineHopS));
    Spec pdFein = spectrogram(deg, rateHz, bandHz, kFineHopS).first;
    const std::size_t k = std::min(pr.frames, (pdFein.frames - 1) / fein + 1);

    // Match the levels: what matters is the shape, not the loudness. Measured in the
    // speech frames so that noise in the pauses does not count.
    DVec frameDb(k);
    double maxDb = -std::numeric_limits<double>::infinity();
    for (std::size_t j = 0; j < k; ++j) {
        DVec col(kBands);
        for (std::size_t b = 0; b < kBands; ++b) {
            col[b] = pr.at(b, j);
        }
        frameDb[j] = db(sum(col));
        maxDb = std::max(maxDb, frameDb[j]);
    }
    std::vector<bool> aktiv(k);
    DVec prActive;
    DVec pdActive;
    for (std::size_t j = 0; j < k; ++j) {
        aktiv[j] = frameDb[j] >= maxDb - kActiveDb;
        if (aktiv[j]) {
            for (std::size_t b = 0; b < kBands; ++b) {
                prActive.push_back(pr.at(b, j));
                pdActive.push_back(pdFein.at(b, j * fein));
            }
        }
    }
    const double faktor = sum(prActive) / std::max(sum(pdActive), 1e-30);

    double spitze = -std::numeric_limits<double>::infinity();
    for (std::size_t b = 0; b < kBands; ++b) {
        for (std::size_t j = 0; j < k; ++j) {
            spitze = std::max(spitze, db(pr.at(b, j)));
        }
    }
    const double boden = spitze - kFloorDb;
    Mat r(kBands, DVec(k));
    for (std::size_t b = 0; b < kBands; ++b) {
        for (std::size_t j = 0; j < k; ++j) {
            r[b][j] = std::max(db(pr.at(b, j)), boden) - boden;
        }
    }
    Mat d(kBands, DVec(pdFein.frames));
    for (std::size_t b = 0; b < kBands; ++b) {
        for (std::size_t j = 0; j < pdFein.frames; ++j) {
            d[b][j] = std::max(db(pdFein.at(b, j) * faktor), boden) - boden;
        }
    }
    const auto weit = long(dsp::pyRound(kMaxShiftS / kFineHopS));

    std::vector<DVec> jeBand;
    for (std::size_t a = 0; a + kPatchFrames <= k; a += kPatchFrames) {
        std::size_t active = 0;
        for (std::size_t j = a; j < a + kPatchFrames; ++j) {
            active += aktiv[j] ? 1 : 0;
        }
        if (double(active) / double(kPatchFrames) < 0.5) {
            continue;
        }
        Mat rp(kBands, DVec(kPatchFrames));
        for (std::size_t b = 0; b < kBands; ++b) {
            for (std::size_t j = 0; j < kPatchFrames; ++j) {
                rp[b][j] = r[b][a + j];
            }
        }
        DVec best;
        double bestMean = 0.0;
        for (long v = -weit; v <= weit; ++v) {
            const long first = long(a * fein) + v;
            const long lastCol = first + long(fein * (kPatchFrames - 1));
            if (first < 0 || lastCol >= long(pdFein.frames)) {
                continue;
            }
            Mat dp(kBands, DVec(kPatchFrames));
            for (std::size_t b = 0; b < kBands; ++b) {
                for (std::size_t j = 0; j < kPatchFrames; ++j) {
                    dp[b][j] = d[b][std::size_t(first) + fein * j];
                }
            }
            DVec m = nsimRowMeans(rp, dp);
            const double mm = mean(m);
            if (best.empty() || mm > bestMean) {
                best = std::move(m);
                bestMean = mm;
            }
        }
        if (!best.empty()) {
            jeBand.push_back(std::move(best));
        }
    }
    SpeechNote note;
    note.bandHz = mitten;
    if (jeBand.empty()) {
        note.nsim = std::nan("");
        note.bandNsim.assign(mitten.size(), std::nan(""));
        return note;
    }
    note.bandNsim.assign(kBands, 0.0);
    for (std::size_t b = 0; b < kBands; ++b) {
        DVec col(jeBand.size());
        for (std::size_t p = 0; p < jeBand.size(); ++p) {
            col[p] = jeBand[p][b];
        }
        note.bandNsim[b] = mean(col);
    }
    note.nsim = mean(note.bandNsim);
    note.patches = int(jeBand.size());
    return note;
}

double pathGain(const DVec& x, const DVec& y, const DVec& noise, double rateHz, std::array<double, 2> bandHz) {
    const double px = mean(squared(bandLimit(x, rateHz, bandHz)));
    const double py = mean(squared(bandLimit(y, rateHz, bandHz)));
    const double pn = noise.empty() ? 0.0 : mean(squared(bandLimit(noise, rateHz, bandHz)));
    return px > 0.0 ? std::max(py - pn, 0.0) / px : 0.0;
}

std::pair<double, double> idealNote(const DVec& ref, const DVec& noise, double gain, double rateHz,
                                    std::array<double, 2> bandHz) {
    const DVec r = bandLimit(ref, rateHz, bandHz);
    DVec n = bandLimit(noise, rateHz, bandHz);
    if (n.empty()) {
        n.assign(1, 0.0);
    }
    DVec nr(r.size());
    for (std::size_t i = 0; i < r.size(); ++i) {
        nr[i] = n[i % n.size()]; // np.resize: repeated cyclically
    }
    const double g = std::sqrt(std::max(gain, 0.0));
    DVec s(r.size());
    DVec mix(r.size());
    for (std::size_t i = 0; i < r.size(); ++i) {
        s[i] = g * r[i];
        mix[i] = s[i] + nr[i];
    }
    const double pn = mean(squared(nr));
    const double snr = pn > 0.0 ? 10.0 * std::log10(std::max(mean(squared(s)), 1e-30) / pn)
                                : std::numeric_limits<double>::infinity();
    return {speechNote(ref, mix, rateHz, bandHz).nsim, snr};
}

} // namespace styxmtr::pathcheck
