#include "app/data_file.h"

#include <algorithm>
#include <array>
#include <string_view>

#include <QFileInfo>
#include <QStringDecoder>

namespace styxmtr::app::datafile {

namespace {

// Windows-1252 from 0x80 to 0x9F; everything else is as in Latin-1. 0 = not assigned.
constexpr std::array<char16_t, 32> kWindows1252{
    0x20AC, 0,      0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
    0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178};

} // namespace

const QStringList& extensions() {
    static const QStringList list{QStringLiteral("txt"), QStringLiteral("adi"), QStringLiteral("csv"),
                                  QStringLiteral("gpx"), QStringLiteral("pdf")};
    return list;
}

QString extensionOf(const QString& name) {
    const QString extension = QFileInfo(name).suffix().toLower();
    return extensions().contains(extension) ? extension : QString();
}

bool fits(const QString& extension, const std::vector<std::uint8_t>& data) {
    if (!extensions().contains(extension) || data.empty() || data.size() > kMaxBytes) {
        return false;
    }
    if (extension == QLatin1String("pdf")) {
        constexpr std::string_view kStart = "%PDF-";
        return data.size() > kStart.size() && std::equal(kStart.begin(), kStart.end(), data.begin());
    }
    return std::find(data.begin(), data.end(), std::uint8_t(0)) == data.end();
}

std::vector<std::uint8_t> encodeText(const QString& text) {
    std::vector<std::uint8_t> out;
    for (const QChar c : text) {
        const char16_t code = c.unicode();
        const auto special = std::find(kWindows1252.begin(), kWindows1252.end(), code);
        if (code != 0 && (code < 0x80 || (code >= 0xA0 && code <= 0xFF))) {
            out.push_back(std::uint8_t(code));
        } else if (code != 0 && special != kWindows1252.end()) {
            out.push_back(std::uint8_t(0x80 + (special - kWindows1252.begin())));
        } else {
            const QByteArray utf8 = text.toUtf8();
            return {utf8.begin(), utf8.end()};
        }
    }
    return out;
}

QString decodeText(const std::vector<std::uint8_t>& data, qsizetype length) {
    QStringDecoder utf8(QStringDecoder::Utf8);
    QString text = utf8(QByteArrayView(data.data(), qsizetype(data.size())));
    if (utf8.hasError()) {
        text.clear();
        for (const std::uint8_t byte : data) {
            text += byte >= 0x80 && byte < 0xA0 ? QChar(kWindows1252[byte - 0x80U]) : QChar(byte);
        }
    }
    // Control characters and those that turn the direction of the text around.
    for (QChar& c : text) {
        if (c.category() == QChar::Other_Control || c.category() == QChar::Other_Format) {
            c = QLatin1Char(' ');
        }
    }
    return text.simplified().left(length);
}

} // namespace styxmtr::app::datafile
