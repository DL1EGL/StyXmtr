// Received pictures (app/sstv_image.h): every format a station may send, and what
// must not hurt: damaged files, huge sizes, something else entirely.
#include <QtTest>

#include <cstdint>
#include <cstdlib>
#include <random>
#include <vector>

#include <QBuffer>
#include <QImage>

#include "app/sstv_image.h"

using namespace styxmtr::app;
using sstvimage::Error;
using sstvimage::Format;
using sstvimage::Picture;
using Bytes = std::vector<std::uint8_t>;

namespace {

Bytes fromArray(const QByteArray& raw) {
    return {raw.begin(), raw.end()};
}

Bytes fromFile(const char* name) {
    QFile file(QStringLiteral(STYXMTR_TEST_DATA_DIR "/sstv/") + QString::fromLatin1(name));
    return file.open(QIODevice::ReadOnly) ? fromArray(file.readAll()) : Bytes();
}

Bytes saved(const QImage& image, const char* format) {
    QByteArray raw;
    QBuffer buffer(&raw);
    buffer.open(QIODevice::WriteOnly);
    return image.save(&buffer, format, 100) ? fromArray(raw) : Bytes();
}

// What the small pictures in tests/data/sstv show.
QColor expected(int x, int y) {
    return {x * 4, y * 5, 255 - x * 2};
}

QImage small() {
    QImage image(64, 48, QImage::Format_RGB32);
    for (int y = 0; y < 48; ++y) {
        for (int x = 0; x < 64; ++x) {
            image.setPixelColor(x, y, expected(x, y));
        }
    }
    return image;
}

int distance(const QColor& a, const QColor& b) {
    return std::max({std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue())});
}

void put32(Bytes& data, std::size_t at, std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) {
        data[at + i] = std::uint8_t(value >> (24U - 8U * i));
    }
}

} // namespace

class TestSstvImage : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void farben_data() {
        QTest::addColumn<QByteArray>("data");
        QTest::addColumn<Format>("format");
        QTest::addColumn<int>("tolerance");
        const auto row = [](const char* name, const Bytes& data, Format format, int tolerance) {
            QTest::newRow(name) << QByteArray(reinterpret_cast<const char*>(data.data()), qsizetype(data.size()))
                                << format << tolerance;
        };
        row("jp2", fromFile("rgb.jp2"), Format::Jpeg2000, 0);
        row("j2k", fromFile("rgb.j2k"), Format::Jpeg2000, 0);
        row("jp2 ycc", fromFile("ycc.jp2"), Format::Jpeg2000, 3);
        row("jp2 rgba", fromFile("rgba.jp2"), Format::Jpeg2000, 0);
        row("gif", fromFile("colours.gif"), Format::Gif, 24);
        row("png", saved(small(), "png"), Format::Png, 0);
        row("bmp", saved(small(), "bmp"), Format::Bmp, 0);
        row("jpeg", saved(small(), "jpeg"), Format::Jpeg, 12);
    }

    void farben() {
        QFETCH(QByteArray, data);
        QFETCH(Format, format);
        QFETCH(int, tolerance);
        QVERIFY(!data.isEmpty());
        const Picture p = sstvimage::decode(fromArray(data));
        QCOMPARE(p.error, Error::None);
        QCOMPARE(p.format, format);
        QCOMPARE(p.image.size(), QSize(64, 48));
        for (int y = 0; y < 48; ++y) {
            for (int x = 0; x < 64; ++x) {
                const QColor got = p.image.pixelColor(x, y);
                QVERIFY2(distance(got, expected(x, y)) <= tolerance,
                         qPrintable(QStringLiteral("%1,%2 %3").arg(x).arg(y).arg(got.name())));
            }
        }
    }

    void grau() {
        for (const char* name : {"grey.jp2", "grey16.jp2"}) {
            const Picture p = sstvimage::decode(fromFile(name));
            QCOMPARE(p.error, Error::None);
            for (int x = 0; x < 64; ++x) {
                QCOMPARE(p.image.pixelColor(x, 20), QColor(x * 4, x * 4, x * 4));
            }
        }
    }

    void transparenz() {
        const Picture p = sstvimage::decode(fromFile("rgba.jp2"));
        QCOMPARE(p.image.pixelColor(10, 10).alpha(), 40);
        QCOMPARE(p.image.pixelColor(63, 10).alpha(), 252);
    }

    // A picture that went through the transmitter of QSSTV-Experimental and our receiver.
    void empfangen() {
        const Picture p = sstvimage::decode(fromFile("received.jp2"));
        QCOMPARE(p.error, Error::None);
        QCOMPARE(p.image.size(), QSize(320, 240));
        const QColor bars[] = {Qt::red, Qt::green, Qt::blue, Qt::white, Qt::black};
        for (int i = 0; i < 5; ++i) {
            QVERIFY(distance(p.image.pixelColor(42 + 56 * i, 50), bars[i]) < 25);
        }
        QVERIFY(distance(p.image.pixelColor(30, 200), QColor(23, 213, 150)) < 25);
    }

    // The beginning of a file that is still arriving: from a tenth on there is a
    // picture, and it comes closer to the whole one the more is there.
    void teilbild() {
        const Bytes whole = fromFile("received.jp2");
        const QImage target = sstvimage::decode(whole).image;
        QVERIFY(!target.isNull());
        double before = 1e9;
        for (const int percent : {10, 25, 50, 100}) {
            const Bytes start(whole.begin(), whole.begin() + std::ptrdiff_t(whole.size()) * percent / 100);
            const QImage part = sstvimage::decodeStart(start).image;
            QCOMPARE(part.size(), target.size());
            double sum = 0.0;
            for (int y = 0; y < target.height(); y += 8) {
                for (int x = 0; x < target.width(); x += 8) {
                    sum += distance(part.pixelColor(x, y), target.pixelColor(x, y));
                }
            }
            QVERIFY2(sum < before, qPrintable(QString::number(percent)));
            before = sum;
        }
        QCOMPARE(before, 0.0);
        // Every length: a picture or none, never anything worse.
        for (std::size_t n = 0; n < whole.size(); n += 7) {
            (void)sstvimage::decodeStart(Bytes(whole.begin(), whole.begin() + std::ptrdiff_t(n)));
        }
        QCOMPARE(sstvimage::decodeStart(fromArray("GIF89a")).error, Error::Damaged);
    }

    void unbekannt() {
        QCOMPARE(sstvimage::decode({}).error, Error::NotAPicture);
        QCOMPARE(sstvimage::decode(fromArray("MZ this is no picture")).error, Error::NotAPicture);
        // Scripts and links to files have no business here.
        QCOMPARE(sstvimage::decode(fromArray("<svg xmlns=\"http://www.w3.org/2000/svg\"/>")).error, Error::NotAPicture);
        const Picture avif = sstvimage::decode(fromArray(QByteArray::fromHex("00000020667479706176696600000000")));
        QCOMPARE(avif.error, Error::Unsupported);
        QCOMPARE(avif.format, Format::Avif);
    }

    // The header promises a picture that would fill the memory.
    void zuGross() {
        Bytes png = saved(small(), "png");
        put32(png, 16, 100'000);
        QVERIFY(sstvimage::decode(png).error != Error::None);
        QImage wide(sstvimage::kMaxSide + 1, 1, QImage::Format_RGB32);
        wide.fill(Qt::red);
        QCOMPARE(sstvimage::decode(saved(wide, "png")).error, Error::TooLarge);

        const Bytes j2k = fromFile("rgb.j2k");
        QVERIFY(j2k.size() > 100);
        Bytes big = j2k;
        put32(big, 8, 60'000);
        put32(big, 12, 60'000);
        QCOMPARE(sstvimage::decode(big).error, Error::TooLarge);
        Bytes tiles = j2k; // 64 x 48 tiles of one pixel
        put32(tiles, 24, 1);
        put32(tiles, 28, 1);
        QCOMPARE(sstvimage::decode(tiles).error, Error::TooLarge);
        Bytes components = j2k;
        components[40] = 0x40;
        QCOMPARE(sstvimage::decode(components).error, Error::Damaged);
    }

    void abgeschnitten() {
        for (const char* name : {"rgb.jp2", "rgb.j2k", "colours.gif"}) {
            const Bytes whole = fromFile(name);
            for (std::size_t size = 0; size < whole.size(); size += 7) {
                const Picture p = sstvimage::decode(Bytes(whole.begin(), whole.begin() + std::ptrdiff_t(size)));
                QVERIFY(p.image.isNull() == (p.error != Error::None));
            }
            QCOMPARE(sstvimage::decode(Bytes(whole.begin(), whole.begin() + 60)).error, Error::Damaged);
        }
    }

    // An own picture for sending: scaled down, as large as asked for, readable, and
    // recognisable from its first half.
    void vorbereiten() {
        QImage large(1'000, 700, QImage::Format_RGB32);
        for (int y = 0; y < large.height(); ++y) {
            for (int x = 0; x < large.width(); ++x) {
                large.setPixel(x, y, qRgb(x / 4, y / 3, (x / 50 + y / 50) % 2 * 200));
            }
        }
        const sstvimage::Prepared p = sstvimage::prepare(saved(large, "png"), 320, 0.6);
        QCOMPARE(p.error, Error::None);
        QCOMPARE(QSize(p.width, p.height), QSize(320, 224));
        QCOMPARE(p.extension, std::string("jp2"));
        const double budget = 320.0 * 224.0 * 0.6 / 8.0;
        QVERIFY2(double(p.data.size()) < budget * 1.05 && double(p.data.size()) > budget * 0.7,
                 std::to_string(p.data.size()).c_str());
        const QImage wanted = large.scaled(320, 224, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        const auto error = [&](const QImage& got) {
            double sum = 0.0;
            for (int y = 0; y < 224; ++y) {
                for (int x = 0; x < 320; ++x) {
                    sum += std::abs(qRed(got.pixel(x, y)) - qRed(wanted.pixel(x, y)));
                }
            }
            return sum / (320.0 * 224.0);
        };
        const Picture whole = sstvimage::decode(p.data);
        QCOMPARE(whole.image.size(), QSize(320, 224));
        QVERIFY(error(whole.image) < 8.0);
        const Picture half = sstvimage::decodeStart(
            Bytes(p.data.begin(), p.data.begin() + std::ptrdiff_t(p.data.size() / 2)));
        QCOMPARE(half.image.size(), QSize(320, 224));
        QVERIFY(error(half.image) < 20.0);
        // More bits, more bytes.
        QVERIFY(sstvimage::prepare(saved(large, "png"), 320, 1.2).data.size() > p.data.size());
    }

    // For the rows of the lists: fits into the box, a small one stays, junk gives nothing.
    void vorschau() {
        const auto file = [](const QSize& size) {
            QImage image(size, QImage::Format_RGB32);
            image.fill(Qt::darkGreen);
            QByteArray bytes;
            QBuffer buffer(&bytes);
            buffer.open(QIODevice::WriteOnly);
            image.save(&buffer, "PNG");
            return Bytes(bytes.begin(), bytes.end());
        };
        const QSize box(144, 96);
        for (const bool own : {true, false}) {
            QCOMPARE(sstvimage::thumbnail(file({900, 600}), box, own).size(), QSize(144, 96));
            QCOMPARE(sstvimage::thumbnail(file({300, 900}), box, own).size(), QSize(32, 96));
            QCOMPARE(sstvimage::thumbnail(file({4000, 2}), box, own).size(), QSize(144, 1));
            QCOMPARE(sstvimage::thumbnail(file({40, 30}), box, own).size(), QSize(40, 30));
            QVERIFY(sstvimage::thumbnail(Bytes{1, 2, 3}, box, own).isNull());
        }
        // Larger than a picture from the air may be, but fine as an own photo.
        const Bytes large = file({5000, 4000});
        QCOMPARE(sstvimage::thumbnail(large, box, true).size(), QSize(120, 96));
        QVERIFY(sstvimage::thumbnail(large, box, false).isNull());
    }

    void vorbereitenSonderfaelle() {
        // Small enough already: the very same bytes.
        const sstvimage::Prepared again = sstvimage::prepare(sstvimage::prepare(saved(small(), "png"), 320, 2.0).data,
                                                             320, 3.0);
        QCOMPARE(again.extension, std::string("jp2"));
        QCOMPARE(again.data, sstvimage::prepare(saved(small(), "png"), 320, 2.0).data);
        // Transparent becomes white, tiny pictures work, damaged ones say so.
        QImage clear(40, 30, QImage::Format_ARGB32);
        clear.fill(Qt::transparent);
        const Picture white = sstvimage::decode(sstvimage::prepare(saved(clear, "png"), 320, 1.0).data);
        QVERIFY(qGray(white.image.pixel(20, 15)) > 250);
        for (const QSize size : {QSize(1, 1), QSize(5, 3), QSize(3'000, 2)}) {
            QImage tiny(size, QImage::Format_RGB32);
            tiny.fill(Qt::red);
            const sstvimage::Prepared p = sstvimage::prepare(saved(tiny, "png"), 320, 1.0);
            QCOMPARE(p.error, Error::None);
            QCOMPARE(sstvimage::decode(p.data).image.size(), QSize(p.width, p.height));
        }
        // A photo from a telephone, 70 megapixels: more than is taken from the air.
        QImage photo(10'000, 7'000, QImage::Format_RGB888);
        photo.fill(Qt::darkGreen);
        const sstvimage::Prepared scaled = sstvimage::prepare(saved(photo, "jpg"), 800, 1.0);
        QCOMPARE(scaled.error, Error::None);
        QCOMPARE(QSize(scaled.width, scaled.height), QSize(800, 560));
        QCOMPARE(sstvimage::prepare({1, 2, 3}, 320, 1.0).error, Error::NotAPicture);
        QCOMPARE(sstvimage::prepare({}, 320, 1.0).error, Error::NotAPicture);
        Bytes cut = saved(small(), "png");
        cut.resize(40);
        QVERIFY(sstvimage::prepare(cut, 320, 1.0).error != Error::None);
    }

    // Bytes changed at random: an error or a wrong picture, nothing else.
    void stripsForTheAir() {
        using strippicture::Quality;
        QImage photo(900, 600, QImage::Format_RGB32);
        for (int y = 0; y < photo.height(); ++y) {
            for (int x = 0; x < photo.width(); ++x) {
                photo.setPixel(x, y, qRgb(x * 255 / 900, y * 255 / 600, (x / 40 + y / 40) % 2 * 200));
            }
        }
        const sstvimage::Prepared p = sstvimage::prepareStrips(saved(photo, "png"), 640, Quality::Normal);
        QCOMPARE(p.error, Error::None);
        QCOMPARE(p.extension, std::string("sxp"));
        QVERIFY(p.width == 640 && p.height == 426);
        QVERIFY(p.data.size() <
                sstvimage::prepare(saved(photo, "png"), 640, sstvimage::bitsFor(Quality::Normal)).data.size());
        const Picture back = sstvimage::decode(p.data);
        QCOMPARE(back.error, Error::None);
        QCOMPARE(back.format, sstvimage::Format::Strips);
        QCOMPARE(back.image.size(), QSize(640, 426));
        // Half of it: a picture so far, but not a complete one.
        const std::vector<std::uint8_t> half(p.data.begin(), p.data.begin() + std::ptrdiff_t(p.data.size() / 2));
        QCOMPARE(sstvimage::decodeStart(half).image.size(), QSize(640, 426));
        QVERIFY(sstvimage::decode(half).error != Error::None);
        // A file already smaller goes out as it is.
        const std::vector<std::uint8_t> small = sstvimage::prepare(saved(photo, "png"), 640, 0.02).data;
        QCOMPARE(sstvimage::prepareStrips(small, 640, Quality::High).data, small);
        QCOMPARE(sstvimage::prepareStrips({1, 2, 3}, 320, Quality::Low).error, Error::NotAPicture);
    }

    void beschaedigt() {
        std::mt19937 rng(4711);
        const auto below = [&](std::size_t n) { return std::size_t(rng()) % n; };
        for (const char* name : {"rgb.jp2", "rgb.j2k", "ycc.jp2", "grey16.jp2", "rgba.jp2", "colours.gif"}) {
            const Bytes whole = fromFile(name);
            QVERIFY(!whole.empty());
            for (int round = 0; round < 400; ++round) {
                Bytes data = whole;
                // Every other round hits the headers only.
                const std::size_t range = round % 2 == 0 ? data.size() : std::min<std::size_t>(data.size(), 220);
                for (std::size_t n = 1 + below(4); n > 0; --n) {
                    data[below(range)] = std::uint8_t(rng());
                }
                const Picture p = sstvimage::decode(data);
                QVERIFY(p.image.isNull() == (p.error != Error::None));
                QVERIFY(std::int64_t(p.image.width()) * p.image.height() <= sstvimage::kMaxPixels);
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestSstvImage)
#include "tst_sstv_image.moc"
