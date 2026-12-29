// Pictures of the ALT-Modem (app/strip_picture.h): the way there and back, what is
// visible while parts are missing, and files that are damaged or lie.
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

#include <QImage>
#include <QPainter>

#include "app/sstv_image.h"
#include "app/strip_picture.h"

using namespace styxmtr::app;
using strippicture::Gap;
using strippicture::Picture;
using strippicture::Quality;
using Bytes = std::vector<std::uint8_t>;

namespace {

constexpr std::size_t kNoLimit = std::size_t(1) << 24U;

// Something with areas, edges, colours and fine detail.
QImage scene(int width, int height) {
    QImage image(width, height, QImage::Format_RGB32);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int wave = int(24.0 * std::sin(x * 0.31) * std::cos(y * 0.23));
            image.setPixel(x, y, qRgb(40 + 160 * x / width, 60 + 120 * y / height + wave, 200 - 150 * x / width));
        }
    }
    QPainter painter(&image);
    painter.fillRect(width / 8, height / 8, width / 4, height / 4, QColor(230, 40, 30));
    painter.fillRect(width / 2, height / 2, width / 4, height / 3, QColor(250, 220, 40));
    painter.setPen(QPen(Qt::white, 3));
    painter.drawLine(0, 0, width, height);
    return image;
}

// Mean squared difference over rows [from, to) as dB below full scale; higher is better.
double psnr(const QImage& a, const QImage& b, int from, int to) {
    double sum = 0.0;
    for (int y = from; y < to; ++y) {
        for (int x = 0; x < a.width(); ++x) {
            const QRgb p = a.pixel(x, y);
            const QRgb q = b.pixel(x, y);
            for (const int d : {qRed(p) - qRed(q), qGreen(p) - qGreen(q), qBlue(p) - qBlue(q)}) {
                sum += d * d;
            }
        }
    }
    return 10.0 * std::log10(255.0 * 255.0 / std::max(1e-9, sum / (3.0 * a.width() * (to - from))));
}

bool sameRows(const QImage& a, const QImage& b, int from, int to) {
    return a.copy(0, from, a.width(), to - from) == b.copy(0, from, b.width(), to - from);
}

std::size_t number(const Bytes& data, std::size_t at, std::size_t bytes) {
    std::size_t value = 0;
    for (std::size_t i = 0; i < bytes; ++i) {
        value = value << 8U | data[at + i];
    }
    return value;
}

// Where the parts lie, read as the description of the format says: 0 the preview.
std::vector<Gap> partsOf(const Bytes& data) {
    const std::size_t height = number(data, 6, 2);
    const std::size_t strip = number(data, 8, 2);
    const std::size_t count = (height + strip - 1) / strip;
    std::vector<Gap> parts;
    std::size_t at = 13 + 3 * count;
    for (std::size_t i = 0; i <= count; ++i) {
        parts.push_back({at, number(data, 10 + 3 * i, 3)});
        at += parts.back().bytes;
    }
    return parts;
}

} // namespace

class TestStripPicture : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void thereAndBack() {
        const QImage original = scene(640, 480);
        double last = 0.0;
        std::size_t size = 0;
        for (const Quality quality : {Quality::Low, Quality::Normal, Quality::High}) {
            const Bytes file = strippicture::encode(original, quality, kNoLimit);
            const Picture p = strippicture::decode(file);
            QVERIFY(p.complete());
            QCOMPARE(p.strips, 4);
            QCOMPARE(p.image.size(), original.size());
            const double match = psnr(original, p.image, 0, 480);
            QVERIFY2(match > 28.0, qPrintable(QString::number(match)));
            QVERIFY(match > last);
            QVERIFY(file.size() > size);
            last = match;
            size = file.size();
        }
    }

    // Others build on this: see the manual, chapter 17.
    void layoutOfTheFile() {
        const Bytes file = strippicture::encode(scene(322, 201), Quality::Normal, kNoLimit);
        QCOMPARE(Bytes(file.begin(), file.begin() + 4), (Bytes{'S', 'X', 'P', '1'}));
        QCOMPARE(number(file, 4, 2), std::size_t(322));
        QCOMPARE(number(file, 6, 2), std::size_t(201));
        QCOMPARE(number(file, 8, 2), std::size_t(64));
        const std::vector<Gap> parts = partsOf(file);
        QCOMPARE(parts.size(), std::size_t(5)); // the preview and 64 + 64 + 64 + 9 rows
        QCOMPARE(parts.back().from + parts.back().bytes, file.size());
        for (const Gap& part : parts) {
            QCOMPARE(int(file[part.from]), 0x0A); // an AV1 sequence header with a size field
        }
        QVERIFY(strippicture::isStripPicture(file.data(), file.size()));
        QVERIFY(!strippicture::isStripPicture(file.data(), 3));
    }

    // While it arrives: soon something of the whole picture, then sharp from the top.
    void growsWhileItArrives() {
        const QImage original = scene(640, 480);
        const Bytes file = strippicture::encode(original, Quality::Normal, kNoLimit);
        const std::vector<Gap> parts = partsOf(file);
        const QImage whole = strippicture::decode(file).image;
        std::size_t first = 0;
        int sharp = 0;
        for (std::size_t size = 0; size <= file.size(); size += 97) {
            const Picture p = strippicture::decode(Bytes(file.begin(), file.begin() + std::ptrdiff_t(size)));
            QVERIFY(p.sharp >= sharp);
            sharp = p.sharp;
            QCOMPARE(p.image.isNull(), size < parts[1].from);
            if (!p.image.isNull()) {
                first = first == 0 ? size : first;
                QCOMPARE(p.image.size(), original.size());
                QVERIFY(sameRows(p.image, whole, 0, std::min(480, 128 * sharp)));
                QVERIFY(psnr(original, p.image, 0, 480) > 15.0);
            }
        }
        QVERIFY2(first * 4 < file.size(), qPrintable(QStringLiteral("%1 of %2").arg(first).arg(file.size())));
        QCOMPARE(sharp, 3); // the last step ends before the end
    }

    void gapCostsOneStrip() {
        const Bytes file = strippicture::encode(scene(640, 480), Quality::Normal, kNoLimit);
        const std::vector<Gap> parts = partsOf(file);
        const QImage whole = strippicture::decode(file).image;
        for (int lost = 0; lost < 4; ++lost) {
            const Gap& part = parts[std::size_t(lost) + 1];
            const Gap gap{part.from + part.bytes / 2, 1};
            Bytes holed = file;
            holed[gap.from] ^= 0xFFU; // never looked at
            const Picture p = strippicture::decode(holed, {gap});
            QCOMPARE(p.sharp, 3);
            QVERIFY(p.preview);
            for (int i = 0; i < 4; ++i) {
                QCOMPARE(sameRows(p.image, whole, 128 * i, std::min(480, 128 * (i + 1))), i != lost);
            }
            QVERIFY(psnr(whole, p.image, 128 * lost, std::min(480, 128 * (lost + 1))) > 12.0);
        }
        // A gap over the border costs both, one that only touches none.
        QCOMPARE(strippicture::decode(file, {{parts[2].from - 1, 2}}).sharp, 2);
        QCOMPARE(strippicture::decode(file, {{parts[2].from, parts[2].bytes}}).sharp, 3);
    }

    void withoutPreviewOrHeader() {
        const Bytes file = strippicture::encode(scene(640, 480), Quality::Normal, kNoLimit);
        const std::vector<Gap> parts = partsOf(file);
        const QImage whole = strippicture::decode(file).image;
        QVERIFY(strippicture::decode(file, {parts[0]}).complete());
        const Picture bare = strippicture::decode(file, {parts[0], parts[2]});
        QVERIFY(!bare.preview);
        QCOMPARE(bare.sharp, 3);
        QCOMPARE(qAlpha(bare.image.pixel(300, 200)), 0);
        QCOMPARE(qAlpha(bare.image.pixel(300, 20)), 255);
        QVERIFY(sameRows(bare.image.convertToFormat(QImage::Format_RGB32), whole, 0, 128));
        const Picture nothing = strippicture::decode(file, {{parts[0].from, file.size() - parts[0].from}});
        QVERIFY(nothing.image.isNull());
        QCOMPARE(nothing.strips, 4);
        QVERIFY(strippicture::decode(file, {{12, 1}}).image.isNull());
        QCOMPARE(strippicture::decode(file, {{12, 1}}).strips, 0);
        QVERIFY(strippicture::decode({}).image.isNull());
    }

    void staysBelowTheLimit() {
        std::mt19937 random(5);
        QImage noise(320, 240, QImage::Format_RGB32);
        for (int y = 0; y < 240; ++y) {
            for (int x = 0; x < 320; ++x) {
                noise.setPixel(x, y, QRgb(0xFF000000U | (random() & 0xFFFFFFU)));
            }
        }
        const std::size_t free = strippicture::encode(noise, Quality::High, kNoLimit).size();
        const Bytes limited = strippicture::encode(noise, Quality::High, free / 2);
        QVERIFY(!limited.empty());
        QVERIFY(limited.size() <= free / 2);
        QVERIFY(strippicture::decode(limited).complete());
    }

    void unusualSizes() {
        for (const QSize size : {QSize(1, 1), QSize(2, 3), QSize(5, 700), QSize(700, 5), QSize(333, 65), QSize(64, 129),
                                 QSize(1280, 321)}) {
            const QImage original = scene(size.width(), size.height());
            const Picture p = strippicture::decode(strippicture::encode(original, Quality::High, kNoLimit));
            QVERIFY2(p.complete(), qPrintable(QStringLiteral("%1 x %2").arg(size.width()).arg(size.height())));
            QCOMPARE(p.image.size(), size);
            QVERIFY(psnr(original, p.image, 0, size.height()) > 20.0);
        }
        QVERIFY(strippicture::encode({}, Quality::Normal, kNoLimit).empty());
        QImage wide(sstvimage::kMaxSide + 1, 1, QImage::Format_RGB32);
        wide.fill(Qt::white);
        QVERIFY(strippicture::encode(wide, Quality::Normal, kNoLimit).empty());
    }

    void headersThatLie() {
        const Bytes file = strippicture::encode(scene(320, 240), Quality::Normal, kNoLimit);
        const auto with = [&](std::size_t at, int high, int low) {
            Bytes changed = file;
            changed[at] = std::uint8_t(high);
            changed[at + 1] = std::uint8_t(low);
            return strippicture::decode(changed);
        };
        QVERIFY(with(4, 0, 0).image.isNull());       // no width
        QVERIFY(with(4, 0xFF, 0xFF).image.isNull()); // far too wide
        QVERIFY(with(6, 0xFF, 0xFF).image.isNull());
        QVERIFY(with(8, 0, 0).image.isNull());  // no strips
        QVERIFY(with(8, 0, 2).image.isNull());  // thousands of them
        QVERIFY(with(8, 0, 65).image.isNull()); // odd
        // Parts of another size than the header says are not shown.
        QCOMPARE(with(4, 1, 0x50).sharp, 0);
        QVERIFY(with(4, 1, 0x50).image.isNull());
        // A part that claims to be longer than the file.
        QCOMPARE(with(13, 0xFF, 0xFF).sharp, 0);
        QVERIFY(with(13, 0xFF, 0xFF).preview);
    }

    // The picture printed in the manual (section 17.11), made by another encoder.
    void pictureInTheManual() {
        const QByteArray hex(
            "5358503100200020001000002D0000260000260A081808BF6880868342322117878786218492493E454000903E"
            "B0D3FD8AFADE26CCE04E70A5B3EB6594A61A120A091810FFED1010D06840321917878786218492493E400000AE"
            "BC3B178082A6FBBDED131ED00A091810FFED1010D06840321917878786218492493E400000AEBC3B177CB5818C"
            "C9051594D0");
        const QByteArray bytes = QByteArray::fromHex(hex);
        QCOMPARE(bytes.size(), 140);
        const Picture p = strippicture::decode({bytes.begin(), bytes.end()});
        QVERIFY(p.complete());
        QCOMPARE(p.strips, 2);
        QCOMPARE(p.image.size(), QSize(32, 32));
        const auto near = [&](int x, int y, const QColor& want) {
            const QColor c = p.image.pixelColor(x, y);
            return std::abs(c.red() - want.red()) <= 1 && std::abs(c.green() - want.green()) <= 1 &&
                   std::abs(c.blue() - want.blue()) <= 1;
        };
        QVERIFY(near(8, 8, QColor(200, 40, 40)) && near(31, 31, QColor(30, 60, 190)));
    }

    void damagedBytes() {
        const Bytes file = strippicture::encode(scene(320, 240), Quality::Normal, kNoLimit);
        std::mt19937 random(7);
        for (int run = 0; run < 600; ++run) {
            Bytes data = file;
            const int hits = 1 + int(random() % 6);
            for (int i = 0; i < hits; ++i) {
                data[random() % data.size()] = std::uint8_t(random());
            }
            if (run % 3 == 0) {
                data.resize(random() % data.size());
            }
            const Picture p = strippicture::decode(data);
            QVERIFY(std::int64_t(p.image.width()) * p.image.height() <= sstvimage::kMaxPixels);
            QVERIFY(p.sharp <= p.strips);
        }
    }
};

QTEST_GUILESS_MAIN(TestStripPicture)
#include "tst_strip_picture.moc"
