#include "core/ed25519.h"

#include <QByteArray>
#include <QCryptographicHash>

#include <array>

namespace styxmtr::ed25519 {

namespace {

using i64 = std::int64_t;
using u8 = std::uint8_t;
using Gf = std::array<i64, 16>;
using Point = std::array<Gf, 4>;

const Gf kZero{};
const Gf kOne{1};

void carry(Gf& o) {
    for (int i = 0; i < 16; ++i) {
        o[std::size_t(i)] += (i64(1) << 16);
        const i64 c = o[std::size_t(i)] >> 16;
        o[std::size_t((i + 1) * (i < 15))] += c - 1 + 37 * (c - 1) * (i == 15);
        o[std::size_t(i)] -= c * (i64(1) << 16);
    }
}

void select(Gf& p, Gf& q, int b) {
    const i64 c = ~(i64(b) - 1);
    for (std::size_t i = 0; i < 16; ++i) {
        const i64 t = c & (p[i] ^ q[i]);
        p[i] ^= t;
        q[i] ^= t;
    }
}

void pack25519(u8* o, const Gf& n) {
    Gf t = n;
    Gf m{};
    carry(t);
    carry(t);
    carry(t);
    for (int j = 0; j < 2; ++j) {
        m[0] = t[0] - 0xffed;
        for (std::size_t i = 1; i < 15; ++i) {
            m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
            m[i - 1] &= 0xffff;
        }
        m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
        const int b = int((m[15] >> 16) & 1);
        m[14] &= 0xffff;
        select(t, m, 1 - b);
    }
    for (std::size_t i = 0; i < 16; ++i) {
        o[2 * i] = u8(t[i] & 0xff);
        o[2 * i + 1] = u8((t[i] >> 8) & 0xff);
    }
}

bool equalBytes(const u8* a, const u8* b, std::size_t n) {
    unsigned d = 0;
    for (std::size_t i = 0; i < n; ++i) {
        d |= unsigned(a[i] ^ b[i]);
    }
    return d == 0;
}

bool differ(const Gf& a, const Gf& b) {
    u8 c[32];
    u8 d[32];
    pack25519(c, a);
    pack25519(d, b);
    return !equalBytes(c, d, 32);
}

u8 parity(const Gf& a) {
    u8 d[32];
    pack25519(d, a);
    return d[0] & 1;
}

void unpack25519(Gf& o, const u8* n) {
    for (std::size_t i = 0; i < 16; ++i) {
        o[i] = i64(n[2 * i]) + (i64(n[2 * i + 1]) << 8);
    }
    o[15] &= 0x7fff;
}

void add(Gf& o, const Gf& a, const Gf& b) {
    for (std::size_t i = 0; i < 16; ++i) {
        o[i] = a[i] + b[i];
    }
}

void sub(Gf& o, const Gf& a, const Gf& b) {
    for (std::size_t i = 0; i < 16; ++i) {
        o[i] = a[i] - b[i];
    }
}

void mul(Gf& o, const Gf& a, const Gf& b) {
    std::array<i64, 31> t{};
    for (std::size_t i = 0; i < 16; ++i) {
        for (std::size_t j = 0; j < 16; ++j) {
            t[i + j] += a[i] * b[j];
        }
    }
    for (std::size_t i = 0; i < 15; ++i) {
        t[i] += 38 * t[i + 16];
    }
    for (std::size_t i = 0; i < 16; ++i) {
        o[i] = t[i];
    }
    carry(o);
    carry(o);
}

void square(Gf& o, const Gf& a) {
    mul(o, a, a);
}

void invert(Gf& o, const Gf& in) {
    Gf c = in;
    for (int a = 253; a >= 0; --a) {
        square(c, c);
        if (a != 2 && a != 4) {
            mul(c, c, in);
        }
    }
    o = c;
}

void pow2523(Gf& o, const Gf& in) {
    Gf c = in;
    for (int a = 250; a >= 0; --a) {
        square(c, c);
        if (a != 1) {
            mul(c, c, in);
        }
    }
    o = c;
}

Gf small(i64 v) {
    Gf g{};
    g[0] = v;
    return g;
}

// The curve constants, computed: d = -121665/121666, 2d,
// sqrt(-1) = 2^((p-1)/4) and the base point (y = 4/5, x even).
struct Curve {
    Gf d, d2, sqrtm1, bx, by;
    Curve() {
        Gf inv{};
        invert(inv, small(121666));
        Gf minus{};
        sub(minus, kZero, small(121665));
        mul(d, minus, inv);
        carry(d);
        add(d2, d, d);
        // 2^(2^253 - 5): bits 252..3 set, bit 2 not, bits 1 and 0 set.
        Gf c = kOne;
        const Gf two = small(2);
        for (int bit = 252; bit >= 0; --bit) {
            square(c, c);
            if (bit >= 3 || bit == 1 || bit == 0) {
                mul(c, c, two);
            }
        }
        sqrtm1 = c;
        Gf inv5{};
        invert(inv5, small(5));
        mul(by, small(4), inv5);
        // x from y: x^2 = (y^2 - 1) / (d y^2 + 1)
        Gf y2{}, num{}, den{}, t{}, den2{}, den4{}, den6{}, chk{};
        square(y2, by);
        sub(num, y2, kOne);
        mul(den, y2, d);
        add(den, den, kOne);
        square(den2, den);
        square(den4, den2);
        mul(den6, den4, den2);
        mul(t, den6, num);
        mul(t, t, den);
        pow2523(t, t);
        mul(t, t, num);
        mul(t, t, den);
        mul(t, t, den);
        mul(bx, t, den);
        square(chk, bx);
        mul(chk, chk, den);
        if (differ(chk, num)) {
            mul(bx, bx, sqrtm1);
        }
        if (parity(bx) != 0) {
            sub(bx, kZero, bx);
        }
    }
};

const Curve& curve() {
    static const Curve c;
    return c;
}

void addPoints(Point& p, const Point& q) {
    const Curve& k = curve();
    Gf a{}, b{}, c{}, d{}, t{}, e{}, f{}, g{}, h{};
    sub(a, p[1], p[0]);
    sub(t, q[1], q[0]);
    mul(a, a, t);
    add(b, p[0], p[1]);
    add(t, q[0], q[1]);
    mul(b, b, t);
    mul(c, p[3], q[3]);
    mul(c, c, k.d2);
    mul(d, p[2], q[2]);
    add(d, d, d);
    sub(e, b, a);
    sub(f, d, c);
    add(g, d, c);
    add(h, b, a);
    mul(p[0], e, f);
    mul(p[1], h, g);
    mul(p[2], g, f);
    mul(p[3], e, h);
}

void swapPoints(Point& p, Point& q, u8 b) {
    for (std::size_t i = 0; i < 4; ++i) {
        select(p[i], q[i], b);
    }
}

void packPoint(u8* r, const Point& p) {
    Gf tx{}, ty{}, zi{};
    invert(zi, p[2]);
    mul(tx, p[0], zi);
    mul(ty, p[1], zi);
    pack25519(r, ty);
    r[31] ^= u8(parity(tx) << 7);
}

void scalarMult(Point& p, Point q, const u8* s) {
    p = {kZero, kOne, kOne, kZero};
    for (int i = 255; i >= 0; --i) {
        const u8 b = u8((s[i / 8] >> (i & 7)) & 1);
        swapPoints(p, q, b);
        addPoints(q, p);
        Point copy = p;
        addPoints(p, copy);
        swapPoints(p, q, b);
    }
}

void scalarBase(Point& p, const u8* s) {
    const Curve& k = curve();
    Point q{};
    q[0] = k.bx;
    q[1] = k.by;
    q[2] = kOne;
    mul(q[3], k.bx, k.by);
    scalarMult(p, q, s);
}

const std::array<i64, 32> kL = {0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58, 0xd6, 0x9c, 0xf7,
                                0xa2, 0xde, 0xf9, 0xde, 0x14, 0,    0,    0,    0,    0,    0,
                                0,    0,    0,    0,    0,    0,    0,    0,    0,    0x10};

void modL(u8* r, std::array<i64, 64>& x) {
    for (int i = 63; i >= 32; --i) {
        i64 c = 0;
        int j = i - 32;
        for (; j < i - 12; ++j) {
            x[std::size_t(j)] += c - 16 * x[std::size_t(i)] * kL[std::size_t(j - (i - 32))];
            c = (x[std::size_t(j)] + 128) >> 8;
            x[std::size_t(j)] -= c * 256;
        }
        x[std::size_t(j)] += c;
        x[std::size_t(i)] = 0;
    }
    i64 c = 0;
    for (std::size_t j = 0; j < 32; ++j) {
        x[j] += c - (x[31] >> 4) * kL[j];
        c = x[j] >> 8;
        x[j] &= 255;
    }
    for (std::size_t j = 0; j < 32; ++j) {
        x[j] -= c * kL[j];
    }
    for (std::size_t i = 0; i < 32; ++i) {
        x[i + 1] += x[i] >> 8;
        r[i] = u8(x[i] & 255);
    }
}

void reduce(u8* r) {
    std::array<i64, 64> x{};
    for (std::size_t i = 0; i < 64; ++i) {
        x[i] = i64(r[i]);
        r[i] = 0;
    }
    modL(r, x);
}

// -A from the 32 bytes of A; false if it is not a point on the curve.
bool unpackNeg(Point& r, const u8* p) {
    const Curve& k = curve();
    Gf t{}, chk{}, num{}, den{}, den2{}, den4{}, den6{};
    r[2] = kOne;
    unpack25519(r[1], p);
    square(num, r[1]);
    mul(den, num, k.d);
    sub(num, num, r[2]);
    add(den, r[2], den);
    square(den2, den);
    square(den4, den2);
    mul(den6, den4, den2);
    mul(t, den6, num);
    mul(t, t, den);
    pow2523(t, t);
    mul(t, t, num);
    mul(t, t, den);
    mul(t, t, den);
    mul(r[0], t, den);
    square(chk, r[0]);
    mul(chk, chk, den);
    if (differ(chk, num)) {
        mul(r[0], r[0], k.sqrtm1);
    }
    square(chk, r[0]);
    mul(chk, chk, den);
    if (differ(chk, num)) {
        return false;
    }
    if (parity(r[0]) == (p[31] >> 7)) {
        sub(r[0], kZero, r[0]);
    }
    mul(r[3], r[0], r[1]);
    return true;
}

} // namespace

bool verify(const std::string& publicKey, const std::string& message, const std::string& signature) {
    if (publicKey.size() != 32 || signature.size() != 64) {
        return false;
    }
    const auto* pk = reinterpret_cast<const u8*>(publicKey.data());
    const auto* sig = reinterpret_cast<const u8*>(signature.data());
    // S must be less than L (RFC 8032, 5.1.7); otherwise every signature would
    // have a second valid one.
    for (int i = 31; i >= 0; --i) {
        const i64 s = sig[32 + i];
        if (s < kL[std::size_t(i)]) {
            break;
        }
        if (s > kL[std::size_t(i)] || i == 0) {
            return false;
        }
    }
    Point q{};
    if (!unpackNeg(q, pk)) {
        return false;
    }
    QByteArray data;
    data.append(signature.data(), 32);
    data.append(publicKey.data(), 32);
    data.append(message.data(), qsizetype(message.size()));
    const QByteArray digest = QCryptographicHash::hash(data, QCryptographicHash::Sha512);
    std::array<u8, 64> h{};
    std::copy(digest.begin(), digest.end(), reinterpret_cast<char*>(h.data()));
    reduce(h.data());
    Point p{};
    scalarMult(p, q, h.data());
    Point sb{};
    scalarBase(sb, sig + 32);
    addPoints(p, sb);
    u8 t[32];
    packPoint(t, p);
    return equalBytes(sig, t, 32);
}

} // namespace styxmtr::ed25519
