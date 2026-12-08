#include "rig/tx_feed.h"

#include <algorithm>
#include <stdexcept>

#include "core/numtext.h"

namespace styxmtr::rig {

TxAudioFeed::TxAudioFeed(int audioRateHz, double signalHz, double bufferS)
    : audioRate_(audioRateHz), signal_(signalHz), maxSamples_(std::size_t(bufferS * audioRateHz)) {}

int TxAudioFeed::factorFor(int rateHz) const {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    if (audioRate_ % rateHz != 0) {
        throw std::invalid_argument(std::to_string(rateHz) + " Hz lassen sich nicht ganzzahlig auf " +
                                    std::to_string(audioRate_) + " Hz bringen (es blieben " +
                                    numtext::fixed(double(audioRate_) / rateHz, 4) +
                                    " Stufen). LogRunner schickt 8000 oder 16000 Hz");
    }
    if (rateHz / 2.0 <= signal_) {
        throw std::invalid_argument(std::to_string(rateHz) + " Hz tragen das Nutzband bis " +
                                    numtext::fixed(signal_, 0) + " Hz nicht (die halbe Rate ist " +
                                    numtext::fixed(rateHz / 2.0, 0) + " Hz)");
    }
    return audioRate_ / rateHz;
}

dsp::Interpolator* TxAudioFeed::interpolator(int rateHz) {
    auto it = interpolators_.find(rateHz);
    if (it == interpolators_.end()) {
        const int factor = factorFor(rateHz);
        std::unique_ptr<dsp::Interpolator> made;
        if (factor != 1) {
            made = std::make_unique<dsp::Interpolator>(double(rateHz), factor, signal_);
        }
        it = interpolators_.emplace(rateHz, std::move(made)).first;
    }
    return it->second.get();
}

std::int64_t TxAudioFeed::submit(const std::string& pcm, int rateHz) {
    if (pcm.size() < 2) {
        return 0;
    }
    const std::size_t n = pcm.size() / 2;
    dsp::CVec values(n);
    for (std::size_t i = 0; i < n; ++i) {
        const auto lo = static_cast<unsigned char>(pcm[2 * i]);
        const auto hi = static_cast<unsigned char>(pcm[2 * i + 1]);
        const auto sample = static_cast<std::int16_t>(static_cast<std::uint16_t>(lo | (hi << 8U)));
        values[i] = dsp::cf(static_cast<float>(sample) / 32768.0f, 0.0f);
    }
    std::lock_guard lock(mutex_);
    dsp::Interpolator* up = interpolator(rateHz);
    const dsp::CVec wide = up != nullptr ? (*up)(values) : values;
    for (const dsp::cf& v : wide) {
        buffer_.push_back(v.real());
    }
    if (buffer_.size() > maxSamples_) {
        // The oldest is dropped: with live audio, the newest is what should be transmitted.
        const std::size_t over = buffer_.size() - maxSamples_;
        buffer_.erase(buffer_.begin(), buffer_.begin() + std::ptrdiff_t(over));
        dropped_ += std::int64_t(over);
    }
    return std::int64_t(wide.size());
}

void TxAudioFeed::setPrefill(double seconds) {
    std::lock_guard lock(mutex_);
    prefill_ = std::size_t(std::max(0L, dsp::pyRound(seconds * audioRate_)));
}

dsp::FVec TxAudioFeed::pull(std::size_t samples, bool keyed) {
    dsp::FVec out(samples, 0.0f);
    if (samples == 0) {
        return out;
    }
    std::lock_guard lock(mutex_);
    if (!keyed) {
        // Not keyed: only drain; empty is then the normal case, not a gap.
        const std::size_t take = std::min(samples, buffer_.size());
        buffer_.erase(buffer_.begin(), buffer_.begin() + std::ptrdiff_t(take));
        primed_ = false;
        return out;
    }
    if (!primed_ && prefill_ > 0) {
        // Pre-fill on top of the chunk that is pulled now.
        if (buffer_.size() < prefill_ + samples) {
            return out;
        }
        primed_ = true;
    }
    const std::size_t take = std::min(samples, buffer_.size());
    std::copy(buffer_.begin(), buffer_.begin() + std::ptrdiff_t(take), out.begin());
    buffer_.erase(buffer_.begin(), buffer_.begin() + std::ptrdiff_t(take));
    if (take < samples) {
        underruns_ += std::int64_t(samples - take);
        ++gaps_;
        primed_ = false;
    }
    return out;
}

std::size_t TxAudioFeed::pending() const {
    std::lock_guard lock(mutex_);
    return buffer_.size();
}

void TxAudioFeed::reset() {
    std::lock_guard lock(mutex_);
    buffer_.clear();
    primed_ = false;
    for (auto& entry : interpolators_) {
        if (entry.second) {
            entry.second->reset();
        }
    }
}

std::int64_t TxAudioFeed::dropped() const {
    std::lock_guard lock(mutex_);
    return dropped_;
}

std::int64_t TxAudioFeed::underruns() const {
    std::lock_guard lock(mutex_);
    return underruns_;
}

std::int64_t TxAudioFeed::gaps() const {
    std::lock_guard lock(mutex_);
    return gaps_;
}

} // namespace styxmtr::rig
