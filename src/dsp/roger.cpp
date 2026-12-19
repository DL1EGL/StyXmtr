#include "dsp/roger.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

#include "dsp/filters.h"
#include "dsp/npy.h"

namespace styxmtr::dsp {

namespace {

constexpr double kRampS = 0.005;
constexpr double kTuneToneHz = 1'000.0;
constexpr double kTwoToneLowHz = 700.0;
constexpr double kTwoToneHighHz = 1'900.0;
constexpr double kPulseOnS = 0.100;
constexpr double kPulsePeriodS = 0.500;
// Noise: 0 to 3000 Hz.
constexpr double kNoiseTopHz = 3'000.0;
constexpr double kNoiseRms = 0.25;    // after the lowpass; peaks clipped at 1
constexpr int kNoiseTaps = 255;
// Speech noise: spectrum like an average voice, falling by 6 dB per octave below
// 100 Hz and above 500 Hz (similar to USASI and ITU-T P.50), then band-limited to
// 3000 Hz like the white noise.
constexpr double kSpeechLowHz = 100.0;
constexpr double kSpeechHighHz = 500.0;

// Python's % on float: never negative for a positive divisor.
using npy::pyMod;

} // namespace

const std::vector<std::string>& rogerPeeps() {
    static const std::vector<std::string> names = {"off", "quindar", "cw"};
    return names;
}

std::vector<std::string> morseOf(const std::string& text) {
    static const std::map<char, const char*> table = {
        {'A', ".-"},    {'B', "-..."},   {'C', "-.-."},   {'D', "-.."},    {'E', "."},     {'F', "..-."},
        {'G', "--."},   {'H', "...."},   {'I', ".."},     {'J', ".---"},   {'K', "-.-"},   {'L', ".-.."},
        {'M', "--"},    {'N', "-."},     {'O', "---"},    {'P', ".--."},   {'Q', "--.-"},  {'R', ".-."},
        {'S', "..."},   {'T', "-"},      {'U', "..-"},    {'V', "...-"},   {'W', ".--"},   {'X', "-..-"},
        {'Y', "-.--"},  {'Z', "--.."},   {'0', "-----"},  {'1', ".----"},  {'2', "..---"}, {'3', "...--"},
        {'4', "....-"}, {'5', "....."},  {'6', "-...."},  {'7', "--..."},  {'8', "---.."}, {'9', "----."},
        {'/', "-..-."}, {'-', "-....-"}, {'?', "..--.."}, {'.', ".-.-.-"}, {'=', "-...-"}, {'+', ".-.-."},
    };
    std::vector<std::string> out;
    for (const char c : text) {
        if (c == ' ') {
            if (!out.empty() && out.back() != " ") {
                out.emplace_back(" ");
            }
            continue;
        }
        const auto it = table.find(c);
        if (it != table.end()) {
            out.emplace_back(it->second);
        }
    }
    while (!out.empty() && out.back() == " ") {
        out.pop_back();
    }
    return out;
}

RogerTone::RogerTone(double rateHz, const std::string& name, double levelDb, const std::string& cwText, int cwWpm)
    : rate_(rateHz) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    if (name != "quindar" && name != "cw") {
        throw std::invalid_argument("unbekannter Roger-Peep '" + name + "'");
    }
    const double level = std::min(std::max(levelDb, kRogerLevelMinDb), kRogerLevelMaxDb);
    amplitude_ = std::pow(10.0, level / 20.0);
    if (name == "quindar") {
        total_ = pyRound(kQuindarS * rateHz);
        return;
    }
    hz_ = kCwPeepHz;
    const int wpm = std::clamp(cwWpm, kCwPeepWpmMin, kCwPeepWpmMax);
    const double dot = 1.2 / double(wpm) * rateHz; // samples
    double at = 0.0;
    bool first = true;
    for (const std::string& sign : morseOf(cwText)) {
        if (sign == " ") {
            at += 4.0 * dot; // 3 after the character, 7 between words
            continue;
        }
        if (!first) {
            at += 3.0 * dot;
        }
        first = false;
        for (std::size_t i = 0; i < sign.size(); ++i) {
            if (i > 0) {
                at += dot;
            }
            const double length = sign[i] == '-' ? 3.0 * dot : dot;
            keyed_.emplace_back(pyRound(at), pyRound(at + length));
            at += length;
        }
    }
    total_ = keyed_.empty() ? 0 : keyed_.back().second;
}

FVec RogerTone::operator()(std::size_t count) {
    FVec out(count, 0.0f);
    const long long rest = total_ - n_;
    if (rest <= 0 || count == 0) {
        return out;
    }
    const long long k = std::min((long long)count, rest);
    const double ramp = double(std::max(1L, pyRound(kRampS * rate_)));
    std::size_t stretch = 0;
    for (long long i = 0; i < k; ++i) {
        const long long n = n_ + i;
        long long start = 0;
        long long end = total_;
        if (!keyed_.empty()) {
            while (stretch < keyed_.size() && keyed_[stretch].second <= n) {
                ++stretch;
            }
            if (stretch == keyed_.size() || n < keyed_[stretch].first) {
                continue; // key up
            }
            start = keyed_[stretch].first;
            end = keyed_[stretch].second;
        }
        const double tone = std::sin(2.0 * kPi * hz_ * double(n) / rate_);
        const double envelope = std::min(1.0, std::min(double(n - start) + 1.0, double(end - n)) / ramp);
        out[std::size_t(i)] = float(amplitude_ * envelope * tone);
    }
    n_ += k;
    return out;
}

const std::vector<std::string>& tuneSignals() {
    static const std::vector<std::string> names = {"sine1000", "twotone", "pulse", "noise", "speech"};
    return names;
}

TuneTone::TuneTone(double rateHz, const std::string& signal) : rate_(rateHz), signal_(signal) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    const auto& known = tuneSignals();
    if (std::find(known.begin(), known.end(), signal) == known.end()) {
        throw std::invalid_argument("unbekannte Abstimmhilfe '" + signal +
                                    "', bekannt: sine1000, twotone, pulse, noise, speech");
    }
    if (signal_ == "noise" || signal_ == "speech") {
        lowpass_ = std::make_unique<Fir>(lowpass(kNoiseTopHz, rate_, kNoiseTaps));
        // Calibrate the level: two seconds through all filters, then start over
        // (same seed, empty filters), so every run sounds the same.
        double sum = 0.0;
        std::size_t count = 0;
        const std::size_t block = std::max<std::size_t>(1, std::size_t(rate_ / 50.0));
        for (int i = 0; i < 100; ++i) {
            const FVec y = noiseBlock(block);
            if (i >= 10) { // skip the filters' settling
                for (const float v : y) {
                    sum += double(v) * double(v);
                }
                count += y.size();
            }
        }
        const double rms = count > 0 ? std::sqrt(sum / double(count)) : 0.0;
        noiseGain_ = rms > 0.0 ? kNoiseRms / rms : 1.0;
        lowpass_ = std::make_unique<Fir>(lowpass(kNoiseTopHz, rate_, kNoiseTaps));
        seed_ = 0x5eed;
        speechHp_ = 0.0;
        speechLp_ = 0.0;
    }
}

// One block of noise, filtered and scaled by noiseGain_ (1.0 during calibration), unclipped.
FVec TuneTone::noiseBlock(std::size_t samples) {
    const bool speech = signal_ == "speech";
    const double hp = 1.0 - std::exp(-2.0 * kPi * kSpeechLowHz / rate_);
    const double lp = 1.0 - std::exp(-2.0 * kPi * kSpeechHighHz / rate_);
    CDVec block(samples);
    for (auto& v : block) {
        double x = gauss();
        if (speech) {
            speechHp_ += hp * (x - speechHp_); // lowpass 100 Hz ...
            x -= speechHp_;                    // ... subtracted: highpass 100 Hz
            speechLp_ += lp * (x - speechLp_); // lowpass 500 Hz
            x = speechLp_;
        }
        v = {x, 0.0};
    }
    const CDVec shaped = lowpass_->process(block);
    FVec out(samples);
    for (std::size_t i = 0; i < samples && i < shaped.size(); ++i) {
        out[i] = float(noiseGain_ * shaped[i].real());
    }
    return out;
}

TuneTone::TuneTone(double rateHz, const std::string& signal, FVec samples)
    : rate_(rateHz), signal_(signal), once_(std::move(samples)) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
}

TuneTone::~TuneTone() = default;

// Normally distributed (Box-Muller) from splitmix64; no <random>, so every build sounds the same.
double TuneTone::gauss() {
    auto next = [this] {
        std::uint64_t z = (seed_ += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return (double((z ^ (z >> 31)) >> 11) + 0.5) / 9007199254740992.0; // (0, 1)
    };
    return std::sqrt(-2.0 * std::log(next())) * std::cos(2.0 * kPi * next());
}

FVec TuneTone::operator()(std::size_t samples) {
    FVec out(samples);
    if (!once_.empty()) {
        for (std::size_t i = 0; i < samples; ++i) {
            const auto at = std::size_t(n_) + i;
            out[i] = at < once_.size() ? once_[at] : 0.0f;
        }
        n_ += (long long)samples;
        return out;
    }
    if (signal_ == "noise" || signal_ == "speech") {
        // White or speech-shaped, up to 3000 Hz, RMS kNoiseRms; peaks clipped at 1.
        out = noiseBlock(samples);
        for (float& v : out) {
            v = std::clamp(v, -1.0f, 1.0f);
        }
        n_ += (long long)samples;
        return out;
    }
    for (std::size_t i = 0; i < samples; ++i) {
        const double t = (double(n_) + double(i)) / rate_;
        double wave = 0.0;
        if (signal_ == "twotone") {
            wave = 0.5 * (std::sin(2.0 * kPi * kTwoToneLowHz * t) + std::sin(2.0 * kPi * kTwoToneHighHz * t));
        } else {
            wave = std::sin(2.0 * kPi * kTuneToneHz * t);
            if (signal_ == "pulse" && !(pyMod(t, kPulsePeriodS) < kPulseOnS)) {
                wave = 0.0;
            }
        }
        out[i] = float(wave);
    }
    n_ += (long long)samples;
    return out;
}

} // namespace styxmtr::dsp
