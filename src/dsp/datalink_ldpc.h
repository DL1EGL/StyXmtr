// The error protection of the own data mode (dsp/datalink.h): six LDPC codes of the
// repeat-accumulate kind, blocks of 16200 and 3240 bits at the rates 1/2, 2/3 and 3/4.
//
// The data bits come in groups of Z = n/60, m = n-k are the checks, q = m/Z. The table
// names for every group the checks of its first bit; bit z has the same plus z*q,
// modulo m. Parity bit i is parity bit i-1 plus all data bits of check i.
#pragma once

#include <cstdint>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp::datalink {

enum class Rate { R1_2, R2_3, R3_4 };

class Code {
public:
    using Bits = std::vector<std::uint8_t>; // one bit per entry

    static const Code& get(Rate rate, bool shortBlock);

    int n() const { return n_; }
    int k() const { return k_; }
    // Data bits in, data and parity bits out.
    Bits encode(const Bits& data) const;
    // `llr`: logarithm of P(0)/P(1) per bit, replaced by the result of the decoding.
    // True if every check holds.
    bool decode(FVec& llr, int maxRounds) const;

private:
    Code(int n, int k, const std::uint16_t* table, int highGroups, int highDegree);
    bool settled(const FVec& llr) const; // every check holds

    int n_ = 0;
    int k_ = 0;
    int perCheck_ = 0;                // data bits in every check
    std::vector<std::uint16_t> bits_; // the data bits of check 0, of check 1, ...
};

} // namespace styxmtr::dsp::datalink
