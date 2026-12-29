#include "app/sstv_image.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <memory>
#include <string_view>
#include <utility>

#include <QBuffer>
#include <QByteArray>
#include <QImageReader>
#include <QPainter>

#include "openjpeg.h"

namespace styxmtr::app::sstvimage {

namespace {

bool sizeAllowed(std::int64_t width, std::int64_t height) {
    return width <= kMaxSide && height <= kMaxSide && width * height <= kMaxPixels;
}

Picture failed(Format format, Error error) {
    return {QImage(), format, error};
}

Picture decodeWithQt(const std::vector<std::uint8_t>& data, Format format, const char* name) {
    const QByteArray bytes = QByteArray::fromRawData(reinterpret_cast<const char*>(data.data()),
                                                     qsizetype(data.size()));
    QBuffer buffer;
    buffer.setData(bytes);
    if (!buffer.open(QIODevice::ReadOnly)) {
        return failed(format, Error::Damaged);
    }
    QImageReader reader(&buffer, name);
    reader.setAutoDetectImageFormat(false);
    const QSize size = reader.size();
    if (size.isEmpty()) {
        return failed(format, Error::Damaged);
    }
    if (!sizeAllowed(size.width(), size.height())) {
        return failed(format, Error::TooLarge);
    }
    const QImage image = reader.read();
    if (image.isNull()) {
        return failed(format, Error::Damaged);
    }
    return {image, format, Error::None};
}

// The bytes as a stream for OpenJPEG.
struct Source {
    const std::uint8_t* data;
    std::size_t size;
    std::size_t at;
};

OPJ_SIZE_T readSource(void* buffer, OPJ_SIZE_T bytes, void* user) {
    Source& s = *static_cast<Source*>(user);
    const std::size_t n = std::min(std::size_t(bytes), s.size - s.at);
    if (n == 0) {
        return OPJ_SIZE_T(-1); // the end
    }
    std::memcpy(buffer, s.data + s.at, n);
    s.at += n;
    return n;
}

OPJ_OFF_T skipSource(OPJ_OFF_T bytes, void* user) {
    Source& s = *static_cast<Source*>(user);
    if (bytes < 0 || std::uint64_t(bytes) > s.size - s.at) {
        return -1;
    }
    s.at += std::size_t(bytes);
    return bytes;
}

OPJ_BOOL seekSource(OPJ_OFF_T position, void* user) {
    Source& s = *static_cast<Source*>(user);
    if (position < 0 || std::uint64_t(position) > s.size) {
        return OPJ_FALSE;
    }
    s.at = std::size_t(position);
    return OPJ_TRUE;
}

struct CodecDeleter {
    void operator()(opj_codec_t* codec) const { opj_destroy_codec(codec); }
};
struct StreamDeleter {
    void operator()(opj_stream_t* stream) const { opj_stream_destroy(stream); }
};
struct ImageDeleter {
    void operator()(opj_image_t* image) const { opj_image_destroy(image); }
};

// One component, read at any pixel of the picture as 8 bits.
class Plane {
public:
    Plane(const opj_image_comp_t& comp, int width, int height)
        : data_(comp.data), w_(int(comp.w)), h_(int(comp.h)), width_(width), height_(height),
          max_((std::int64_t(1) << comp.prec) - 1), offset_(comp.sgnd != 0 ? std::int64_t(1) << (comp.prec - 1) : 0) {}

    int at(int x, int y) const {
        // Chroma may have fewer samples than the picture has pixels.
        const auto cx = std::int64_t(x) * w_ / width_;
        const auto cy = std::int64_t(y) * h_ / height_;
        const std::int64_t value = std::clamp<std::int64_t>(data_[cy * w_ + cx] + offset_, 0, max_);
        return int((value * 255 + max_ / 2) / max_);
    }

private:
    const OPJ_INT32* data_;
    int w_;
    int h_;
    int width_;
    int height_;
    std::int64_t max_;
    std::int64_t offset_;
};

int toByte(double value) {
    return int(std::clamp(value + 0.5, 0.0, 255.0));
}

// OpenJPEG allocates several kilobytes per tile while it reads the header, before
// anybody can ask for the size. So look at every place that could be the start of
// a code stream first.
Error checkCodeStreams(const std::vector<std::uint8_t>& data) {
    constexpr std::uint8_t kStart[] = {0xFF, 0x4F, 0xFF, 0x51};
    constexpr std::size_t kHeaderBytes = 42; // up to and including the number of components
    constexpr std::int64_t kMaxTiles = 1'024;
    auto at = data.begin();
    while ((at = std::search(at, data.end(), std::begin(kStart), std::end(kStart))) != data.end()) {
        const auto left = std::size_t(data.end() - at);
        if (left < kHeaderBytes) {
            return Error::Damaged;
        }
        const auto u32 = [&](std::ptrdiff_t i) {
            return std::int64_t(at[i]) << 24 | std::int64_t(at[i + 1]) << 16 | std::int64_t(at[i + 2]) << 8 |
                   std::int64_t(at[i + 3]);
        };
        const std::int64_t width = u32(8) - u32(16);
        const std::int64_t height = u32(12) - u32(20);
        const std::int64_t tileWidth = u32(24);
        const std::int64_t tileHeight = u32(28);
        const int components = at[40] << 8 | at[41];
        if (width <= 0 || height <= 0 || tileWidth <= 0 || tileHeight <= 0 || components < 1 || components > 4) {
            return Error::Damaged;
        }
        // One more per direction, because the tiles need not start with the picture.
        if (!sizeAllowed(width, height) || (width / tileWidth + 2) * (height / tileHeight + 2) > kMaxTiles) {
            return Error::TooLarge;
        }
        at += std::ptrdiff_t(sizeof kStart);
    }
    return Error::None;
}

Picture decodeJpeg2000(const std::vector<std::uint8_t>& data, bool whole) {
    constexpr Format kFormat = Format::Jpeg2000;
    if (const Error error = checkCodeStreams(data); error != Error::None) {
        return failed(kFormat, error);
    }
    const bool raw = data[0] == 0xFF; // a bare code stream, no JP2 file around it
    Source source{data.data(), data.size(), 0};
    const std::unique_ptr<opj_stream_t, StreamDeleter> stream(opj_stream_create(OPJ_J2K_STREAM_CHUNK_SIZE, OPJ_TRUE));
    const std::unique_ptr<opj_codec_t, CodecDeleter> codec(opj_create_decompress(raw ? OPJ_CODEC_J2K : OPJ_CODEC_JP2));
    if (!stream || !codec) {
        return failed(kFormat, Error::Damaged);
    }
    opj_stream_set_user_data(stream.get(), &source, nullptr);
    opj_stream_set_user_data_length(stream.get(), data.size());
    opj_stream_set_read_function(stream.get(), readSource);
    opj_stream_set_skip_function(stream.get(), skipSource);
    opj_stream_set_seek_function(stream.get(), seekSource);

    opj_dparameters_t parameters;
    opj_set_default_decoder_parameters(&parameters);
    opj_image_t* header = nullptr;
    const bool headerRead = opj_setup_decoder(codec.get(), &parameters) == OPJ_TRUE &&
                            opj_decoder_set_strict_mode(codec.get(), whole ? OPJ_TRUE : OPJ_FALSE) == OPJ_TRUE &&
                            opj_read_header(stream.get(), codec.get(), &header) == OPJ_TRUE;
    const std::unique_ptr<opj_image_t, ImageDeleter> image(header);
    if (!headerRead || !image || image->x1 <= image->x0 || image->y1 <= image->y0) {
        return failed(kFormat, Error::Damaged);
    }
    if (!sizeAllowed(std::int64_t(image->x1) - image->x0, std::int64_t(image->y1) - image->y0)) {
        return failed(kFormat, Error::TooLarge);
    }
    if (image->numcomps < 1 || image->numcomps > 4) {
        return failed(kFormat, Error::Damaged);
    }
    // The rest of the file is missing while it arrives, so there is no end to read.
    if (opj_decode(codec.get(), stream.get(), image.get()) != OPJ_TRUE ||
        (whole && opj_end_decompress(codec.get(), stream.get()) != OPJ_TRUE)) {
        return failed(kFormat, Error::Damaged);
    }

    // A palette may have changed the components while decoding.
    const OPJ_UINT32 comps = image->numcomps;
    if (comps < 1 || comps > 4) {
        return failed(kFormat, Error::Damaged);
    }
    std::int64_t width = 0;
    std::int64_t height = 0;
    bool subsampled = false;
    for (OPJ_UINT32 i = 0; i < comps; ++i) {
        const opj_image_comp_t& c = image->comps[i];
        if (c.data == nullptr || c.w == 0 || c.h == 0 || c.prec < 1 || c.prec > 31 || !sizeAllowed(c.w, c.h)) {
            return failed(kFormat, Error::Damaged);
        }
        subsampled = subsampled || c.w != image->comps[0].w || c.h != image->comps[0].h;
        width = std::max(width, std::int64_t(c.w));
        height = std::max(height, std::int64_t(c.h));
    }
    if (!sizeAllowed(width, height)) {
        return failed(kFormat, Error::TooLarge);
    }

    // 1 grey, 2 grey and alpha, 3 colour, 4 colour and alpha.
    const bool colour = comps >= 3;
    const bool alpha = comps == 2 || comps == 4;
    const bool ycc = colour &&
                     (image->color_space == OPJ_CLRSPC_SYCC || (image->color_space != OPJ_CLRSPC_SRGB && subsampled));
    const auto plane = [&](OPJ_UINT32 i) { return Plane(image->comps[i], int(width), int(height)); };
    const Plane first = plane(0);
    const Plane second = plane(colour ? 1 : 0);
    const Plane third = plane(colour ? 2 : 0);
    const Plane opacity = plane(comps - 1);
    QImage out(int(width), int(height), alpha ? QImage::Format_ARGB32 : QImage::Format_RGB32);
    if (out.isNull()) {
        return failed(kFormat, Error::TooLarge);
    }
    for (int y = 0; y < int(height); ++y) {
        auto* line = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < int(width); ++x) {
            int r = first.at(x, y);
            int g = second.at(x, y);
            int b = third.at(x, y);
            if (ycc) {
                const double luma = r;
                const double cb = g - 128.0;
                const double cr = b - 128.0;
                r = toByte(luma + 1.402 * cr);
                g = toByte(luma - 0.344136 * cb - 0.714136 * cr);
                b = toByte(luma + 1.772 * cb);
            }
            line[x] = qRgba(r, g, b, alpha ? opacity.at(x, y) : 255);
        }
    }
    return {out, kFormat, Error::None};
}

} // namespace

Format formatOf(const std::uint8_t* data, std::size_t size) {
    const std::string_view head(reinterpret_cast<const char*>(data), std::min<std::size_t>(size, 16));
    const auto starts = [&](std::string_view magic, std::size_t at = 0) {
        return head.size() >= at + magic.size() && head.substr(at, magic.size()) == magic;
    };
    using namespace std::string_view_literals;
    if (starts("\xFF\xD8\xFF"sv)) {
        return Format::Jpeg;
    }
    if (starts("\x89PNG\r\n\x1A\n"sv)) {
        return Format::Png;
    }
    if (starts("GIF87a"sv) || starts("GIF89a"sv)) {
        return Format::Gif;
    }
    if (starts("BM"sv)) {
        return Format::Bmp;
    }
    if (starts("\0\0\0\x0CjP  \r\n\x87\n"sv) || starts("\xFF\x4F\xFF\x51"sv)) {
        return Format::Jpeg2000;
    }
    if (starts("ftypavif"sv, 4) || starts("ftypavis"sv, 4)) {
        return Format::Avif;
    }
    if (strippicture::isStripPicture(data, size)) {
        return Format::Strips;
    }
    return Format::Unknown;
}

namespace {

Picture decodeStrips(const std::vector<std::uint8_t>& data, bool whole) {
    const strippicture::Picture p = strippicture::decode(data);
    if (p.image.isNull() || (whole && !p.complete())) {
        return failed(Format::Strips, Error::Damaged);
    }
    return {p.image, Format::Strips, Error::None};
}

} // namespace

Picture decode(const std::vector<std::uint8_t>& data) {
    const Format format = formatOf(data.data(), data.size());
    switch (format) {
    case Format::Jpeg:
        return decodeWithQt(data, format, "jpeg");
    case Format::Png:
        return decodeWithQt(data, format, "png");
    case Format::Gif:
        return decodeWithQt(data, format, "gif");
    case Format::Bmp:
        return decodeWithQt(data, format, "bmp");
    case Format::Jpeg2000:
        return decodeJpeg2000(data, true);
    case Format::Avif:
        return failed(format, Error::Unsupported);
    case Format::Strips:
        return decodeStrips(data, true);
    case Format::Unknown:
        break;
    }
    return failed(Format::Unknown, Error::NotAPicture);
}

Picture decodeStart(const std::vector<std::uint8_t>& data) {
    const Format format = formatOf(data.data(), data.size());
    if (format == Format::Jpeg2000) {
        return decodeJpeg2000(data, false);
    }
    if (format == Format::Strips) {
        return decodeStrips(data, false);
    }
    if (format == Format::Jpeg) {
        return decodeWithQt(data, format, "jpeg");
    }
    return failed(format, Error::Damaged);
}

namespace {

struct Sink {
    std::vector<std::uint8_t> data;
    std::size_t at = 0;
};

OPJ_SIZE_T writeSink(void* buffer, OPJ_SIZE_T bytes, void* user) {
    Sink& s = *static_cast<Sink*>(user);
    if (s.data.size() < s.at + bytes) {
        s.data.resize(s.at + bytes);
    }
    std::memcpy(s.data.data() + s.at, buffer, bytes);
    s.at += bytes;
    return bytes;
}

OPJ_OFF_T skipSink(OPJ_OFF_T bytes, void* user) {
    static_cast<Sink*>(user)->at += std::size_t(bytes);
    return bytes;
}

OPJ_BOOL seekSink(OPJ_OFF_T position, void* user) {
    static_cast<Sink*>(user)->at = std::size_t(position);
    return OPJ_TRUE;
}

std::vector<std::uint8_t> encodeJpeg2000(const QImage& picture, double bitsPerPixel) {
    constexpr OPJ_UINT32 kComponents = 3;
    constexpr int kLayers = 5;
    const auto width = OPJ_UINT32(picture.width());
    const auto height = OPJ_UINT32(picture.height());
    std::array<opj_image_cmptparm_t, kComponents> comps{};
    for (opj_image_cmptparm_t& c : comps) {
        c.dx = c.dy = 1;
        c.w = width;
        c.h = height;
        c.prec = 8;
    }
    const std::unique_ptr<opj_image_t, ImageDeleter> image(
        opj_image_create(kComponents, comps.data(), OPJ_CLRSPC_SRGB));
    const std::unique_ptr<opj_codec_t, CodecDeleter> codec(opj_create_compress(OPJ_CODEC_JP2));
    const std::unique_ptr<opj_stream_t, StreamDeleter> stream(opj_stream_create(OPJ_J2K_STREAM_CHUNK_SIZE, OPJ_FALSE));
    if (!image || !codec || !stream) {
        return {};
    }
    image->x1 = width;
    image->y1 = height;
    for (int y = 0; y < picture.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(picture.constScanLine(y));
        for (int x = 0; x < picture.width(); ++x) {
            const std::size_t at = std::size_t(y) * width + std::size_t(x);
            image->comps[0].data[at] = qRed(line[x]);
            image->comps[1].data[at] = qGreen(line[x]);
            image->comps[2].data[at] = qBlue(line[x]);
        }
    }
    opj_cparameters_t parameters;
    opj_set_default_encoder_parameters(&parameters);
    parameters.irreversible = 1;
    parameters.tcp_mct = 1;
    parameters.cp_disto_alloc = 1;
    parameters.prog_order = OPJ_LRCP; // layer by layer: blurred first, then sharper
    parameters.tcp_numlayers = kLayers;
    for (int layer = 0; layer < kLayers; ++layer) {
        parameters.tcp_rates[layer] = float(24.0 / bitsPerPixel * double(1 << (kLayers - 1 - layer)));
    }
    // Small pictures have no room for six resolutions.
    while (parameters.numresolution > 1 && (std::min(width, height) >> (parameters.numresolution - 1)) < 4) {
        --parameters.numresolution;
    }
    Sink sink;
    opj_stream_set_user_data(stream.get(), &sink, nullptr);
    opj_stream_set_write_function(stream.get(), writeSink);
    opj_stream_set_skip_function(stream.get(), skipSink);
    opj_stream_set_seek_function(stream.get(), seekSink);
    if (opj_setup_encoder(codec.get(), &parameters, image.get()) != OPJ_TRUE ||
        opj_start_compress(codec.get(), image.get(), stream.get()) != OPJ_TRUE ||
        opj_encode(codec.get(), stream.get()) != OPJ_TRUE || opj_end_compress(codec.get(), stream.get()) != OPJ_TRUE) {
        return {};
    }
    return std::move(sink.data);
}

} // namespace

namespace {

// An own picture, read no larger than needed for `longestSide`.
Picture readOwn(const std::vector<std::uint8_t>& file, int longestSide) {
    const Format format = formatOf(file.data(), file.size());
    if (format == Format::Jpeg || format == Format::Png || format == Format::Gif || format == Format::Bmp) {
        // The own picture from the own disk: the reader's own limit on memory applies,
        // and a photo from a telephone is turned the right way up.
        QByteArray bytes(reinterpret_cast<const char*>(file.data()), qsizetype(file.size()));
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        reader.setAutoTransform(true);
        const QSize size = reader.size();
        if (size.isValid() && std::max(size.width(), size.height()) > 2 * longestSide) {
            reader.setScaledSize(
                size.scaled(2 * longestSide, 2 * longestSide, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
        }
        const QImage image = reader.read();
        return {image, format, image.isNull() ? Error::Damaged : Error::None};
    }
    return decode(file);
}

} // namespace

QImage thumbnail(const std::vector<std::uint8_t>& file, const QSize& box, bool own) {
    const QImage image = (own ? readOwn(file, std::max(box.width(), box.height())) : decode(file)).image;
    if (image.isNull() || (image.width() <= box.width() && image.height() <= box.height())) {
        return image;
    }
    return image.scaled(image.size().scaled(box, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)), Qt::IgnoreAspectRatio,
                        Qt::SmoothTransformation);
}

namespace {

// Small enough for `longestSide` and without transparency.
QImage fitted(QImage image, int longestSide) {
    if (std::max(image.width(), image.height()) > longestSide) {
        image = image.scaled(image.size().scaled(longestSide, longestSide, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)),
                             Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    if (image.hasAlphaChannel()) {
        QImage opaque(image.size(), QImage::Format_RGB32);
        opaque.fill(Qt::white);
        QPainter(&opaque).drawImage(0, 0, image);
        image = opaque;
    }
    return image.convertToFormat(QImage::Format_RGB32);
}

std::size_t budget(const QSize& size, double bitsPerPixel) {
    return std::size_t(double(size.width()) * double(size.height()) * bitsPerPixel / 8.0);
}

// Whether the file can go out as it is, being no larger than `most`.
bool goodAsItIs(const Picture& picture, std::size_t bytes, int longestSide, std::size_t most) {
    return (picture.format == Format::Jpeg || picture.format == Format::Jpeg2000) &&
           std::max(picture.image.width(), picture.image.height()) <= longestSide && bytes <= most;
}

Prepared unchanged(const std::vector<std::uint8_t>& file, const Picture& picture) {
    return {file, picture.format == Format::Jpeg ? "jpg" : "jp2", picture.image.width(), picture.image.height(),
            Error::None};
}

Prepared packed(std::vector<std::uint8_t> data, const char* extension, const QSize& size) {
    if (data.empty()) {
        return {{}, {}, 0, 0, Error::Damaged};
    }
    return {std::move(data), extension, size.width(), size.height(), Error::None};
}

} // namespace

Prepared prepare(const std::vector<std::uint8_t>& file, int longestSide, double bitsPerPixel) {
    const Picture picture = readOwn(file, longestSide);
    if (picture.error != Error::None) {
        return {{}, {}, 0, 0, picture.error};
    }
    if (goodAsItIs(picture, file.size(), longestSide, budget(picture.image.size(), bitsPerPixel))) {
        return unchanged(file, picture);
    }
    const QImage image = fitted(picture.image, longestSide);
    return packed(encodeJpeg2000(image, bitsPerPixel), "jp2", image.size());
}

double bitsFor(strippicture::Quality quality) {
    switch (quality) {
    case strippicture::Quality::Low:
        return 0.3;
    case strippicture::Quality::High:
        return 1.0;
    case strippicture::Quality::Normal:
        break;
    }
    return 0.6;
}

Prepared prepareStrips(const std::vector<std::uint8_t>& file, int longestSide, strippicture::Quality quality) {
    const Picture picture = readOwn(file, longestSide);
    if (picture.error != Error::None) {
        return {{}, {}, 0, 0, picture.error};
    }
    const QImage image = fitted(picture.image, longestSide);
    std::vector<std::uint8_t> data = strippicture::encode(image, quality, budget(image.size(), bitsFor(quality)));
    if (goodAsItIs(picture, file.size(), longestSide, data.size())) {
        return unchanged(file, picture);
    }
    return packed(std::move(data), "sxp", image.size());
}

} // namespace styxmtr::app::sstvimage
