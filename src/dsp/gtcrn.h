// GTCRN, the speech enhancement network of Mic NR, computed directly.
//
// The network (Xiaobin Rong, MIT, ICASSP 2024) is tiny: about half a million
// multiplications per step. Through ONNX Runtime a step still took 0.56 ms on the
// PC, because nearly all of the time went into managing 400 graph nodes that only
// slice, transpose and copy. Here the fixed structure is written out, and the weights
// come from the unchanged model file gtcrn_simple.onnx. tests/data/gtcrn_reference.bin
// holds what ONNX Runtime computes; the test compares against it.
#pragma once

#include <cstddef>
#include <memory>
#include <vector>

namespace styxmtr::dsp::mic_nr {

class Gtcrn {
public:
    static constexpr std::size_t kSpectrumBins = 257;

    // model: the contents of gtcrn_simple.onnx. Throws std::runtime_error if it is
    // damaged or a different network.
    explicit Gtcrn(const std::vector<char>& model);
    ~Gtcrn();
    Gtcrn(const Gtcrn&) = delete;
    Gtcrn& operator=(const Gtcrn&) = delete;

    // One step: spectrum in and out as real, imaginary per bin (2 * kSpectrumBins values,
    // may be the same memory). The network remembers the earlier steps.
    void step(const float* in, float* out);
    void reset(); // forgets the earlier steps

private:
    struct Net;
    std::unique_ptr<Net> net_;
};

} // namespace styxmtr::dsp::mic_nr
