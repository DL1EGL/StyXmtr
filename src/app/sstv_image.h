// Pictures of digital SSTV: from the bytes of a received file to a QImage, and from
// an own picture to a file small enough to send.
//
// The bytes come from the air, so nothing in them is trusted: the format is told
// from the content and never from the name, only the formats below reach a decoder,
// and the size of the picture is checked before the decoder allocates it.
//
// Thread safe: no shared state.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <QImage>

#include "app/strip_picture.h"

namespace styxmtr::app::sstvimage {

inline constexpr int kMaxSide = 8'192;
inline constexpr std::int64_t kMaxPixels = 16'000'000;

enum class Format { Unknown, Jpeg, Png, Gif, Bmp, Jpeg2000, Avif, Strips };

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
// sharper, JPEG comes from the top, strips do both. Other formats and too few bytes: an
// error.
Picture decodeStart(const std::vector<std::uint8_t>& data);

// Small, to fit into `box`, null if it cannot be read. `own`: a file from the own disk,
// which may be a large photo; one from the air keeps the limits of decode().
QImage thumbnail(const std::vector<std::uint8_t>& file, const QSize& box, bool own);

// The file as it goes on the air: its bytes and the extension that belongs to them.
struct Prepared {
    std::vector<std::uint8_t> data; // empty if there is an error
    std::string extension;
    int width = 0;
    int height = 0;
    Error error = Error::None;
};

// Scales the picture down to `longestSide` (never up) and compresses it to about
// `bitsPerPixel` as JPEG 2000, coarse to fine, so that the receiver sees something
// early. A JPEG or JPEG 2000 file that is small enough already stays as it is.
Prepared prepare(const std::vector<std::uint8_t>& file, int longestSide, double bitsPerPixel);
// How many that is for "low", "normal" and "high".
double bitsFor(strippicture::Quality quality);
// The same as a preview and strips (app/strip_picture.h), as good as prepare() in fewer
// bytes. A JPEG or JPEG 2000 file that is even smaller stays as it is.
Prepared prepareStrips(const std::vector<std::uint8_t>& file, int longestSide, strippicture::Quality quality);

} // namespace styxmtr::app::sstvimage
