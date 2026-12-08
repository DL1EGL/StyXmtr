// The AD9361 FIR decimator: design, render as text, load.
// Port of plutotrx/device/firfilter.py (the Python predecessor in the AdalmPluto
// project), with the same coefficients (tests/tst_core.cpp compares them with Python).
//
// Without a FIR the AD9361 accepts no rate below 2 083 333 Hz; our working
// rates (1.344 MS/s, 768 kS/s) are below that. Also: only a FIR that StyXmtr
// loaded itself in this run counts; a foreign one brings an unknown gain
// (measured: 6 dB).
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace styxmtr::device {

class Backend;

struct FirFilter {
    std::vector<int> coefficients;
    // The TX column, with twice the sum at factor 4. When interpolating, each
    // output value uses only every fourth coefficient: with sum 65536 each
    // phase carries 16384, i.e. half the voltage, measured 4 dB less than at
    // factor 2. With 131072 each phase carries 32768, as at factor 2.
    // Empty: same as coefficients.
    std::vector<int> txCoefficients;
    int factor = 1;
    double rateHz = 0.0;
    double passbandHz = 0.0;
    double stopbandHz = 0.0;
    int rxGainDb = -6;
    int txGainDb = 0; // like libad9361 ("TX 3 GAIN 0"); -6 cost 6 dB (measured)

    double inputRateHz() const { return rateHz * factor; }
    std::string text() const; // content for filter_fir_config
    double stopbandDb() const;
    double passbandRippleDb() const;
};

namespace fir {

inline constexpr double kMinRateNoFirHz = 2'083'333.0;
inline constexpr double kSafeRateHz = 2'083'334.0;

double minRateHz(int factor);
int neededFactor(double rateHz);
double kaiserBeta(double attenuationDb);
// Throws std::invalid_argument like design_fir (ValueError).
FirFilter design(double rateHz, int txGainDb = 0, std::optional<int> factor = {}, int taps = 128,
                 double usableFraction = 0.8, double attenuationDb = 80.0, int rxGainDb = -6);

struct State {
    std::optional<std::string> summary;
    std::optional<bool> enabled;
    std::optional<double> minRateHz;
};

State readState(Backend& backend);
std::string setEnabled(Backend& backend, bool on);
State load(Backend& backend, const FirFilter& filter, bool keepRate = true);
// Makes sure `rateHz` works. nullopt: nothing to do.
std::optional<State> ensure(Backend& backend, double rateHz, int txGainDb);
// Our FIR or none, for program start.
std::optional<State> enforce(Backend& backend, double rateHz, int txGainDb);

} // namespace fir
} // namespace styxmtr::device
