// Pictures received by digital SSTV: from the bytes of the file to a QImage.
//
// The bytes come from the air, so nothing in them is trusted: the format is told
// from the content and never from the name, only the formats below reach a decoder,
// and the size of the picture is checked before the decoder allocates it.
//
// Thread safe: no shared state.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <QImage>

namespace styxmtr::app::sstvimage {

inline constexpr int kMaxSide = 8'192;
inline constexpr std::int64_t kMaxPixels = 16'000'000;

enum class Format { Unknown, Jpeg, Png, Gif, Bmp, Jpeg2000, Avif };

enum class Error {
    None,
    NotAPicture, // unknown content
    Unsupported, // a picture, but no decoder for it (AVIF)
    TooLarge,
    Damaged,
};

struct Picture {
    QImage image; // null if there is an error
    Format format = Format::Unknown;
    Error error = Error::None;
};

Format formatOf(const std::uint8_t* data, std::size_t size);
Picture decode(const std::vector<std::uint8_t>& data);
// The beginning of a file that is still arriving: JPEG 2000 comes blurred and gets
// sharper, JPEG comes from the top. Other formats and too few bytes: an error.
Picture decodeStart(const std::vector<std::uint8_t>& data);

} // namespace styxmtr::app::sstvimage
