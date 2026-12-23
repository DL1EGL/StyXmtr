// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kristijonas Adomaitis and OnAir contributors
// Shortened for StyXmtr on 23 December 2026: only the decoder interface that hfdig_hamdrm.h needs.
// The original also declares OnAir's receiver around it.
#pragma once
#include <cstddef>
#include "dect2/common/ring.h"

namespace dect2 {

constexpr double kHfdigAudioRate = 8000.0;   // the audio every decoder gets

class HfdigDecoder {
public:
    virtual ~HfdigDecoder() = default;
    virtual void reset() = 0;                                  // after a retune: forget the signal (what was decoded stays)
    virtual void feedAudio(const float* x, size_t n) = 0;      // 8000 Hz, about -1 .. 1
};

} // namespace dect2
