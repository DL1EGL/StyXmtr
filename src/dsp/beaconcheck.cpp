#include "dsp/beaconcheck.h"

#include <cmath>
#include <functional>
#include <limits>

#include "dsp/filters.h"
#include "dsp/npy.h"

namespace styxmtr::dsp::beaconcheck {

namespace {

// np.arange(start, stop, step) for floating point: length ceil((stop-start)/step),
// values start + i * ((start + step) - start); this is how numpy fills it.
std::vector<double> arange(double start, double stop, double step) {
    const double count = std::ceil((stop - start) / step);
    if (!(count > 0)) {
        return {};
    }
    const auto n = static_cast<std::size_t>(count);
    std::vector<double> out(n);
    const double delta = (start + step) - start;
    for (std::size_t i = 0; i < n; ++i) {
        out[i] = i == 0 ? start : start + double(i) * delta;
    }
    return out;
}

CDVec toDouble(const CVec& x) {
    CDVec out(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        out[i] = cd(x[i].real(), x[i].imag());
    }
    return out;
}

double sq(double v) {
    return v * v;
}

// |z|**2 like numpy: magnitude via hypot, then squared.
double power(const cd& z) {
    return sq(std::hypot(z.real(), z.imag()));
}

// Moves the carrier at carrierHz to 0 Hz: x * exp(-2j*pi*f*t), t = n / rate.
CDVec mixDown(const CDVec& x, double rateHz, double carrierHz) {
    CDVec y(x.size());
    const double k = (-2.0 * kPi) * carrierHz;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double phase = k * (double(i) / rateHz);
        y[i] = x[i] * cd(std::cos(phase), std::sin(phase));
    }
    return y;
}

// For the spectrum: sets everything outside |f| <= limit to zero.
void keepBand(CDVec& spectrum, double rateHz, double limitHz) {
    const std::vector<double> f = npy::fftfreq(spectrum.size(), 1.0 / rateHz);
    for (std::size_t i = 0; i < spectrum.size(); ++i) {
        if (std::abs(f[i]) > limitHz) {
            spectrum[i] = cd(0.0, 0.0);
        }
    }
}

// Parabola through three points: fractional position between them.
double vertex(double a, double b, double c) {
    const double nenner = a - 2.0 * b + c;
    return nenner != 0.0 ? 0.5 * (a - c) / nenner : 0.0;
}

} // namespace

double manchesterScore(const CDVec& x, double rateHz, double chipRateHz) {
    const double spc = rateHz / chipRateHz;
    const auto width = static_cast<std::size_t>(std::max(1L, pyRound(spc)));
    if (x.size() < 4 * width) {
        return 0.0;
    }
    // Mean over one chip, starting at every position (via the running sum).
    CDVec summe(x.size() + 1, cd(0.0, 0.0));
    for (std::size_t i = 0; i < x.size(); ++i) {
        summe[i + 1] = summe[i] + x[i];
    }
    CDVec mittel(summe.size() - width);
    for (std::size_t i = 0; i < mittel.size(); ++i) {
        mittel[i] = npy::divide(summe[i + width] - summe[i], double(width));
    }
    std::optional<std::pair<double, double>> beste;
    for (int phase = 0; phase < kTimingPhases; ++phase) {
        const double lage = double(phase) * spc / double(kTimingPhases);
        const std::vector<double> stellen = arange(lage, double(mittel.size() - 1), spc);
        if (stellen.size() < 8) {
            continue;
        }
        CDVec chips(stellen.size());
        std::vector<double> leistungen(stellen.size());
        for (std::size_t i = 0; i < stellen.size(); ++i) {
            chips[i] = mittel[static_cast<std::size_t>(std::nearbyint(stellen[i]))];
            leistungen[i] = power(chips[i]);
        }
        const double leistung = npy::mean(leistungen);
        if (leistung <= 0.0) {
            continue;
        }
        std::vector<double> gerade;
        std::vector<double> ungerade;
        for (std::size_t i = 1; i < chips.size(); ++i) {
            const double p = (chips[i] * std::conj(chips[i - 1])).real() / leistung;
            ((i - 1) % 2 == 0 ? gerade : ungerade).push_back(p);
        }
        const bool geradeInnen = npy::mean(gerade) < npy::mean(ungerade);
        const std::vector<double>& innen = geradeInnen ? gerade : ungerade;
        const std::vector<double>& zwischen = geradeInnen ? ungerade : gerade;
        const double value = -npy::mean(innen);
        const double streuung = npy::stdPop(zwischen) - npy::stdPop(innen);
        if (!beste || value > beste->first) {
            beste = std::pair(value, streuung);
        }
    }
    if (!beste) {
        return 0.0;
    }
    return beste->second >= kMinDataSpread ? beste->first : std::min(beste->first, 0.0);
}

Check checkAt(const CDVec& x, double rateHz, double carrierHz, int parts, double lineDb) {
    // Down to 0 Hz and only the bandwidth of the beacon (+-750 Hz).
    CDVec spek = fft(mixDown(x, rateHz, carrierHz), x.size());
    keepBand(spek, rateHz, kBeaconHalfWidthHz);
    const CDVec y = ifft(spek);
    // np.array_split: the first n % parts segments are one sample longer.
    const auto teile = static_cast<std::size_t>(std::max(1, parts));
    const std::size_t basis = y.size() / teile;
    const std::size_t extra = y.size() % teile;
    std::vector<double> values;
    std::size_t start = 0;
    for (std::size_t k = 0; k < teile; ++k) {
        const std::size_t len = basis + (k < extra ? 1 : 0);
        const CDVec stueck(y.begin() + std::ptrdiff_t(start), y.begin() + std::ptrdiff_t(start + len));
        values.push_back(manchesterScore(stueck, rateHz));
        start += len;
    }
    Check check;
    check.carrierHz = carrierHz;
    check.score = npy::median(values);
    check.passed = int(std::count_if(values.begin(), values.end(), [](double w) { return w >= kMinScore; }));
    check.parts = int(values.size());
    check.lineDb = lineDb;
    return check;
}

std::vector<std::pair<double, double>> linePeaks(const CDVec& xIn, double rateHz, double maxHz, int count,
                                                 double minGapHz) {
    if (xIn.size() < 64) {
        return {};
    }
    // Band-limit before squaring, otherwise the doubled offset aliases back.
    CDVec spek = fft(xIn, xIn.size());
    keepBand(spek, rateHz, 0.24 * rateHz);
    const CDVec x = ifft(spek);
    const DVec window = hanning(int(x.size()));
    CDVec q(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        q[i] = (x[i] * x[i]) * window[i];
    }
    const std::size_t n = std::size_t(1) << npy::ceilLog2(double(q.size()));
    const CDVec bins = fft(q, n);
    std::vector<double> spektrum(n);
    for (std::size_t i = 0; i < n; ++i) {
        spektrum[i] = power(bins[i]);
    }
    const std::vector<double> achse = npy::fftfreq(n, 1.0 / rateHz);
    const double grenze = std::min(2.0 * maxHz, 0.45 * rateHz);
    std::vector<double> innenWerte;
    std::vector<double> suche(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        if (std::abs(achse[i]) <= grenze) {
            innenWerte.push_back(spektrum[i]);
            suche[i] = spektrum[i];
        }
    }
    if (innenWerte.empty()) {
        return {};
    }
    const double sockel = npy::median(innenWerte);
    if (sockel <= 0) {
        return {};
    }
    const double binHz = rateHz / double(n);
    const auto gap = static_cast<long>(std::max(1, int(2.0 * minGapHz / binHz)));
    const auto nn = static_cast<long>(n);
    std::vector<std::pair<double, double>> out;
    for (int k = 0; k < count; ++k) {
        const std::size_t i = npy::argmax(suche);
        if (suche[i] <= 0) {
            break;
        }
        const double a = spektrum[(i + n - 1) % n];
        const double b = spektrum[i];
        const double c = spektrum[(i + 1) % n];
        const double fein = vertex(a, b, c);
        out.emplace_back((achse[i] + fein * binHz) / 2.0, 10.0 * std::log10(b / sockel));
        const long lo = long(i) - gap;
        const long hi = long(i) + gap + 1;
        auto clear = [&](long from, long to) {
            for (long j = std::max(0L, from); j < std::min(nn, to); ++j) {
                suche[std::size_t(j)] = 0.0;
            }
        };
        if (lo < 0) {
            clear(nn + lo, nn);
            clear(0, hi);
        } else if (hi > nn) {
            clear(lo, nn);
            clear(0, hi - nn);
        } else {
            clear(lo, hi);
        }
    }
    return out;
}

CDVec removeTones(const CDVec& x, double rateHz, int maxTones) {
    CDVec y = x;
    if (y.size() < 256) {
        return y;
    }
    const std::size_t n = std::size_t(1) << (npy::ceilLog2(double(y.size())) + 1);
    const double binHz = rateHz / double(n);
    const long weit = std::max(4L, long(100.0 / binHz));
    const long eng = std::max(2L, long(10.0 / binHz));
    const DVec window = hanning(int(y.size()));
    const std::vector<double> achse = npy::fftfreq(n, 1.0 / rateHz);
    const auto nn = static_cast<long>(n);
    for (int tone = 0; tone < maxTones; ++tone) {
        CDVec gefenstert(y.size());
        for (std::size_t i = 0; i < y.size(); ++i) {
            gefenstert[i] = y[i] * window[i];
        }
        const CDVec bins = fft(gefenstert, n);
        std::vector<double> spektrum(n);
        std::vector<double> innen(n, 0.0);
        for (std::size_t i = 0; i < n; ++i) {
            spektrum[i] = power(bins[i]);
            if (std::abs(achse[i]) <= 0.45 * rateHz) {
                innen[i] = spektrum[i];
            }
        }
        const std::size_t i = npy::argmax(innen);
        // np.r_[i-weit : i-eng, i+eng+1 : i+weit+1] % n
        std::vector<double> nachbarn;
        auto take = [&](long from, long to) {
            for (long j = from; j < to; ++j) {
                nachbarn.push_back(spektrum[std::size_t(((j % nn) + nn) % nn)]);
            }
        };
        take(long(i) - weit, long(i) - eng);
        take(long(i) + eng + 1, long(i) + weit + 1);
        const double umgebung = npy::median(nachbarn);
        if (umgebung <= 0 || spektrum[i] < umgebung * std::pow(10.0, kToneRatioDb / 10.0)) {
            break;
        }
        const double fein = vertex(spektrum[(i + n - 1) % n], spektrum[i], spektrum[(i + 1) % n]);
        const double f = achse[i] + fein * binHz;
        const double k = (2.0 * kPi) * f;
        CDVec dreh(y.size());
        CDVec produkt(y.size());
        for (std::size_t j = 0; j < y.size(); ++j) {
            const double phase = k * (double(j) / rateHz);
            dreh[j] = cd(std::cos(phase), std::sin(phase));
            produkt[j] = y[j] * std::conj(dreh[j]);
        }
        const cd amplitude = npy::mean(produkt);
        for (std::size_t j = 0; j < y.size(); ++j) {
            y[j] -= amplitude * dreh[j];
        }
    }
    return y;
}

std::optional<Check> select(const std::vector<Check>& checked) {
    std::vector<Check> bestanden;
    for (const Check& c : checked) {
        if (c.verified()) {
            bestanden.push_back(c);
        }
    }
    if (bestanden.empty()) {
        return std::nullopt;
    }
    std::stable_sort(bestanden.begin(), bestanden.end(),
                     [](const Check& a, const Check& b) { return a.carrierHz < b.carrierHz; });
    std::vector<std::vector<Check>> groups;
    for (const Check& c : bestanden) {
        if (!groups.empty() && c.carrierHz - groups.back().back().carrierHz < kGroupHz) {
            groups.back().push_back(c);
        } else {
            groups.push_back({c});
        }
    }
    // Across groups the strongest line, within the group the highest score
    // (max() returns the first one on a tie).
    auto strongest = [](const std::vector<Check>& g) {
        double best = -std::numeric_limits<double>::infinity();
        for (const Check& c : g) {
            best = std::max(best, c.lineDb);
        }
        return best;
    };
    const std::vector<Check>* group = &groups.front();
    for (const auto& g : groups) {
        if (strongest(g) > strongest(*group)) {
            group = &g;
        }
    }
    const Check* best = &group->front();
    for (const Check& c : *group) {
        if (c.score > best->score) {
            best = &c;
        }
    }
    return *best;
}

Result bestLine(const CDVec& x, double rateHz, double maxHz, int count) {
    std::vector<Check> checked;
    for (const auto& [f, db] : linePeaks(x, rateHz, maxHz, count)) {
        checked.push_back(checkAt(x, rateHz, f, kParts, db));
    }
    if (std::none_of(checked.begin(), checked.end(), [](const Check& c) { return c.verified(); })) {
        // First without, then with tone removal: the beacon's fill bytes form lines themselves.
        const CDVec ohne = removeTones(x, rateHz);
        for (const auto& [f, db] : linePeaks(ohne, rateHz, maxHz, count)) {
            checked.push_back(checkAt(ohne, rateHz, f, kParts, db));
        }
    }
    return {select(checked), checked};
}

Result findVerified(const CVec& iq, double rateHz, double centreHz, double halfWidthHz, double sliceRateHz,
                    int maxCandidates, double marginDb) {
    const std::size_t n = std::size_t(1) << npy::ceilLog2(double(std::max<std::size_t>(iq.size(), 2)));
    const CVec spektrum = fftFloat(iq, n); // numpy 2: complex64 stays float32
    const double binHz = rateHz / double(n);
    // Sorted by frequency (argsort of fftfreq is fftshift).
    const std::vector<double> frei = npy::fftfreq(n, 1.0 / rateHz);
    std::vector<double> achse(n);
    CVec spek(n);
    for (std::size_t j = 0; j < n; ++j) {
        const std::size_t source = (j + n / 2) % n;
        achse[j] = frei[source];
        spek[j] = spektrum[source];
    }
    std::vector<float> leistung(n);
    for (std::size_t j = 0; j < n; ++j) {
        const float a = std::hypot(spek[j].real(), spek[j].imag());
        leistung[j] = a * a;
    }
    // Smoothed over about 300 Hz: np.convolve(leistung, ones(k)/k, "same").
    const auto k = static_cast<std::size_t>(std::max(1, int(300.0 / binHz)));
    const double weight = 1.0 / double(k);
    const std::size_t offset = (k - 1) / 2;
    std::vector<double> glatt(n, 0.0);
    for (std::size_t j = 0; j < n; ++j) {
        const long full = long(j + offset);
        double s = 0.0;
        for (std::size_t m = 0; m < k; ++m) {
            const long idx = full - long(m);
            if (idx >= 0 && idx < long(n)) {
                s += double(leistung[std::size_t(idx)]) * weight;
            }
        }
        glatt[j] = s;
    }
    std::vector<bool> window(n);
    bool any = false;
    std::vector<double> imFenster;
    for (std::size_t j = 0; j < n; ++j) {
        window[j] = std::abs(achse[j] - centreHz) <= halfWidthHz;
        if (window[j]) {
            any = true;
            imFenster.push_back(glatt[j]);
        }
    }
    if (!any) {
        return {std::nullopt, {}};
    }
    const auto halb = static_cast<long>(sliceRateHz / 2.0 / binHz);
    const auto zeit = static_cast<std::size_t>(pyRound(double(2 * halb) * double(iq.size()) / double(n)));

    // Positions with energy, strongest first, then sorted by closeness to the expected position.
    std::vector<std::size_t> positions;
    {
        const double sockel = npy::median(imFenster);
        std::vector<double> suche(n, 0.0);
        for (std::size_t j = 0; j < n; ++j) {
            if (window[j]) {
                suche[j] = glatt[j];
            }
        }
        const auto sperre = static_cast<long>(std::max(1, int(500.0 / binHz)));
        for (int c = 0; c < maxCandidates; ++c) {
            const std::size_t i = npy::argmax(suche);
            if (suche[i] <= sockel * std::pow(10.0, marginDb / 10.0)) {
                break;
            }
            positions.push_back(i);
            for (long j = std::max(0L, long(i) - sperre); j < std::min(long(n), long(i) + sperre + 1); ++j) {
                suche[std::size_t(j)] = 0.0;
            }
        }
    }
    std::stable_sort(positions.begin(), positions.end(), [&](std::size_t a, std::size_t b) {
        return std::abs(achse[a] - centreHz) < std::abs(achse[b] - centreHz);
    });
    const double rateSchmal = double(2 * halb) * binHz;
    const float scale = static_cast<float>(double(2 * halb) / double(n));

    auto checkAround = [&](std::size_t i) -> Result {
        const long a = long(i) - halb;
        const long b = long(i) + halb;
        if (a < 0 || b > long(n)) {
            return {std::nullopt, {}};
        }
        // np.fft.ifft(np.fft.ifftshift(spek[a:b]))[:zeit] * (2*halb/n), in float32
        const auto len = static_cast<std::size_t>(b - a);
        CVec shifted(len);
        for (std::size_t j = 0; j < len; ++j) {
            shifted[j] = spek[std::size_t(a) + (j + len / 2) % len];
        }
        const CVec zurueck = ifftFloat(shifted);
        CVec schmal(std::min(zeit, zurueck.size()));
        for (std::size_t j = 0; j < schmal.size(); ++j) {
            schmal[j] = zurueck[j] * scale;
        }
        Result r = bestLine(toDouble(schmal), rateSchmal, 900.0, 3);
        for (Check& c : r.second) {
            c.carrierHz += achse[i];
        }
        if (r.first) {
            r.first->carrierHz += achse[i];
        }
        return r;
    };

    std::vector<Check> checked;
    for (std::size_t i : positions) {
        auto [chosen, alle] = checkAround(i);
        checked.insert(checked.end(), alle.begin(), alle.end());
        // Re-centre: cut out again around the chosen one, at most three times.
        for (int round = 0; round < 3 && chosen; ++round) {
            std::size_t nearest = 0;
            double gap = std::numeric_limits<double>::infinity();
            for (std::size_t j = 0; j < n; ++j) {
                const double d = std::abs(achse[j] - chosen->carrierHz);
                if (d < gap) {
                    gap = d;
                    nearest = j;
                }
            }
            auto [neu, weitere] = checkAround(nearest);
            checked.insert(checked.end(), weitere.begin(), weitere.end());
            if (!neu) {
                break;
            }
            const bool fertig = std::abs(neu->carrierHz - chosen->carrierHz) < 5.0;
            chosen = neu;
            if (fertig) {
                break;
            }
        }
        if (chosen && chosen->score >= 0.7) {
            return {chosen, checked};
        }
    }
    return {select(checked), checked};
}

} // namespace styxmtr::dsp::beaconcheck
