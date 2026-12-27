#include "dsp/gtcrn.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>

// As in resample.cpp: SSE2 belongs to every x86-64 processor.
#if (defined(_M_X64) && !defined(_M_ARM64EC)) || defined(__SSE2__)
#define STYXMTR_GTCRN_SSE2 1
#include <emmintrin.h>
#endif

namespace styxmtr::dsp::mic_nr {

namespace {

// -- Four floats at once ---------------------------------------------------------

#ifdef STYXMTR_GTCRN_SSE2
struct F4 {
    __m128 v;
};
inline F4 load(const float* p) {
    return {_mm_loadu_ps(p)};
}
inline void store(float* p, F4 a) {
    _mm_storeu_ps(p, a.v);
}
inline F4 all(float x) {
    return {_mm_set1_ps(x)};
}
inline F4 operator+(F4 a, F4 b) {
    return {_mm_add_ps(a.v, b.v)};
}
inline F4 operator-(F4 a, F4 b) {
    return {_mm_sub_ps(a.v, b.v)};
}
inline F4 operator*(F4 a, F4 b) {
    return {_mm_mul_ps(a.v, b.v)};
}
inline F4 operator/(F4 a, F4 b) {
    return {_mm_div_ps(a.v, b.v)};
}
inline F4 lower(F4 a, F4 b) {
    return {_mm_min_ps(a.v, b.v)};
}
inline F4 upper(F4 a, F4 b) {
    return {_mm_max_ps(a.v, b.v)};
}
#else
// Plain loops over four values; the compilers turn them into NEON instructions.
struct F4 {
    float v[4];
};
template <typename Op>
inline F4 each(F4 a, F4 b, Op op) {
    F4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = op(a.v[i], b.v[i]);
    }
    return r;
}
inline F4 load(const float* p) {
    F4 r;
    std::memcpy(r.v, p, sizeof r.v);
    return r;
}
inline void store(float* p, F4 a) {
    std::memcpy(p, a.v, sizeof a.v);
}
inline F4 all(float x) {
    return {{x, x, x, x}};
}
inline F4 operator+(F4 a, F4 b) {
    return each(a, b, [](float x, float y) { return x + y; });
}
inline F4 operator-(F4 a, F4 b) {
    return each(a, b, [](float x, float y) { return x - y; });
}
inline F4 operator*(F4 a, F4 b) {
    return each(a, b, [](float x, float y) { return x * y; });
}
inline F4 operator/(F4 a, F4 b) {
    return each(a, b, [](float x, float y) { return x / y; });
}
inline F4 lower(F4 a, F4 b) {
    return each(a, b, [](float x, float y) { return x < y ? x : y; });
}
inline F4 upper(F4 a, F4 b) {
    return each(a, b, [](float x, float y) { return x > y ? x : y; });
}
#endif

// Rational approximation of tanh (the one from Eigen), a few 1e-7 off.
inline F4 tanh4(F4 x) {
    x = upper(all(-7.90531110763549805f), lower(all(7.90531110763549805f), x));
    const F4 x2 = x * x;
    F4 p = x2 * all(-2.76076847742355e-16f) + all(2.00018790482477e-13f);
    p = p * x2 + all(-8.60467152213735e-11f);
    p = p * x2 + all(5.12229709037114e-08f);
    p = p * x2 + all(1.48572235717979e-05f);
    p = p * x2 + all(6.37261928875436e-04f);
    p = p * x2 + all(4.89352455891786e-03f);
    F4 q = x2 * all(1.19825839466702e-06f) + all(1.18534705686654e-04f);
    q = q * x2 + all(2.26843463243900e-03f);
    q = q * x2 + all(4.89352518554385e-03f);
    return x * p / q;
}

inline F4 sigmoid4(F4 x) {
    return all(0.5f) + all(0.5f) * tanh4(all(0.5f) * x);
}

// -- Rows over frequency ---------------------------------------------------------

constexpr std::size_t kChannels = 16;
constexpr std::size_t kHalf = kChannels / 2; // the network works in two halves
constexpr std::size_t kMargin = 4;
constexpr std::size_t kLanes = 12; // mix() computes this many frequencies at once

constexpr std::size_t lanes(std::size_t bins) {
    return (bins + kLanes - 1) / kLanes * kLanes;
}

// One channel over N frequencies. In front of and behind the values there are always
// zeros: a filter that reaches past the edge reads them.
template <std::size_t N>
struct Row {
    std::array<float, kMargin + lanes(N) + kMargin> raw{};
    float* data() { return raw.data() + kMargin; }
    const float* data() const { return raw.data() + kMargin; }
    void clean() { std::fill(raw.begin() + kMargin + N, raw.end(), 0.0f); }
};
template <std::size_t N, std::size_t C = kChannels>
using Map = std::array<Row<N>, C>;

struct Tap {
    const float* from;
    float weight;
};

// out = bias + sum of the taps, over all lanes: every convolution, matrix and gate of
// the network that runs over frequency comes down to this.
void mix(const Tap* taps, std::size_t count, float bias, float* out, std::size_t size) {
    for (std::size_t i = 0; i < size; i += kLanes) {
        F4 a = all(bias);
        F4 b = a;
        F4 c = a;
        for (std::size_t t = 0; t < count; ++t) {
            const F4 w = all(taps[t].weight);
            const float* x = taps[t].from + i;
            a = a + w * load(x);
            b = b + w * load(x + 4);
            c = c + w * load(x + 8);
        }
        store(out + i, a);
        store(out + i + 4, b);
        store(out + i + 8, c);
    }
}

template <std::size_t N>
void mix(const Tap* taps, std::size_t count, float bias, Row<N>& out) {
    mix(taps, count, bias, out.data(), lanes(N));
    out.clean();
}

template <std::size_t N>
void prelu(Row<N>& row, float slope) {
    const F4 zero = all(0.0f);
    const F4 s = all(slope);
    float* x = row.data();
    for (std::size_t i = 0; i < lanes(N); i += 4) {
        const F4 v = load(x + i);
        store(x + i, upper(v, zero) + s * lower(v, zero));
    }
}

// -- The model file --------------------------------------------------------------

[[noreturn]] void damaged(const std::string& what) {
    throw std::runtime_error("Mic NR: Das Modell passt nicht (" + what + ")");
}

// Just enough protobuf to read the weights and the order of the nodes.
class Message {
public:
    explicit Message(std::string_view bytes) : rest_(bytes) {}
    // The next field; false at the end. value for numbers, bytes for everything else.
    bool next() {
        if (rest_.empty()) {
            return false;
        }
        const std::uint64_t key = number();
        field = key >> 3U;
        value = 0;
        bytes = {};
        switch (key & 7U) {
        case 0:
            value = number();
            break;
        case 1:
            bytes = take(8);
            break;
        case 2:
            bytes = take(number());
            break;
        case 5:
            bytes = take(4);
            break;
        default:
            damaged("Feldtyp");
        }
        return true;
    }
    std::uint64_t field = 0;
    std::uint64_t value = 0;
    std::string_view bytes;

private:
    std::uint64_t number() {
        std::uint64_t out = 0;
        for (unsigned shift = 0; shift < 64; shift += 7) {
            const auto byte = static_cast<unsigned char>(take(1)[0]);
            out |= std::uint64_t(byte & 0x7FU) << shift;
            if (byte < 0x80U) {
                return out;
            }
        }
        damaged("Zahl");
    }
    std::string_view take(std::uint64_t size) {
        if (size > rest_.size()) {
            damaged("abgeschnitten");
        }
        const std::string_view out = rest_.substr(0, std::size_t(size));
        rest_.remove_prefix(std::size_t(size));
        return out;
    }
    std::string_view rest_;
};

using Weights = std::vector<float>;

// The weights by name, and per kind of node those of its instances in the order they
// are computed. Most names in the file are only numbers, so the order counts.
class Model {
public:
    explicit Model(const std::vector<char>& file) {
        Message model(std::string_view(file.data(), file.size()));
        while (model.next()) {
            if (model.field == 7) { // graph
                graph(model.bytes);
            }
        }
    }
    const Weights& named(const std::string& name, std::size_t size) const {
        const auto it = tensors_.find(name);
        if (it == tensors_.end() || it->second.size() != size) {
            damaged(name);
        }
        return it->second;
    }
    // Input `input` of the next `op` node (advance: go on to the one after it).
    const Weights& next(const std::string& op, std::size_t input, std::size_t size, bool advance = true) {
        const auto it = nodes_.find(op);
        std::size_t& at = used_[op];
        if (it == nodes_.end() || at >= it->second.size() || input >= it->second[at].size()) {
            damaged(op);
        }
        const Weights& out = named(it->second[at][input], size);
        at += advance ? 1 : 0;
        return out;
    }
    void finished() const {
        for (const auto& [op, nodes] : nodes_) {
            const auto it = used_.find(op);
            if (it != used_.end() && it->second != nodes.size()) {
                damaged(op + " uebrig");
            }
        }
    }

private:
    void graph(std::string_view bytes) {
        Message g(bytes);
        while (g.next()) {
            if (g.field == 1) {
                node(g.bytes);
            } else if (g.field == 5) {
                tensor(g.bytes);
            }
        }
    }
    void node(std::string_view bytes) {
        std::vector<std::string> inputs;
        std::string op;
        Message n(bytes);
        while (n.next()) {
            if (n.field == 1) {
                inputs.emplace_back(n.bytes);
            } else if (n.field == 4) {
                op = std::string(n.bytes);
            }
        }
        nodes_[op].push_back(std::move(inputs));
    }
    void tensor(std::string_view bytes) {
        std::string name;
        std::string_view raw;
        std::uint64_t type = 0;
        Message t(bytes);
        while (t.next()) {
            if (t.field == 2) {
                type = t.value;
            } else if (t.field == 8) {
                name = std::string(t.bytes);
            } else if (t.field == 9) {
                raw = t.bytes;
            }
        }
        if (type != 1) { // only float32; the rest are sizes and indices
            return;
        }
        Weights values(raw.size() / sizeof(float));
        if (!values.empty()) {
            std::memcpy(values.data(), raw.data(), values.size() * sizeof(float));
        }
        tensors_[name] = std::move(values);
    }

    std::map<std::string, Weights> tensors_;
    std::map<std::string, std::vector<std::vector<std::string>>> nodes_;
    std::map<std::string, std::size_t> used_;
};

// Batch normalisation as factor and offset per channel, to go into the convolution
// in front of it.
struct Norm {
    Weights scale;
    Weights shift;
};

Norm batchNorm(Model& model, std::size_t channels) {
    constexpr float kEpsilon = 1e-5f;
    const Weights& weight = model.next("BatchNormalization", 1, channels, false);
    const Weights& bias = model.next("BatchNormalization", 2, channels, false);
    const Weights& mean = model.next("BatchNormalization", 3, channels, false);
    const Weights& variance = model.next("BatchNormalization", 4, channels);
    Norm out;
    for (std::size_t c = 0; c < channels; ++c) {
        out.scale.push_back(weight[c] / std::sqrt(variance[c] + kEpsilon));
        out.shift.push_back(bias[c] - mean[c] * out.scale[c]);
    }
    return out;
}

// A convolution: weights[out][in * kernel + k], one bias per output channel.
struct Conv {
    std::size_t in = 0; // inputs per output channel, kernel included
    Weights weights;
    Weights bias;
    const float* row(std::size_t out) const { return weights.data() + out * in; }
};

Conv convolution(Model& model, std::size_t out, std::size_t in) {
    Conv c;
    c.in = in;
    c.weights = model.next("Conv", 1, out * in, false);
    c.bias = model.next("Conv", 2, out);
    return c;
}

// Transposed convolution: stored as [group][in][out][kernel]. Comes back in the order
// of Conv, with the batch normalisation behind it included.
Conv transposed(Model& model, std::size_t groups, std::size_t in, std::size_t out, std::size_t kernel) {
    const Weights& w = model.next("ConvTranspose", 1, groups * in * out * kernel, false);
    const Weights& b = model.next("ConvTranspose", 2, groups * out);
    const Norm norm = batchNorm(model, groups * out);
    Conv c;
    c.in = in * kernel;
    c.weights.resize(w.size());
    for (std::size_t g = 0; g < groups; ++g) {
        for (std::size_t o = 0; o < out; ++o) {
            const std::size_t channel = g * out + o;
            for (std::size_t i = 0; i < in; ++i) {
                for (std::size_t k = 0; k < kernel; ++k) {
                    c.weights[(channel * in + i) * kernel + k] = w[((g * in + i) * out + o) * kernel + k] *
                                                                 norm.scale[channel];
                }
            }
            c.bias.push_back(b[channel] * norm.scale[channel] + norm.shift[channel]);
        }
    }
    return c;
}

// -- Recurrent parts -------------------------------------------------------------

// Weights of one GRU, all as [gate * hidden + h][input], gates in the order update,
// reset, candidate. The reset gate acts after the multiplication (linear_before_reset).
struct Gru {
    Weights input;       // [3 * hidden][in]
    Weights recurrent;   // [3 * hidden][hidden]
    Weights inputBias;   // [3 * hidden]
    Weights stateBias;   // [3 * hidden]
};

// The GRU nodes of the file hold one or two directions.
std::vector<Gru> gru(Model& model, std::size_t in, std::size_t hidden, std::size_t directions) {
    const std::size_t gates = 3 * hidden;
    const Weights& w = model.next("GRU", 1, directions * gates * in, false);
    const Weights& r = model.next("GRU", 2, directions * gates * hidden, false);
    const Weights& b = model.next("GRU", 3, directions * 2 * gates);
    const auto part = [](const Weights& x, std::size_t index, std::size_t size) {
        const auto first = x.begin() + std::ptrdiff_t(index * size);
        return Weights(first, first + std::ptrdiff_t(size));
    };
    std::vector<Gru> out;
    for (std::size_t d = 0; d < directions; ++d) {
        out.push_back(
            {part(w, d, gates * in), part(r, d, gates * hidden), part(b, 2 * d, gates), part(b, 2 * d + 1, gates)});
    }
    return out;
}

// [rows][cols] to [cols][rows].
Weights turned(const Weights& w, std::size_t cols) {
    const std::size_t rows = w.size() / cols;
    Weights out(w.size());
    for (std::size_t r = 0; r < rows; ++r) {
        for (std::size_t c = 0; c < cols; ++c) {
            out[c * rows + r] = w[r * cols + c];
        }
    }
    return out;
}

// out += weights * x, weights as [x][size], size a multiple of four.
void addColumns(const float* weights, const float* x, std::size_t count, float* out, std::size_t size) {
    for (std::size_t i = 0; i < size; i += 4) {
        F4 sum = load(out + i);
        for (std::size_t c = 0; c < count; ++c) {
            sum = sum + all(x[c]) * load(weights + c * size + i);
        }
        store(out + i, sum);
    }
}

// One step of a single sequence with H hidden values. gates: input part and biases of
// update and reset, input part and its bias of the candidate; recurrent as [h][3 * H].
template <std::size_t H>
void gruStep(const float* recurrent, const float* stateBias, const float* gates, float* state) {
    std::array<float, 3 * H> sums{};
    std::copy(gates, gates + 2 * H, sums.begin());
    std::copy(stateBias, stateBias + H, sums.begin() + 2 * H);
    addColumns(recurrent, state, H, sums.data(), 3 * H);
    for (std::size_t h = 0; h < H; h += 4) {
        const F4 update = sigmoid4(load(sums.data() + h));
        const F4 reset = sigmoid4(load(sums.data() + H + h));
        const F4 candidate = tanh4(load(gates + 2 * H + h) + reset * load(sums.data() + 2 * H + h));
        const F4 before = load(state + h);
        store(state + h, candidate + update * (before - candidate));
    }
}

// -- Building blocks of the network ----------------------------------------------

constexpr std::size_t kBands = 33;  // frequencies in the middle of the network
constexpr std::size_t kMid = 65;    // after the first convolution
constexpr std::size_t kWide = 129;  // after merging the high frequencies
constexpr std::size_t kLinear = 65; // the lowest bins pass unmerged
constexpr std::size_t kHighBins = Gtcrn::kSpectrumBins - kLinear;
constexpr std::size_t kHighBands = kWide - kLinear;

using Bands = Map<kBands>;

// Temporal attention: weights each channel by its energy now and before.
class Attention {
public:
    explicit Attention(Model& model, const std::string& bias) {
        const Gru g = std::move(gru(model, kHalf, kHidden, 1).front());
        input_ = turned(g.input, kHalf);
        recurrent_ = turned(g.recurrent, kHidden);
        start_ = g.inputBias;
        for (std::size_t i = 0; i < 2 * kHidden; ++i) {
            start_[i] += g.stateBias[i];
        }
        stateBias_.assign(g.stateBias.end() - std::ptrdiff_t(kHidden), g.stateBias.end());
        out_ = model.next("MatMul", 1, kHidden * kHalf);
        outBias_ = model.named(bias, kHalf);
    }
    void apply(Map<kBands, kHalf>& x) {
        std::array<float, kHalf> energy{};
        for (std::size_t c = 0; c < kHalf; ++c) {
            const float* row = x[c].data(); // zeros behind the last band
            F4 sum = all(0.0f);
            for (std::size_t i = 0; i < lanes(kBands); i += 4) {
                sum = sum + load(row + i) * load(row + i);
            }
            std::array<float, 4> parts{};
            store(parts.data(), sum);
            energy[c] = (parts[0] + parts[1] + parts[2] + parts[3]) / float(kBands);
        }
        Weights& gates = gates_;
        gates = start_;
        addColumns(input_.data(), energy.data(), kHalf, gates.data(), 3 * kHidden);
        gruStep<kHidden>(recurrent_.data(), stateBias_.data(), gates.data(), state_.data());
        std::array<float, kHalf> gain{};
        std::copy(outBias_.begin(), outBias_.end(), gain.begin());
        addColumns(out_.data(), state_.data(), kHidden, gain.data(), kHalf);
        for (std::size_t c = 0; c < kHalf; c += 4) {
            store(gain.data() + c, sigmoid4(load(gain.data() + c)));
        }
        for (std::size_t c = 0; c < kHalf; ++c) {
            float* row = x[c].data();
            for (std::size_t i = 0; i < lanes(kBands); i += 4) {
                store(row + i, load(row + i) * all(gain[c]));
            }
        }
    }
    void reset() { state_.fill(0.0f); }

private:
    static constexpr std::size_t kHidden = 16;
    Weights input_;
    Weights recurrent_;
    Weights start_;
    Weights stateBias_;
    Weights out_;
    Weights outBias_;
    Weights gates_;
    std::array<float, kHidden> state_{};
};

// Grouped temporal convolution: half of the channels runs through three convolutions
// (the middle one also over time) and the attention, the other half passes; then both
// are interleaved.
class TimeBlock {
public:
    TimeBlock(Model& model, bool decoder, std::size_t dilation, const std::string& bias) : dilation_(dilation) {
        if (decoder) {
            first_ = transposed(model, 1, 3 * kHalf, kChannels, 1);
        } else {
            first_ = convolution(model, kChannels, 3 * kHalf);
        }
        firstSlope_ = model.next("PRelu", 1, 1)[0];
        if (decoder) {
            depth_ = transposed(model, kChannels, 1, 1, 9);
            // Transposed, the kernel runs backwards over time and frequency.
            for (std::size_t c = 0; c < kChannels; ++c) {
                std::reverse(depth_.weights.begin() + std::ptrdiff_t(9 * c),
                             depth_.weights.begin() + std::ptrdiff_t(9 * (c + 1)));
            }
        } else {
            depth_ = convolution(model, kChannels, 9);
        }
        depthSlope_ = model.next("PRelu", 1, 1)[0];
        last_ = decoder ? transposed(model, 1, kChannels, kHalf, 1) : convolution(model, kHalf, kChannels);
        attention_ = std::make_unique<Attention>(model, bias);
        history_.resize(2 * dilation + 1);
    }

    void apply(Bands& x) {
        Bands& now = history_[at_];
        std::array<Tap, 3 * kHalf> taps{};
        for (std::size_t o = 0; o < kChannels; ++o) {
            const float* w = first_.row(o);
            for (std::size_t c = 0; c < kHalf; ++c) {
                for (std::size_t k = 0; k < 3; ++k) { // each band with its two neighbours
                    taps[3 * c + k] = {x[c].data() + k - 1, w[3 * c + k]};
                }
            }
            mix(taps.data(), taps.size(), first_.bias[o], now[o]);
            prelu(now[o], firstSlope_);
        }
        const std::size_t size = history_.size();
        const Bands* times[3] = {&history_[(at_ + 1) % size], &history_[(at_ + 1 + dilation_) % size], &now};
        at_ = (at_ + 1) % size;
        for (std::size_t c = 0; c < kChannels; ++c) {
            const float* w = depth_.row(c);
            for (std::size_t t = 0; t < 3; ++t) {
                for (std::size_t k = 0; k < 3; ++k) {
                    taps[3 * t + k] = {(*times[t])[c].data() + k - 1, w[3 * t + k]};
                }
            }
            mix(taps.data(), 9, depth_.bias[c], deep_[c]);
            prelu(deep_[c], depthSlope_);
        }
        for (std::size_t o = 0; o < kHalf; ++o) {
            for (std::size_t c = 0; c < kChannels; ++c) {
                taps[c] = {deep_[c].data(), last_.row(o)[c]};
            }
            mix(taps.data(), kChannels, last_.bias[o], out_[o]);
        }
        attention_->apply(out_);
        Map<kBands, kHalf> passed;
        std::copy(x.begin() + kHalf, x.end(), passed.begin());
        for (std::size_t c = 0; c < kHalf; ++c) {
            x[2 * c] = out_[c];
            x[2 * c + 1] = passed[c];
        }
    }
    void reset() {
        std::fill(history_.begin(), history_.end(), Bands{});
        at_ = 0;
        attention_->reset();
    }

private:
    std::size_t dilation_;
    Conv first_;
    Conv depth_;
    Conv last_;
    float firstSlope_ = 0.0f;
    float depthSlope_ = 0.0f;
    std::unique_ptr<Attention> attention_;
    std::vector<Bands> history_; // ring over time, at_ is the slot for now
    std::size_t at_ = 0;
    Bands deep_{};
    Map<kBands, kHalf> out_{};
};

// Dual-path recurrence: first along frequency in both directions, then along time per
// frequency; each with a matrix, layer normalisation and the input added.
class DualPath {
public:
    DualPath(Model& model, const std::string& name) {
        for (std::size_t g = 0; g < 2; ++g) {
            for (const Gru& one : gru(model, kHalf, kNarrow, 2)) {
                Along a;
                a.input = one.input;
                a.start = one.inputBias;
                for (std::size_t i = 0; i < 2 * kNarrow; ++i) {
                    a.start[i] += one.stateBias[i];
                }
                a.recurrent = turned(one.recurrent, kNarrow);
                a.stateBias.assign(one.stateBias.end() - std::ptrdiff_t(kNarrow), one.stateBias.end());
                along_.push_back(std::move(a));
            }
        }
        intra_ = Finish(model, name + ".intra");
        for (std::size_t g = 0; g < 2; ++g) {
            over_.push_back(std::move(gru(model, kHalf, kHalf, 1).front()));
        }
        inter_ = Finish(model, name + ".inter");
    }

    void apply(Bands& x) {
        frequency(x);
        intra_.apply(hidden_, x);
        time(x);
        inter_.apply(state_, x);
    }
    void reset() { state_ = Bands{}; }

private:
    static constexpr std::size_t kNarrow = 4; // hidden values per direction and half
    struct Along {
        Weights input;
        Weights start;
        Weights recurrent;
        Weights stateBias;
    };
    // Matrix, layer normalisation, residual.
    struct Finish {
        Finish() = default;
        Finish(Model& model, const std::string& name) {
            matrix = turned(model.next("MatMul", 1, kChannels * kChannels), kChannels);
            bias = model.named(name + "_fc.bias", kChannels);
            const Weights& w = model.named(name + "_ln.weight", kBands * kChannels);
            const Weights& b = model.named(name + "_ln.bias", kBands * kChannels);
            for (std::size_t c = 0; c < kChannels; ++c) {
                for (std::size_t f = 0; f < kBands; ++f) {
                    scale[c].data()[f] = w[f * kChannels + c];
                    shift[c].data()[f] = b[f * kChannels + c];
                }
            }
        }
        void apply(const Bands& in, Bands& x) {
            std::array<Tap, kChannels> taps{};
            double sum = 0.0;
            double squares = 0.0;
            for (std::size_t o = 0; o < kChannels; ++o) {
                for (std::size_t c = 0; c < kChannels; ++c) {
                    taps[c] = {in[c].data(), matrix[o * kChannels + c]};
                }
                mix(taps.data(), kChannels, bias[o], mixed[o]);
                const float* row = mixed[o].data();
                for (std::size_t f = 0; f < kBands; ++f) {
                    sum += double(row[f]);
                    squares += double(row[f]) * double(row[f]);
                }
            }
            constexpr double kCount = double(kBands * kChannels);
            const double mean = sum / kCount;
            const double variance = std::max(0.0, squares / kCount - mean * mean);
            const F4 middle = all(float(mean));
            const F4 factor = all(float(1.0 / std::sqrt(variance + 1e-8)));
            for (std::size_t c = 0; c < kChannels; ++c) {
                float* out = x[c].data();
                for (std::size_t i = 0; i < lanes(kBands); i += 4) {
                    const F4 normal = (load(mixed[c].data() + i) - middle) * factor;
                    store(out + i, load(out + i) + normal * load(scale[c].data() + i) + load(shift[c].data() + i));
                }
                x[c].clean();
            }
        }
        Weights matrix;
        Weights bias;
        Bands scale{};
        Bands shift{};
        Bands mixed{};
    };

    void frequency(const Bands& x) {
        std::array<Tap, kHalf> taps{};
        for (std::size_t run = 0; run < along_.size(); ++run) {
            const Along& a = along_[run];
            const std::size_t half = run / 2;
            const bool backwards = run % 2 == 1;
            // The input part of all gates at once over all frequencies ...
            std::array<std::array<float, 3 * kNarrow>, lanes(kBands)> gates;
            for (std::size_t g = 0; g < 3 * kNarrow; ++g) {
                for (std::size_t c = 0; c < kHalf; ++c) {
                    taps[c] = {x[half * kHalf + c].data(), a.input[g * kHalf + c]};
                }
                std::array<float, lanes(kBands)> row;
                mix(taps.data(), kHalf, a.start[g], row.data(), row.size());
                for (std::size_t f = 0; f < kBands; ++f) {
                    gates[f][g] = row[f];
                }
            }
            // ... then the recurrence from one frequency to the next.
            std::array<float, kNarrow> state{};
            for (std::size_t i = 0; i < kBands; ++i) {
                const std::size_t f = backwards ? kBands - 1 - i : i;
                gruStep<kNarrow>(a.recurrent.data(), a.stateBias.data(), gates[f].data(), state.data());
                for (std::size_t h = 0; h < kNarrow; ++h) {
                    hidden_[run * kNarrow + h].data()[f] = state[h];
                }
            }
        }
    }

    void time(const Bands& x) {
        std::array<Tap, 2 * kHalf> taps{};
        for (std::size_t half = 0; half < 2; ++half) {
            const Gru& g = over_[half];
            Row<kBands>* state = state_.data() + half * kHalf;
            const auto fill = [&](std::size_t gate, bool input, std::size_t at) {
                for (std::size_t c = 0; c < kHalf; ++c) {
                    taps[at + c] = input ? Tap{x[half * kHalf + c].data(), g.input[gate * kHalf + c]}
                                         : Tap{state[c].data(), g.recurrent[gate * kHalf + c]};
                }
            };
            Map<kBands, 2 * kHalf> gates;
            for (std::size_t i = 0; i < 2 * kHalf; ++i) { // update, reset
                fill(i, true, 0);
                fill(i, false, kHalf);
                mix(taps.data(), 2 * kHalf, g.inputBias[i] + g.stateBias[i], gates[i]);
            }
            Map<kBands, kHalf> next;
            for (std::size_t h = 0; h < kHalf; ++h) {
                const std::size_t gate = 2 * kHalf + h;
                Row<kBands> before;
                fill(gate, false, 0);
                mix(taps.data(), kHalf, g.stateBias[gate], before);
                fill(gate, true, 0);
                mix(taps.data(), kHalf, g.inputBias[gate], next[h]);
                for (std::size_t i = 0; i < lanes(kBands); i += 4) {
                    const F4 update = sigmoid4(load(gates[h].data() + i));
                    const F4 reset = sigmoid4(load(gates[kHalf + h].data() + i));
                    const F4 candidate = tanh4(load(next[h].data() + i) + reset * load(before.data() + i));
                    store(next[h].data() + i, candidate + update * (load(state[h].data() + i) - candidate));
                }
                next[h].clean();
            }
            std::copy(next.begin(), next.end(), state);
        }
    }

    std::vector<Along> along_; // first half forwards, backwards, second half likewise
    std::vector<Gru> over_;    // one per half
    Finish intra_;
    Finish inter_;
    Bands hidden_{};
    Bands state_{}; // hidden values along time, kept from step to step
};

// One entry of the sparse matrices that merge and split the high frequencies.
struct Entry {
    std::size_t from;
    std::size_t to;
    float weight;
};

std::vector<Entry> sparse(const Weights& w, std::size_t cols) {
    std::vector<Entry> out;
    for (std::size_t i = 0; i < w.size(); ++i) {
        if (w[i] != 0.0f) {
            out.push_back({i / cols, i % cols, w[i]});
        }
    }
    return out;
}

template <std::size_t N, std::size_t C>
void add(Map<N, C>& x, const Map<N, C>& y) {
    for (std::size_t c = 0; c < C; ++c) {
        for (std::size_t i = 0; i < lanes(N); i += 4) {
            store(x[c].data() + i, load(x[c].data() + i) + load(y[c].data() + i));
        }
    }
}

// Even and odd values of a row, for convolutions with a step of two.
template <std::size_t N>
struct Split {
    Row<(N + 1) / 2> even;
    Row<(N + 1) / 2> odd;
    void set(const Row<N>& x) {
        for (std::size_t i = 0; i < (N + 1) / 2; ++i) {
            even.data()[i] = x.data()[2 * i];
            odd.data()[i] = x.data()[2 * i + 1]; // the last one reads the zero behind the row
        }
    }
};

} // namespace

// -- The network -----------------------------------------------------------------

struct Gtcrn::Net {
    explicit Net(const std::vector<char>& file) : Net(Model(file)) {}

    explicit Net(Model model)
        : merge(sparse(model.next("MatMul", 1, kHighBins * kHighBands), kHighBands)),
          enter(convolution(model, kChannels, 9 * 5)), enterSlope(model.next("PRelu", 1, 1)[0]),
          shrink(convolution(model, kChannels, kHalf * 5)), shrinkSlope(model.next("PRelu", 1, 1)[0]) {
        const std::size_t dilations[3] = {1, 2, 5};
        for (std::size_t i = 0; i < 3; ++i) {
            encoder.push_back(std::make_unique<TimeBlock>(
                model, false, dilations[i], "encoder.en_convs." + std::to_string(i + 2) + ".tra.att_fc.bias"));
        }
        first = std::make_unique<DualPath>(model, "dpgrnn1");
        second = std::make_unique<DualPath>(model, "dpgrnn2");
        for (std::size_t i = 0; i < 3; ++i) {
            decoder.push_back(std::make_unique<TimeBlock>(
                model, true, dilations[2 - i], "decoder.de_convs." + std::to_string(i) + ".tra.att_fc.bias"));
        }
        grow = transposed(model, 2, kHalf, kHalf, 5);
        growSlope = model.next("PRelu", 1, 1)[0];
        leave = transposed(model, 1, kChannels, 2, 5);
        split = sparse(model.next("MatMul", 1, kHighBands * kHighBins), kHighBins);
        model.finished();
    }

    void step(const float* in, float* out) {
        encode(in);
        first->apply(x);
        second->apply(x);
        for (std::size_t i = 0; i < 3; ++i) {
            add(x, skips[2 - i]);
            decoder[i]->apply(x);
        }
        decode();
        apply(in, out);
    }

    void encode(const float* in) {
        std::array<std::array<float, kSpectrumBins>, 3> parts; // magnitude, real, imaginary
        for (std::size_t k = 0; k < kSpectrumBins; ++k) {
            const float re = in[2 * k];
            const float im = in[2 * k + 1];
            parts[0][k] = std::sqrt(re * re + im * im + 1e-12f);
            parts[1][k] = re;
            parts[2][k] = im;
        }
        // Each part comes three times, shifted by -1, 0 and 1 in frequency.
        std::array<Split<kWide>, 9> shifted;
        for (std::size_t p = 0; p < 3; ++p) {
            Row<kWide> wide;
            std::copy_n(parts[p].begin(), kLinear, wide.data());
            for (const Entry& e : merge) {
                wide.data()[kLinear + e.to] += parts[p][kLinear + e.from] * e.weight;
            }
            for (std::size_t s = 0; s < 3; ++s) {
                Row<kWide> row;
                std::copy_n(wide.data() + s - 1, kWide, row.data());
                shifted[3 * p + s].set(row);
            }
        }
        std::array<Tap, 9 * 5> taps{};
        for (std::size_t o = 0; o < kChannels; ++o) {
            for (std::size_t i = 0; i < 9; ++i) {
                halfStep(shifted[i], enter.row(o) + 5 * i, taps.data() + 5 * i);
            }
            mix(taps.data(), taps.size(), enter.bias[o], entered[o]);
            prelu(entered[o], enterSlope);
        }
        std::array<Split<kMid>, kChannels> halves;
        for (std::size_t c = 0; c < kChannels; ++c) {
            halves[c].set(entered[c]);
        }
        for (std::size_t o = 0; o < kChannels; ++o) {
            for (std::size_t i = 0; i < kHalf; ++i) {
                halfStep(halves[o / kHalf * kHalf + i], shrink.row(o) + 5 * i, taps.data() + 5 * i);
            }
            mix(taps.data(), kHalf * 5, shrink.bias[o], x[o]);
            prelu(x[o], shrinkSlope);
        }
        shrunk = x;
        for (std::size_t i = 0; i < 3; ++i) {
            encoder[i]->apply(x);
            skips[i] = x;
        }
    }

    // The five taps around 2 * o: o - 1, o and o + 1 of the even, o - 1 and o of the odd values.
    template <std::size_t N>
    static void halfStep(const Split<N>& s, const float* w, Tap* taps) {
        taps[0] = {s.even.data() - 1, w[0]};
        taps[1] = {s.odd.data() - 1, w[1]};
        taps[2] = {s.even.data(), w[2]};
        taps[3] = {s.odd.data(), w[3]};
        taps[4] = {s.even.data() + 1, w[4]};
    }

    // Transposed convolution with a step of two: 2 * i + k - 2 receives in[i] * w[k].
    template <std::size_t N, std::size_t C>
    static void doubled(const Row<N>* in, std::size_t count, const Conv& conv, std::size_t channel, Row<2 * N - 1>& out,
                        std::array<Tap, C>& taps) {
        const float* w = conv.row(channel);
        Row<N> even;
        Row<N> odd;
        for (std::size_t i = 0; i < count; ++i) {
            taps[3 * i] = {in[i].data() + 1, w[5 * i]};
            taps[3 * i + 1] = {in[i].data(), w[5 * i + 2]};
            taps[3 * i + 2] = {in[i].data() - 1, w[5 * i + 4]};
        }
        mix(taps.data(), 3 * count, conv.bias[channel], even);
        for (std::size_t i = 0; i < count; ++i) {
            taps[2 * i] = {in[i].data() + 1, w[5 * i + 1]};
            taps[2 * i + 1] = {in[i].data(), w[5 * i + 3]};
        }
        mix(taps.data(), 2 * count, conv.bias[channel], odd);
        for (std::size_t i = 0; i < N; ++i) {
            out.data()[2 * i] = even.data()[i];
            if (i + 1 < N) {
                out.data()[2 * i + 1] = odd.data()[i];
            }
        }
    }

    void decode() {
        add(x, shrunk);
        std::array<Tap, 3 * kChannels> taps{};
        Map<kMid> wide;
        for (std::size_t o = 0; o < kChannels; ++o) {
            doubled(x.data() + o / kHalf * kHalf, kHalf, grow, o, wide[o], taps);
            prelu(wide[o], growSlope);
        }
        add(wide, entered);
        for (std::size_t o = 0; o < 2; ++o) {
            doubled(wide.data(), kChannels, leave, o, mask[o], taps);
            for (std::size_t i = 0; i < lanes(kWide); i += 4) {
                store(mask[o].data() + i, tanh4(load(mask[o].data() + i)));
            }
        }
    }

    // The mask is a complex factor per bin.
    void apply(const float* in, float* out) {
        std::array<std::array<float, kSpectrumBins>, 2> full{};
        for (std::size_t o = 0; o < 2; ++o) {
            std::copy_n(mask[o].data(), kLinear, full[o].begin());
            for (const Entry& e : split) {
                full[o][kLinear + e.to] += mask[o].data()[kLinear + e.from] * e.weight;
            }
        }
        for (std::size_t k = 0; k < kSpectrumBins; ++k) {
            const float re = in[2 * k];
            const float im = in[2 * k + 1];
            out[2 * k] = re * full[0][k] - im * full[1][k];
            out[2 * k + 1] = im * full[0][k] + re * full[1][k];
        }
    }

    std::vector<Entry> merge;
    Conv enter;
    float enterSlope;
    Conv shrink;
    float shrinkSlope;
    std::vector<std::unique_ptr<TimeBlock>> encoder;
    std::unique_ptr<DualPath> first;
    std::unique_ptr<DualPath> second;
    std::vector<std::unique_ptr<TimeBlock>> decoder;
    Conv grow;
    float growSlope = 0.0f;
    Conv leave;
    std::vector<Entry> split;

    // Values on their way through the network.
    Bands x{};
    Map<kMid> entered{};
    Bands shrunk{};
    std::array<Bands, 3> skips{};
    std::array<Row<kWide>, 2> mask{};
};

Gtcrn::Gtcrn(const std::vector<char>& model) : net_(std::make_unique<Net>(model)) {}

Gtcrn::~Gtcrn() = default;

void Gtcrn::step(const float* in, float* out) {
    net_->step(in, out);
}

void Gtcrn::reset() {
    for (auto* blocks : {&net_->encoder, &net_->decoder}) {
        for (auto& block : *blocks) {
            block->reset();
        }
    }
    net_->first->reset();
    net_->second->reset();
}

} // namespace styxmtr::dsp::mic_nr
