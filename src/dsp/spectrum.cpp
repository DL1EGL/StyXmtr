#include "dsp/spectrum.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "core/qo100.h"
#include "dsp/filters.h"

namespace styxmtr::dsp {

namespace {

constexpr int kColumnFloorSpan = 201;
constexpr double kBlendLowDb = 3.0;
constexpr double kBlendHighDb = 6.0;
constexpr double kPeakMinDb = 6.0;
constexpr double kPeakSeparationHz = 3000.0;
constexpr double kPeakBeaconGuardHz = 2000.0;
constexpr double kDcTimeConstantS = 0.2;
constexpr double kRangeMinDb = 20.0;
constexpr double kRangeMaxDb = 90.0;
constexpr double kDefaultGuardHz = 20'000.0;
// Zoom FFT: the image shows at most 80 % of the decimated rate. The last filter
// passes up to 42 %, above that it rolls off up to half the rate; whatever aliases
// back in lands outside the 80 %. The stages before it may roll off broadly (half
// of their new Nyquist limit); they only have to keep the later band clear.
constexpr double kZoomShown = 0.8;
constexpr double kZoomCutoff = 0.42;
constexpr double kZoomStageTransition = 0.5;

double median(std::vector<double> values) {
    const std::size_t n = values.size();
    std::sort(values.begin(), values.end());
    return n % 2 ? values[n / 2] : (values[n / 2 - 1] + values[n / 2]) / 2.0;
}

// np.interp with clamped edges.
double interp(double x, const DVec& xs, const DVec& ys) {
    if (x <= xs.front()) {
        return ys.front();
    }
    if (x >= xs.back()) {
        return ys.back();
    }
    const auto upper = std::upper_bound(xs.begin(), xs.end(), x);
    const std::size_t i = static_cast<std::size_t>(upper - xs.begin()) - 1;
    const double t = (x - xs[i]) / (xs[i + 1] - xs[i]);
    return ys[i] + t * (ys[i + 1] - ys[i]);
}

// Running median over blocks, linear in between (like _running_median).
DVec runningMedian(const DVec& values, int span) {
    const std::size_t n = values.size();
    const std::size_t block = std::max(1, span / 2);
    if (n <= block) {
        return DVec(n, median(values));
    }
    const std::size_t cut = n - n % block;
    DVec medians;
    DVec centres;
    for (std::size_t start = 0; start < cut; start += block) {
        medians.push_back(median(DVec(values.begin() + static_cast<std::ptrdiff_t>(start),
                                      values.begin() + static_cast<std::ptrdiff_t>(start + block))));
        centres.push_back(double(start) + (double(block) - 1.0) / 2.0);
    }
    if (cut < n) {
        medians.push_back(median(DVec(values.begin() + static_cast<std::ptrdiff_t>(cut), values.end())));
        centres.push_back((double(cut) + double(n) - 1.0) / 2.0);
    }
    DVec out(n);
    for (std::size_t i = 0; i < n; ++i) {
        out[i] = interp(double(i), centres, medians);
    }
    return out;
}

DVec blackmanHarrisPeriodic(int n) {
    DVec w(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        const double k = 2.0 * kPi * i / (n - 1);
        w[static_cast<std::size_t>(i)] = 0.35875 - 0.48829 * std::cos(k) + 0.14128 * std::cos(2 * k) -
                                         0.01168 * std::cos(3 * k);
    }
    return w;
}

} // namespace

FVec windowValues(const std::string& name, int n) {
    DVec w;
    if (name == "hann") {
        w = hanning(n);
    } else if (name == "blackman_harris") {
        w = blackmanHarrisPeriodic(n);
    } else if (name == "youssef_touil") {
        w = blackmanHarrisPeriodic(n);
        for (int i = 0; i < n; ++i) {
            const double distance = std::abs(i - (n - 1) / 2.0);
            w[static_cast<std::size_t>(i)] *= std::exp(-2.0 * 0.005 * distance / (n - 1));
        }
    } else if (name == "kaiser_bessel") {
        w = kaiserWindow(n, 3.0 * kPi);
    } else {
        throw std::invalid_argument("Fensterfunktion '" + name + "' gibt es nicht");
    }
    FVec out(w.size());
    std::transform(w.begin(), w.end(), out.begin(), [](double v) { return static_cast<float>(v); });
    return out;
}

wire::Value Sweep::toRecord() const {
    using wire::Value;
    Value record = Value::record();
    record.set("center_hz", Value::number(centerHz));
    record.set("span_hz", Value::number(spanHz));
    record.set("points", Value::bytes(points));
    record.set("scope_mode", Value::string(scopeMode));
    record.set("range_db", Value::number(rangeDb));
    record.set("out_of_range", Value::boolean(outOfRange));
    Value beaconList = Value::tuple();
    for (const auto& [key, column] : beacons) {
        beaconList.append(Value::tuple({Value::string(key), Value::integer(column)}));
    }
    record.set("beacons", beaconList);
    Value peakList = Value::tuple();
    for (int column : peaks) {
        peakList.append(Value::integer(column));
    }
    record.set("peaks", peakList);
    record.set("s9_below_ref_db", s9BelowRefDb ? Value::number(*s9BelowRefDb) : Value::null());
    record.set("low_hz", Value::number(lowHz()));
    record.set("high_hz", Value::number(highHz()));
    record.set("edges", Value::tuple({Value::number(lowHz()), Value::number(highHz())}));
    record.set("width_hz", Value::number(2.0 * spanHz));
    record.set("hz_per_point", Value::number(2.0 * spanHz / double(std::max<std::size_t>(points.size(), 1))));
    record.set("frame_s", Value::number(frameSeconds));
    return record;
}

Spectrum::Spectrum(double rateHz, double loHz, double lnbLoHz, int points, double spanHz,
                   std::optional<double> centerHz, int nfft, int averages, double refDbfs, double rangeDb,
                   double beaconOffsetHz, const std::string& window, bool dcBlock)
    : rate_(rateHz), lo_(loHz), lnbLo_(lnbLoHz), points_(points), nfft_(nfft), averages_(averages), refDbfs_(refDbfs),
      rangeDb_(rangeDb), beaconOffset_(beaconOffsetHz), window_(window), dcBlock_(dcBlock) {
    if (points < 1) {
        throw std::invalid_argument("ein Durchlauf braucht mindestens einen Punkt");
    }
    if (nfft < 64 || (nfft & (nfft - 1)) != 0) {
        throw std::invalid_argument("nfft muss eine Zweierpotenz ab 64 sein");
    }
    const auto& beacons = qo100::beacons();
    const double low = beacons.front().downlinkHz;
    const double high = beacons.back().downlinkHz;
    span_ = spanHz > 0.0 ? spanHz : (high - low) + 2.0 * kDefaultGuardHz;
    center_ = centerHz ? *centerHz : (low + high) / 2.0;
    win_ = windowValues(window_, nfft_);
    float total = 0.0f;
    for (float v : win_) {
        total += v;
    }
    windowPower_ = double(total) * double(total);
    sum_.assign(static_cast<std::size_t>(nfft_), 0.0);
    computeEdges();
}

double Spectrum::basebandOf(double downlinkHz) const {
    return qo100::downlinkToIf(downlinkHz, lnbLo_, beaconOffset_) - lo_;
}

void Spectrum::computeEdges() {
    const double low = center_ - span_ / 2.0;
    edges_.resize(static_cast<std::size_t>(points_) + 1);
    for (int i = 0; i <= points_; ++i) {
        const double downlink = low + i * hzPerPoint();
        const auto index = static_cast<long long>(basebandOf(downlink) / binHz() + nfft_ / 2.0);
        edges_[static_cast<std::size_t>(i)] = std::clamp<long long>(index, 0, nfft_);
    }
}

void Spectrum::setView(std::optional<double> centerHz, std::optional<double> spanHz) {
    if (centerHz) {
        center_ = *centerHz;
    }
    if (spanHz) {
        if (*spanHz <= 0) {
            throw std::invalid_argument("die Spanne muss grösser als 0 sein");
        }
        span_ = *spanHz;
    }
    computeEdges();
    if (zoom_ > 1 || zoomed_) {
        configureZoom();
    }
}

void Spectrum::setRange(double rangeDb) {
    rangeDb_ = std::min(std::max(rangeDb, kRangeMinDb), kRangeMaxDb);
    if (zoomed_) {
        zoomed_->setRange(rangeDb_);
    }
}

void Spectrum::setBeaconOffset(double hz) {
    beaconOffset_ = hz;
    computeEdges();
    // The visible section stays at the same downlink: retune the mixer, keep the
    // averaging in progress (the offset changes in small steps).
    if (zoomed_ && !aimZoom()) {
        dropZoom();
    }
}

void Spectrum::setWindow(const std::string& name) {
    if (name == window_) {
        return;
    }
    win_ = windowValues(name, nfft_);
    window_ = name;
    float total = 0.0f;
    for (float v : win_) {
        total += v;
    }
    windowPower_ = double(total) * double(total);
    std::fill(sum_.begin(), sum_.end(), 0.0);
    count_ = 0;
    if (zoomed_) {
        zoomed_->setWindow(name);
    }
}

void Spectrum::setNfft(int nfft) {
    if (nfft < 64 || (nfft & (nfft - 1)) != 0) {
        throw std::invalid_argument("nfft muss eine Zweierpotenz ab 64 sein");
    }
    if (nfft == nfft_) {
        return;
    }
    nfft_ = nfft;
    win_ = windowValues(window_, nfft_);
    float total = 0.0f;
    for (float v : win_) {
        total += v;
    }
    windowPower_ = double(total) * double(total);
    rest_.clear();
    sum_.assign(static_cast<std::size_t>(nfft_), 0.0);
    // The old power belongs to the old length.
    power_.clear();
    count_ = 0;
    computeEdges();
    zoomClock();
}

void Spectrum::setEdges(double lowHz, double highHz) {
    if (highHz <= lowHz) {
        throw std::invalid_argument("die obere Kante muss über der unteren liegen");
    }
    setView((lowHz + highHz) / 2.0, highHz - lowHz);
}

void Spectrum::setEdges(double lowHz, double highHz, int zoom) {
    if (zoom < 1) {
        throw std::invalid_argument("die Zoomstufe muss mindestens 1 sein");
    }
    zoom_ = zoom;
    setEdges(lowHz, highHz);
}

void Spectrum::setZoom(int zoom) {
    if (zoom < 1) {
        throw std::invalid_argument("die Zoomstufe muss mindestens 1 sein");
    }
    if (zoom == zoom_) {
        return;
    }
    zoom_ = zoom;
    configureZoom();
}

void Spectrum::configureZoom() {
    // The largest power of two up to the zoom level at which the section still
    // fits into the shown 80 % of the decimated rate.
    int decimation = 1;
    for (int d = 2; d <= zoom_; d *= 2) {
        if (rate_ / d * kZoomShown >= span_ - 1e-6) {
            decimation = d;
        }
    }
    if (decimation == 1) {
        dropZoom();
        return;
    }
    if (!zoomed_ || decimation != decimation_) {
        decimation_ = decimation;
        const double rateOut = rate_ / decimation;
        nco_ = std::make_unique<Nco>(rate_);
        decimator_ = std::make_unique<Decimator>(rate_, splitFactors(decimation), rateOut * kZoomCutoff,
                                                 kZoomStageTransition);
        zoomed_ = std::make_unique<Spectrum>(rateOut, lo_, lnbLo_, points_, span_, center_, nfft_, 1, refDbfs_,
                                             rangeDb_, beaconOffset_, window_, false);
        zoomed_->setPeaks(peakCount_);
    }
    zoomed_->setRef(refDbfs()); // shifted by zoomLiftDb
    if (!aimZoom()) {
        dropZoom();
        return;
    }
    zoomed_->setView(center_, span_);
    zoomed_->reset();
    zoomClock();
}

bool Spectrum::aimZoom() {
    const double shift = basebandOf(center_);
    if (std::abs(shift) > rate_ / 2.0) {
        return false; // the centre lies outside the sampled window
    }
    zoomShiftHz_ = shift;
    nco_->setShift(-shift);
    zoomed_->relocate(lo_ + shift, lnbLo_, beaconOffset_);
    return true;
}

void Spectrum::zoomClock() {
    if (!zoomed_) {
        return;
    }
    // The same number of frames per second as without zoom: per frame only
    // `samples` values arrive. If that is not enough for one FFT, the FFTs
    // overlap (down to a hop of one eighth) and there is no more averaging.
    const int hop = std::min(this->hop(), nfft_);
    const int samples = std::max(1, hop * averages_ / decimation_);
    int zoomHop = hop;
    int averages = static_cast<int>(std::lround(double(samples) / double(hop)));
    if (averages < 1) {
        zoomHop = std::max(samples, nfft_ / 8);
        averages = 1;
    }
    zoomed_->setNfft(nfft_);
    zoomed_->setHop(zoomHop);
    zoomed_->setAverages(averages);
}

void Spectrum::relocate(double loHz, double lnbLoHz, double beaconOffsetHz) {
    lo_ = loHz;
    lnbLo_ = lnbLoHz;
    beaconOffset_ = beaconOffsetHz;
    computeEdges();
}

void Spectrum::dropZoom() {
    zoomed_.reset();
    decimator_.reset();
    nco_.reset();
    decimation_ = 1;
}

void Spectrum::setAverages(int averages) {
    if (averages < 1) {
        throw std::invalid_argument("averages muss mindestens 1 sein");
    }
    averages_ = averages;
    std::fill(sum_.begin(), sum_.end(), 0.0);
    count_ = 0;
    zoomClock();
}

void Spectrum::setHop(std::optional<int> hop) {
    if (hop == hop_) {
        return;
    }
    hop_ = hop;
    std::fill(sum_.begin(), sum_.end(), 0.0);
    count_ = 0;
    zoomClock();
}

void Spectrum::retarget(double loHz, double lnbLoHz, double beaconOffsetHz) {
    lo_ = loHz;
    lnbLo_ = lnbLoHz;
    beaconOffset_ = beaconOffsetHz;
    reset();
    computeEdges();
    if (zoom_ > 1 || zoomed_) {
        configureZoom();
    }
}

void Spectrum::reset() {
    rest_.clear();
    dc_.reset();
    std::fill(sum_.begin(), sum_.end(), 0.0);
    count_ = 0;
    if (zoomed_) {
        zoomed_->reset();
        decimator_->reset();
        nco_->reset();
    }
}

void Spectrum::discard() {
    rest_.clear();
    if (count_) {
        std::fill(sum_.begin(), sum_.end(), 0.0);
        count_ = 0;
    }
    if (zoomed_) {
        zoomed_->discard();
    }
}

std::optional<Sweep> Spectrum::feed(const CVec& block) {
    std::vector<Sweep> all = feedAll(block);
    if (all.empty()) {
        return std::nullopt;
    }
    return std::move(all.back());
}

std::vector<Sweep> Spectrum::feedAll(const CVec& block) {
    if (!block.empty()) {
        if (dcBlock_) {
            cd mean(0.0, 0.0);
            for (const cf& v : block) {
                mean += cd(v.real(), v.imag());
            }
            mean /= double(block.size());
            if (!dc_) {
                dc_ = mean;
            } else {
                const double share = 1.0 - std::exp(-(double(block.size()) / rate_) / kDcTimeConstantS);
                *dc_ += share * (mean - *dc_);
            }
            const cf dc(static_cast<float>(dc_->real()), static_cast<float>(dc_->imag()));
            for (const cf& v : block) {
                rest_.push_back(v - dc);
            }
        } else {
            rest_.insert(rest_.end(), block.begin(), block.end());
        }
    }
    std::vector<Sweep> result;
    const std::size_t hop = static_cast<std::size_t>(std::min(hop_.value_or(nfft_), nfft_));
    std::size_t start = 0;
    while (rest_.size() - start >= static_cast<std::size_t>(nfft_)) {
        CVec piece(rest_.begin() + static_cast<std::ptrdiff_t>(start),
                   rest_.begin() + static_cast<std::ptrdiff_t>(start + static_cast<std::size_t>(nfft_)));
        for (std::size_t i = 0; i < piece.size(); ++i) {
            piece[i] *= win_[i];
        }
        start += hop;
        const CVec z = fftFloat(piece);
        for (std::size_t i = 0; i < z.size(); ++i) {
            sum_[i] += double(z[i].real() * z[i].real() + z[i].imag() * z[i].imag());
        }
        if (++count_ >= averages_) {
            // With the zoom FFT the image comes from there; the power over the
            // whole window is still needed (beacon, S-meter, path checker).
            if (zoomed_) {
                takePower();
            } else {
                result.push_back(sweep());
            }
            std::fill(sum_.begin(), sum_.end(), 0.0);
            count_ = 0;
        }
    }
    rest_.erase(rest_.begin(), rest_.begin() + static_cast<std::ptrdiff_t>(start));
    if (zoomed_ && !block.empty()) {
        CVec input(block);
        if (dcBlock_ && dc_) {
            const cf dc(static_cast<float>(dc_->real()), static_cast<float>(dc_->imag()));
            for (cf& v : input) {
                v -= dc;
            }
        }
        for (Sweep& one : zoomed_->feedAll((*decimator_)((*nco_)(input)))) {
            result.push_back(std::move(one));
        }
    }
    return result;
}

DVec Spectrum::columnValues(const DVec& power) const {
    DVec extended(power);
    extended.push_back(0.0);
    const std::size_t columns = static_cast<std::size_t>(points_);
    DVec peak(columns);
    DVec mean(columns);
    for (std::size_t i = 0; i < columns; ++i) {
        const auto a = static_cast<std::size_t>(edges_[i]);
        const auto b = static_cast<std::size_t>(edges_[i + 1]);
        if (b > a) {
            double m = extended[a];
            double s = 0.0;
            for (std::size_t k = a; k < b; ++k) {
                m = std::max(m, extended[k]);
                s += extended[k];
            }
            peak[i] = m;
            mean[i] = s / double(std::max<std::size_t>(b - a, 1));
        } else {
            peak[i] = extended[a];
            mean[i] = extended[a] / 1.0;
        }
    }
    const DVec floor = runningMedian(mean, kColumnFloorSpan);
    DVec out(columns);
    for (std::size_t i = 0; i < columns; ++i) {
        const double excess = 10.0 * std::log10(std::max(peak[i], 1e-30) / std::max(floor[i], 1e-30));
        const double weight = std::clamp((excess - kBlendLowDb) / (kBlendHighDb - kBlendLowDb), 0.0, 1.0);
        out[i] = mean[i] + weight * (peak[i] - mean[i]);
    }
    return out;
}

std::vector<std::pair<std::string, int>> Spectrum::beaconColumns() const {
    const double low = center_ - span_ / 2.0;
    const double high = center_ + span_ / 2.0;
    std::vector<std::pair<std::string, int>> out;
    for (const qo100::Beacon& beacon : qo100::beacons()) {
        if (low <= beacon.downlinkHz && beacon.downlinkHz <= high) {
            const int column = static_cast<int>((beacon.downlinkHz - low) / hzPerPoint());
            out.emplace_back(beacon.key, std::clamp(column, 0, points_ - 1));
        }
    }
    return out;
}

std::vector<int> Spectrum::peakColumns(const DVec& db) const {
    if (peakCount_ <= 0 || db.size() < 3) {
        return {};
    }
    const DVec floor = runningMedian(db, kColumnFloorSpan);
    const double hz = std::max(hzPerPoint(), 1e-9);
    const double guard = kPeakBeaconGuardHz / hz;
    const auto beacons = beaconColumns();
    std::vector<int> candidates;
    for (std::size_t k = 1; k + 1 < db.size(); ++k) {
        const bool rising = db[k] >= db[k - 1] && db[k] >= db[k + 1];
        const bool loud = db[k] - floor[k] >= kPeakMinDb;
        const bool clear = std::all_of(beacons.begin(), beacons.end(),
                                       [&](const auto& b) { return std::abs(int(k) - b.second) > guard; });
        if (rising && loud && clear) {
            candidates.push_back(static_cast<int>(k));
        }
    }
    std::stable_sort(candidates.begin(), candidates.end(),
                     [&](int a, int b) { return db[static_cast<std::size_t>(a)] > db[static_cast<std::size_t>(b)]; });
    const double spacing = kPeakSeparationHz / hz;
    std::vector<int> chosen;
    for (int column : candidates) {
        if (std::all_of(chosen.begin(), chosen.end(), [&](int other) { return std::abs(column - other) >= spacing; })) {
            chosen.push_back(column);
            if (static_cast<int>(chosen.size()) >= peakCount_) {
                break;
            }
        }
    }
    return chosen;
}

void Spectrum::takePower() {
    const std::size_t n = static_cast<std::size_t>(nfft_);
    power_.assign(n, 0.0);
    // fftshift: negative half to the front
    const double scale = double(count_) * windowPower_;
    for (std::size_t i = 0; i < n; ++i) {
        power_[i] = sum_[(i + n / 2) % n] / scale;
    }
}

Sweep Spectrum::sweep() {
    takePower();
    const DVec values = columnValues(power_);
    DVec db(values.size());
    std::string bytes(values.size(), '\0');
    const double bottom = refDbfs_ - rangeDb_;
    for (std::size_t i = 0; i < values.size(); ++i) {
        db[i] = 10.0 * std::log10(std::max(values[i], 1e-30));
        const double level = std::clamp(std::nearbyint((db[i] - bottom) / rangeDb_ * kMaxLevel), 0.0,
                                        double(kMaxLevel));
        bytes[i] = static_cast<char>(static_cast<unsigned char>(level));
    }
    Sweep result;
    result.centerHz = center_;
    result.spanHz = span_ / 2.0;
    result.points = std::move(bytes);
    result.rangeDb = rangeDb_;
    result.beacons = beaconColumns();
    result.peaks = peakColumns(db);
    result.frameSeconds = double(hop()) * double(averages_) / rate_;
    return result;
}

std::optional<std::pair<int, int>> Spectrum::bins(double downlinkHz, double widthHz) const {
    const double middle = basebandOf(downlinkHz);
    int a = static_cast<int>((middle - widthHz / 2.0) / binHz() + nfft_ / 2.0);
    int b = static_cast<int>((middle + widthHz / 2.0) / binHz() + nfft_ / 2.0) + 1;
    if (b <= 0 || a >= nfft_) {
        return std::nullopt;
    }
    a = std::max(a, 0);
    b = std::min(b, nfft_);
    if (b - a < 1) {
        return std::nullopt;
    }
    return std::pair(a, b);
}

std::optional<double> Spectrum::bandPower(double downlinkHz, double widthHz) const {
    if (power_.empty() || widthHz <= 0.0) {
        return std::nullopt;
    }
    const auto range = bins(downlinkHz, widthHz);
    if (!range) {
        return std::nullopt;
    }
    const double base = median(power_);
    double above = 0.0;
    for (int k = range->first; k < range->second; ++k) {
        above += power_[static_cast<std::size_t>(k)];
    }
    above -= base * (range->second - range->first);
    return above > 0.0 ? std::optional<double>(above) : std::nullopt;
}

// Like bandPower, but above the local base level: median of the bins within
// aroundHz around the window (band_power_local; otherwise, on the real device,
// every SSB window read about -4 dB relative to the beacon, even where there was
// nothing).
std::optional<double> Spectrum::bandPowerLocal(double downlinkHz, double widthHz, double aroundHz) const {
    if (power_.empty() || widthHz <= 0.0) {
        return std::nullopt;
    }
    const auto window = bins(downlinkHz, widthHz);
    const auto around = bins(downlinkHz, aroundHz);
    if (!window || !around) {
        return std::nullopt;
    }
    const DVec local(power_.begin() + around->first, power_.begin() + around->second);
    const double base = median(local);
    double above = 0.0;
    for (int k = window->first; k < window->second; ++k) {
        above += power_[static_cast<std::size_t>(k)];
    }
    above -= base * (window->second - window->first);
    return above > 0.0 ? std::optional<double>(above) : std::nullopt;
}

std::optional<double> Spectrum::levelRatioDb(double aHz, double aWidthHz, double bHz, double bWidthHz) const {
    const auto a = bandPower(aHz, aWidthHz);
    const auto b = bandPower(bHz, bWidthHz);
    if (!a || !b) {
        return std::nullopt;
    }
    return 10.0 * std::log10(*a / *b);
}

std::optional<double> Spectrum::channelDbfs(double downlinkHz, double widthHz) const {
    if (power_.empty() || widthHz <= 0.0 || win_.empty()) {
        return std::nullopt;
    }
    const auto range = bins(downlinkHz, widthHz);
    if (!range) {
        return std::nullopt;
    }
    double total = 0.0;
    for (int k = range->first; k < range->second; ++k) {
        total += power_[static_cast<std::size_t>(k)];
    }
    // Noise bandwidth in bins: N * sum(w^2) / sum(w)^2 (Hann: 1.5).
    double squares = 0.0;
    for (float v : win_) {
        squares += double(v) * double(v);
    }
    const double enbw = double(win_.size()) * squares / windowPower_;
    total /= enbw;
    return total > 0.0 ? std::optional<double>(10.0 * std::log10(total)) : std::nullopt;
}

std::optional<double> Spectrum::channelPerBinDbfs(double downlinkHz, double widthHz) const {
    if (power_.empty() || widthHz <= 0.0) {
        return std::nullopt;
    }
    const auto range = bins(downlinkHz, widthHz);
    if (!range) {
        return std::nullopt;
    }
    double total = 0.0;
    for (int k = range->first; k < range->second; ++k) {
        total += power_[static_cast<std::size_t>(k)];
    }
    // Divided by the nominal width, not by the bin count: that changes by one
    // as the beacon drifts against the bin grid and would make the value jump.
    total /= widthHz / binHz();
    return total > 0.0 ? std::optional<double>(10.0 * std::log10(total)) : std::nullopt;
}

void Spectrum::autoscale(const Sweep& sweep, double headroomDb) {
    if (sweep.points.empty()) {
        return;
    }
    const double bottom = refDbfs_ - rangeDb_;
    DVec db(sweep.points.size());
    for (std::size_t i = 0; i < db.size(); ++i) {
        db[i] = bottom + double(static_cast<unsigned char>(sweep.points[i])) / kMaxLevel * rangeDb_;
    }
    const double peak = *std::max_element(db.begin(), db.end());
    // np.percentile(db, 20): linear between neighbours.
    DVec sorted = db;
    std::sort(sorted.begin(), sorted.end());
    const double pos = 0.2 * double(sorted.size() - 1);
    const auto low = static_cast<std::size_t>(std::floor(pos));
    const std::size_t high = std::min(low + 1, sorted.size() - 1);
    const double floorDb = sorted[low] + (sorted[high] - sorted[low]) * (pos - double(low));
    refDbfs_ = peak + headroomDb;
    setRange(refDbfs_ - (floorDb - 5.0));
}

std::optional<double> Spectrum::peakDbfs(double downlinkHz, double widthHz) const {
    if (power_.empty() || widthHz <= 0.0) {
        return std::nullopt;
    }
    const auto range = bins(downlinkHz, widthHz);
    if (!range) {
        return std::nullopt;
    }
    double peak = 0.0;
    for (int k = range->first; k < range->second; ++k) {
        peak = std::max(peak, power_[static_cast<std::size_t>(k)]);
    }
    return peak > 0.0 ? std::optional<double>(10.0 * std::log10(peak)) : std::nullopt;
}

} // namespace styxmtr::dsp
