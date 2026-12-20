#pragma once
// Smoothing of the spectrum curve like PlutoTRX (spectrumShape.smoothLevels): each
// frame is blended progressively with the previous ones. Upwards, the new frame
// counts twice as much, at most fully - a signal that appears is there at once,
// while the noise floor becomes calm. Only the curve, never the waterfall.

#include <QByteArray>

#include <algorithm>
#include <cmath>
#include <vector>

namespace styxmtr::app {

// The duration of one pass of the large band scope at 0.768 MS/s (8 x 8192 samples):
// the factors below hold for it. At a higher rate the passes come more often and are
// counted for less, so that the curve is as calm per second (requested by the author,
// 20 Dec 2026).
inline constexpr double kSmoothingReferenceSeconds = 65536.0 / 768000.0;

// The factor for a pass of `seconds`: the same blend per second as `factor` per
// reference pass; 0 or less = one reference pass (unknown duration).
inline double smoothingFor(double factor, double seconds) {
    const double alpha = std::clamp(factor, 0.0, 1.0);
    if (!(seconds > 0.0) || !(alpha < 1.0)) {
        return alpha;
    }
    // At most four reference passes: a long pause must not count as a jump.
    const double share = std::min(seconds / kSmoothingReferenceSeconds, 4.0);
    return 1.0 - std::pow(1.0 - alpha, share);
}

// Factor per level: off 1, light 0.5, medium 0.3, strong 0.15 (PlutoTRX SMOOTHING).
inline void smoothSpectrum(std::vector<float>& curve, const QByteArray& points, double factor) {
    const double alpha = std::clamp(factor, 0.0, 1.0);
    const std::size_t n = std::size_t(points.size());
    if (curve.size() != n || !(alpha < 1.0)) {
        curve.resize(n);
        for (std::size_t i = 0; i < n; ++i) {
            curve[i] = float(static_cast<unsigned char>(points[qsizetype(i)]));
        }
        return;
    }
    const double up = std::min(1.0, alpha * 2.0);
    for (std::size_t i = 0; i < n; ++i) {
        const double before = curve[i];
        const double now = static_cast<unsigned char>(points[qsizetype(i)]);
        curve[i] = float(before + (now > before ? up : alpha) * (now - before));
    }
}

} // namespace styxmtr::app
