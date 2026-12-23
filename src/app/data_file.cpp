#include "app/data_file.h"

#include <algorithm>
#include <string_view>

#include <QFileInfo>

namespace styxmtr::app::datafile {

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

} // namespace styxmtr::app::datafile
