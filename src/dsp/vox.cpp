#include "dsp/vox.h"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "core/numtext.h"
#include "dsp/npy.h"

namespace styxmtr::dsp {

namespace {

double toDb(double value) {
    return 20.0 * std::log10(std::max(value, std::pow(10.0, kVoxSilenceDbfs / 20.0)));
}

// RMS per block, like np.sqrt((g ** 2).mean(axis=1)) in float64.
DVec blockRms(const FVec& x, std::size_t blocks, std::size_t block) {
    DVec out(blocks);
    DVec squares(block);
    for (std::size_t i = 0; i < blocks; ++i) {
        for (std::size_t k = 0; k < block; ++k) {
            const double v = x[i * block + k];
            squares[k] = v * v;
        }
        out[i] = std::sqrt(npy::pairwiseSum(squares.data(), block) / double(block));
    }
    return out;
}

} // namespace

Vox::Vox(double rateHz, double thresholdDbfs, double hangS, double lookaheadS, double isolationDb, double attackS,
         double blockS)
    : rate_(rateHz), threshold_(thresholdDbfs), hang_(hangS), isolation_(isolationDb) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    if (thresholdDbfs <= kVoxSilenceDbfs) {
        throw std::invalid_argument("die Schwelle " + numtext::general(thresholdDbfs) +
                                    " dBFS liegt auf oder unter der digitalen Stille (" +
                                    numtext::general(kVoxSilenceDbfs) + " dBFS). So tastet die VOX auf Rauschen");
    }
    if (thresholdDbfs > 0.0) {
        throw std::invalid_argument("die Schwelle muss unter 0 dBFS liegen");
    }
    if (hangS < 0) {
        throw std::invalid_argument("die Haltezeit darf nicht negativ sein");
    }
    if (lookaheadS < 0) {
        throw std::invalid_argument("der Vorlauf darf nicht negativ sein");
    }
    block_ = std::size_t(std::max(1L, pyRound(blockS * rateHz)));
    aAttack_ = std::exp(-(double(block_) / rateHz) / std::max(attackS, 1e-9));
    lookahead_ = std::size_t(pyRound(lookaheadS * rateHz));
    delay_.assign(lookahead_, 0.0f);
}

VoxState Vox::state() const {
    return {keyed_, toDb(level_), toDb(monitor_), threshold_, hangLeft_};
}

void Vox::setThreshold(double thresholdDbfs) {
    threshold_ = std::clamp(thresholdDbfs, kVoxSilenceDbfs + 1.0, -1.0);
}

void Vox::setHang(double hangS) {
    hang_ = std::max(0.0, hangS);
    hangLeft_ = std::min(hangLeft_, hang_);
}

void Vox::setIsolation(double isolationDb) {
    isolation_ = isolationDb;
}

void Vox::setMonitorHold(double holdS, double releaseDbPerS) {
    monitorHoldS_ = std::max(0.0, holdS);
    const double perBlockDb = std::max(0.0, releaseDbPerS) * double(block_) / rate_;
    monitorRelease_ = std::pow(10.0, -perBlockDb / 20.0);
    monitorHoldLeft_ = std::min(monitorHoldLeft_, monitorHoldS_);
}

void Vox::reset() {
    monitorHoldLeft_ = 0.0;
    delay_.assign(lookahead_, 0.0f);
    rest_.clear();
    restMonitor_.clear();
    level_ = monitor_ = 0.0;
    keyed_ = false;
    hangLeft_ = 0.0;
    keyings_ = 0;
}

std::pair<FVec, bool> Vox::process(const FVec& audio, const FVec* monitor) {
    if (audio.empty()) {
        return {{}, keyed_};
    }
    if (monitor != nullptr && monitor->size() != audio.size()) {
        throw std::invalid_argument("das Monitorsignal hat " + std::to_string(monitor->size()) +
                                    " Werte, das Mikrofonsignal " + std::to_string(audio.size()) +
                                    " - verglichen wird Block gegen Block, also muessen beide gleich lang sein");
    }
    decide(audio, monitor);
    FVec stream = std::move(delay_);
    stream.insert(stream.end(), audio.begin(), audio.end());
    FVec out(stream.begin(), stream.begin() + std::ptrdiff_t(audio.size()));
    delay_.assign(stream.begin() + std::ptrdiff_t(audio.size()), stream.end());
    return {out, keyed_};
}

void Vox::decide(const FVec& x, const FVec* monitor) {
    FVec raw = rest_;
    raw.insert(raw.end(), x.begin(), x.end());
    FVec rawMonitor = restMonitor_;
    if (monitor != nullptr) {
        rawMonitor.insert(rawMonitor.end(), monitor->begin(), monitor->end());
    } else {
        rawMonitor.insert(rawMonitor.end(), x.size(), 0.0f);
    }
    const std::size_t full = raw.size() / block_;
    if (full == 0) {
        rest_ = std::move(raw);
        restMonitor_ = std::move(rawMonitor);
        hold(double(x.size()) / rate_);
        return;
    }
    rest_.assign(raw.begin() + std::ptrdiff_t(full * block_), raw.end());
    restMonitor_.assign(rawMonitor.begin() + std::ptrdiff_t(full * block_), rawMonitor.end());
    const DVec rms = blockRms(raw, full, block_);
    const DVec rmsMonitor = blockRms(rawMonitor, full, block_);
    const double limit = std::pow(10.0, threshold_ / 20.0);
    const double decoupled = std::pow(10.0, (-isolation_ + kVoxAntiReserveDb) / 20.0);
    const double step = double(block_) / rate_;
    for (std::size_t i = 0; i < full; ++i) {
        const double value = rms[i];
        const double mon = rmsMonitor[i];
        level_ = value > level_ ? value : value + (level_ - value) * aAttack_;
        if (monitorHoldS_ > 0.0) {
            // Hold the peak, then fall slowly: the echo in the microphone arrives later.
            if (mon >= monitor_) {
                monitor_ = mon;
                monitorHoldLeft_ = monitorHoldS_;
            } else if (monitorHoldLeft_ > 0.0) {
                monitorHoldLeft_ -= step;
            } else {
                monitor_ = std::max(mon, monitor_ * monitorRelease_);
            }
        } else {
            monitor_ = mon > monitor_ ? mon : mon + (monitor_ - mon) * aAttack_;
        }
        const double anti = monitor_ * decoupled;
        if (level_ >= limit && level_ > anti) {
            if (!keyed_) {
                ++keyings_;
            }
            keyed_ = true;
            hangLeft_ = hang_;
        } else {
            hold(step);
        }
    }
}

void Vox::hold(double seconds) {
    if (!keyed_) {
        return;
    }
    hangLeft_ -= seconds;
    if (hangLeft_ <= 0.0) {
        hangLeft_ = 0.0;
        keyed_ = false;
    }
}

} // namespace styxmtr::dsp
