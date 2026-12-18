#include "core/licensing.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>

#include <algorithm>
#include <cctype>

#include "core/config.h"
#include "core/ed25519.h"
#include "wire/json.h"

namespace styxmtr::licensing {

using wire::Value;

namespace {

constexpr qint64 kClockSlackSeconds = 24 * 3600;

std::optional<QDateTime> parseMoment(const Value& value) {
    if (value.kind() != Value::Kind::String) {
        return std::nullopt;
    }
    QDateTime moment = QDateTime::fromString(QString::fromStdString(value.asString()), Qt::ISODate);
    if (!moment.isValid()) {
        return std::nullopt;
    }
    if (moment.timeSpec() == Qt::LocalTime) {
        moment.setTimeZone(QTimeZone::UTC);
    }
    return moment;
}

std::string isoSeconds(const QDateTime& moment) {
    return moment.toUTC().toString(Qt::ISODate).toStdString();
}

QDateTime effectiveNow(const QDateTime& now, const Value& state) {
    const std::optional<QDateTime> lastSeen = parseMoment(state.get("last_seen"));
    if (lastSeen && now < lastSeen->addSecs(-kClockSlackSeconds)) {
        return *lastSeen;
    }
    return now;
}

std::string text(const Value& v) {
    return v.kind() == Value::Kind::String ? v.asString() : std::string();
}

} // namespace

std::string publicKey() {
    return QByteArray::fromHex("514ce182c6d10a5e794bbbd500863b40b380b5c15f1fde063e57b0bf839ae2c8").toStdString();
}

// The texts of InvalidKey are German and marked for lupdate (context "licensing");
// the user interface translates them (Radio::installKey).
Key parseKey(const std::string& textIn, const std::string& publicKey) {
    std::string compact;
    for (const char c : textIn) {
        if (!std::isspace(static_cast<unsigned char>(c))) {
            compact += c;
        }
    }
    std::string upperHead = compact.substr(0, kKeyPrefix.size());
    std::transform(upperHead.begin(), upperHead.end(), upperHead.begin(),
                   [](unsigned char c) { return char(std::toupper(c)); });
    if (upperHead == kLogRunnerPrefix) {
        throw InvalidKey(
            "app",
            QT_TRANSLATE_NOOP("licensing",
                              "Das ist ein LogRunner-Schlüssel. StyXmtr braucht einen eigenen, beginnend mit PT1-."));
    }
    if (upperHead != kKeyPrefix) {
        throw InvalidKey("format", QT_TRANSLATE_NOOP("licensing", "Das ist kein StyXmtr-Schlüssel."));
    }
    const std::string body = compact.substr(kKeyPrefix.size());
    const std::size_t dot = body.find('.');
    const std::string payloadPart = body.substr(0, dot);
    const std::string signaturePart = dot == std::string::npos ? std::string() : body.substr(dot + 1);
    const auto decode = [](const std::string& part) {
        const auto result = QByteArray::fromBase64Encoding(
            QByteArray::fromStdString(part), QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
        if (!result) {
            throw InvalidKey("format", QT_TRANSLATE_NOOP("licensing", "Der Schlüssel ist beschädigt."));
        }
        return result.decoded.toStdString();
    };
    const std::string raw = decode(payloadPart);
    const std::string signature = decode(signaturePart);
    if (!ed25519::verify(publicKey, raw, signature)) {
        throw InvalidKey("signature", QT_TRANSLATE_NOOP("licensing", "Die Unterschrift des Schlüssels ist ungültig."));
    }
    Value data;
    std::string app;
    try {
        data = wire::parseJson(raw);
        app = text(data.get("app"));
    } catch (const std::exception&) {
        throw InvalidKey("content", QT_TRANSLATE_NOOP("licensing", "Der Schlüssel ist unvollständig."));
    }
    // The application is in the signed part: the prefix can be swapped,
    // "app" cannot. Without "app" it is a version 1 LogRunner key or an early
    // StyXmtr key that has to be reissued.
    if (app != kAppId) {
        throw InvalidKey("app", QT_TRANSLATE_NOOP(
                                    "licensing", "Der Schlüssel gehört zu einer anderen Anwendung, nicht zu StyXmtr."));
    }
    try {
        Key key;
        key.id = text(data.get("id"));
        key.callsign = text(data.get("call"));
        std::transform(key.callsign.begin(), key.callsign.end(), key.callsign.begin(),
                       [](unsigned char c) { return char(std::toupper(c)); });
        key.holder = text(data.get("name"));
        key.issued = QDate::fromString(QString::fromStdString(text(data.get("iss"))), Qt::ISODate);
        if (key.id.empty() || key.callsign.empty() || !key.issued.isValid()) {
            throw InvalidKey("content", QT_TRANSLATE_NOOP("licensing", "Der Schlüssel ist unvollständig."));
        }
        return key;
    } catch (const InvalidKey&) {
        throw;
    } catch (const std::exception&) {
        throw InvalidKey("content", QT_TRANSLATE_NOOP("licensing", "Der Schlüssel ist unvollständig."));
    }
}

std::string baseCallsign(const std::string& call) {
    std::string upper = call;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return char(std::toupper(c)); });
    std::vector<std::string> parts;
    std::string current;
    for (const char c : upper + "/") {
        if (c == '/') {
            const auto first = current.find_first_not_of(" \t");
            const auto last = current.find_last_not_of(" \t");
            if (first != std::string::npos) {
                parts.push_back(current.substr(first, last - first + 1));
            }
            current.clear();
        } else {
            current += c;
        }
    }
    std::string best;
    for (const std::string& part : parts) {
        const bool digit = std::any_of(part.begin(), part.end(), [](unsigned char c) { return std::isdigit(c); });
        const bool alpha = std::any_of(part.begin(), part.end(), [](unsigned char c) { return std::isalpha(c); });
        if (digit && alpha && part.size() > best.size()) {
            best = part;
        }
    }
    if (best.empty()) {
        return parts.empty() ? std::string() : parts.front();
    }
    return best;
}

bool isPrerelease(const std::string& version) {
    static const QRegularExpression pattern(QStringLiteral("\\d(a|b|rc|dev)\\d*$"),
                                            QRegularExpression::CaseInsensitiveOption);
    return pattern.match(QString::fromStdString(version).trimmed()).hasMatch();
}

Value Status::toValue() const {
    Value out = Value::map();
    out.set("mode", Value::string(mode));
    out.set("usable", Value::boolean(usable));
    out.set("expires", Value::string(expires.isValid() ? expires.toString(Qt::ISODate).toStdString() : ""));
    out.set("days_left", Value::integer(daysLeft));
    out.set("callsign", Value::string(callsign));
    out.set("holder", Value::string(holder));
    out.set("key_id", Value::string(keyId));
    out.set("problem", Value::string(problem));
    out.set("remind", Value::boolean(remind));
    return out;
}

Status evaluate(const std::string& version, const QDateTime& now, const Value& state, const std::string& callsign,
                const std::optional<QDate>& released, const std::string& publicKey) {
    const QDate today = effectiveNow(now, state).toUTC().date();
    // The stored key, and whether it matches the station's callsign.
    std::optional<Key> key;
    std::string problem;
    const std::string keyText = text(state.get("key"));
    if (!keyText.empty()) {
        try {
            key = parseKey(keyText, publicKey);
        } catch (const InvalidKey&) {
            key.reset();
        }
    }
    if (key && !callsign.empty() && baseCallsign(key->callsign) != baseCallsign(callsign)) {
        problem = "callsign";
    }
    Status out;
    if (key) {
        out.callsign = key->callsign;
        out.holder = key->holder;
        out.keyId = key->id;
    }
    if (isPrerelease(version)) {
        // A beta: free until 90 days after its build; a key does not change that.
        out.mode = "beta";
        out.usable = true;
        if (released && released->isValid()) {
            out.expires = released->addDays(kBetaDays);
            out.daysLeft = int(today.daysTo(out.expires));
            if (out.daysLeft < 0) {
                out.mode = "beta_expired";
                out.usable = false;
            } else {
                out.remind = out.daysLeft < kReminderDays;
            }
        }
        return out;
    }
    if (key && problem.empty()) {
        out.mode = "registered";
        out.usable = true;
        return out;
    }
    if (const std::optional<QDateTime> started = parseMoment(state.get("trial_started"))) {
        const QDate end = started->toUTC().date().addDays(kTrialDays);
        const int days = int(today.daysTo(end));
        if (days >= 0) {
            out.mode = "trial";
            out.usable = true;
            out.expires = end;
            out.daysLeft = days;
            out.problem = problem;
            out.remind = days < kReminderDays;
            return out;
        }
    }
    out.mode = "expired";
    out.usable = false;
    out.problem = problem.empty() ? "trial_over" : problem;
    return out;
}

std::string defaultStatePath() {
    return QDir(QString::fromStdString(core::configDir()))
        .filePath(QStringLiteral("styxmtr-activation.json"))
        .toStdString();
}

Value readState(const std::string& path) {
    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::ReadOnly)) {
        return Value::map();
    }
    try {
        const Value data = wire::parseJson(file.readAll().toStdString());
        return data.kind() == Value::Kind::Map ? data : Value::map();
    } catch (const std::exception&) {
        return Value::map();
    }
}

void writeState(const std::string& path, const Value& state) {
    const QString name = QString::fromStdString(path);
    QDir().mkpath(QFileInfo(name).absolutePath());
    QSaveFile file(name);
    if (!file.open(QIODevice::WriteOnly)) {
        throw std::runtime_error("lässt sich nicht schreiben: " + path);
    }
    const std::string text = wire::writeJson(state) + "\n";
    file.write(text.data(), qint64(text.size()));
    if (!file.commit()) {
        throw std::runtime_error("lässt sich nicht schreiben: " + path);
    }
}

Status check(const std::string& statePath, const std::string& version, const std::string& callsign,
             const std::optional<QDate>& released, const QDateTime& now) {
    Value state = readState(statePath);
    bool changed = false;
    if (text(state.get("trial_started")).empty() && !isPrerelease(version)) {
        state.set("trial_started", Value::string(isoSeconds(now)));
        changed = true;
    }
    const QDateTime current = effectiveNow(now, state);
    const std::optional<QDateTime> lastSeen = parseMoment(state.get("last_seen"));
    if (!lastSeen || current > *lastSeen) {
        state.set("last_seen", Value::string(isoSeconds(current)));
        changed = true;
    }
    if (changed) {
        try {
            writeState(statePath, state);
        } catch (const std::exception&) {
            // A state that cannot be written does not stop anyone.
        }
    }
    return evaluate(version, now, state, callsign, released);
}

Key installKey(const std::string& statePath, const std::string& textIn, const std::string& publicKey) {
    const Key key = parseKey(textIn, publicKey);
    Value state = readState(statePath);
    std::string compact;
    for (const char c : textIn) {
        if (!std::isspace(static_cast<unsigned char>(c))) {
            compact += c;
        }
    }
    state.set("key", Value::string(compact));
    writeState(statePath, state);
    return key;
}

std::optional<QDate> releaseDate() {
#ifdef STYXMTR_BUILD_DATE
    const QDate date = QDate::fromString(QStringLiteral(STYXMTR_BUILD_DATE), Qt::ISODate);
    if (date.isValid()) {
        return date;
    }
#endif
    return std::nullopt;
}

} // namespace styxmtr::licensing
