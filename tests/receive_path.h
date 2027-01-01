// Audio of a data mode on the air and back: single sideband in noise at the rate of the
// Pluto, then through the receive chain without a calibrated noise floor.
#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <random>
#include <string>

#include "core/config.h"
#include "core/qo100.h"
#include "dsp/rx_chain.h"
#include "dsp/upconv.h"
#include "wire/value.h"

namespace styxmtr::testing {

// `audio` at 16 kHz after four seconds of noise, one second of noise behind it. The S/N is
// meant in 3 kHz. Returns the audio of the chain at 48 kHz.
inline dsp::FVec throughReceiver(const dsp::FVec& audio, const std::string& mode, double snrDb) {
    constexpr double kRate = 576'000.0;
    constexpr double kDial = 10'489'700'000.0;
    constexpr double kOffsetHz = 50'000.0;
    wire::Value dict = wire::Value::map();
    dict.set("lnb_lo_hz", wire::Value::number(qo100::kLnbLoNominal));
    const double lo = qo100::downlinkToIf(kDial, qo100::kLnbLoNominal, 0.0) - kOffsetHz;
    dsp::RxChain chain(kRate, lo, core::Config::fromDict(dict), mode);
    chain.tune(kDial);

    dsp::Interpolator up(16'000.0, 3, 3'400.0);
    const dsp::CVec wide = up(dsp::CVec(audio.begin(), audio.end()));
    double power = 0.0;
    for (const auto& v : wide) {
        power += double(v.real()) * double(v.real());
    }
    power /= double(wide.size());
    // Real audio on a carrier: half of the power lies in the sideband that is received.
    const double density = power / 2.0 / std::pow(10.0, snrDb / 10.0) / 3'000.0;
    std::mt19937 random(5);
    std::normal_distribution<float> noise(0.0F, float(std::sqrt(density * kRate / 2.0)));

    constexpr std::size_t kUp = 12;
    constexpr std::size_t kBefore = std::size_t(4.0 * kRate);
    const std::size_t total = kBefore + wide.size() * kUp + std::size_t(kRate);
    dsp::FVec heard;
    for (std::size_t at = 0; at < total;) {
        dsp::CVec block(std::min<std::size_t>(5'760, total - at));
        for (auto& v : block) {
            v = {noise(random), noise(random)};
            const std::size_t i = at >= kBefore ? (at - kBefore) / kUp : wide.size();
            if (i + 1 < wide.size()) {
                const float part = float((at - kBefore) % kUp) / float(kUp);
                const float level = wide[i].real() * (1.0F - part) + wide[i + 1].real() * part;
                const double turn = 2.0 * std::numbers::pi * std::fmod(kOffsetHz * double(at) / kRate, 1.0);
                v += level * dsp::cf(std::polar(1.0, turn));
            }
            ++at;
        }
        const dsp::FVec out = chain(block);
        heard.insert(heard.end(), out.begin(), out.end());
    }
    return heard;
}

} // namespace styxmtr::testing
