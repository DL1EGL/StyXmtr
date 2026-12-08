#include "dsp/beacon_search.h"

#include <cmath>
#include <limits>
#include <stdexcept>

#include "core/qo100.h"
#include "dsp/filters.h"
#include "dsp/npy.h"

namespace styxmtr::dsp {

double noisePeakDb(std::size_t bins) {
    return 10.0 * std::log10(std::log(double(std::max<std::size_t>(bins, 2))) / std::log(2.0));
}

std::pair<std::vector<double>, std::vector<double>> averagedSpectrum(const CVec& block, std::size_t nfft,
                                                                     double overlap) {
    nfft = std::min(nfft, block.size());
    if (nfft < 64) {
        throw std::invalid_argument("Block zu kurz für ein Spektrum");
    }
    const auto schritt = static_cast<std::size_t>(std::max(1, int(double(nfft) * (1.0 - overlap))));
    const DVec hann = hanning(int(nfft));
    std::vector<float> fenster(nfft);
    for (std::size_t i = 0; i < nfft; ++i) {
        fenster[i] = static_cast<float>(hann[i]);
    }
    std::vector<double> summe(nfft, 0.0);
    std::size_t anzahl = 0;
    CVec stueck(nfft);
    for (std::size_t start = 0; start + nfft <= block.size(); start += schritt) {
        for (std::size_t i = 0; i < nfft; ++i) {
            stueck[i] = block[start + i] * fenster[i];
        }
        const CVec bins = fftFloat(stueck);
        for (std::size_t i = 0; i < nfft; ++i) {
            const float a = std::hypot(bins[i].real(), bins[i].imag());
            summe[i] += double(a * a);
        }
        ++anzahl;
    }
    for (double& v : summe) {
        v /= double(anzahl);
    }
    return {npy::fftfreq(nfft), summe};
}

PatternMatch findLnbOffset(const CVec& block, double sampleRateHz, double loHz, double lnbLoHz, double maxOffsetHz,
                           std::size_t nfft, int minHits, double minMarginDb, double hitDb) {
    const auto [freqs, leistung] = averagedSpectrum(block, nfft);
    const double binHz = sampleRateHz / double(leistung.size());
    const std::size_t size = leistung.size();

    // "Peakiness": how far each point lies above the base level, in dB.
    std::vector<double> db(size);
    for (std::size_t i = 0; i < size; ++i) {
        db[i] = 10.0 * std::log10(std::max(leistung[i], 1e-30));
    }
    const double mitte = npy::median(db);
    // Sorted by frequency (argsort of the axis = fftshift).
    std::vector<double> achse(size);
    std::vector<double> spitz(size);
    for (std::size_t j = 0; j < size; ++j) {
        const std::size_t source = (j + size / 2) % size;
        achse[j] = freqs[source] * sampleRateHz;
        spitz[j] = std::max(db[source] - mitte, 0.0);
    }

    std::vector<double> erwartet;
    for (const qo100::Beacon& b : qo100::beacons()) {
        if (b.frequencyKnown) {
            erwartet.push_back(b.downlinkHz - lnbLoHz - loHz);
        }
    }
    const int zaehne = int(erwartet.size());
    const long schritte = long(maxOffsetHz / binHz);
    if (schritte < 1) {
        return {std::nullopt, 0.0, 0, maxOffsetHz, zaehne};
    }
    const std::size_t lagen = std::size_t(2 * schritte + 1);
    std::vector<double> index(erwartet.size());
    for (std::size_t z = 0; z < erwartet.size(); ++z) {
        index[z] = (erwartet[z] - achse[0]) / binHz;
    }
    std::vector<double> punkte(lagen);
    long gueltigGesamt = 0;
    for (std::size_t s = 0; s < lagen; ++s) {
        const long shift = long(s) - schritte;
        int gueltig = 0;
        std::vector<double> werte(erwartet.size());
        for (std::size_t z = 0; z < erwartet.size(); ++z) {
            const auto stelle = static_cast<long>(std::nearbyint(index[z] + double(shift)));
            const bool ok = stelle >= 0 && stelle < long(size);
            werte[z] = ok ? spitz[std::size_t(stelle)] : 0.0;
            gueltig += ok ? 1 : 0;
        }
        // werte.sum(axis=1): the first element plus the rest summed pairwise.
        const double summe = werte.empty() ? 0.0 : werte[0] + npy::pairwiseSum(werte.data() + 1, werte.size() - 1);
        gueltigGesamt += gueltig;
        punkte[s] = gueltig >= minHits ? summe : -1.0;
    }
    const std::size_t beste = npy::argmax(punkte);
    if (punkte[beste] <= 0) {
        return {std::nullopt, 0.0, 0, maxOffsetHz, zaehne};
    }
    // Margin to the best match that does not lie nearby.
    const double naheGrenze = 0.5 * qo100::beaconMiddle().bandwidthHz / binHz + 2.0;
    double zweitbeste = -std::numeric_limits<double>::infinity();
    for (std::size_t s = 0; s < lagen; ++s) {
        if (std::abs(double(long(s) - long(beste))) >= naheGrenze) {
            zweitbeste = std::max(zweitbeste, punkte[s]);
        }
    }
    if (!std::isfinite(zweitbeste)) {
        zweitbeste = 0.0;
    }
    const double abstand = punkte[beste] - std::max(zweitbeste, 0.0);

    const long geprueft = std::max(gueltigGesamt, 2L);
    const double schwelle = std::max(hitDb, 10.0 * std::log10(std::log(double(geprueft)) / std::log(2.0)));
    const long shift = long(beste) - schritte;
    int treffer = 0;
    for (std::size_t z = 0; z < erwartet.size(); ++z) {
        const auto stelle = static_cast<long>(std::nearbyint(index[z] + double(shift)));
        const double wert = stelle >= 0 && stelle < long(size) ? spitz[std::size_t(stelle)] : 0.0;
        treffer += wert >= schwelle ? 1 : 0;
    }
    if (abstand < minMarginDb || treffer < minHits) {
        return {std::nullopt, abstand, treffer, maxOffsetHz, zaehne};
    }
    // baseband = expected - lnb_error, so the shift is its negative.
    return {-(double(shift) * binHz), abstand, treffer, maxOffsetHz, zaehne};
}

} // namespace styxmtr::dsp
