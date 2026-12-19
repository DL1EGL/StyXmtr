#include "dsp/detail.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "dsp/filters.h"
#include "dsp/spectrum.h"

namespace styxmtr::dsp {

namespace {

constexpr std::size_t kNfft = 4096;
constexpr std::size_t kHop = 2048;
constexpr double kIdleS = 2.0;
constexpr int kDetailMaxLevel = 160;
constexpr int kFloorLevel = 16;
constexpr double kFloorFollow = 0.05;
constexpr double kRelevantDb = 50.0;
// The passband needs this many columns to determine the floor on its own.
constexpr std::size_t kFloorMinBins = 8;
constexpr double kDbBase = -130.0;
constexpr double kDbStep = 0.5;
constexpr int kWaveDivs[] = {1, 3, 10, 30, 100, 300};
constexpr int kWaveDivisions = 10;
constexpr long kWaveRawMax = 1500;
constexpr long kWaveColumns = 1000;
constexpr int kTriggerMaxDivMs = 10;
constexpr double kTriggerSearchS = 0.05;
constexpr double kTriggerHysteresis = 0.1;
constexpr double kWaveFullScale = 32767.0;
constexpr double kIfMarginHz = 5000.0;
// Cutoff frequency of the decimator, as a fraction of the new rate (like the zoom FFT in the band scope).
constexpr double kDecimCutoff = 0.42;
// The section may reach up to 80 % of the new Nyquist limit.
constexpr double kDecimUsable = 0.8;

// np.percentile, linear.
double percentile(DVec values, double q) {
    std::sort(values.begin(), values.end());
    const double pos = q / 100.0 * double(values.size() - 1);
    const auto low = static_cast<std::size_t>(std::floor(pos));
    const std::size_t high = std::min(low + 1, values.size() - 1);
    return values[low] + (pos - double(low)) * (values[high] - values[low]);
}

std::string encodeDb(const DVec& db) {
    std::string out(db.size(), '\0');
    for (std::size_t i = 0; i < db.size(); ++i) {
        out[i] = static_cast<char>(
            static_cast<unsigned char>(std::clamp(std::nearbyint((db[i] - kDbBase) / kDbStep), 0.0, 255.0)));
    }
    return out;
}

std::string encodeWave(const FVec& lows, const FVec& highs) {
    std::string out(lows.size() * 4, '\0');
    for (std::size_t i = 0; i < lows.size(); ++i) {
        for (int j = 0; j < 2; ++j) {
            const double v = j == 0 ? lows[i] : highs[i];
            const auto s = static_cast<std::int16_t>(
                std::clamp(std::nearbyint(v * kWaveFullScale), -kWaveFullScale, kWaveFullScale));
            out[4 * i + 2 * static_cast<std::size_t>(j)] = static_cast<char>(s & 0xFF);
            out[4 * i + 2 * static_cast<std::size_t>(j) + 1] = static_cast<char>((s >> 8) & 0xFF);
        }
    }
    return out;
}

std::optional<long> triggerStart(const FVec& samples, long length, long search) {
    const long latest = static_cast<long>(samples.size()) - length;
    if (latest < 1) {
        return std::nullopt;
    }
    const long offset = std::max(0L, latest - 2 * search);
    double peak = 0.0;
    for (std::size_t i = static_cast<std::size_t>(offset); i < samples.size(); ++i) {
        peak = std::max(peak, double(std::abs(samples[i])));
    }
    if (peak < 1e-6) {
        return std::nullopt;
    }
    std::optional<long> found;
    long belowCount = 0;          // number of values below -threshold so far
    long belowAtPrevious = 0;     // ... at the previous zero crossing (or start)
    const double threshold = -kTriggerHysteresis * peak;
    for (long i = offset; i < static_cast<long>(samples.size()); ++i) {
        // Rising zero crossing between i-1 and i (inside the region)
        if (i > offset && samples[static_cast<std::size_t>(i - 1)] < 0.0f &&
            samples[static_cast<std::size_t>(i)] >= 0.0f) {
            const bool armed = belowCount - belowAtPrevious > 0;
            belowAtPrevious = belowCount;
            if (armed && i <= latest && i >= latest - search) {
                found = i;
            }
        }
        if (double(samples[static_cast<std::size_t>(i)]) < threshold) {
            ++belowCount;
        }
    }
    return found;
}

} // namespace

double detailAudioSpanHz(const std::string& family) {
    if (family == "am" || family == "fm") {
        return 6500.0;
    }
    return family == "cw" ? 1000.0 : 3250.0;
}

double detailIfSpanHz(const std::string& family) {
    return detailAudioSpanHz(family) + kIfMarginHz;
}

int detailDecimation(double viewHz, double widthHz, double rateHz) {
    int d = 1;
    if (!(viewHz > 0.0) || !(widthHz > 0.0) || !(rateHz > 0.0)) {
        return d;
    }
    while (d < kDetailMaxDecimation) {
        if (widthHz * double(kNfft) * double(d) / rateHz >= kDetailWantedPoints) {
            break; // fine enough
        }
        if (viewHz > kDecimUsable * rateHz / (2.0 * double(2 * d))) {
            break; // the section would no longer fit below the new Nyquist limit
        }
        d *= 2;
    }
    return d;
}

std::string DetailView::Scale::operator()(DVec db, std::size_t from, std::size_t to) {
    for (double& v : db) {
        v = std::max(v, kDbBase);
    }
    // Measure the floor only inside the passband when it is known. Otherwise, with
    // a narrow CW filter, the filter skirts were counted too, the floor dropped
    // (on the Pluto at 400 Hz: -70 instead of -51 dB) and the noise in the passband
    // shone so brightly that the signal was lost in it.
    to = std::min(to, db.size());
    const bool inside = from < to && to - from >= kFloorMinBins;
    const DVec measured = inside ? DVec(db.begin() + static_cast<std::ptrdiff_t>(from),
                                        db.begin() + static_cast<std::ptrdiff_t>(to))
                                 : db;
    const double top = percentile(measured, 95.0);
    DVec relevant;
    for (double v : measured) {
        if (v > top - kRelevantDb) {
            relevant.push_back(v);
        }
    }
    const double floor = percentile(relevant.empty() ? measured : relevant, 20.0);
    floorDb = floorDb ? *floorDb + kFloorFollow * (floor - *floorDb) : floor;
    return encodeDb(db);
}

DetailView::DetailView(double rateHz, const std::string& ifWindow)
    : rate_(rateHz), window_(hanning(static_cast<int>(kNfft))), audioSpanHz_(3250.0), ifSpanHz_(5000.0) {
    double total = 0.0;
    for (double v : window_) {
        total += v;
    }
    gain_ = 2.0 / total;
    setIfWindow(ifWindow);
    ifRate_ = rate_;
    fillIfFreqs(rate_);
    fillAudioFreqs(rate_);
    audioBins_ = binsFor(audioSpanHz_);
    waveRing_.assign(static_cast<std::size_t>(pyRound(rate_ * (kWaveDivisions * 300 / 1000.0 + 2 * kTriggerSearchS))),
                     0.0f);
}

void DetailView::setIfWindow(const std::string& name) {
    const FVec values = windowValues(name, static_cast<int>(kNfft));
    ifWindow_.assign(values.begin(), values.end());
    ifWindowName_ = name;
    double total = 0.0;
    for (double v : ifWindow_) {
        total += v;
    }
    ifGain_ = 2.0 / total;
}

bool DetailView::wanted() const {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - asked_).count() < kIdleS;
}

void DetailView::fillIfFreqs(double rateHz) {
    ifFreqs_.resize(kNfft);
    for (std::size_t i = 0; i < kNfft; ++i) {
        // fftshift(fftfreq): from -n/2 to n/2-1
        ifFreqs_[i] = (double(i) - double(kNfft / 2)) * rateHz / double(kNfft);
    }
}

void DetailView::fillAudioFreqs(double rateHz) {
    audioFreqs_.clear();
    for (std::size_t k = 0; k <= kNfft / 2; ++k) {
        audioFreqs_.push_back(double(k) * rateHz / double(kNfft));
    }
}

template <typename Vec>
void DetailView::keepRaw(Vec& raw, const Vec& block) {
    // Enough that even decimation 4 has a full frame, plus lead-in for the decimator.
    const std::size_t keep = kNfft * std::size_t(kDetailMaxDecimation) + kNfft / 4;
    raw.insert(raw.end(), block.begin(), block.end());
    if (raw.size() > keep) {
        raw.erase(raw.begin(), raw.end() - static_cast<std::ptrdiff_t>(keep));
    }
}

void DetailView::setViews(double ifViewHz, double audioViewHz) {
    ifViewHz_ = std::isfinite(ifViewHz) ? std::max(0.0, ifViewHz) : 0.0;
    audioViewHz_ = std::isfinite(audioViewHz) ? std::max(0.0, audioViewHz) : 0.0;
}

std::size_t DetailView::binsFor(double spanHz) const {
    return static_cast<std::size_t>(std::lower_bound(audioFreqs_.begin(), audioFreqs_.end(), spanHz) -
                                    audioFreqs_.begin()) +
           1;
}

void DetailView::feedIf(const CVec& iq, double vfoHz, double spanHz, double rateHz) {
    if (!wanted() || iq.empty()) {
        return;
    }
    const double rate = rateHz > 0.0 ? rateHz : rate_;
    // Finer sampling only in the narrow chain (48 kHz), not in WFM.
    const double view = ifViewHz_ > 0.0 ? std::min(ifViewHz_, spanHz) : 0.0;
    const int d = rate == rate_ ? detailDecimation(view, 2.0 * view, rate) : 1;
    // Keep the latest input values: a new decimation factor recomputes them at
    // once instead of waiting up to 0.34 s for a full frame.
    if (rate == rate_) {
        keepRaw(ifRaw_, iq);
    } else {
        ifRaw_.clear();
    }
    bool replay = false;
    if (rate != ifRate_ || d != ifD_) {
        // Different rate (WFM <-> narrow) or different decimation: new axis, the
        // old buffer no longer applies.
        const bool sameRate = rate == ifRate_;
        const int oldD = ifD_;
        ifRate_ = rate;
        ifD_ = d;
        fillIfFreqs(ifRate_ / double(ifD_));
        ifDecim_ = ifD_ > 1 ? std::make_unique<Decimator>(ifRate_, std::vector<int>{ifD_},
                                                          kDecimCutoff * ifRate_ / double(ifD_))
                            : nullptr;
        ifPhase_ = 0.0;
        ifBuf_.clear();
        if (sameRate && ifScale_.floorDb) {
            // Without a floor the UI briefly showed no curve when the decimation
            // changed, and the image jumped. The floor per point falls with the
            // point width: 3 dB per doubling.
            *ifScale_.floorDb += 10.0 * std::log10(double(oldD) / double(ifD_));
        } else {
            ifScale_.floorDb.reset();
        }
        replay = sameRate;
    }
    const CVec& input = replay ? ifRaw_ : iq;
    if (ifDecim_) {
        // Mix the VFO to 0, then divide the rate: the section is centred.
        CVec mixed(input.size());
        const double step = -2.0 * kPi * vfoHz / ifRate_;
        for (std::size_t i = 0; i < input.size(); ++i) {
            const double phase = ifPhase_ + step * double(i);
            mixed[i] = input[i] * cf(float(std::cos(phase)), float(std::sin(phase)));
        }
        ifPhase_ = std::remainder(ifPhase_ + step * double(input.size()), 2.0 * kPi);
        const CVec slow = (*ifDecim_)(mixed);
        ifBuf_.insert(ifBuf_.end(), slow.begin(), slow.end());
    } else {
        ifBuf_.insert(ifBuf_.end(), input.begin(), input.end());
    }
    if (replay && ifBuf_.size() > kNfft) {
        // Only compute the newest frame; before it the decimator was still settling.
        ifBuf_.erase(ifBuf_.begin(), ifBuf_.end() - static_cast<std::ptrdiff_t>(kNfft));
    }
    // The same number of frames per second as without decimation: the hop gets smaller.
    const std::size_t hop = std::max<std::size_t>(1, kHop / std::size_t(ifD_));
    const double center = ifDecim_ ? 0.0 : vfoHz;
    std::size_t start = 0;
    while (ifBuf_.size() - start >= kNfft) {
        CDVec frame(kNfft);
        for (std::size_t i = 0; i < kNfft; ++i) {
            const cf v = ifBuf_[start + i];
            frame[i] = cd(v.real(), v.imag()) * ifWindow_[i];
        }
        start += hop;
        const CDVec spectrum = fft(frame, kNfft);
        ifSpanHz_ = ifDecim_ ? view : spanHz;
        const double low = center - ifSpanHz_;
        const double high = center + ifSpanHz_;
        const auto i0 = static_cast<std::size_t>(std::lower_bound(ifFreqs_.begin(), ifFreqs_.end(), low) -
                                                 ifFreqs_.begin());
        const auto i1 = static_cast<std::size_t>(std::lower_bound(ifFreqs_.begin(), ifFreqs_.end(), high) -
                                                 ifFreqs_.begin());
        DVec db;
        for (std::size_t i = i0; i < i1; ++i) {
            const cd value = spectrum[(i + kNfft / 2) % kNfft] * ifGain_;
            db.push_back(20.0 * std::log10(std::abs(value) + 1e-12));
        }
        ifPoints_ = ifScale_(db);
        ifCenterHz_ = vfoHz;
        ++seq_;
        ++ifSeq_;
    }
    ifBuf_.erase(ifBuf_.begin(), ifBuf_.begin() + static_cast<std::ptrdiff_t>(start));
}

void DetailView::feedAudio(const FVec& audio, double spanHz, std::optional<std::pair<double, double>> passbandHz) {
    if (!wanted() || audio.empty()) {
        return;
    }
    const double view = audioViewHz_ > 0.0 ? std::min(audioViewHz_, spanHz) : 0.0;
    const int d = detailDecimation(view, view, rate_);
    keepRaw(audioRaw_, audio);
    bool replay = false;
    if (d != audioD_) {
        const int oldD = audioD_;
        audioD_ = d;
        fillAudioFreqs(rate_ / double(audioD_));
        audioDecim_ = audioD_ > 1 ? std::make_unique<Decimator>(rate_, std::vector<int>{audioD_},
                                                                kDecimCutoff * rate_ / double(audioD_))
                                  : nullptr;
        audioBuf_.clear();
        // Carry the floor over instead of discarding it, otherwise the UI briefly shows nothing.
        if (audioScale_.floorDb) {
            *audioScale_.floorDb += 10.0 * std::log10(double(oldD) / double(audioD_));
        }
        replay = true;
    }
    // With decimation, deliver only the shown section. The reported width only
    // changes with the next frame, otherwise the UI would stretch the old frame
    // to the new width.
    const double deliver = audioDecim_ ? view : spanHz;
    audioBins_ = binsFor(deliver); // the axis depends on the decimation
    feedWave(audio);
    const FVec& input = replay ? audioRaw_ : audio;
    if (audioDecim_) {
        CVec in(input.size());
        for (std::size_t i = 0; i < input.size(); ++i) {
            in[i] = cf(input[i], 0.0f);
        }
        const CVec slow = (*audioDecim_)(in);
        for (const cf& v : slow) {
            audioBuf_.push_back(v.real());
        }
    } else {
        audioBuf_.insert(audioBuf_.end(), input.begin(), input.end());
    }
    if (replay && audioBuf_.size() > kNfft) {
        audioBuf_.erase(audioBuf_.begin(), audioBuf_.end() - static_cast<std::ptrdiff_t>(kNfft));
    }
    const std::size_t hop = std::max<std::size_t>(1, kHop / std::size_t(audioD_));
    std::size_t start = 0;
    while (audioBuf_.size() - start >= kNfft) {
        DVec frame(kNfft);
        for (std::size_t i = 0; i < kNfft; ++i) {
            frame[i] = double(audioBuf_[start + i]) * window_[i];
        }
        start += hop;
        const CDVec spectrum = rfft(frame);
        DVec db;
        for (std::size_t k = 0; k < std::min(audioBins_, spectrum.size()); ++k) {
            db.push_back(20.0 * std::log10(std::abs(spectrum[k] * gain_) + 1e-12));
        }
        std::size_t from = 0;
        std::size_t to = db.size();
        if (passbandHz) {
            // Do not count the skirts of the channel filter: subtract a tenth of
            // the width, at most 50 Hz, at each edge.
            const double margin = std::min(50.0, (passbandHz->second - passbandHz->first) / 10.0);
            const double low = std::max(0.0, passbandHz->first + margin);
            const double high = passbandHz->second - margin;
            from = static_cast<std::size_t>(std::lower_bound(audioFreqs_.begin(), audioFreqs_.end(), low) -
                                            audioFreqs_.begin());
            to = static_cast<std::size_t>(std::upper_bound(audioFreqs_.begin(), audioFreqs_.end(), high) -
                                          audioFreqs_.begin());
            // Very narrow (CW FIL 3, 100 Hz: only 7 columns at 48 kHz): then take
            // the required columns around the centre of the passband.
            if (to < from + kFloorMinBins) {
                const double middle = (passbandHz->first + passbandHz->second) / 2.0;
                const auto centre = static_cast<std::size_t>(
                    std::lower_bound(audioFreqs_.begin(), audioFreqs_.end(), middle) - audioFreqs_.begin());
                from = centre > kFloorMinBins / 2 ? centre - kFloorMinBins / 2 : 0;
                to = from + kFloorMinBins;
            }
        }
        audioPoints_ = audioScale_(db, from, to);
        audioSpanHz_ = deliver;
        ++seq_;
        ++audioSeq_;
    }
    audioBuf_.erase(audioBuf_.begin(), audioBuf_.begin() + static_cast<std::ptrdiff_t>(start));
}

void DetailView::feedWave(const FVec& audio) {
    const std::size_t size = waveRing_.size();
    const std::size_t take = std::min(audio.size(), size);
    for (std::size_t i = 0; i < take; ++i) {
        waveRing_[(wavePos_ + i) % size] = audio[audio.size() - take + i];
    }
    wavePos_ = (wavePos_ + take) % size;
}

wire::Value DetailView::read(int waveDivMs) {
    using wire::Value;
    if (std::find(std::begin(kWaveDivs), std::end(kWaveDivs), waveDivMs) == std::end(kWaveDivs)) {
        throw std::invalid_argument("Zeitstufe nicht in (1, 3, 10, 30, 100, 300)");
    }
    asked_ = std::chrono::steady_clock::now();
    if (ifPoints_.empty() && audioPoints_.empty()) {
        return Value::null();
    }
    FVec ordered(waveRing_.size());
    for (std::size_t i = 0; i < ordered.size(); ++i) {
        ordered[i] = waveRing_[(wavePos_ + i) % waveRing_.size()];
    }
    long length = std::max(1L, pyRound(rate_ * kWaveDivisions * waveDivMs / 1000.0));
    const long block = length <= kWaveRawMax ? 1 : (length + kWaveColumns - 1) / kWaveColumns;
    length = (length + block - 1) / block * block;
    std::optional<long> start;
    if (waveDivMs <= kTriggerMaxDivMs) {
        start = triggerStart(ordered, length, pyRound(rate_ * kTriggerSearchS));
    }
    const bool triggered = start.has_value();
    const long from = start ? *start : std::max(0L, static_cast<long>(ordered.size()) - length);
    const long available = std::min<long>(length, static_cast<long>(ordered.size()) - from);
    const long usable = available / block * block;
    FVec lows;
    FVec highs;
    for (long b = 0; b < usable; b += block) {
        float lo = ordered[static_cast<std::size_t>(from + b)];
        float hi = lo;
        for (long k = 0; k < block; ++k) {
            const float v = ordered[static_cast<std::size_t>(from + b + k)];
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        lows.push_back(lo);
        highs.push_back(hi);
    }
    Value out = Value::map();
    out.set("seq", Value::integer(seq_));
    out.set("if_seq", Value::integer(ifSeq_));
    out.set("audio_seq", Value::integer(audioSeq_));
    out.set("if_span_hz", Value::number(ifSpanHz_));
    // Decimation factor per half (1, 2 or 4): the UI averages fewer waterfall rows
    // the longer a single frame already lasts.
    out.set("if_decimation", Value::integer(ifD_));
    out.set("audio_decimation", Value::integer(audioD_));
    out.set("if_points", Value::bytes(ifPoints_));
    out.set("if_floor_db", ifScale_.floorDb ? Value::number(*ifScale_.floorDb) : Value::null());
    out.set("if_center_hz", Value::number(ifCenterHz_));
    out.set("audio_span_hz", Value::number(audioSpanHz_));
    out.set("audio_points", Value::bytes(audioPoints_));
    out.set("audio_floor_db", audioScale_.floorDb ? Value::number(*audioScale_.floorDb) : Value::null());
    out.set("audio_wave", Value::bytes(encodeWave(lows, highs)));
    out.set("wave_div_ms", Value::integer(waveDivMs));
    out.set("wave_block", Value::integer(block));
    out.set("wave_triggered", Value::boolean(triggered));
    out.set("db_base", Value::number(kDbBase));
    out.set("db_step", Value::number(kDbStep));
    out.set("max_level", Value::integer(kDetailMaxLevel));
    out.set("floor_level", Value::integer(kFloorLevel));
    return out;
}

} // namespace styxmtr::dsp
