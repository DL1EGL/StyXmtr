#include "service/token.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRandomGenerator>

#include <stdexcept>

namespace styxmtr::token {

std::pair<std::string, bool> loadOrCreate(const std::string& path) {
    const QString file = QString::fromStdString(path);
    {
        QFile existing(file);
        if (existing.open(QIODevice::ReadOnly)) {
            const std::string text = existing.readAll().trimmed().toStdString();
            if (!text.empty()) {
                return {text, false};
            }
        }
    }
    static const char digits[] = "0123456789abcdef";
    std::string token;
    for (int i = 0; i < 32; ++i) {
        token += digits[QRandomGenerator::system()->bounded(16)];
    }
    QDir().mkpath(QFileInfo(file).absolutePath());
    QFile out(file);
    // Create and restrict first, then write.
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        throw std::runtime_error("Schluesseldatei laesst sich nicht schreiben: " + path);
    }
    out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    out.write((token + "\n").c_str());
    return {token, true};
}

bool equalConstantTime(const std::string& a, const std::string& b) {
    unsigned char difference = a.size() == b.size() ? 0 : 1;
    const std::size_t n = a.size() > b.size() ? a.size() : b.size();
    for (std::size_t i = 0; i < n; ++i) {
        const unsigned char x = i < a.size() ? static_cast<unsigned char>(a[i]) : 0;
        const unsigned char y = i < b.size() ? static_cast<unsigned char>(b[i]) : 0;
        difference |= static_cast<unsigned char>(x ^ y);
    }
    return difference == 0;
}

} // namespace styxmtr::token
