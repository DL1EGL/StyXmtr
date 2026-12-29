#include "app/strip_picture.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <optional>
#include <utility>

#include "aom/aom_decoder.h"
#include "aom/aom_encoder.h"
#include "aom/aomcx.h"
#include "aom/aomdx.h"
#include "app/sstv_image.h"

namespace styxmtr::app::strippicture {

namespace {

using Bytes = std::vector<std::uint8_t>;

constexpr std::array<std::uint8_t, 4> kMagic{'S', 'X', 'P', '1'};
constexpr std::size_t kFixedBytes = 13; // up to and including the size of the preview
constexpr std::size_t kLengthBytes = 3;
constexpr int kMinStripHeight = 16;
constexpr int kPreviewScale = 4;

int previewSide(int side) {
    return (side + kPreviewScale - 1) / kPreviewScale;
}

struct Part {
    std::size_t from = 0;
    std::size_t bytes = 0;
};

struct Header {
    int width = 0;
    int height = 0;
    int stripHeight = 0;
    Part preview;
    std::vector<Part> strips;
};

bool present(const Part& part, std::size_t size, const std::vector<Gap>& gaps) {
    return part.bytes > 0 && part.from + part.bytes <= size && std::ranges::none_of(gaps, [&](const Gap& gap) {
               return gap.from < part.from + part.bytes && gap.from + gap.bytes > part.from;
           });
}

std::optional<Header> readHeader(const Bytes& data, const std::vector<Gap>& gaps) {
    if (!isStripPicture(data.data(), data.size()) || !present({0, kFixedBytes}, data.size(), gaps)) {
        return {};
    }
    const auto number = [&](std::size_t at, std::size_t bytes) {
        std::size_t value = 0;
        for (std::size_t i = 0; i < bytes; ++i) {
            value = value << 8U | data[at + i];
        }
        return value;
    };
    Header h;
    h.width = int(number(4, 2));
    h.height = int(number(6, 2));
    h.stripHeight = int(number(8, 2));
    if (h.width < 1 || h.height < 1 || h.width > sstvimage::kMaxSide || h.height > sstvimage::kMaxSide ||
        std::int64_t(h.width) * h.height > sstvimage::kMaxPixels || h.stripHeight < kMinStripHeight ||
        h.stripHeight % 2 != 0) {
        return {};
    }
    const auto count = std::size_t((h.height + h.stripHeight - 1) / h.stripHeight);
    std::size_t at = kFixedBytes + count * kLengthBytes;
    if (!present({0, at}, data.size(), gaps)) {
        return {};
    }
    h.preview = {at, number(kFixedBytes - kLengthBytes, kLengthBytes)};
    at += h.preview.bytes;
    for (std::size_t i = 0; i < count; ++i) {
        h.strips.push_back({at, number(kFixedBytes + i * kLengthBytes, kLengthBytes)});
        at += h.strips.back().bytes;
    }
    return h;
}

struct ImageDeleter {
    void operator()(aom_image_t* image) const { aom_img_free(image); }
};

// Owns a codec from the moment it is initialized.
class Codec {
public:
    Codec() = default;
    ~Codec() {
        if (ready) {
            aom_codec_destroy(&context);
        }
    }
    Codec(const Codec&) = delete;
    Codec& operator=(const Codec&) = delete;

    aom_codec_ctx_t context{};
    bool ready = false;
};

int toByte(int scaled) {
    return std::clamp((scaled + (1 << 15)) >> 16, 0, 255);
}

// Null if the part is damaged or has another size than it should.
QImage decodePart(const Bytes& data, const Part& part, QSize size) {
    const std::uint8_t* begin = data.data() + part.from;
    // The size first: nothing is allocated for a part that lies about it.
    aom_codec_stream_info_t info{};
    if (aom_codec_peek_stream_info(aom_codec_av1_dx(), begin, part.bytes, &info) != AOM_CODEC_OK ||
        info.w != unsigned(size.width()) || info.h != unsigned(size.height())) {
        return {};
    }
    Codec codec;
    aom_codec_dec_cfg_t config{};
    config.threads = 1;
    config.allow_lowbitdepth = 1;
    codec.ready = aom_codec_dec_init(&codec.context, aom_codec_av1_dx(), &config, 0) == AOM_CODEC_OK;
    if (!codec.ready || aom_codec_decode(&codec.context, begin, part.bytes, nullptr) != AOM_CODEC_OK) {
        return {};
    }
    aom_codec_iter_t next = nullptr;
    const aom_image_t* image = aom_codec_get_frame(&codec.context, &next);
    if (image == nullptr || image->fmt != AOM_IMG_FMT_I420 || image->bit_depth != 8 || image->monochrome != 0 ||
        image->d_w != unsigned(size.width()) || image->d_h != unsigned(size.height())) {
        return {};
    }
    QImage out(size, QImage::Format_RGB32);
    if (out.isNull()) {
        return {};
    }
    const int chromaWidth = (size.width() + 1) / 2;
    const int chromaHeight = (size.height() + 1) / 2;
    // The chroma samples lie in the middle of four pixels: 9, 3, 3 and 1 sixteenths.
    const auto chroma = [&](int plane, int x, int y) {
        const auto row = [&](int cy) {
            return image->planes[plane] + std::ptrdiff_t(std::clamp(cy, 0, chromaHeight - 1)) * image->stride[plane];
        };
        const std::uint8_t* near = row(y / 2);
        const std::uint8_t* far = row(y / 2 + (y % 2 != 0 ? 1 : -1));
        const int cx = x / 2;
        const int fx = std::clamp(cx + (x % 2 != 0 ? 1 : -1), 0, chromaWidth - 1);
        return (9 * near[cx] + 3 * near[fx] + 3 * far[cx] + far[fx] + 8) / 16 - 128;
    };
    for (int y = 0; y < size.height(); ++y) {
        const std::uint8_t* luma = image->planes[AOM_PLANE_Y] + std::ptrdiff_t(y) * image->stride[AOM_PLANE_Y];
        auto* line = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            const int l = luma[x] << 16;
            const int cb = chroma(AOM_PLANE_U, x, y);
            const int cr = chroma(AOM_PLANE_V, x, y);
            // BT.601, scaled by 65536.
            line[x] = qRgb(toByte(l + 91'881 * cr), toByte(l - 22'554 * cb - 46'802 * cr), toByte(l + 116'130 * cb));
        }
    }
    return out;
}

std::unique_ptr<aom_image_t, ImageDeleter> toYuv(const QImage& picture) {
    const int width = picture.width();
    const int height = picture.height();
    std::unique_ptr<aom_image_t, ImageDeleter> out(
        aom_img_alloc(nullptr, AOM_IMG_FMT_I420, unsigned(width), unsigned(height), 16));
    if (!out) {
        return out;
    }
    out->range = AOM_CR_FULL_RANGE;
    const auto line = [&](int y) { return reinterpret_cast<const QRgb*>(picture.constScanLine(y)); };
    for (int y = 0; y < height; ++y) {
        const QRgb* from = line(y);
        std::uint8_t* to = out->planes[AOM_PLANE_Y] + std::ptrdiff_t(y) * out->stride[AOM_PLANE_Y];
        for (int x = 0; x < width; ++x) {
            to[x] = std::uint8_t(toByte(19'595 * qRed(from[x]) + 38'470 * qGreen(from[x]) + 7'471 * qBlue(from[x])));
        }
    }
    for (int y = 0; y < (height + 1) / 2; ++y) {
        const QRgb* upper = line(2 * y);
        const QRgb* lower = line(std::min(2 * y + 1, height - 1));
        std::uint8_t* u = out->planes[AOM_PLANE_U] + std::ptrdiff_t(y) * out->stride[AOM_PLANE_U];
        std::uint8_t* v = out->planes[AOM_PLANE_V] + std::ptrdiff_t(y) * out->stride[AOM_PLANE_V];
        for (int x = 0; x < (width + 1) / 2; ++x) {
            const int right = std::min(2 * x + 1, width - 1);
            int r = 0;
            int g = 0;
            int b = 0;
            for (const QRgb p : {upper[2 * x], upper[right], lower[2 * x], lower[right]}) {
                r += qRed(p);
                g += qGreen(p);
                b += qBlue(p);
            }
            constexpr int kMiddle = 128 << 16;
            u[x] = std::uint8_t(toByte(kMiddle + (-11'059 * r - 21'709 * g + 32'768 * b) / 4));
            v[x] = std::uint8_t(toByte(kMiddle + (32'768 * r - 27'439 * g - 5'329 * b) / 4));
        }
    }
    return out;
}

// `level`: the quantizer of the encoder, 0 (best) to 63. Empty if the encoder fails.
Bytes encodePart(const QImage& picture, int level) {
    constexpr int kSpeed = 6; // 4 saves up to a tenth, but takes four times as long
    const auto image = toYuv(picture);
    aom_codec_enc_cfg_t config{};
    if (!image || aom_codec_enc_config_default(aom_codec_av1_cx(), &config, AOM_USAGE_ALL_INTRA) != AOM_CODEC_OK) {
        return {};
    }
    config.g_w = unsigned(picture.width());
    config.g_h = unsigned(picture.height());
    config.g_limit = 1; // a still picture, with the short header for it
    config.g_lag_in_frames = 0;
    config.g_threads = 1;
    config.rc_end_usage = AOM_Q;
    Codec codec;
    codec.ready = aom_codec_enc_init(&codec.context, aom_codec_av1_cx(), &config, 0) == AOM_CODEC_OK;
    if (!codec.ready || aom_codec_control(&codec.context, AOME_SET_CPUUSED, kSpeed) != AOM_CODEC_OK ||
        aom_codec_control(&codec.context, AOME_SET_TUNING, AOM_TUNE_IQ) != AOM_CODEC_OK ||
        aom_codec_control(&codec.context, AOME_SET_CQ_LEVEL, level) != AOM_CODEC_OK ||
        aom_codec_control(&codec.context, AV1E_SET_COLOR_RANGE, AOM_CR_FULL_RANGE) != AOM_CODEC_OK ||
        aom_codec_encode(&codec.context, image.get(), 0, 1, 0) != AOM_CODEC_OK) {
        return {};
    }
    Bytes out;
    const auto collect = [&] {
        aom_codec_iter_t next = nullptr;
        while (const aom_codec_cx_pkt_t* packet = aom_codec_get_cx_data(&codec.context, &next)) {
            if (packet->kind == AOM_CODEC_CX_FRAME_PKT) {
                const auto* bytes = static_cast<const std::uint8_t*>(packet->data.frame.buf);
                out.insert(out.end(), bytes, bytes + packet->data.frame.sz);
            }
        }
    };
    collect();
    if (aom_codec_encode(&codec.context, nullptr, 0, 1, 0) != AOM_CODEC_OK) {
        return {};
    }
    collect();
    constexpr std::array<std::uint8_t, 2> kDelimiter{0x12, 0x00}; // says nothing in front of a single frame
    if (out.size() > kDelimiter.size() && std::equal(kDelimiter.begin(), kDelimiter.end(), out.begin())) {
        out.erase(out.begin(), out.begin() + std::ptrdiff_t(kDelimiter.size()));
    }
    return out;
}

// Low strips show more progress, high ones cost less.
int stripHeightFor(int height) {
    return height <= 320 ? 64 : 128;
}

Bytes encodeAt(const QImage& picture, int stripHeight, const Bytes& preview, int level) {
    std::vector<Bytes> parts{preview};
    for (int y = 0; y < picture.height(); y += stripHeight) {
        parts.push_back(
            encodePart(picture.copy(0, y, picture.width(), std::min(stripHeight, picture.height() - y)), level));
        if (parts.back().empty()) {
            return {};
        }
    }
    Bytes out(kMagic.begin(), kMagic.end());
    const auto put = [&](std::size_t value, unsigned bytes) {
        while (bytes-- > 0) {
            out.push_back(std::uint8_t(value >> (8U * bytes)));
        }
    };
    put(std::size_t(picture.width()), 2);
    put(std::size_t(picture.height()), 2);
    put(std::size_t(stripHeight), 2);
    for (const Bytes& part : parts) {
        if (part.size() >= std::size_t(1) << (8U * kLengthBytes)) {
            return {};
        }
        put(part.size(), kLengthBytes);
    }
    for (const Bytes& part : parts) {
        out.insert(out.end(), part.begin(), part.end());
    }
    return out;
}

} // namespace

bool isStripPicture(const std::uint8_t* data, std::size_t size) {
    return size >= kMagic.size() && std::equal(kMagic.begin(), kMagic.end(), data);
}

Picture decode(const std::vector<std::uint8_t>& data, const std::vector<Gap>& gaps) {
    Picture out;
    const std::optional<Header> header = readHeader(data, gaps);
    if (!header) {
        return out;
    }
    const QSize size(header->width, header->height);
    out.strips = int(header->strips.size());
    std::vector<QImage> strips;
    for (int i = 0; i < out.strips; ++i) {
        const Part& part = header->strips[std::size_t(i)];
        const int height = std::min(header->stripHeight, size.height() - i * header->stripHeight);
        strips.push_back(present(part, data.size(), gaps) ? decodePart(data, part, {size.width(), height}) : QImage());
        out.sharp += strips.back().isNull() ? 0 : 1;
    }
    QImage preview;
    if (!out.complete() && present(header->preview, data.size(), gaps)) {
        preview = decodePart(data, header->preview, {previewSide(size.width()), previewSide(size.height())});
        out.preview = !preview.isNull();
    }
    if (out.sharp == 0 && !out.preview) {
        return out;
    }
    out.image = out.preview ? preview.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                  .convertToFormat(QImage::Format_RGB32)
                            : QImage(size, out.complete() ? QImage::Format_RGB32 : QImage::Format_ARGB32);
    if (out.image.isNull()) {
        return out;
    }
    if (!out.preview) {
        out.image.fill(Qt::transparent);
    }
    for (int i = 0; i < out.strips; ++i) {
        const QImage& strip = strips[std::size_t(i)];
        for (int y = 0; y < strip.height(); ++y) {
            std::memcpy(out.image.scanLine(i * header->stripHeight + y), strip.constScanLine(y),
                        std::size_t(size.width()) * sizeof(QRgb));
        }
    }
    return out;
}

std::vector<std::uint8_t> encode(const QImage& picture, Quality quality, std::size_t maxBytes) {
    constexpr int kPreviewLevel = 46; // it is only seen enlarged
    constexpr int kWorst = 63;
    if (picture.isNull() || picture.width() > sstvimage::kMaxSide || picture.height() > sstvimage::kMaxSide ||
        std::int64_t(picture.width()) * picture.height() > sstvimage::kMaxPixels) {
        return {};
    }
    const QImage image = picture.convertToFormat(QImage::Format_RGB32);
    const QSize small(previewSide(image.width()), previewSide(image.height()));
    const Bytes preview = encodePart(
        image.scaled(small, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32),
        kPreviewLevel);
    if (preview.empty()) {
        return {};
    }
    const int stripHeight = stripHeightFor(image.height());
    // As good as JPEG 2000 with 0.3, 0.6 and 1 bits per pixel, measured as MS-SSIM.
    int level = quality == Quality::Low ? 60 : quality == Quality::High ? 44 : 52;
    Bytes out = encodeAt(image, stripHeight, preview, level);
    while (out.size() > maxBytes && level < kWorst) {
        level = std::min(level + 3, kWorst);
        out = encodeAt(image, stripHeight, preview, level);
    }
    return out;
}

} // namespace styxmtr::app::strippicture
