// Unpacks ZIP files from the multimedia beacon, only as much as
// mmcontent._unzip needs: read the central directory, unpack entries that are
// "stored" (0) or "deflate" (8) and check the CRC-32 like zipfile.testzip().
// Own inflate implementation per RFC 1951, without a third-party library.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace styxmtr::dsp::zipread {

using Bytes = std::vector<std::uint8_t>;

std::uint32_t crc32(const Bytes& data);

// Unpack raw deflate (without zlib header); nothing if the stream is broken
// or would yield more than maxOut bytes.
std::optional<Bytes> inflate(const Bytes& data, std::size_t maxOut);

struct Entry {
    std::string name; // as zipfile reads it: UTF-8 with flag 0x800, otherwise CP437
    bool utf8Name = false;
    std::uint16_t method = 0;
    std::uint32_t crc = 0;
    std::uint64_t compressedSize = 0;
    std::uint64_t fileSize = 0;
    std::uint64_t headerOffset = 0;
    bool isDir() const { return !name.empty() && name.back() == '/'; }
};

// The central directory; nothing if it is not a readable ZIP.
std::optional<std::vector<Entry>> entries(const Bytes& zip);
// Unpack one entry and check its CRC; nothing on error.
std::optional<Bytes> read(const Bytes& zip, const Entry& entry);

} // namespace styxmtr::dsp::zipread
