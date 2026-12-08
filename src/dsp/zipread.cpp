#include "dsp/zipread.h"

#include <array>

namespace styxmtr::dsp::zipread {

namespace {

// -- Inflate (RFC 1951) ---------------------------------------------------------

struct Huffman {
    std::array<std::uint16_t, 16> count{}; // codes per length
    std::vector<std::uint16_t> symbol;     // symbols ordered by code
};

class BitReader {
public:
    explicit BitReader(const Bytes& data) : data_(data) {}
    bool bits(int need, unsigned& out) {
        out = 0;
        for (int i = 0; i < need; ++i) {
            if (pos_ >= data_.size()) {
                return false;
            }
            const unsigned bit = (data_[pos_] >> bit_) & 1U;
            out |= bit << i;
            if (++bit_ == 8) {
                bit_ = 0;
                ++pos_;
            }
        }
        return true;
    }
    void alignByte() {
        if (bit_ != 0) {
            bit_ = 0;
            ++pos_;
        }
    }
    bool byte(std::uint8_t& out) {
        if (pos_ >= data_.size()) {
            return false;
        }
        out = data_[pos_++];
        return true;
    }

private:
    const Bytes& data_;
    std::size_t pos_ = 0;
    int bit_ = 0;
};

// Canonical Huffman code from the code lengths; false for an oversubscribed code.
bool build(Huffman& h, const std::uint16_t* lengths, int n) {
    h.count.fill(0);
    for (int i = 0; i < n; ++i) {
        ++h.count[lengths[i]];
    }
    if (h.count[0] == n) {
        h.symbol.clear();
        return true; // empty code (only allowed for distances)
    }
    int left = 1;
    for (int len = 1; len < 16; ++len) {
        left <<= 1;
        left -= h.count[std::size_t(len)];
        if (left < 0) {
            return false;
        }
    }
    std::array<std::uint16_t, 16> offs{};
    for (int len = 1; len < 15; ++len) {
        offs[std::size_t(len + 1)] = std::uint16_t(offs[std::size_t(len)] + h.count[std::size_t(len)]);
    }
    h.symbol.assign(std::size_t(n), 0);
    for (int i = 0; i < n; ++i) {
        if (lengths[i] != 0) {
            h.symbol[offs[lengths[i]]++] = std::uint16_t(i);
        }
    }
    return true;
}

// Read one symbol (bit by bit, code from the most significant bit).
int decode(BitReader& in, const Huffman& h) {
    int code = 0;
    int first = 0;
    int index = 0;
    for (int len = 1; len < 16; ++len) {
        unsigned bit = 0;
        if (!in.bits(1, bit)) {
            return -1;
        }
        code |= int(bit);
        const int count = h.count[std::size_t(len)];
        if (code - count < first) {
            return h.symbol[std::size_t(index + (code - first))];
        }
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

constexpr std::array<std::uint16_t, 29> kLenBase = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                                    31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr std::array<std::uint16_t, 29> kLenExtra = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                                     2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr std::array<std::uint16_t, 30> kDistBase = {1,    2,    3,    4,    5,    7,    9,    13,    17,    25,
                                                     33,   49,   65,   97,   129,  193,  257,  385,   513,   769,
                                                     1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr std::array<std::uint16_t, 30> kDistExtra = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                                      6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

bool codes(BitReader& in, Bytes& out, const Huffman& lencode, const Huffman& distcode, std::size_t maxOut) {
    while (true) {
        const int symbol = decode(in, lencode);
        if (symbol < 0) {
            return false;
        }
        if (symbol < 256) {
            if (out.size() >= maxOut) {
                return false;
            }
            out.push_back(std::uint8_t(symbol));
            continue;
        }
        if (symbol == 256) {
            return true;
        }
        const int li = symbol - 257;
        if (li >= 29) {
            return false;
        }
        unsigned extra = 0;
        if (!in.bits(kLenExtra[std::size_t(li)], extra)) {
            return false;
        }
        const std::size_t len = kLenBase[std::size_t(li)] + extra;
        const int di = decode(in, distcode);
        if (di < 0 || di >= 30) {
            return false;
        }
        if (!in.bits(kDistExtra[std::size_t(di)], extra)) {
            return false;
        }
        const std::size_t dist = kDistBase[std::size_t(di)] + extra;
        if (dist > out.size() || out.size() + len > maxOut) {
            return false;
        }
        for (std::size_t i = 0; i < len; ++i) {
            out.push_back(out[out.size() - dist]);
        }
    }
}

bool fixedBlock(BitReader& in, Bytes& out, std::size_t maxOut) {
    static const std::pair<Huffman, Huffman> tables = [] {
        std::array<std::uint16_t, 288> lengths{};
        int i = 0;
        for (; i < 144; ++i) {
            lengths[std::size_t(i)] = 8;
        }
        for (; i < 256; ++i) {
            lengths[std::size_t(i)] = 9;
        }
        for (; i < 280; ++i) {
            lengths[std::size_t(i)] = 7;
        }
        for (; i < 288; ++i) {
            lengths[std::size_t(i)] = 8;
        }
        Huffman len;
        build(len, lengths.data(), 288);
        std::array<std::uint16_t, 30> dl{};
        dl.fill(5);
        Huffman dist;
        build(dist, dl.data(), 30);
        return std::pair(len, dist);
    }();
    return codes(in, out, tables.first, tables.second, maxOut);
}

bool dynamicBlock(BitReader& in, Bytes& out, std::size_t maxOut) {
    unsigned nlen = 0;
    unsigned ndist = 0;
    unsigned ncode = 0;
    if (!in.bits(5, nlen) || !in.bits(5, ndist) || !in.bits(4, ncode)) {
        return false;
    }
    nlen += 257;
    ndist += 1;
    ncode += 4;
    if (nlen > 286 || ndist > 30) {
        return false;
    }
    static constexpr std::array<int, 19> order = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    std::array<std::uint16_t, 320> lengths{};
    for (unsigned i = 0; i < ncode; ++i) {
        unsigned v = 0;
        if (!in.bits(3, v)) {
            return false;
        }
        lengths[std::size_t(order[i])] = std::uint16_t(v);
    }
    Huffman lencode;
    if (!build(lencode, lengths.data(), 19)) {
        return false;
    }
    unsigned index = 0;
    while (index < nlen + ndist) {
        const int symbol = decode(in, lencode);
        if (symbol < 0) {
            return false;
        }
        if (symbol < 16) {
            lengths[index++] = std::uint16_t(symbol);
            continue;
        }
        std::uint16_t repeat = 0;
        unsigned times = 0;
        if (symbol == 16) {
            if (index == 0) {
                return false;
            }
            repeat = lengths[index - 1];
            if (!in.bits(2, times)) {
                return false;
            }
            times += 3;
        } else if (symbol == 17) {
            if (!in.bits(3, times)) {
                return false;
            }
            times += 3;
        } else {
            if (!in.bits(7, times)) {
                return false;
            }
            times += 11;
        }
        if (index + times > nlen + ndist) {
            return false;
        }
        while (times-- > 0) {
            lengths[index++] = repeat;
        }
    }
    if (lengths[256] == 0) {
        return false; // no end-of-block symbol
    }
    Huffman distcode;
    if (!build(lencode, lengths.data(), int(nlen)) || !build(distcode, lengths.data() + nlen, int(ndist))) {
        return false;
    }
    return codes(in, out, lencode, distcode, maxOut);
}

std::uint32_t le32(const Bytes& b, std::size_t at) {
    return std::uint32_t(b[at]) | std::uint32_t(b[at + 1]) << 8 | std::uint32_t(b[at + 2]) << 16 |
           std::uint32_t(b[at + 3]) << 24;
}

std::uint16_t le16(const Bytes& b, std::size_t at) {
    return std::uint16_t(b[at] | b[at + 1] << 8);
}

// CP437 (like zipfile without the UTF-8 flag) to UTF-8: here it is enough that
// every byte stays one character; safe_name replaces everything except ASCII anyway.
std::string cp437Name(const Bytes& raw) {
    return std::string(raw.begin(), raw.end());
}

} // namespace

std::uint32_t crc32(const Bytes& data) {
    static const std::array<std::uint32_t, 256> table = [] {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1U) != 0 ? 0xEDB88320U ^ (c >> 1) : c >> 1;
            }
            t[i] = c;
        }
        return t;
    }();
    std::uint32_t crc = 0xFFFFFFFFU;
    for (std::uint8_t b : data) {
        crc = table[(crc ^ b) & 0xFF] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFU;
}

std::optional<Bytes> inflate(const Bytes& data, std::size_t maxOut) {
    BitReader in(data);
    Bytes out;
    unsigned last = 0;
    do {
        unsigned type = 0;
        if (!in.bits(1, last) || !in.bits(2, type)) {
            return std::nullopt;
        }
        bool ok = false;
        if (type == 0) {
            in.alignByte();
            std::uint8_t a = 0;
            std::uint8_t b = 0;
            std::uint8_t c = 0;
            std::uint8_t d = 0;
            if (!in.byte(a) || !in.byte(b) || !in.byte(c) || !in.byte(d)) {
                return std::nullopt;
            }
            const unsigned len = unsigned(a) | unsigned(b) << 8;
            if ((len ^ 0xFFFFU) != (unsigned(c) | unsigned(d) << 8) || out.size() + len > maxOut) {
                return std::nullopt;
            }
            for (unsigned i = 0; i < len; ++i) {
                std::uint8_t v = 0;
                if (!in.byte(v)) {
                    return std::nullopt;
                }
                out.push_back(v);
            }
            ok = true;
        } else if (type == 1) {
            ok = fixedBlock(in, out, maxOut);
        } else if (type == 2) {
            ok = dynamicBlock(in, out, maxOut);
        }
        if (!ok) {
            return std::nullopt;
        }
    } while (last == 0);
    return out;
}

std::optional<std::vector<Entry>> entries(const Bytes& zip) {
    // Search for the end of the central directory from the back (archive comment up to 64 kB).
    if (zip.size() < 22) {
        return std::nullopt;
    }
    std::size_t eocd = zip.size();
    for (std::size_t i = zip.size() - 22 + 1; i-- > 0;) {
        if (le32(zip, i) == 0x06054b50U) {
            eocd = i;
            break;
        }
        if (zip.size() - i > 22 + 65535) {
            break;
        }
    }
    if (eocd == zip.size()) {
        return std::nullopt;
    }
    const std::uint16_t count = le16(zip, eocd + 10);
    const std::uint32_t dirSize = le32(zip, eocd + 12);
    const std::uint32_t dirOffset = le32(zip, eocd + 16);
    // Like zipfile: if junk data precedes the archive, everything shifts by "concat".
    if (std::uint64_t(dirOffset) + dirSize > eocd) {
        return std::nullopt;
    }
    const std::size_t concat = eocd - dirSize - dirOffset;
    std::vector<Entry> out;
    std::size_t p = std::size_t(dirOffset) + concat;
    for (std::uint16_t n = 0; n < count; ++n) {
        if (p + 46 > zip.size() || le32(zip, p) != 0x02014b50U) {
            return std::nullopt;
        }
        Entry e;
        const std::uint16_t flags = le16(zip, p + 8);
        e.method = le16(zip, p + 10);
        e.crc = le32(zip, p + 16);
        e.compressedSize = le32(zip, p + 20);
        e.fileSize = le32(zip, p + 24);
        const std::uint16_t nameLen = le16(zip, p + 28);
        const std::uint16_t extraLen = le16(zip, p + 30);
        const std::uint16_t commentLen = le16(zip, p + 32);
        e.headerOffset = std::uint64_t(le32(zip, p + 42)) + concat;
        if (p + 46 + nameLen > zip.size()) {
            return std::nullopt;
        }
        const Bytes raw(zip.begin() + std::ptrdiff_t(p + 46), zip.begin() + std::ptrdiff_t(p + 46 + nameLen));
        e.utf8Name = (flags & 0x800) != 0;
        e.name = e.utf8Name ? std::string(raw.begin(), raw.end()) : cp437Name(raw);
        out.push_back(e);
        p += 46 + std::size_t(nameLen) + extraLen + commentLen;
    }
    return out;
}

std::optional<Bytes> read(const Bytes& zip, const Entry& entry) {
    const std::size_t h = std::size_t(entry.headerOffset);
    if (h + 30 > zip.size() || le32(zip, h) != 0x04034b50U) {
        return std::nullopt;
    }
    const std::size_t start = h + 30 + le16(zip, h + 26) + le16(zip, h + 28);
    if (start + entry.compressedSize > zip.size()) {
        return std::nullopt;
    }
    const Bytes raw(zip.begin() + std::ptrdiff_t(start), zip.begin() + std::ptrdiff_t(start + entry.compressedSize));
    std::optional<Bytes> data;
    if (entry.method == 0) {
        data = raw;
    } else if (entry.method == 8) {
        data = inflate(raw, std::size_t(entry.fileSize));
    }
    if (!data || data->size() != entry.fileSize || crc32(*data) != entry.crc) {
        return std::nullopt;
    }
    return data;
}

} // namespace styxmtr::dsp::zipread
