#include "app/vfo_dyn.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace styxmtr::app::midi {

namespace {

// (from counts per second, step in Hz), ascending; below that 1 Hz.
constexpr std::pair<double, int> kTable[] = {
    {25.0, 2}, {35.0, 5}, {45.0, 10}, {50.0, 25}, {75.0, 50}, {100.0, 250}, {150.0, 500}, {175.0, 1000},
};
constexpr int kStages[] = {1, 2, 5, 10, 25, 50, 250, 500, 1000};

double seconds(DynSelector::Clock::duration d) {
    return std::chrono::duration<double>(d).count();
}

} // namespace

const int* DynSelector::stages() {
    return kStages;
}

int DynSelector::stageCount() {
    return int(std::size(kStages));
}

int DynSelector::stepFor(double countsPerSecond) {
    int step = 1;
    for (const auto& [from, hz] : kTable) {
        if (countsPerSecond >= from) {
            step = hz;
        }
    }
    return step;
}

int DynSelector::indexOf(int stepHz) {
    int i = 0;
    while (i + 1 < stageCount() && kStages[i + 1] <= stepHz) {
        ++i;
    }
    return i;
}

// StepLadder: up immediately, down at most one level per 300 ms.
int DynSelector::ladder(int targetHz, Clock::time_point now) {
    const int target = indexOf(targetHz);
    if (target >= stage_) {
        stage_ = target;
        lastDrop_ = now;
    } else {
        const auto drops = int(std::floor(seconds(now - lastDrop_) / seconds(kStageTime)));
        if (drops > 0) {
            stage_ = std::max(target, stage_ - drops);
            lastDrop_ = stage_ == target ? now
                                         : lastDrop_ + std::chrono::duration_cast<Clock::duration>(kStageTime * drops);
        }
    }
    return stepHz();
}

int DynSelector::next(int counts, Clock::time_point now) {
    if (counts == 0) {
        return stepHz();
    }
    const int direction = counts > 0 ? 1 : -1;
    if (direction != direction_) {
        // Turning back means searching for the spot: finest step at once.
        recent_.clear();
        direction_ = direction;
        smoothed_ = 0.0;
        smoothedAt_ = now;
        stage_ = 0;
    }
    recent_.emplace_back(now, std::abs(counts));
    while (!recent_.empty() && seconds(now - recent_.front().first) > kWindowS) {
        recent_.pop_front();
    }
    int sum = 0;
    for (const auto& entry : recent_) {
        sum += entry.second;
    }
    lastRate_ = sum / kWindowS;
    const double dt = std::max(0.0, seconds(now - smoothedAt_));
    const double follow = seconds(lastRate_ > smoothed_ ? kInertiaUp : kInertia);
    smoothed_ = lastRate_ + (smoothed_ - lastRate_) * std::exp(-dt / follow);
    smoothedAt_ = now;
    releasedAt_ = now + kReleaseDelay;
    active_ = true;
    const int step = ladder(stepFor(smoothed_), now);

    if (gestureEvents_ == 0) {
        gestureStart_ = now;
    }
    ++gestureEvents_;
    gestureCounts_ += std::abs(counts);
    peakRaw_ = std::max(peakRaw_, lastRate_);
    peakSmoothed_ = std::max(peakSmoothed_, smoothed_);
    peakStep_ = std::max(peakStep_, step);
    return step;
}

int DynSelector::detents(int counts) {
    if (counts != 0 && rest_ != 0 && (counts > 0) != (rest_ > 0)) {
        rest_ = 0;
    }
    const int total = rest_ + counts;
    const int whole = total / kCountsPerDetent; // towards zero, also when negative
    rest_ = total - whole * kCountsPerDetent;
    return whole;
}

bool DynSelector::fall(Clock::time_point now) {
    if (!active_ || now <= releasedAt_) {
        return false;
    }
    const int before = stepHz();
    smoothed_ = 0.0;
    recent_.clear();
    ladder(1, now);
    if (stepHz() <= 1) {
        active_ = false;
        direction_ = 0;
        if (gestureEvents_ > 0) {
            gestureDone_ = true;
            gestureMs_ = seconds(now - gestureStart_) * 1000.0;
        }
    }
    return stepHz() != before;
}

void DynSelector::rest() {
    recent_.clear();
    direction_ = 0;
    lastRate_ = 0.0;
    smoothed_ = 0.0;
    active_ = false;
    stage_ = 0;
    rest_ = 0;
}

std::string DynSelector::gesture() {
    if (!gestureDone_) {
        return {};
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "VFO-DYN: %.0f ms, %d Meldungen, %d Zaehler, Spitze roh %.0f/s, geglaettet %.0f/s, Schritt bis %d Hz",
                  gestureMs_, gestureEvents_, gestureCounts_, peakRaw_, peakSmoothed_, peakStep_);
    gestureDone_ = false;
    gestureEvents_ = 0;
    gestureCounts_ = 0;
    peakRaw_ = 0.0;
    peakSmoothed_ = 0.0;
    peakStep_ = 0;
    return line;
}

} // namespace styxmtr::app::midi
