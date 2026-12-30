#include "dsp/cw_decoder.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "dsp/filters.h"
#include "dsp/onnx_runtime.h"

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include "onnxruntime_c_api.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace styxmtr::dsp::cw {

// -- The three lines ----------------------------------------------------------------

namespace {

constexpr int kFft = 256;
constexpr int kLineHop = 48;
constexpr double kLineHz = double(kRateHz) / kFft;

// Hann window times cosine and sine, for one tone and its three lines.
struct Lines {
    std::array<std::array<float, kFft>, kLines> re{};
    std::array<std::array<float, kFft>, kLines> im{};

    explicit Lines(double toneHz) {
        for (std::size_t line = 0; line < kLines; ++line) {
            const double w = 2.0 * kPi * (toneHz + (double(line) - 1.0) * kLineHz) / kRateHz;
            for (int i = 0; i < kFft; ++i) {
                const double hann = 0.5 - 0.5 * std::cos(2.0 * kPi * i / kFft);
                re[line][std::size_t(i)] = float(hann * std::cos(w * i));
                im[line][std::size_t(i)] = float(hann * std::sin(w * i));
            }
        }
    }
};

double toneAt(const ToneTrack& track, std::int64_t sample) {
    double hz = track.front().second;
    for (const auto& [from, value] : track) {
        if (from > sample) {
            break;
        }
        hz = value;
    }
    return hz;
}

} // namespace

FVec spectrogram(const float* audio, std::size_t size, std::int64_t first, const ToneTrack& track) {
    if (size < std::size_t(kFft) || track.empty()) {
        throw std::invalid_argument("CW: Fenster zu kurz");
    }
    // Mirrored at both ends, like np.pad(mode="reflect").
    constexpr std::size_t pad = kFft / 2;
    FVec x(size + 2 * pad);
    std::copy_n(audio, size, x.begin() + pad);
    for (std::size_t i = 0; i < pad; ++i) {
        x[pad - 1 - i] = audio[i + 1];
        x[pad + size + i] = audio[size - 2 - i];
    }
    const std::size_t frames = 1 + size / kLineHop;
    FVec out(frames * kLines);
    double hz = toneAt(track, first);
    Lines lines(hz);
    for (std::size_t f = 0; f < frames; ++f) {
        const double now = toneAt(track, first + std::int64_t(f * kLineHop));
        if (now != hz) {
            hz = now;
            lines = Lines(hz);
        }
        const float* in = x.data() + f * kLineHop;
        for (std::size_t line = 0; line < kLines; ++line) {
            float re = 0.0f;
            float im = 0.0f;
            firPoint(in, lines.re[line].data(), lines.im[line].data(), kFft, re, im);
            out[f * kLines + line] = std::hypot(re, im);
        }
    }
    // noise_q90_log1p: the noise level from the 90 % quantile.
    constexpr double kQuantile = 0.9;
    FVec sorted = out;
    const auto q = sorted.begin() + std::ptrdiff_t(std::floor(kQuantile * double(sorted.size() - 1)));
    std::nth_element(sorted.begin(), q, sorted.end());
    const double peak = *std::max_element(q, sorted.end());
    const double noise = std::max({double(*q) / std::sqrt(-2.0 * std::log(1.0 - kQuantile)), peak * 1e-3, 1e-5});
    for (float& v : out) {
        v = std::log1p(v / float(noise));
    }
    return out;
}

// -- The network --------------------------------------------------------------------

struct Model::Impl {
    const OrtApi* api = nullptr;
    OrtSession* session = nullptr;
    OrtMemoryInfo* memory = nullptr;

    void check(OrtStatus* status) const {
        if (status != nullptr) {
            const std::string message = std::string("CW-Modell: ") + api->GetErrorMessage(status);
            api->ReleaseStatus(status);
            throw std::runtime_error(message);
        }
    }

    ~Impl() {
        if (memory != nullptr) {
            api->ReleaseMemoryInfo(memory);
        }
        if (session != nullptr) {
            api->ReleaseSession(session);
        }
    }
};

Model::Model(const std::vector<char>& bytes) : impl_(std::make_unique<Impl>()) {
    const ort::Runtime& rt = ort::runtime();
    if (!rt.error.empty()) {
        throw std::runtime_error(rt.error);
    }
    Impl& m = *impl_;
    m.api = rt.api;
    m.check(m.api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &m.memory));
    OrtSessionOptions* raw = nullptr;
    m.check(m.api->CreateSessionOptions(&raw));
    const std::unique_ptr<OrtSessionOptions, void (*)(OrtSessionOptions*)> options(raw, m.api->ReleaseSessionOptions);
    // One thread is plenty for 5 ms per second, and it leaves the other cores alone.
    m.check(m.api->SetIntraOpNumThreads(raw, 1));
    m.check(m.api->SetInterOpNumThreads(raw, 1));
    m.check(m.api->CreateSessionFromArray(rt.env, bytes.data(), bytes.size(), raw, &m.session));
}

Model::~Model() = default;

FVec Model::run(FVec lines) const {
    const Impl& m = *impl_;
    using Value = std::unique_ptr<OrtValue, void (*)(OrtValue*)>;
    const std::array<std::int64_t, 4> shape{1, 1, std::int64_t(lines.size() / kLines), std::int64_t(kLines)};
    OrtValue* raw = nullptr;
    m.check(m.api->CreateTensorWithDataAsOrtValue(m.memory, lines.data(), lines.size() * sizeof(float), shape.data(),
                                                  shape.size(), ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &raw));
    const Value in(raw, m.api->ReleaseValue);
    const char* inName = "spectrogram";
    const char* outName = "log_probs";
    const OrtValue* inputs[] = {in.get()};
    raw = nullptr;
    m.check(m.api->Run(m.session, nullptr, &inName, inputs, 1, &outName, 1, &raw));
    const Value out(raw, m.api->ReleaseValue);
    OrtTensorTypeAndShapeInfo* info = nullptr;
    m.check(m.api->GetTensorTypeAndShape(out.get(), &info));
    std::size_t count = 0;
    OrtStatus* status = m.api->GetTensorShapeElementCount(info, &count);
    m.api->ReleaseTensorTypeAndShapeInfo(info);
    m.check(status);
    if (count % kClasses != 0) {
        throw std::runtime_error("CW-Modell: unerwartete Ausgabe");
    }
    float* data = nullptr;
    m.check(m.api->GetTensorMutableData(out.get(), reinterpret_cast<void**>(&data)));
    return FVec(data, data + count);
}

// -- Joining the windows --------------------------------------------------------------

namespace {

constexpr char kChars[] = ",./0123456789?ABCDEFGHIJKLMNOPQRSTUVWXYZ ";
constexpr int kBlank = 41;
constexpr int kSpace = 40;
constexpr std::int64_t kWindowSamples = 12 * kRateHz;
constexpr std::int64_t kLeftContextFrames = 133; // 4 s
constexpr std::int64_t kGuardFrames = 67;        // 2 s: text younger than this may still change
constexpr std::int64_t kWordFrames = 67;         // so many empty frames are a word space in any case
constexpr double kLeftRampS = 2.0;
constexpr double kRightRampS = 1.0;
constexpr float kMinWeight = 1e-3f;

double smoothstep(double v) {
    const double t = std::clamp(v, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

void logSoftmax(float* row) {
    const float peak = *std::max_element(row, row + kClasses);
    float sum = 0.0f;
    for (std::size_t c = 0; c < kClasses; ++c) {
        sum += std::exp(row[c] - peak);
    }
    const float norm = peak + std::log(sum);
    for (std::size_t c = 0; c < kClasses; ++c) {
        row[c] -= norm;
    }
}

// Every character may also count one frame earlier or later, so that windows that
// disagree by a frame still support each other.
FVec dilated(FVec p) {
    const std::size_t frames = p.size() / kClasses;
    for (std::size_t f = 0; f < frames; ++f) {
        logSoftmax(&p[f * kClasses]);
    }
    FVec out = p;
    for (std::size_t f = 0; f < frames; ++f) {
        for (std::size_t c = 0; c < std::size_t(kBlank); ++c) {
            float& v = out[f * kClasses + c];
            if (f > 0) {
                v = std::max(v, p[(f - 1) * kClasses + c]);
            }
            if (f + 1 < frames) {
                v = std::max(v, p[(f + 1) * kClasses + c]);
            }
        }
        logSoftmax(&out[f * kClasses]);
    }
    return out;
}

struct Span {
    int symbol;
    std::int64_t start;
    std::int64_t end;
};

std::string toText(const Span* begin, const Span* end, bool space) {
    std::string out;
    for (const Span* s = begin; s != end; ++s) {
        if (s->symbol == kSpace) {
            space = true;
            continue;
        }
        if (space) {
            out += ' ';
            space = false;
        }
        out += kChars[s->symbol];
    }
    return out;
}

} // namespace

std::int64_t Stitcher::contextStart() const {
    return std::max<std::int64_t>(0, frozenEnd_ - kLeftContextFrames);
}

std::int64_t Stitcher::windowStart(std::int64_t endSample) const {
    const std::int64_t earliest = endSample - kWindowSamples;
    return std::max(contextStart(), earliest > 0 ? (earliest + kHop - 1) / kHop : 0);
}

void Stitcher::add(std::int64_t startFrame, const FVec& logits, bool final) {
    const std::int64_t count = std::int64_t(logits.size() / kClasses);
    if (count > 0) {
        const std::int64_t endFrame = startFrame + count;
        if (const std::int64_t rows = endFrame - rowBase_; rows > std::int64_t(weights_.size())) {
            sums_.resize(std::size_t(rows) * kClasses, 0.0f);
            weights_.resize(std::size_t(rows), 0.0f);
        }
        const FVec p = dilated(logits);
        constexpr double frameS = double(kHop) / kRateHz;
        for (std::int64_t f = std::max<std::int64_t>(0, frozenEnd_ - startFrame); f < count; ++f) {
            const double left = startFrame == 0 ? 1.0 : smoothstep(double(f) * frameS / kLeftRampS);
            const double right = final ? 1.0 : smoothstep(double(count - 1 - f) * frameS / kRightRampS);
            const float weight = std::max(kMinWeight, float(left * right));
            const std::size_t row = std::size_t(startFrame + f - rowBase_);
            for (std::size_t c = 0; c < kClasses; ++c) {
                sums_[row * kClasses + c] += weight * p[std::size_t(f) * kClasses + c];
            }
            weights_[row] += weight;
        }
        coveredEnd_ = std::max(coveredEnd_, endFrame);
        frozenEnd_ = std::max(frozenEnd_, endFrame - kGuardFrames);
    }
    if (final) {
        frozenEnd_ = coveredEnd_;
    }
}

void Stitcher::forget(std::int64_t frame) {
    frame = std::max(frame, committedEnd_);
    if (frame >= coveredEnd_) {
        return;
    }
    const std::ptrdiff_t row = std::ptrdiff_t(frame - rowBase_);
    std::fill(sums_.begin() + row * std::ptrdiff_t(kClasses), sums_.end(), 0.0f);
    std::fill(weights_.begin() + row, weights_.end(), 0.0f);
    frozenEnd_ = std::min(frozenEnd_, frame);
}

std::string Stitcher::take(bool final) {
    pending_.clear();
    const std::int64_t start = committedEnd_;
    const std::int64_t count = coveredEnd_ - start;
    if (count <= 0) {
        return {};
    }
    // The likeliest symbol per frame; a frame no window has seen is empty.
    std::vector<int> likeliest(std::size_t(count), kBlank);
    for (std::int64_t f = 0; f < count; ++f) {
        const std::size_t row = std::size_t(start + f - rowBase_);
        if (weights_[row] > 0.0f) {
            const float* p = &sums_[row * kClasses];
            likeliest[std::size_t(f)] = int(std::max_element(p, p + kClasses) - p);
        }
    }
    // A long gap between two characters is a word space, even if the network saw none.
    std::vector<int> symbols = likeliest;
    int previous = last_ == Last::Char ? -2 : last_ == Last::Space ? kSpace : -1;
    for (std::size_t f = 0; f < symbols.size();) {
        if (symbols[f] != kBlank) {
            previous = symbols[f++];
            continue;
        }
        const std::size_t from = f;
        while (f < symbols.size() && symbols[f] == kBlank) {
            ++f;
        }
        const std::int64_t length = std::int64_t(f - from) + (from == 0 ? blankFrames_ : 0);
        if (length >= kWordFrames && previous != -1 && previous != kSpace && f < symbols.size() &&
            symbols[f] != kSpace) {
            std::fill(symbols.begin() + std::ptrdiff_t(from), symbols.begin() + std::ptrdiff_t(f), kSpace);
        }
    }
    std::vector<Span> spans;
    for (std::size_t f = 0; f < symbols.size(); ++f) {
        if (symbols[f] == kBlank) {
            continue;
        }
        const std::int64_t frame = start + std::int64_t(f);
        if (f > 0 && symbols[f] == symbols[f - 1]) {
            spans.back().end = frame;
        } else {
            spans.push_back({symbols[f], frame, frame});
        }
    }

    const bool startsWord = !hasText_ || last_ == Last::Space;
    const std::int64_t limit = final ? std::numeric_limits<std::int64_t>::max() : frozenEnd_;
    std::size_t committed = 0;
    for (std::size_t i = 0; i < spans.size() && spans[i].end + 1 < limit; ++i) {
        if (spans[i].symbol != kSpace) {
            committed = i + 1;
        }
    }
    std::string text;
    if (committed > 0) {
        // The very first word gets no space.
        text = toText(spans.data(), spans.data() + committed, startsWord);
        if (!hasText_ && !text.empty() && text.front() == ' ') {
            text.erase(0, 1);
        }
        hasText_ = true;
        committedEnd_ = spans[committed - 1].end + 1;
        last_ = Last::Char;
        blankFrames_ = 0;
    }

    // Also let go of the pause up to the next character, but remember how long it was.
    std::int64_t release = final ? coveredEnd_ : frozenEnd_;
    for (std::size_t i = committed; i < spans.size(); ++i) {
        if (spans[i].symbol != kSpace) {
            release = std::min(release, spans[i].start);
            break;
        }
    }
    --release;
    for (std::int64_t f = committedEnd_; f < release; ++f) {
        if (likeliest[std::size_t(f - start)] == kSpace) {
            last_ = Last::Space;
            blankFrames_ = 0;
        } else {
            ++blankFrames_;
        }
    }
    committedEnd_ = std::max(committedEnd_, release);
    if (const std::int64_t drop = std::min(committedEnd_ - rowBase_, std::int64_t(weights_.size())); drop > 0) {
        sums_.erase(sums_.begin(), sums_.begin() + std::ptrdiff_t(drop * std::int64_t(kClasses)));
        weights_.erase(weights_.begin(), weights_.begin() + std::ptrdiff_t(drop));
        rowBase_ += drop;
    }

    std::size_t rest = committed;
    while (rest < spans.size() && spans[rest].end < committedEnd_) {
        ++rest;
    }
    pending_ = toText(spans.data() + rest, spans.data() + spans.size(), !hasText_ || last_ == Last::Space);
    return text;
}

// -- The tone -------------------------------------------------------------------------

namespace {

constexpr std::size_t kToneFft = 1024; // zero-padded: 3.1 Hz per bin
constexpr std::size_t kToneWindow = 512;
constexpr double kBinHz = double(kRateHz) / double(kToneFft);
constexpr int kFirstBin = 48; // 150 Hz
constexpr int kLastBin = 432; // 1350 Hz
constexpr int kBins = kLastBin - kFirstBin + 1;
constexpr double kFramesPerS = double(kRateHz) / ToneFinder::kHop;
constexpr std::size_t kSearchFrames = std::size_t(6 * kFramesPerS);
constexpr std::size_t kNearFrames = std::size_t(3 * kFramesPerS);
constexpr std::size_t kMinFrames = std::size_t(2 * kFramesPerS);
// A keyed tone this much above the noise beside it. Averaged over 6 s, noise reaches 1.6.
constexpr double kMinRatio = 3.0;
constexpr double kActiveRatio = 3.0;
constexpr std::size_t kActiveFrames = 10; // 0.5 s
// Spread of the power over time, standard deviation over mean: about 1 for keying. A steady
// carrier r times above the noise has sqrt(2r - 1) / r, so a weak one spreads a good deal too.
constexpr double kMinSpread = 0.5;
constexpr double kSpreadOverCarrier = 1.25;
// 100 Hz further from the pitch weigh as much as 6 dB: the operator tunes to the pitch.
constexpr double kDbPerHz = 0.06;

double hzOf(double bin) {
    return (bin + kFirstBin) * kBinHz;
}

int binOf(double hz) {
    return std::clamp(int(std::lround(hz / kBinHz)) - kFirstBin, 0, kBins - 1);
}

// The top of a peak between the bins, from its two neighbours.
double peakHz(const DVec& s, int bin) {
    if (bin <= 0 || bin >= kBins - 1) {
        return hzOf(bin);
    }
    const double a = std::log(s[std::size_t(bin - 1)] + 1e-30);
    const double b = std::log(s[std::size_t(bin)] + 1e-30);
    const double c = std::log(s[std::size_t(bin + 1)] + 1e-30);
    const double curve = a - 2.0 * b + c;
    return hzOf(bin + (curve < 0.0 ? std::clamp(0.5 * (a - c) / curve, -0.5, 0.5) : 0.0));
}

} // namespace

ToneFinder::ToneFinder(double pitchHz) : pitchHz_(pitchHz), window_(hanning(int(kToneWindow))) {}

void ToneFinder::reset() {
    rest_.clear();
    frames_.clear();
    framesSeen_ = 0;
    samples_ = 0;
}

void ToneFinder::feed(const FVec& audio) {
    samples_ += std::int64_t(audio.size());
    rest_.insert(rest_.end(), audio.begin(), audio.end());
    std::size_t pos = 0;
    DVec x(kToneFft, 0.0);
    for (; pos + kToneWindow <= rest_.size(); pos += std::size_t(kHop)) {
        for (std::size_t i = 0; i < kToneWindow; ++i) {
            x[i] = rest_[pos + i] * window_[i];
        }
        const CDVec s = rfft(x);
        FVec power(std::size_t(kBins), 0.0f);
        for (std::size_t b = 0; b < power.size(); ++b) {
            power[b] = float(std::norm(s[b + std::size_t(kFirstBin)]));
        }
        frames_.push_back(std::move(power));
        ++framesSeen_;
        if (frames_.size() > std::size_t(kHistoryS * kFramesPerS)) {
            frames_.pop_front();
        }
    }
    rest_.erase(rest_.begin(), rest_.begin() + std::ptrdiff_t(pos));
}

std::int64_t ToneFinder::sampleOf(std::size_t frame) const {
    // The middle of the analysis window.
    return (framesSeen_ - std::int64_t(frames_.size()) + std::int64_t(frame)) * kHop + std::int64_t(kToneWindow / 2);
}

DVec ToneFinder::mean(std::size_t frames) const {
    frames = std::min(frames, frames_.size());
    DVec out(std::size_t(kBins), 0.0);
    for (std::size_t f = frames_.size() - frames; f < frames_.size(); ++f) {
        for (std::size_t b = 0; b < out.size(); ++b) {
            out[b] += frames_[f][b];
        }
    }
    for (double& v : out) {
        v /= double(std::max<std::size_t>(1, frames));
    }
    return out;
}

// The noise beside a tone, 19 to 50 Hz away. The louder side counts: at the edge of the
// receive filter the other one is empty, and noise would look like a tone against it.
double ToneFinder::floorAt(const DVec& spectrum, int bin) {
    constexpr int kFrom = 6;
    constexpr int kTo = 16;
    double out = 0.0;
    for (const int side : {-1, 1}) {
        DVec v;
        for (int d = kFrom; d <= kTo; ++d) {
            if (const int b = bin + side * d; b >= 0 && b < kBins) {
                v.push_back(spectrum[std::size_t(b)]);
            }
        }
        if (v.empty()) {
            continue;
        }
        const auto middle = v.begin() + std::ptrdiff_t(v.size() / 2);
        std::nth_element(v.begin(), middle, v.end());
        out = std::max(out, *middle);
    }
    return out;
}

double ToneFinder::score(double level, double hz) const {
    return 10.0 * std::log10(level + 1e-30) - kDbPerHz * std::abs(hz - pitchHz_);
}

std::optional<ToneFinder::Tone> ToneFinder::best(std::optional<double> fromHz, double apartHz) const {
    if (frames_.size() < kMinFrames) {
        return {};
    }
    const DVec s = mean(kSearchFrames);
    const std::size_t used = std::min(kSearchFrames, frames_.size());
    std::optional<Tone> out;
    for (int b = 1; b < kBins - 1; ++b) {
        const double level = s[std::size_t(b)];
        if (level < s[std::size_t(b - 1)] || level <= s[std::size_t(b + 1)] || level <= 0.0) {
            continue;
        }
        const double hz = peakHz(s, b);
        if (fromHz && std::abs(hz - *fromHz) < apartHz) {
            continue;
        }
        const double points = score(level, hz);
        const double floor = floorAt(s, b);
        if ((out && points <= out->scoreDb) || level < kMinRatio * floor) {
            continue;
        }
        double square = 0.0;
        for (std::size_t f = frames_.size() - used; f < frames_.size(); ++f) {
            const double p = frames_[f][std::size_t(b)];
            square += p * p;
        }
        const double spread = std::sqrt(std::max(0.0, square / double(used) - level * level)) / level;
        const double ratio = level / std::max(floor, 1e-30);
        if (spread >= std::max(kMinSpread, kSpreadOverCarrier * std::sqrt(2.0 * ratio - 1.0) / ratio)) {
            out = Tone{hz, points};
        }
    }
    return out;
}

std::optional<ToneFinder::Tone> ToneFinder::current(double hz) const {
    if (samples_ - lastActive(hz) > kRateHz) {
        return {};
    }
    const DVec s = mean(kNearFrames);
    const int center = binOf(hz);
    int top = center;
    for (int b = std::max(0, center - 4); b <= std::min(kBins - 1, center + 4); ++b) {
        if (s[std::size_t(b)] > s[std::size_t(top)]) {
            top = b;
        }
    }
    const double at = peakHz(s, top);
    return Tone{at, score(s[std::size_t(top)], at)};
}

std::optional<std::pair<std::int64_t, double>> ToneFinder::jump(double hz) const {
    constexpr std::size_t kLook = std::size_t(kFramesPerS);
    constexpr int kReach = 10;         // bins, 31 Hz; what is further away is another station
    constexpr double kLeastHz = 8.0;   // less than that is left to the slow following
    constexpr double kDominance = 4.0; // so much stronger than at the old place
    if (frames_.size() < kSearchFrames) {
        return {};
    }
    const DVec s = mean(kLook);
    const int old = binOf(hz);
    int top = old;
    for (int b = std::max(0, old - kReach); b <= std::min(kBins - 1, old + kReach); ++b) {
        if (s[std::size_t(b)] > s[std::size_t(top)]) {
            top = b;
        }
    }
    const double at = peakHz(s, top);
    const double level = s[std::size_t(top)];
    if (std::abs(at - hz) < kLeastHz || level < kDominance * s[std::size_t(old)] ||
        level < kMinRatio * floorAt(s, top)) {
        return {};
    }
    // Up to the moment that divides the two best: before it the old place is louder in total,
    // after it the new one. A pause in the keying does not count for either.
    std::size_t moment = frames_.size() - 1;
    double sum = 0.0;
    double most = 0.0;
    for (std::size_t f = frames_.size(); f-- > frames_.size() - kSearchFrames;) {
        sum += double(frames_[f][std::size_t(top)]) - double(frames_[f][std::size_t(old)]);
        if (sum > most) {
            most = sum;
            moment = f;
        }
    }
    return std::pair(sampleOf(moment), at);
}

std::vector<bool> ToneFinder::activity(double hz) const {
    const int center = binOf(hz);
    std::vector<bool> out(frames_.size(), false);
    const double limit = kActiveRatio * floorAt(mean(kSearchFrames), center) * double(kActiveFrames);
    double sum = 0.0;
    for (std::size_t f = 0; f < frames_.size(); ++f) {
        sum += frames_[f][std::size_t(center)];
        if (f >= kActiveFrames) {
            sum -= frames_[f - kActiveFrames][std::size_t(center)];
        }
        out[f] = sum > limit && f + 1 >= kActiveFrames;
    }
    return out;
}

std::int64_t ToneFinder::lastActive(double hz) const {
    const std::vector<bool> on = activity(hz);
    for (std::size_t f = on.size(); f-- > 0;) {
        if (on[f]) {
            return sampleOf(f);
        }
    }
    return -1;
}

std::int64_t ToneFinder::onset(double hz) const {
    constexpr std::size_t kGap = std::size_t(3 * kFramesPerS);
    const std::vector<bool> on = activity(hz);
    std::size_t first = on.size();
    for (std::size_t f = on.size(); f-- > 0;) {
        if (on[f]) {
            first = f;
        } else if (first < on.size() && first - f > kGap) {
            break;
        }
    }
    if (first == on.size()) {
        return samples_;
    }
    // The activity looks back over half a second, and the network likes a little silence first.
    return std::max<std::int64_t>(0, sampleOf(first) - kRateHz);
}

// -- The whole way --------------------------------------------------------------------

namespace {

constexpr double kApartHz = 25.0;        // closer than this it is the same station
constexpr double kStrongerDb = 6.0;      // so much better another tone has to be to take over
constexpr int kRivalSteps = 3;           // and so many seconds long
constexpr double kSwitchAfterS = 5.0;    // silence after which another tone takes over
constexpr double kEndAfterS = 6.0;       // silence after which the transmission is over
constexpr double kReadAfterS = 3.0;      // how long to go on reading into the silence
constexpr std::int64_t kFirstEnd = 2 * kRateHz;
constexpr double kKeepS = ToneFinder::kHistoryS + 6.0;

} // namespace

Decoder::Decoder(const std::vector<char>& model, double pitchHz)
    : model_(model), decimator_(kAudioRateHz, double(kRateHz), 1400.0), finder_(pitchHz) {}

std::optional<double> Decoder::toneHz() const {
    return session_ ? std::optional<double>(session_->track.back().second) : std::nullopt;
}

std::vector<Event> Decoder::feed(const FVec& audio48k) {
    std::vector<Event> out;
    // In pieces of a tenth of a second, so that every step sees the same audio however
    // large the blocks are.
    constexpr std::size_t kPiece = 4800;
    for (std::size_t at = 0; at < audio48k.size(); at += kPiece) {
        const std::size_t size = std::min(kPiece, audio48k.size() - at);
        CVec block(size);
        for (std::size_t i = 0; i < size; ++i) {
            block[i] = cf(audio48k[at + i], 0.0f);
        }
        const CVec low = decimator_(block);
        FVec real(low.size());
        std::transform(low.begin(), low.end(), real.begin(), [](cf v) { return v.real(); });
        audio_.insert(audio_.end(), real.begin(), real.end());
        finder_.feed(real);
        if (finder_.samples() >= nextStep_) {
            nextStep_ += kRateHz;
            step(out);
        }
    }
    if (const std::int64_t extra = std::int64_t(audio_.size()) - std::int64_t(kKeepS * kRateHz); extra > kRateHz) {
        audio_.erase(audio_.begin(), audio_.begin() + std::ptrdiff_t(extra));
        audioBase_ += extra;
    }
    return out;
}

void Decoder::step(std::vector<Event>& out) {
    if (session_) {
        Session& s = *session_;
        if (const auto jump = finder_.jump(s.track.back().second)) {
            while (s.track.size() > 1 && s.track.back().first >= jump->first) {
                s.track.pop_back();
            }
            s.track.push_back(*jump);
            s.stitcher.forget(std::max<std::int64_t>(0, jump->first - s.start) / Stitcher::kHop);
        }
        const double hz = s.track.back().second;
        const std::optional<ToneFinder::Tone> own = finder_.current(hz);
        if (own) {
            // Follow slowly: the estimate wavers by a hertz or two.
            const double next = hz + std::clamp(0.5 * (own->hz - hz), -6.0, 6.0);
            s.track.emplace_back(std::max(s.track.back().first, finder_.samples() - kRateHz), next);
            while (s.track.size() > 1 && s.track[1].first <= audioBase_) {
                s.track.erase(s.track.begin());
            }
        }
        const double silentS = double(finder_.samples() - finder_.lastActive(hz)) / kRateHz;
        const std::optional<ToneFinder::Tone> other = finder_.best(hz, kApartHz);
        const bool otherIsKeyed = other && finder_.current(other->hz);
        const bool better = otherIsKeyed && own && other->scoreDb > own->scoreDb + kStrongerDb;
        s.rival = better ? s.rival + 1 : 0;
        if (silentS < kReadAfterS) {
            read(out);
        }
        if (s.rival < kRivalSteps && silentS < (otherIsKeyed ? kSwitchAfterS : kEndAfterS)) {
            return;
        }
        end(out);
    }
    const std::optional<ToneFinder::Tone> found = finder_.best();
    // Twice in a row at the same place, then it is one.
    if (found && finder_.current(found->hz) && candidate_ && std::abs(found->hz - candidate_->hz) < kApartHz / 2.0) {
        begin(found->hz, out);
        return;
    }
    candidate_ = found;
}

void Decoder::begin(double hz, std::vector<Event>& out) {
    candidate_.reset();
    std::int64_t start = std::max(finder_.onset(hz), audioBase_);
    if (std::abs(hz - lastHz_) < kApartHz) {
        start = std::max(start, lastEnd_);
    }
    session_.emplace();
    session_->start = start;
    session_->nextEnd = start + kFirstEnd;
    session_->track.emplace_back(start, hz);
    out.push_back({Event::Kind::Begin, {}, hz});
    read(out);
}

void Decoder::read(std::vector<Event>& out) {
    while (session_->nextEnd <= finder_.samples()) {
        const std::int64_t end = session_->nextEnd;
        runWindow(session_->stitcher.windowStart(end - session_->start), end, false, out);
        session_->nextEnd += kRateHz;
    }
}

// Reads what is left, up to a second after the last keying.
void Decoder::end(std::vector<Event>& out) {
    Session& s = *session_;
    const double hz = s.track.back().second;
    const std::int64_t stop = std::clamp(finder_.lastActive(hz) + kRateHz, std::min(s.start, finder_.samples()),
                                         finder_.samples());
    for (;;) {
        const std::int64_t from = s.stitcher.contextStart();
        const std::int64_t to = std::min(stop, s.start + from * Stitcher::kHop + kWindowSamples);
        runWindow(from, to, to >= stop, out);
        if (to >= stop) {
            break;
        }
    }
    out.push_back({Event::Kind::End, {}, hz});
    lastHz_ = hz;
    lastEnd_ = stop;
    session_.reset();
}

void Decoder::runWindow(std::int64_t startFrame, std::int64_t end, bool final, std::vector<Event>& out) {
    Session& s = *session_;
    const std::int64_t from = std::max(audioBase_, s.start + startFrame * Stitcher::kHop);
    FVec logits;
    if (end - from >= kFft) {
        logits = model_.run(
            spectrogram(&audio_[std::size_t(from - audioBase_)], std::size_t(end - from), from, s.track));
        ++windowsRun_;
    }
    s.stitcher.add(startFrame, logits, final);
    if (std::string text = s.stitcher.take(final); !text.empty()) {
        out.push_back({Event::Kind::Text, std::move(text), s.track.back().second});
    }
}

std::vector<Event> Decoder::flush() {
    std::vector<Event> out;
    if (session_) {
        read(out);
        end(out);
    }
    decimator_.reset();
    finder_.reset();
    audio_.clear();
    audioBase_ = 0;
    nextStep_ = kRateHz;
    candidate_.reset();
    lastHz_ = 0.0;
    lastEnd_ = 0;
    return out;
}

} // namespace styxmtr::dsp::cw
