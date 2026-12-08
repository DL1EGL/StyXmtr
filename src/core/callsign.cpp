#include "core/callsign.h"

#include <QString>

#include <cctype>
#include <set>

namespace styxmtr::core {

namespace {

const std::string kTopicReserved = "/+#";

std::string pyRepr(const std::string& text) {
    // Python's repr for text without single quotes in it.
    return "'" + text + "'";
}

} // namespace

std::string normaliseCallsign(const std::string& text) {
    return QString::fromUtf8(text.c_str()).trimmed().toUpper().toStdString();
}

std::vector<std::string> checkCallsign(const std::string& text) {
    const std::string call = normaliseCallsign(text);
    if (call.empty()) {
        return {"Rufzeichen ist leer"};
    }
    std::vector<std::string> out;
    const QString wide = QString::fromStdString(call);
    if (static_cast<std::size_t>(wide.size()) > kMaxCallsignLength) {
        out.push_back("Rufzeichen " + pyRepr(call) + " ist länger als " + std::to_string(kMaxCallsignLength) +
                      " Zeichen");
    }
    std::set<char32_t> reserved;
    std::set<char32_t> other;
    bool ascii = true;
    for (const char32_t c : wide.toStdU32String()) {
        if (c < 128 && kTopicReserved.find(static_cast<char>(c)) != std::string::npos) {
            reserved.insert(c);
        } else if (c >= 128) {
            ascii = false; // Python: isalnum() is true for umlauts, so only "not ASCII"
        } else if (!std::isalnum(static_cast<int>(c))) {
            other.insert(c);
        }
    }
    auto listed = [](const std::set<char32_t>& chars) {
        std::string joined;
        for (const char32_t c : chars) {
            joined += (joined.empty() ? "" : " und ") + std::string("'") + static_cast<char>(c) + "'";
        }
        return joined;
    };
    if (!reserved.empty()) {
        out.push_back("Rufzeichen " + pyRepr(call) + " enthält " + listed(reserved) +
                      " - in einem MQTT-Thema ist das Struktur, keine Angabe. Ein Zusatz wie '/P' kann nicht "
                      "in die Baumwurzel");
    }
    if (!other.empty()) {
        out.push_back("Rufzeichen " + pyRepr(call) + " enthält " + listed(other) +
                      " - erlaubt sind Buchstaben und Ziffern");
    }
    if (!ascii) {
        out.push_back("Rufzeichen " + pyRepr(call) + " ist nicht ASCII");
    }
    return out;
}

} // namespace styxmtr::core
