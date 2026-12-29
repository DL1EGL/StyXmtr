#include "rig/iq_stream.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <vector>

#include "base/log.h"
#include "base/threads.h"
#include "core/qo100.h"

namespace styxmtr::rig {

using wire::Value;

namespace {

constexpr double kCoarseBeaconRangeHz = 20.0; // as in RxChain

void putSample(std::string& pcm, float value) {
    const auto sample = static_cast<std::int16_t>(std::lround(std::clamp(value, -1.0f, 1.0f) * 32767.0f));
    pcm.push_back(static_cast<char>(sample & 0xFF));
    pcm.push_back(static_cast<char>((sample >> 8) & 0xFF));
}

} // namespace

// -- RationalDecimator -------------------------------------------------------------

RationalDecimator::RationalDecimator(std::int64_t rateInHz, std::int64_t rateOutHz) {
    if (rateOutHz <= 0 || rateInHz < rateOutHz) {
        throw std::invalid_argument("Abtastrate liegt unter der Zielrate");
    }
    const std::int64_t common = std::gcd(rateInHz, rateOutHz);
    up_ = rateOutHz / common;
    down_ = rateInHz / common;
    if (up_ > 64) {
        throw std::invalid_argument("Abtastrate passt nicht zur Zielrate");
    }
    // Designed at up_ times the input rate. What folds back lands outside the flat
    // part, hence the edges mirror each other around half the output rate.
    const double wide = double(rateInHz) * double(up_);
    const double flat = kFlatFraction * double(rateOutHz);
    const double half = double(rateOutHz) / 2.0;
    const int taps = dsp::windowTaps(2.0 * (half - flat), wide);
    size_ = (std::size_t(taps) + std::size_t(up_) - 1) / std::size_t(up_);
    const dsp::DVec h = dsp::lowpass(half, wide, taps);
    phases_.assign(std::size_t(up_), dsp::FVec(size_, 0.0f));
    for (std::size_t i = 0; i < h.size(); ++i) {
        // y[n] = sum of h[phase + k*up] * x[position - k]; reversed for firPoint.
        phases_[i % std::size_t(up_)][size_ - 1 - i / std::size_t(up_)] = float(h[i] * double(up_));
    }
    re_.assign(size_ - 1, 0.0f);
    im_.assign(size_ - 1, 0.0f);
}

dsp::CVec RationalDecimator::operator()(const dsp::CVec& block) {
    re_.reserve(size_ - 1 + block.size());
    im_.reserve(size_ - 1 + block.size());
    for (const dsp::cf& v : block) {
        re_.push_back(v.real());
        im_.push_back(v.imag());
    }
    dsp::CVec out;
    const std::int64_t end = std::int64_t(block.size()) * up_;
    out.reserve(std::size_t(end / down_ + 1));
    for (; next_ < end; next_ += down_) {
        const auto at = std::size_t(next_ / up_);
        float re = 0.0f;
        float im = 0.0f;
        dsp::firPoint(phases_[std::size_t(next_ % up_)].data(), re_.data() + at, im_.data() + at, size_, re, im);
        out.emplace_back(re, im);
    }
    next_ -= end;
    re_.erase(re_.begin(), re_.begin() + std::ptrdiff_t(block.size()));
    im_.erase(im_.begin(), im_.begin() + std::ptrdiff_t(block.size()));
    return out;
}

// -- IqStreams ---------------------------------------------------------------------

IqStreams::~IqStreams() {
    stop();
}

void IqStreams::start() {
    const std::lock_guard lock(queueMutex_);
    if (!running_) {
        running_ = true;
        thread_ = std::thread([this] { loop(); });
    }
}

void IqStreams::stop() {
    {
        const std::lock_guard lock(queueMutex_);
        running_ = false;
        queue_.clear();
    }
    queueReady_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
    }
    {
        const std::lock_guard lock(mutex_);
        streams_.clear();
        open_ = 0;
    }
    ready_.notify_all();
}

std::shared_ptr<IqStreams::Stream> IqStreams::at(int id) const {
    const auto it = streams_.find(id);
    if (it == streams_.end()) {
        throw std::out_of_range("I/Q-Strom " + std::to_string(id) + " gibt es nicht");
    }
    return it->second;
}

int IqStreams::open(int rateHz, double centreHz) {
    if (std::find(kRatesHz.begin(), kRatesHz.end(), rateHz) == kRatesHz.end()) {
        throw std::invalid_argument("rate_hz: 48000, 96000, 192000 oder 384000");
    }
    const std::lock_guard lock(mutex_);
    if (streams_.size() >= kMaxStreams) {
        throw std::runtime_error("Es laufen schon " + std::to_string(kMaxStreams) + " I/Q-Ströme");
    }
    auto stream = std::make_shared<Stream>();
    stream->rateHz = rateHz;
    stream->wantedHz = centreHz;
    stream->centreHz = centreHz;
    stream->fetched = Clock::now();
    streams_[++lastId_] = std::move(stream);
    open_ = int(streams_.size());
    return lastId_;
}

void IqStreams::tune(int id, double centreHz) {
    const std::lock_guard lock(mutex_);
    Stream& stream = *at(id);
    if (stream.wantedHz != centreHz) {
        stream.wantedHz = centreHz;
        stream.data.clear();
    }
}

void IqStreams::close(int id) {
    {
        const std::lock_guard lock(mutex_);
        streams_.erase(id);
        open_ = int(streams_.size());
    }
    ready_.notify_all();
}

void IqStreams::feed(const dsp::CVec& block, const IqContext& context) {
    if (!anyOpen()) {
        return;
    }
    {
        const std::lock_guard lock(queueMutex_);
        if (!running_) {
            return;
        }
        if (queue_.size() >= kQueueBlocks) {
            queue_.pop_front();
        }
        queue_.push_back({block, context});
    }
    queueReady_.notify_one();
}

void IqStreams::loop() {
    threads::nameCurrentThread("styxmtr-iq");
    while (true) {
        Job job;
        {
            std::unique_lock lock(queueMutex_);
            queueReady_.wait(lock, [this] { return !queue_.empty() || !running_; });
            if (!running_) {
                return;
            }
            job = std::move(queue_.front());
            queue_.pop_front();
        }
        std::vector<std::shared_ptr<Stream>> streams;
        {
            const std::lock_guard lock(mutex_);
            const Clock::time_point now = Clock::now();
            for (auto it = streams_.begin(); it != streams_.end();) {
                if (now - it->second->fetched > std::chrono::duration<double>(kAbandonedS)) {
                    log::info(log::kRig, "I/Q-Strom " + std::to_string(it->first) + " holt niemand ab: geschlossen");
                    it = streams_.erase(it);
                    continue;
                }
                streams.push_back(it->second);
                ++it;
            }
            open_ = int(streams_.size());
        }
        for (const std::shared_ptr<Stream>& stream : streams) {
            compute(stream, job);
        }
        ready_.notify_all();
    }
}

void IqStreams::compute(const std::shared_ptr<Stream>& stream, const Job& job) {
    Stream& s = *stream;
    const IqContext& context = job.context;
    double wanted = 0.0;
    {
        const std::lock_guard lock(mutex_);
        wanted = s.wantedHz;
    }
    const auto refuse = [&](const char* state) {
        const std::lock_guard lock(mutex_);
        s.state = state;
    };
    if (context.rateHz < double(s.rateHz)) {
        refuse("unsupported");
        return;
    }
    if (s.rateInHz != context.rateHz) {
        try {
            s.down = std::make_unique<RationalDecimator>(std::llround(context.rateHz), s.rateHz);
        } catch (const std::invalid_argument&) {
            refuse("unsupported");
            return;
        }
        s.nco = std::make_unique<dsp::Nco>(context.rateHz);
        s.fine = std::make_unique<dsp::Nco>(double(s.rateHz));
        s.rateInHz = context.rateHz;
    }
    // The section stays inside the sampled window: beyond its edge the other edge
    // would appear, mirrored to a frequency where there is nothing.
    const double reach = (context.rateHz - double(s.rateHz)) / 2.0;
    const auto shiftOf = [&](double hz, double beaconOffsetHz) {
        return qo100::downlinkToIf(hz, context.lnbLoHz, beaconOffsetHz) - context.loHz;
    };
    const auto fits = [&](double hz) { return std::abs(shiftOf(hz, context.beaconOffsetHz)) <= reach; };
    // Where the wanted centre does not fit, the nearest whole kilohertz inside, so that
    // the beacon correction does not move it with every block.
    double centre = wanted;
    if (const double shift = shiftOf(wanted, context.beaconOffsetHz); std::abs(shift) > reach) {
        const double edge = wanted - shift + std::copysign(reach, shift);
        centre = (shift > 0.0 ? std::floor(edge / 1000.0) : std::ceil(edge / 1000.0)) * 1000.0;
        if (!fits(centre)) {
            centre = edge; // no room at all: the whole window
        }
        const std::lock_guard lock(mutex_);
        // Close to the centre of before: stay there.
        if (std::abs(s.centreHz - centre) <= 2000.0 && fits(s.centreHz)) {
            centre = s.centreHz;
        }
    }
    dsp::CVec narrow;
    if (context.resting) {
        narrow = (*s.down)(dsp::CVec(job.block.size()));
    } else {
        if (std::abs(context.beaconOffsetHz - s.coarseBeaconHz) > kCoarseBeaconRangeHz ||
            std::abs(shiftOf(centre, s.coarseBeaconHz)) > context.rateHz / 2.0) {
            s.coarseBeaconHz = context.beaconOffsetHz;
        }
        const double coarse = -shiftOf(centre, s.coarseBeaconHz);
        s.nco->setShift(coarse);
        narrow = (*s.down)((*s.nco)(job.block));
        s.fine->setShift(-shiftOf(centre, context.beaconOffsetHz) - coarse);
        if (s.fine->shift() != 0.0) {
            narrow = (*s.fine)(narrow);
        }
    }
    std::string data;
    data.reserve(narrow.size() * 4);
    for (const dsp::cf& v : narrow) {
        putSample(data, v.real());
        putSample(data, v.imag());
    }
    const std::lock_guard lock(mutex_);
    if (wanted != s.wantedHz) {
        return; // tuned meanwhile
    }
    if (centre != s.centreHz) {
        s.centreHz = centre;
        s.data.clear(); // one read, one centre
    }
    s.state = context.resting ? "resting" : "receiving";
    s.data += data;
    const auto most = std::size_t(kKeepSeconds * double(s.rateHz)) * 4;
    if (s.data.size() > most) {
        const std::size_t over = s.data.size() - most;
        s.data.erase(0, over);
        s.lost += std::int64_t(over / 4);
    }
}

Value IqStreams::read(int id, double timeoutS) {
    std::unique_lock lock(mutex_);
    std::shared_ptr<Stream> stream = at(id);
    stream->fetched = Clock::now();
    ready_.wait_for(lock, std::chrono::duration<double>(std::max(0.0, timeoutS)),
                    [&] { return !stream->data.empty() || !streams_.contains(id); });
    stream = at(id);
    stream->fetched = Clock::now();
    Value out = Value::map();
    out.set("iq", Value::bytes(std::exchange(stream->data, {})));
    out.set("rate_hz", Value::integer(stream->rateHz));
    out.set("centre_hz", Value::number(stream->centreHz));
    out.set("state", Value::string(stream->state));
    out.set("lost", Value::integer(stream->lost));
    return out;
}

} // namespace styxmtr::rig
