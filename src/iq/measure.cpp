#include "iq/measure.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "core/qo100.h"
#include "dsp/beacon_search.h"
#include "dsp/filters.h"
#include "dsp/npy.h"

namespace styxmtr::iq {

namespace {

double db20(double value) {
    return value > 0.0 ? 20.0 * std::log10(value) : -300.0;
}

double meanOf(const std::vector<double>& values, const std::vector<bool>& keep) {
    std::vector<double> picked;
    picked.reserve(values.size());
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (keep[i]) {
            picked.push_back(values[i]);
        }
    }
    return picked.empty() ? 0.0 : dsp::npy::mean(picked);
}

double medianOf(std::vector<double> values) {
    const std::size_t middle = values.size() / 2;
    std::nth_element(values.begin(), values.begin() + std::ptrdiff_t(middle), values.end());
    return values[middle];
}

// Per 5 kHz of downlink the median of the bins, relative to the mean: the
// median ignores a signal that covers less than half the section. A median over
// five neighbouring sections then removes a section that was more than half
// full; the falling edges of the transponder span far more than 25 kHz.
core::NoiseProfile noiseProfile(const std::vector<double>& freqs, const std::vector<double>& power,
                                const std::vector<bool>& region, double rateHz, double base, double average) {
    core::NoiseProfile out;
    out.startHz = qo100::kNbDownlinkLow;
    out.stepHz = kNoiseProfileStepHz;
    const auto sections =
        static_cast<std::size_t>(std::ceil((qo100::kNbDownlinkHigh - qo100::kNbDownlinkLow) / out.stepHz));
    std::vector<std::vector<double>> bins(sections);
    for (std::size_t i = 0; i < freqs.size(); ++i) {
        if (!region[i]) {
            continue;
        }
        const double downlink = freqs[i] * rateHz + base;
        const double position = (downlink - out.startHz) / out.stepHz;
        if (position < 0.0 || position >= double(sections)) {
            continue;
        }
        bins[static_cast<std::size_t>(position)].push_back(power[i]);
    }
    std::vector<double> raw(sections, std::nan(""));
    for (std::size_t k = 0; k < sections; ++k) {
        // Fewer than 16 bins (a section cut off by the sampled window): no value.
        if (bins[k].size() >= 16) {
            raw[k] = 10.0 * std::log10(std::max(medianOf(bins[k]), 1e-30) / average);
        }
    }
    for (std::size_t k = 0; k < sections; ++k) {
        std::vector<double> near;
        for (std::size_t j = k >= 2 ? k - 2 : 0; j <= std::min(k + 2, sections - 1); ++j) {
            if (!std::isnan(raw[j])) {
                near.push_back(raw[j]);
            }
        }
        if (near.empty()) {
            return {}; // a gap: the sampled window does not cover the transponder
        }
        out.db.push_back(medianOf(near));
    }
    return out;
}

} // namespace

LevelReport measureLevels(const dsp::CVec& block) {
    if (block.empty()) {
        throw std::invalid_argument("leerer Block");
    }
    std::vector<double> squares(block.size());
    float peak = 0.0f;
    std::size_t clipped = 0;
    // Clipping hits I and Q separately: full scale at 2047/2048.
    constexpr float limit = 2047.0f / 2048.0f;
    std::vector<dsp::cd> wide(block.size());
    for (std::size_t i = 0; i < block.size(); ++i) {
        const float magnitude = std::hypot(block[i].real(), block[i].imag());
        squares[i] = double(magnitude) * double(magnitude);
        peak = std::max(peak, magnitude);
        if (std::abs(block[i].real()) >= limit || std::abs(block[i].imag()) >= limit) {
            ++clipped;
        }
        wide[i] = dsp::cd(double(block[i].real()), double(block[i].imag()));
    }
    LevelReport out;
    out.samples = std::int64_t(block.size());
    out.rmsDbfs = db20(std::sqrt(dsp::npy::mean(squares)));
    out.peakDbfs = db20(double(peak));
    out.clippedFraction = double(clipped) / double(block.size());
    out.dcDbfs = db20(std::abs(dsp::npy::mean(wide)));
    return out;
}

NoiseFloor measureNoiseFloor(const dsp::CVec& block, const IqMeta& meta, double gainDb, std::size_t nfft,
                             double rejectFactor, int rounds, bool inBandOnly) {
    nfft = std::min(nfft, block.size());
    const auto [freqs, power] = dsp::averagedSpectrum(block, nfft);
    const dsp::DVec window = dsp::hanning(int(nfft));
    const double base = meta.lnbLoHz + meta.loHz; // downlink = baseband + base
    std::vector<bool> region(nfft);
    std::size_t edgeCount = 0;
    for (std::size_t i = 0; i < nfft; ++i) {
        // Stay away from the edges: the AD9361 decimation filters roll off there.
        region[i] = std::abs(freqs[i]) <= 0.40;
        edgeCount += region[i] ? 1 : 0;
    }
    std::string where = "ganzen Fenster";
    if (inBandOnly) {
        // The transponder at baseband position: downlink minus LNB minus LO.
        std::vector<bool> inside(nfft);
        std::size_t count = 0;
        for (std::size_t i = 0; i < nfft; ++i) {
            const double axis = freqs[i] * meta.sampleRateHz;
            inside[i] = region[i] && axis >= qo100::kNbDownlinkLow - base && axis <= qo100::kNbDownlinkHigh - base;
            count += inside[i] ? 1 : 0;
        }
        // At least a tenth of the bins must be inside.
        if (count >= std::max<std::size_t>(64, static_cast<std::size_t>(0.1 * double(edgeCount)))) {
            region = inside;
            where = "Transponder";
        }
    }
    std::vector<double> values;
    for (std::size_t i = 0; i < nfft; ++i) {
        if (region[i]) {
            values.push_back(power[i]);
        }
    }
    std::vector<bool> valid(values.size(), true);
    for (int round = 0; round < rounds; ++round) {
        const bool any = std::find(valid.begin(), valid.end(), true) != valid.end();
        const double average = any ? meanOf(values, valid) : 0.0;
        if (average <= 0.0) {
            break;
        }
        std::vector<bool> next(values.size());
        for (std::size_t i = 0; i < values.size(); ++i) {
            next[i] = values[i] <= rejectFactor * average;
        }
        if (next == valid) {
            break;
        }
        valid = next;
    }
    const bool any = std::find(valid.begin(), valid.end(), true) != valid.end();
    const double average = any ? meanOf(values, valid) : 0.0;
    NoiseFloor out;
    out.gainDb = gainDb;
    out.seconds = double(block.size()) / meta.sampleRateHz;
    out.region = where;
    if (average <= 0.0) {
        out.dbfsPerHz = -300.0;
        out.rejected = 1.0;
        return out;
    }
    std::vector<double> squares(window.size());
    for (std::size_t i = 0; i < window.size(); ++i) {
        squares[i] = window[i] * window[i];
    }
    const double density = average / (dsp::npy::pairwiseSum(squares.data(), squares.size()) * meta.sampleRateHz);
    out.dbfsPerHz = 10.0 * std::log10(density);
    std::size_t kept = 0;
    for (const bool v : valid) {
        kept += v ? 1 : 0;
    }
    out.rejected = 1.0 - double(kept) / double(valid.size());
    if (where == "Transponder") {
        out.profile = noiseProfile(freqs, power, region, meta.sampleRateHz, base, average);
    }
    return out;
}

} // namespace styxmtr::iq
