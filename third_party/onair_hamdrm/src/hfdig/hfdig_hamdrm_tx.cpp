// HamDRM transmitter. StyXmtr: made from OnAir's test transmitter (hfdig_hamdrm_gen.cpp, same commit): the modulator is unchanged, but
// it builds exactly one transmission instead of an endless signal and returns the analytic signal (the audio is its real part), sends the segments in the order QSSTV sends them (the header and the
// last segment again and again, so that a receiver that comes late knows the size), can send chosen segments only, and has the
// Reed-Solomon coder that OnAir has no need for.
#include "dect2/hfdig/hfdig_hamdrm_tx.h"
#include "dect2/drm/drm_fft.h"
#include "hfdig_hamdrm_int.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <deque>

namespace dect2 {

using namespace hamdrm;

namespace {

constexpr int kRunIn = 24, kRunOut = 10;    // QSSTV's RUNINLEN and RUNOUTLEN
constexpr int kHeaderEvery = 50, kHeaderEveryResend = 30;

HamdrmTxFormat valid(HamdrmTxFormat f) {
    f.mode = std::clamp(f.mode, 0, 2); f.occ = std::clamp(f.occ, 0, 1); f.qam = std::clamp(f.qam, 0, 2); f.prot = std::clamp(f.prot, 0, 1);
    return f;
}
drm::MlcCode codeOf(const HamdrmTxFormat& f) {
    return drm::MlcCode(mscParams(f.qam, f.prot, (int)layoutOf(f.mode, f.occ).msc.size()));
}

// what goes out, one entry per frame: -1 the header, otherwise the number of a body segment
std::vector<int> order(int segments, const std::vector<int>& only) {
    std::vector<int> o;
    auto announce = [&] { o.push_back(-1); o.push_back(segments - 1); };
    auto run = [&](int length) {
        for (int n = 0; n < length;) {
            announce(); n++;
            for (int i = 0; i < segments && n < length; i++, n++) o.push_back(i);
        }
    };
    run(kRunIn);
    if (only.empty()) {
        for (int i = 0; i < segments; i++) { if (i % kHeaderEvery == 0) announce(); o.push_back(i); }
    } else {
        int n = 0;
        for (int i : only) if (i >= 0 && i < segments) { if (n++ % kHeaderEveryResend == 0) announce(); o.push_back(i); }
    }
    run(kRunOut);
    return o;
}

class Modulator {
public:
    Modulator(const HamdrmTxFormat& f, const std::string& callsign)
        : f_(f), call_(callsign), L_(layoutOf(f.mode, f.occ)), fft_(L_.g.tu), code_(codeOf(f)) {
        amp_ = (float)(0.35 * std::sqrt(2.0 / (L_.g.kmax - L_.g.kmin + 1)));
    }
    int packetBytes() const { return code_.infoBits() / 8; }

    // one transmission frame of 400 ms at 12 kHz
    void frame(const std::vector<uint8_t>& packet, std::vector<std::complex<float>>& out) {
        const Geometry& g = L_.g;
        const int W = g.kmax - g.kmin + 1;
        std::vector<cf32> cells(L_.pilot);
        auto at = [&](int s, int k) -> cf32& { return cells[(size_t)s * W + (k - g.kmin)]; };
        // FAC
        Fac f;
        f.frame = (int)(count_++ % 3); f.occ = f_.occ; f.qam = f_.qam; f.prot = f_.prot;
        for (int i = 0; i < 3; i++) { const size_t j = (size_t)(f.frame * 3 + i); f.call[i] = j < call_.size() ? call_[j] : 0; }
        uint8_t fb[kFacBits];
        facBits(f, fb);
        scramble(fb, kFacBits);
        std::vector<cf32> fc(kFacCells);
        facCode().encode(fb, fc.data());
        for (int i = 0; i < kFacCells; i++) at(L_.fac[(size_t)i].first, L_.fac[(size_t)i].second) = fc[(size_t)i];
        // the packet, then the cell interleaver over the last kLongDepth frames
        std::vector<uint8_t> u((size_t)code_.infoBits(), 0);
        for (size_t i = 0; i < packet.size() * 8; i++) u[i] = (uint8_t)((packet[i / 8] >> (7 - i % 8)) & 1);
        scramble(u.data(), u.size());
        const int N = (int)L_.msc.size();
        std::vector<cf32> coded((size_t)N);
        code_.encode(u.data(), coded.data());
        history_.push_front(std::move(coded));
        if (history_.size() > (size_t)kLongDepth) history_.pop_back();
        const auto& perm = drm::interleavePerm(N, 5);
        for (int i = 0; i < N; i++) {
            const size_t d = (size_t)(i % kLongDepth);
            at(L_.msc[(size_t)i].first, L_.msc[(size_t)i].second) = d < history_.size() ? history_[d][(size_t)perm[(size_t)i]] : cf32(0, 0);
        }
        // OFDM on the audio carriers, continuous in time
        std::vector<cf32> x((size_t)g.tu);
        const double w = 2 * hfdig::kPi * kCarrier0Hz / kRate;
        for (int s = 0; s < g.ns; s++) {
            std::fill(x.begin(), x.end(), cf32(0, 0));
            for (int k = g.kmin; k <= g.kmax; k++) x[(size_t)k] = at(s, k);
            fft_.inverse(x.data());
            for (int i = 0; i < g.len(); i++) {
                const cf32 v = x[(size_t)((i - g.tg + g.tu) % g.tu)];
                const double ph = std::fmod(w * (double)(n12_++), 2 * hfdig::kPi);
                out.emplace_back(amp_ * (float)(v.real() * std::cos(ph) - v.imag() * std::sin(ph)), amp_ * (float)(v.real() * std::sin(ph) + v.imag() * std::cos(ph)));
            }
        }
    }

private:
    HamdrmTxFormat f_;
    std::string call_;
    const Layout& L_;
    drm::DrmFft fft_;
    drm::MlcCode code_;
    float amp_ = 0;
    std::deque<std::vector<cf32>> history_;
    uint32_t count_ = 0;
    int64_t n12_ = 0;
};

} // namespace

int hamdrmTxSegmentBytes(const HamdrmTxFormat& format) {
    // a body segment and its data group are one packet: 3 bytes of packet, 11 of data group
    return codeOf(valid(format)).infoBits() / 8 - 14;
}

int hamdrmTxSegments(const HamdrmTxFormat& format, size_t bytes) {
    const size_t s = (size_t)hamdrmTxSegmentBytes(format);
    return (int)((bytes + s - 1) / s);
}

int hamdrmTxFrames(const HamdrmTxFormat& format, size_t bytes, size_t nameBytes, const std::vector<int>& only) {
    const int n = hamdrmTxSegments(format, bytes);
    if (n <= 0) return 0;
    const std::vector<int> o = order(n, only);
    // a header too long for one packet takes several
    const size_t room = (size_t)hamdrmTxSegmentBytes(format) + 11, header = 11 + 17 + std::min<size_t>(nameBytes, 80);
    const int per = header == room ? 1 : (int)((header + room - 1) / room);
    return (int)o.size() + (per - 1) * (int)std::count(o.begin(), o.end(), -1);
}

uint16_t hamdrmTxTransportId(const std::string& name) {
    const std::string n = name.substr(0, 80);
    uint8_t x = 0, a = 0;
    for (size_t k = 0; k < n.size(); k++) { x ^= (uint8_t)n[k]; a = (uint8_t)(a + (uint8_t)n[k]); a ^= (uint8_t)k; }
    const unsigned id = 256u * a + x;
    return (uint16_t)(id <= 2 ? id + n.size() : id);
}

std::vector<std::complex<float>> hamdrmTransmission(const HamdrmTxFormat& format, const std::string& name, const std::string& callsign, uint16_t transportId,
                                      const std::vector<uint8_t>& file, const std::vector<int>& only) {
    const HamdrmTxFormat f = valid(format);
    Modulator mod(f, callsign);
    const int bytes = mod.packetBytes(), segBytes = bytes - 14, n = hamdrmTxSegments(f, file.size());
    std::vector<std::complex<float>> out;
    if (n <= 0) return out;
    const std::vector<uint8_t> header = headerData(file.size(), name);
    int headers = 0, bodies = 0, packets = 0;
    for (int which : order(n, only)) {
        Group g;
        g.tid = transportId;
        if (which < 0) {
            g.type = kGroupHeader; g.last = true; g.data = header;
        } else {
            g.type = kGroupBody; g.seg = which; g.last = which == n - 1;
            const size_t a = (size_t)which * (size_t)segBytes, e = std::min(file.size(), a + (size_t)segBytes);
            g.data.assign(file.begin() + (std::ptrdiff_t)a, file.begin() + (std::ptrdiff_t)e);
        }
        const std::vector<uint8_t> d = packGroup(g, which < 0 ? headers++ : bodies++);
        const size_t room = (size_t)bytes - 3;
        for (size_t a = 0; a < d.size();) {
            size_t m = std::min(room, d.size() - a);
            if (m < room) m = std::min(m, room - 1);   // the length byte of a padded packet takes one place
            mod.frame(makePacket(d.data() + a, m, a == 0, a + m == d.size(), packets++, bytes), out);
            a += m;
        }
    }
    return out;
}

std::vector<uint8_t> hamdrmRsEncode(const std::vector<uint8_t>& file, const std::string& extension, int dataBytes) {
    const size_t k = (size_t)dataBytes, R = 255 - k, blocks = (file.size() + 7 + k - 1) / k;
    std::vector<uint8_t> data = {(uint8_t)(k - file.size() % k), (uint8_t)blocks, (uint8_t)(blocks >> 8), 0, 0, 0, 0};
    for (size_t i = 0; i < 3 && i < extension.size(); i++) data[3 + i] = (uint8_t)extension[i];
    data.insert(data.end(), file.begin(), file.end());
    data.resize(blocks * k, 0);

    // GF(256) and the generator with the roots alpha^1 .. alpha^R, as rsDecodeBlock() expects them; the parity stands behind the data
    std::array<uint8_t, 512> ex{};
    std::array<int, 256> lg{};
    for (int i = 0, x = 1; i < 255; i++) { ex[(size_t)i] = ex[(size_t)i + 255] = (uint8_t)x; lg[(size_t)x] = i; x <<= 1; if (x & 0x100) x ^= 0x11D; }
    auto mul = [&](uint8_t a, uint8_t b) { return a && b ? ex[(size_t)(lg[a] + lg[b])] : (uint8_t)0; };
    // the code word is c[0..254] with c[j] at x^j and the data in c[0..k-1]: solve for c[k..254] by dividing in 1/x, where the data is on top
    std::vector<uint8_t> gen(R + 1, 0);
    gen[0] = 1;
    for (size_t r = 1; r <= R; r++) {
        const uint8_t root = ex[(255 - r) % 255];   // 1 / alpha^r
        for (size_t i = r; i > 0; i--) gen[i] = (uint8_t)(gen[i] ^ mul(gen[i - 1], root));
    }
    std::vector<uint8_t> out(blocks * 255);
    std::vector<uint8_t> rem(R);
    for (size_t b = 0; b < blocks; b++) {
        const uint8_t* m = &data[b * k];
        std::fill(rem.begin(), rem.end(), (uint8_t)0);
        for (size_t j = 0; j < k; j++) {
            const uint8_t top = (uint8_t)(m[j] ^ rem[0]);
            for (size_t i = 0; i + 1 < R; i++) rem[i] = (uint8_t)(rem[i + 1] ^ mul(top, gen[i + 1]));
            rem[R - 1] = mul(top, gen[R]);
        }
        for (size_t j = 0; j < 255; j++) out[j * blocks + b] = j < k ? m[j] : rem[j - k];
    }
    return out;
}

} // namespace dect2
