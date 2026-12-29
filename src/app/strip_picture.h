// The picture format of the ALT-Modem: small, and visible long before it is complete.
// First comes a preview of the whole picture with a quarter of its width and height,
// then the picture itself in strips from top to bottom. Every part is an AV1 still
// picture of its own, so a gap costs only the strip it is in. The file:
//
//     4  "SXP1"
//     2  width, 2 height of the picture (all numbers: highest byte first)
//     2  height of a strip, even; the last strip may be lower
//     3  bytes of the preview, 0 = none
//     3  bytes of the strip, for each strip
//     n  the preview, then the strips, without anything in between
//
// A part is the AV1 temporal unit (OBUs with a size field, no temporal delimiter): one
// key frame with 8 bits in 4:2:0. The colours are BT.601 with the full range, as in
// JPEG. The preview has (width + 3) / 4 times (height + 3) / 4 pixels.
#pragma once

#include <cstdint>
#include <vector>

#include <QImage>

namespace styxmtr::app::strippicture {

// Bytes of the file that have not arrived.
struct Gap {
    std::size_t from = 0;
    std::size_t bytes = 0;
};

enum class Quality { Low, Normal, High };

struct Picture {
    QImage image;      // null if there is nothing to show yet
    int strips = 0;    // 0 = the header is missing or no good
    int sharp = 0;     // strips that are there
    bool preview = false;
    bool complete() const { return strips > 0 && sharp == strips; }
};

bool isStripPicture(const std::uint8_t* data, std::size_t size);

// What can be shown of a file that is still arriving. `data` may end early; bytes inside
// a gap are never looked at. Strips that are missing or damaged show the preview, and
// transparent without it.
Picture decode(const std::vector<std::uint8_t>& data, const std::vector<Gap>& gaps = {});

// Never more than about `maxBytes`: a picture with too much detail gets a lower quality.
// Empty for a null picture or one beyond the limits of app/sstv_image.h.
std::vector<std::uint8_t> encode(const QImage& picture, Quality quality, std::size_t maxBytes);

} // namespace styxmtr::app::strippicture
