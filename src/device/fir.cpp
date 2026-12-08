#include "core/numtext.h"
#include "device/fir.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <numeric>
#include <stdexcept>

#include "device/backend.h"
#include "dsp/filters.h"
#include "base/log.h"

namespace styxmtr::device {

namespace {

constexpr int kFactors[] = {1, 2, 4};
constexpr int kTapGroup = 16;
constexpr int kMaxTaps = 128;
constexpr int kCoeffSum = 65536;
constexpr int kCoeffLimit = 32767;
// At this factor the TX column gets twice the sum (FirFilter::txCoefficients).
constexpr int kTxPhaseScaledFactor = 4;
using dsp::besselI0;
using dsp::kPi;
using dsp::sinc;

// Low-pass with an even number of coefficients, sum 1 (type II, like _even_lowpass).
std::vector<double> evenLowpass(double cutoffHz, double rateHz, int taps, double beta) {
    if (!(0.0 < cutoffHz && cutoffHz < rateHz / 2.0)) {
        throw std::invalid_argument("Grenzfrequenz passt nicht zur Rate");
    }
    std::vector<double> h(static_cast<std::size_t>(taps));
    const double alpha = (taps - 1) / 2.0;
    const double i0beta = besselI0(beta);
    for (int i = 0; i < taps; ++i) {
        const double n = i - alpha;
        const double ratio = (i - alpha) / alpha;
        const double window = besselI0(beta * std::sqrt(std::max(0.0, 1.0 - ratio * ratio))) / i0beta;
        h[static_cast<std::size_t>(i)] = 2.0 * cutoffHz / rateHz * sinc(2.0 * cutoffHz / rateHz * n) * window;
    }
    const double total = std::accumulate(h.begin(), h.end(), 0.0);
    for (double& value : h) {
        value /= total;
    }
    return h;
}

// To 16 bits with exactly the requested sum; the remainder goes symmetrically
// to the largest coefficients (like _quantise).
std::vector<int> quantise(const std::vector<double>& h, int sum) {
    const std::size_t n = h.size();
    std::vector<double> raw(n);
    std::vector<long long> whole(n);
    long long total = 0;
    for (std::size_t i = 0; i < n; ++i) {
        raw[i] = h[i] * sum;
        whole[i] = static_cast<long long>(std::nearbyint(raw[i]));
        total += whole[i];
    }
    long long missing = sum - total;
    if (missing != 0) {
        const std::size_t middle = n / 2;
        std::vector<std::size_t> order(middle);
        std::iota(order.begin(), order.end(), std::size_t(0));
        std::stable_sort(order.begin(), order.end(),
                         [&](std::size_t a, std::size_t b) { return std::abs(raw[a]) > std::abs(raw[b]); });
        const long long step = missing > 0 ? 1 : -1;
        for (std::size_t index : order) {
            if (missing == 0) {
                break;
            }
            for (std::size_t place : {index, n - 1 - index}) {
                if (missing == 0) {
                    break;
                }
                whole[place] += step;
                missing -= step;
            }
        }
    }
    std::vector<int> out(n);
    for (std::size_t i = 0; i < n; ++i) {
        if (std::llabs(whole[i]) > kCoeffLimit) {
            throw std::invalid_argument("Koeffizient passt nicht in 16 Bit");
        }
        out[i] = static_cast<int>(whole[i]);
    }
    return out;
}

double responseDb(const FirFilter& filter, double hz) {
    std::complex<double> sum = 0.0;
    double dc = 0.0;
    const double w = 2.0 * kPi * hz / filter.inputRateHz();
    for (std::size_t i = 0; i < filter.coefficients.size(); ++i) {
        sum += double(filter.coefficients[i]) * std::polar(1.0, -w * double(i));
        dc += filter.coefficients[i];
    }
    return 20.0 * std::log10(std::max(std::abs(sum) / dc, 1e-12));
}

std::string trimmed(std::string text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.pop_back();
    }
    std::size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    return text.substr(start);
}

bool isOn(const std::string& text) {
    const std::string t = trimmed(text);
    return t == "1" || t == "Y" || t == "y";
}

} // namespace

std::string FirFilter::text() const {
    std::string out = "# plutotrx: " + std::to_string(coefficients.size()) + " Koeffizienten, Faktor " +
                      std::to_string(factor) + ", " + fixed(rateHz, 0) + " Hz\n";
    out += "# Durchlass " + fixed(passbandHz, 0) + " Hz, Sperrbereich ab " + fixed(stopbandHz, 0) + " Hz\n";
    out += "# tx,rx\n";
    out += "RX 3 GAIN " + std::to_string(rxGainDb) + " DEC " + std::to_string(factor) + "\n";
    out += "TX 3 GAIN " + std::to_string(txGainDb) + " INT " + std::to_string(factor) + "\n";
    for (std::size_t i = 0; i < coefficients.size(); ++i) {
        const int tx = txCoefficients.empty() ? coefficients[i] : txCoefficients[i];
        out += std::to_string(tx) + "," + std::to_string(coefficients[i]) + "\n";
    }
    return out;
}

double FirFilter::stopbandDb() const {
    double worst = -1e9;
    const int points = 4096;
    for (int i = 0; i < points; ++i) {
        const double hz = stopbandHz + (inputRateHz() / 2.0 - stopbandHz) * i / (points - 1);
        worst = std::max(worst, responseDb(*this, hz));
    }
    return worst;
}

double FirFilter::passbandRippleDb() const {
    double low = 1e9;
    double high = -1e9;
    const int points = 4096;
    for (int i = 0; i < points; ++i) {
        const double value = responseDb(*this, passbandHz * i / (points - 1));
        low = std::min(low, value);
        high = std::max(high, value);
    }
    return high - low;
}

namespace fir {

double minRateHz(int factor) {
    if (std::find(std::begin(kFactors), std::end(kFactors), factor) == std::end(kFactors)) {
        throw std::invalid_argument("Faktor " + std::to_string(factor) + " gibt es nicht, nur (1, 2, 4)");
    }
    return std::floor(kMinRateNoFirHz / factor);
}

int neededFactor(double rateHz) {
    for (int factor : kFactors) {
        if (rateHz >= minRateHz(factor)) {
            return factor;
        }
    }
    throw std::invalid_argument(fixed(rateHz, 0) + " Hz liegt unter " + fixed(minRateHz(4), 0) +
                                " Hz, das kann der AD9361 auch mit FIR nicht");
}

double kaiserBeta(double a) {
    return dsp::kaiserBeta(a);
}

FirFilter design(double rateHz, int txGainDb, std::optional<int> factorIn, int taps, double usableFraction,
                 double attenuationDb, int rxGainDb) {
    const int factor = factorIn ? *factorIn : neededFactor(rateHz);
    if (rateHz < minRateHz(factor)) {
        throw std::invalid_argument(fixed(rateHz, 0) + " Hz braucht mindestens Faktor " +
                                    std::to_string(neededFactor(rateHz)) + ", nicht " + std::to_string(factor));
    }
    if (taps % kTapGroup != 0 || taps < kTapGroup || taps > kMaxTaps) {
        throw std::invalid_argument(std::to_string(taps) + " Koeffizienten: nur 16 bis 128 in Gruppen von 16");
    }
    const double input = rateHz * factor;
    const double passband = rateHz * usableFraction / 2.0;
    double stopband = rateHz - passband;
    if (factor == 1) {
        stopband = rateHz / 2.0;
    }
    if (stopband >= input / 2.0) {
        throw std::invalid_argument("bei Faktor " + std::to_string(factor) +
                                    " liegt der Sperrbereich nicht mehr unter der halben FIR-Rate");
    }
    const double edge = (passband + stopband) / 2.0;
    FirFilter filter;
    const std::vector<double> lowpass = evenLowpass(edge, input, taps, kaiserBeta(attenuationDb));
    filter.coefficients = quantise(lowpass, kCoeffSum);
    if (factor == kTxPhaseScaledFactor) {
        filter.txCoefficients = quantise(lowpass, kCoeffSum * 2);
    }
    filter.factor = factor;
    filter.rateHz = rateHz;
    filter.passbandHz = passband;
    filter.stopbandHz = stopband;
    filter.rxGainDb = rxGainDb;
    filter.txGainDb = txGainDb;
    log::info(log::kRig, "FIR entworfen: " + std::to_string(taps) + " Koeffizienten, Faktor " + std::to_string(factor) +
                             ", Durchlass " + numtext::fixed(passband, 0) + " Hz, Sperre ab " +
                             numtext::fixed(stopband, 0) + " Hz -> " + numtext::fixed(filter.stopbandDb(), 1) +
                             " dB (Welligkeit " + numtext::fixed(filter.passbandRippleDb(), 2) + " dB)");
    return filter;
}

State readState(Backend& backend) {
    State state;
    try {
        state.summary = backend.readAttr(kPhy, "filter_fir_config");
    } catch (const DeviceError&) {
    }
    try {
        state.enabled = isOn(backend.readAttr(kPhy, "voltage_filter_fir_en", "out", false));
    } catch (const DeviceError&) {
        try {
            state.enabled = isOn(backend.readAttr(kPhy, "filter_fir_en", kRfChannel, false));
        } catch (const DeviceError&) {
        }
    }
    try {
        std::string raw = trimmed(backend.readAttr(kPhy, "sampling_frequency_available", kRfChannel, false));
        if (!raw.empty() && raw.front() == '[') {
            raw.erase(0, 1);
        }
        state.minRateHz = numtext::parseDouble(raw);
    } catch (const std::exception&) {
    }
    return state;
}

std::string setEnabled(Backend& backend, bool on) {
    const std::string value = on ? "1" : "0";
    if (!on) {
        backend.ownFir.reset();
    }
    try {
        backend.writeAttr(kPhy, "voltage_filter_fir_en", value, "out", false);
        return "in_out_voltage_filter_fir_en";
    } catch (const DeviceError& error) {
        log::info(log::kRig,
                  std::string("gemeinsamer FIR-Schalter nicht gangbar (") + error.what() + "), einzeln versuchen");
    }
    std::string failures;
    for (bool output : {false, true}) {
        try {
            backend.writeAttr(kPhy, "filter_fir_en", value, kRfChannel, output);
        } catch (const DeviceError& error) {
            failures += (failures.empty() ? "" : "; ") + std::string(error.what());
        }
    }
    if (!failures.empty()) {
        throw DeviceError("FIR nicht schaltbar: " + failures);
    }
    return "in_voltage_filter_fir_en + out_voltage_filter_fir_en";
}

State load(Backend& backend, const FirFilter& filter, bool keepRate) {
    std::optional<double> before;
    try {
        before = backend.sampleRateHz(false);
    } catch (const DeviceError&) {
    }
    if (filter.factor > 1) {
        backend.setSampleRateHz(kSafeRateHz, false);
    }
    backend.writeAttr(kPhy, "filter_fir_config", filter.text());
    const std::string which = setEnabled(backend, true);
    backend.ownFir = std::make_shared<FirFilter>(filter);
    State state = readState(backend);
    log::info(log::kRig, "FIR geladen (" + which +
                             "): " + (state.summary ? trimmed(*state.summary) : std::string("ohne Rückmeldung")) +
                             ", Untergrenze " +
                             (state.minRateHz ? fixed(*state.minRateHz, 0) + " Hz" : std::string("unbekannt")));
    if (keepRate && before) {
        try {
            backend.setSampleRateHz(*before, false);
        } catch (const DeviceError& error) {
            log::info(log::kRig,
                      "Rate " + fixed(*before, 0) + " Hz nach dem Laden nicht wiederherstellbar: " + error.what());
        }
    }
    return state;
}

std::optional<State> ensure(Backend& backend, double rateHz, int txGainDb) {
    const std::shared_ptr<FirFilter> own = backend.ownFir;
    if (own && rateHz >= minRateHz(own->factor) && own->txGainDb == txGainDb) {
        return std::nullopt;
    }
    if (rateHz >= kMinRateNoFirHz) {
        return std::nullopt;
    }
    const int factor = neededFactor(rateHz);
    log::warning(log::kRig, fixed(rateHz, 0) + " Hz liegt unter " + fixed(kMinRateNoFirHz, 0) +
                                " Hz - eigener FIR mit Faktor " + std::to_string(factor) + " wird geladen");
    return load(backend, design(rateHz, txGainDb, factor), false);
}

std::optional<State> enforce(Backend& backend, double rateHz, int txGainDb) {
    if (rateHz < kMinRateNoFirHz) {
        return ensure(backend, rateHz, txGainDb);
    }
    const State state = readState(backend);
    if (!state.enabled.value_or(false) || backend.ownFir) {
        return std::nullopt;
    }
    log::warning(log::kRig, "ein fremder FIR war eingeschaltet (" +
                                (state.summary ? trimmed(*state.summary) : std::string("ohne Rückmeldung")) +
                                ") - wird ausgeschaltet, weil " + fixed(rateHz, 0) +
                                " Hz keinen braucht und seine Verstärkung unbekannt ist");
    setEnabled(backend, false);
    return readState(backend);
}

} // namespace fir
} // namespace styxmtr::device
