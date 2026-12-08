#include "pathcheck/align.h"

#include <algorithm>
#include <numeric>
#include <stdexcept>
#include <tuple>

namespace styxmtr::pathcheck {

namespace {

// Cross-correlation of stueck (segment) with vorlage (template), valid part only
// (length s - v + 1).
DVec correlate(const DVec& stueck, const DVec& vorlage) {
    const std::size_t n = pow2AtLeast(double(stueck.size() + vorlage.size()));
    const CDVec a = rfftN(stueck, n);
    const CDVec b = rfftN(vorlage, n);
    CDVec p(a.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
        p[i] = a[i] * std::conj(b[i]);
    }
    DVec korr = dsp::irfft(p, n);
    korr.resize(stueck.size() - vorlage.size() + 1);
    return korr;
}

double sumSquares(const DVec& x, std::size_t a, std::size_t b) {
    DVec sq(x.begin() + std::ptrdiff_t(a), x.begin() + std::ptrdiff_t(b));
    for (double& v : sq) {
        v *= v;
    }
    return sum(sq);
}

// Find the first chirp as the one that has a matching second chirp at the right
// distance. Both are identical, and over the satellite the second one has been
// observed to be slightly stronger.
std::pair<double, double> firstOfPair(const DVec& rx, const DVec& tmpl, std::size_t txStart, std::size_t txEnd,
                                      std::size_t weite) {
    const std::size_t v = tmpl.size();
    const std::size_t a = txStart > v ? txStart - v : 0;
    const std::size_t b = std::min(rx.size(), txStart + weite);
    if (b <= a || b - a < v) {
        throw std::invalid_argument("Suchbereich kuerzer als der Chirp");
    }
    const DVec stueck = slice(rx, a, b);
    DVec korr = correlate(stueck, tmpl);
    for (double& k : korr) {
        k = std::abs(k);
    }
    DVec summe(stueck.size() + 1, 0.0);
    for (std::size_t i = 0; i < stueck.size(); ++i) {
        summe[i + 1] = summe[i] + stueck[i] * stueck[i];
    }
    const double ev = sumSquares(tmpl, 0, v);
    DVec guete(korr.size());
    for (std::size_t i = 0; i < korr.size(); ++i) {
        const double e = std::sqrt(std::max(summe[i + v] - summe[i], 1e-30) * ev);
        guete[i] = korr[i] / e;
    }
    const std::size_t abstand = txEnd - txStart;
    std::vector<std::size_t> order(guete.size());
    std::iota(order.begin(), order.end(), std::size_t(0));
    std::stable_sort(order.begin(), order.end(), [&](std::size_t l, std::size_t r) { return guete[l] > guete[r]; });
    std::vector<std::size_t> kandidaten;
    for (std::size_t i : order) {
        bool frei = true;
        for (std::size_t k : kandidaten) {
            const std::size_t d = i > k ? i - k : k - i;
            if (d <= v) {
                frei = false;
                break;
            }
        }
        if (frei) {
            kandidaten.push_back(i);
        }
        if (kandidaten.size() >= 6) {
            break;
        }
    }
    std::sort(kandidaten.begin(), kandidaten.end());
    for (std::size_t k : kandidaten) {
        const std::size_t expectedAt = a + k + abstand;
        if (expectedAt + v > rx.size()) {
            continue;
        }
        const auto g2 = locate(rx, tmpl, long(expectedAt) - long(v), long(expectedAt + 2 * v)).second;
        if (g2 >= 0.5 * guete[k] && guete[k] >= 0.3) {
            return locate(rx, tmpl, long(a + k) - 2, long(a + k + v + 2));
        }
    }
    return locate(rx, tmpl, long(a), long(b));
}

} // namespace

std::pair<double, double> locate(const DVec& rx, const DVec& tmpl, long start, long stop) {
    start = std::max(0L, start);
    stop = std::min(long(rx.size()), stop);
    if (stop < start || std::size_t(stop - start) < tmpl.size() || tmpl.empty()) {
        throw std::invalid_argument("Suchbereich kuerzer als der Chirp");
    }
    const DVec stueck = slice(rx, std::size_t(start), std::size_t(stop));
    const DVec korr = correlate(stueck, tmpl);
    std::size_t i = 0;
    for (std::size_t j = 1; j < korr.size(); ++j) {
        if (std::abs(korr[j]) > std::abs(korr[i])) {
            i = j;
        }
    }
    double fein = 0.0;
    if (i > 0 && i + 1 < korr.size()) {
        const double a = std::abs(korr[i - 1]);
        const double b = std::abs(korr[i]);
        const double c = std::abs(korr[i + 1]);
        const double nenner = a - 2 * b + c;
        if (nenner != 0.0) {
            fein = 0.5 * (a - c) / nenner;
        }
    }
    const double energie = std::sqrt(sumSquares(tmpl, 0, tmpl.size()) * sumSquares(stueck, i, i + tmpl.size()));
    const double guete = energie > 0.0 ? std::abs(korr[i]) / energie : 0.0;
    return {double(start) + double(i) + fein, guete};
}

DVec shiftResample(const DVec& x, double delay, double scale, std::size_t length) {
    if (std::abs(scale - 1.0) < 1e-9) {
        const long ganz = long(std::floor(delay));
        const double rest = delay - double(ganz);
        DVec y(length, 0.0);
        const long a = std::max(0L, ganz);
        const long b = std::min(long(x.size()), ganz + long(length));
        for (long k = a; k < b; ++k) {
            y[std::size_t(k - ganz)] = x[std::size_t(k)];
        }
        if (std::abs(rest) > 1e-9) {
            const std::size_t n = pow2AtLeast(double(length + 1));
            CDVec spek = rfftN(y, n);
            for (std::size_t k = 0; k < spek.size(); ++k) {
                const double f = double(k) / double(n);
                spek[k] *= std::exp(cd(0.0, -2.0 * kPi * f * -rest));
            }
            y = dsp::irfft(spek, n);
            y.resize(length);
        }
        return y;
    }
    DVec y(length, 0.0);
    const double last = double(x.size()) - 1.0;
    for (std::size_t k = 0; k < length; ++k) {
        const double p = delay + double(k) * scale;
        if (x.empty() || p < 0.0 || p > last) {
            continue;
        }
        if (p == last) {
            y[k] = x.back();
            continue;
        }
        const auto j = std::size_t(std::floor(p));
        y[k] = (x[j + 1] - x[j]) * (p - double(j)) + x[j];
    }
    return y;
}

Alignment align(std::size_t txSize, const DVec& rx, const DVec& tmpl, std::size_t txStart, std::size_t txEnd,
                double rateHz, double maxLatencyS) {
    const auto weite = std::size_t(maxLatencyS * rateHz) + tmpl.size();
    const auto [lage1, g1] = firstOfPair(rx, tmpl, txStart, txEnd, weite);
    const double vermutet = lage1 + double(txEnd - txStart);
    double lage2 = std::nan("");
    double g2 = 0.0;
    try {
        const long v = long(vermutet);
        std::tie(lage2, g2) = locate(rx, tmpl, v - long(tmpl.size()), v + 2 * long(tmpl.size()));
    } catch (const std::invalid_argument&) {
        // The second chirp would lie past the end of the recording, so the first
        // one was probably found wrongly. Result is questionable and without drift,
        // but no crash.
    }
    double skala = (lage2 - lage1) / double(txEnd - txStart);
    const bool vertraut = std::isfinite(skala) && std::abs(skala - 1.0) * 1e6 <= kMaxDriftPpm;
    if (!vertraut) {
        skala = 1.0;
    }
    const double verzoegerung = lage1 - double(txStart) * skala;
    Alignment out;
    out.aligned = shiftResample(rx, verzoegerung, skala, txSize);
    out.latencyS = (lage1 - double(txStart)) / rateHz;
    out.driftPpm = vertraut ? (skala - 1.0) * 1e6 : std::nan("");
    out.match = vertraut ? std::min(g1, g2) : g1;
    out.driftTrusted = vertraut;
    return out;
}

} // namespace styxmtr::pathcheck
