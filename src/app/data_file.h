// Small files that may be sent and received besides pictures (HamDRM): a fixed list
// of extensions, and content that fits them.
//
// The bytes come from the air. They are stored, never opened.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <QString>
#include <QStringList>

namespace styxmtr::app::datafile {

inline constexpr std::size_t kMaxBytes = 500'000;

// txt, adi, csv, gpx, pdf
const QStringList& extensions();

// The extension of a name or path in lower case; empty if it is not on the list.
QString extensionOf(const QString& name);

// Whether the content can be what the extension says: a PDF begins like one, the
// others are text without zero bytes. Neither empty nor larger than kMaxBytes.
bool fits(const QString& extension, const std::vector<std::uint8_t>& data);

} // namespace styxmtr::app::datafile
