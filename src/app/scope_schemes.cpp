#include "app/scope_schemes.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QPainter>
#include <QSaveFile>
#include <QSettings>

#include <algorithm>
#include <optional>

#include "app/settings_file.h"
#include "base/log.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "styxmtr.colors";
constexpr int kMaxNameLength = 60;

std::optional<QRgb> colorOf(const QJsonValue& value) {
    const QString text = value.toString().trimmed();
    if (!text.startsWith(QLatin1Char('#'))) {
        return std::nullopt;
    }
    const QColor color(text);
    if (!color.isValid()) {
        return std::nullopt;
    }
    return qRgb(color.red(), color.green(), color.blue());
}

QString hex(QRgb rgb) {
    return QColor::fromRgb(rgb).name(QColor::HexRgb);
}

// One colour only: black in front of it, as in WSJT-X/JS8Call.
std::vector<QRgb> completed(std::vector<QRgb> map) {
    if (map.size() == 1) {
        map.insert(map.begin(), qRgb(0, 0, 0));
    }
    return condensed(map);
}

// The names of the built-in schemes cannot be taken by own ones.
bool reserved(const QString& name) {
    for (const BuiltinScheme& builtin : builtinSchemes()) {
        if (name.compare(builtin.name, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

// A file name the file systems of all three systems accept.
QString fileStem(const QString& name) {
    QString stem;
    for (const QChar c : name) {
        stem += c.unicode() < 0x20 || QStringLiteral("<>:\"/\\|?*").contains(c) ? QLatin1Char('_') : c;
    }
    while (!stem.isEmpty() && (stem.endsWith(QLatin1Char('.')) || stem.endsWith(QLatin1Char(' ')))) {
        stem.chop(1);
    }
    stem = stem.trimmed();
    if (stem.isEmpty()) {
        stem = QStringLiteral("scheme");
    }
    static const QStringList devices = {QStringLiteral("CON"), QStringLiteral("PRN"), QStringLiteral("AUX"),
                                        QStringLiteral("NUL")};
    const QString upper = stem.section(QLatin1Char('.'), 0, 0).toUpper();
    if (devices.contains(upper) ||
        (upper.size() == 4 && (upper.startsWith(QStringLiteral("COM")) || upper.startsWith(QStringLiteral("LPT"))) &&
         upper.at(3).isDigit())) {
        stem.prepend(QLatin1Char('_'));
    }
    return stem;
}

} // namespace

ScopeSchemes::ScopeSchemes() = default;

ScopeSchemes* ScopeSchemes::instance() {
    static ScopeSchemes* schemes = new ScopeSchemes;
    return schemes;
}

void paintCurveFill(QPainter* painter, const QList<QLineF>& strokes, const QLinearGradient& gradient,
                    const QColor& curve, const QString& fill) {
    if (fill == QLatin1String("line")) {
        return;
    }
    if (fill == QLatin1String("solid")) {
        // Between the two ends of the gradient (0.70 and 0.22).
        QColor even = curve;
        even.setAlphaF(0.45f);
        painter->setPen(QPen(even, 1.0));
    } else {
        painter->setPen(QPen(QBrush(gradient), 1.0));
    }
    painter->drawLines(strokes);
}

ScopeSchemes* ScopeSchemes::create(QQmlEngine*, QJSEngine*) {
    ScopeSchemes* schemes = instance();
    QJSEngine::setObjectOwnership(schemes, QJSEngine::CppOwnership);
    return schemes;
}

void ScopeSchemes::setFolder(const QString& folder) {
    folder_ = folder;
    loaded_ = false;
    entries_.clear();
    Q_EMIT changed();
}

QString ScopeSchemes::folder() const {
    return folder_.isEmpty() ? QDir(settingsFolder()).filePath(QStringLiteral("ColorSchemes")) : folder_;
}

void ScopeSchemes::ensureLoaded() const {
    if (!loaded_) {
        load();
    }
}

void ScopeSchemes::load() const {
    loaded_ = true;
    entries_.clear();
    const QDir dir(folder());
    for (const QFileInfo& info : dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly)) {
            log::warning(kLog, "Farbschema nicht lesbar: " + info.fileName().toStdString());
            continue;
        }
        const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
        Entry entry;
        entry.name = object.value(QStringLiteral("name")).toString().trimmed();
        entry.author = object.value(QStringLiteral("author")).toString().trimmed();
        for (const QJsonValue value : object.value(QStringLiteral("map")).toArray()) {
            if (const auto color = colorOf(value)) {
                entry.map.push_back(*color);
            } else {
                entry.map.clear();
                break;
            }
        }
        entry.map = completed(entry.map);
        if (const auto curve = colorOf(object.value(QStringLiteral("curve")))) {
            entry.curve = QColor::fromRgb(*curve);
        }
        if (const QString fill = object.value(QStringLiteral("fill")).toString(); knownFill(fill)) {
            entry.fill = fill;
        }
        entry.file = info.filePath();
        if (entry.name.isEmpty() || entry.map.size() < 2) {
            log::warning(kLog, "Farbschema übersprungen, ohne Name oder Farben: " + info.fileName().toStdString());
            continue;
        }
        if (reserved(entry.name) || find(entry.name)) {
            log::warning(kLog, "Farbschema übersprungen, Name doppelt: " + info.fileName().toStdString());
            continue;
        }
        entries_.push_back(std::move(entry));
    }
    sortEntries();
}

void ScopeSchemes::sortEntries() const {
    std::sort(entries_.begin(), entries_.end(), [](const Entry& a, const Entry& b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
}

void ScopeSchemes::reload() {
    load();
    Q_EMIT changed();
}

QStringList ScopeSchemes::installShipped() {
    QSettings settings;
    const QString key = QStringLiteral("colorschemes/shipped");
    QStringList offered = settings.value(key).toStringList();
    ensureLoaded();
    QStringList copied;
    const QDir shipped(QStringLiteral(":/colorschemes"));
    for (const QFileInfo& info : shipped.entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name)) {
        const QString name = info.completeBaseName();
        if (offered.contains(name, Qt::CaseInsensitive)) {
            continue;
        }
        offered << name;
        if (find(name) != nullptr) {
            continue; // an own scheme of that name stays as it is
        }
        const QString target = QDir(folder()).filePath(info.fileName());
        if (!QDir().mkpath(folder()) || QFileInfo::exists(target) || !QFile::copy(info.filePath(), target)) {
            log::warning(kLog, "Mitgeliefertes Farbschema nicht angelegt: " + target.toStdString());
            continue;
        }
        // Files from the resource are read-only; the copy is the user's to edit.
        QFile::setPermissions(target, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
        copied << name;
    }
    settings.setValue(key, offered);
    if (!copied.isEmpty()) {
        log::info(kLog, "Mitgelieferte Farbschemata angelegt: " + copied.join(QStringLiteral(", ")).toStdString());
        reload();
    }
    return copied;
}

const ScopeSchemes::Entry* ScopeSchemes::find(const QString& name) const {
    const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& entry) {
        return entry.name.compare(name, Qt::CaseInsensitive) == 0;
    });
    return it == entries_.end() ? nullptr : &*it;
}

QVariantList ScopeSchemes::builtins() const {
    QVariantList out;
    for (const BuiltinScheme& builtin : builtinSchemes()) {
        out << QVariantMap{{QStringLiteral("value"), builtin.id}, {QStringLiteral("text"), builtin.name}};
    }
    return out;
}

QStringList ScopeSchemes::names() const {
    ensureLoaded();
    QStringList out;
    for (const Entry& entry : entries_) {
        out << entry.name;
    }
    return out;
}

ScopePalette ScopeSchemes::palette(const QString& choice) const {
    if (choice == QStringLiteral("preview") && previewing_) {
        return preview_;
    }
    if (choice.startsWith(QStringLiteral("user:"))) {
        ensureLoaded();
        if (const Entry* entry = find(choice.mid(5))) {
            ScopePalette own = userPalette(entry->map, entry->curve);
            own.fill = entry->fill;
            return own;
        }
    }
    return builtinPalette(choice);
}

QVariantMap ScopeSchemes::scheme(const QString& name) const {
    ensureLoaded();
    const Entry* entry = find(name);
    if (!entry) {
        return {};
    }
    QStringList map;
    for (const QRgb rgb : entry->map) {
        map << hex(rgb);
    }
    return {{QStringLiteral("name"), entry->name},
            {QStringLiteral("author"), entry->author},
            {QStringLiteral("map"), map},
            {QStringLiteral("curve"), userPalette(entry->map, entry->curve).curve.name(QColor::HexRgb)},
            {QStringLiteral("fill"), entry->fill}};
}

QVariantMap ScopeSchemes::schemeOf(const QString& choice) const {
    if (choice.startsWith(QStringLiteral("user:"))) {
        QVariantMap own = scheme(choice.mid(5));
        if (!own.isEmpty()) {
            own.insert(QStringLiteral("builtin"), false);
            return own;
        }
    }
    const std::vector<BuiltinScheme>& schemes = builtinSchemes();
    const auto known = std::find_if(schemes.begin(), schemes.end(),
                                    [&choice](const BuiltinScheme& b) { return b.id == choice; });
    const BuiltinScheme& shown = known != schemes.end() ? *known : schemes.front();
    const ScopePalette builtin = builtinPalette(shown.id);
    QStringList map;
    for (const QRgb rgb : builtin.map) {
        map << hex(rgb);
    }
    return {{QStringLiteral("name"), shown.name},
            {QStringLiteral("id"), shown.id},
            {QStringLiteral("author"), QString()},
            {QStringLiteral("map"), map},
            {QStringLiteral("curve"), builtin.curve.name(QColor::HexRgb)},
            {QStringLiteral("fill"), builtin.fill},
            {QStringLiteral("builtin"), true}};
}

void ScopeSchemes::setPreview(const QStringList& map, const QString& curve, const QString& fill) {
    std::vector<QRgb> colors;
    for (const QString& text : map) {
        if (const auto color = colorOf(QJsonValue(text))) {
            colors.push_back(*color);
        }
    }
    const auto trace = colorOf(QJsonValue(curve));
    preview_ = userPalette(condensed(colors), trace ? QColor::fromRgb(*trace) : QColor());
    preview_.fill = knownFill(fill) ? fill : QStringLiteral("gradient");
    previewing_ = true;
    Q_EMIT previewChanged();
}

void ScopeSchemes::clearPreview() {
    if (!previewing_) {
        return;
    }
    previewing_ = false;
    Q_EMIT previewChanged();
}

QString ScopeSchemes::nameError(const QString& name, const QString& except) const {
    if (name.isEmpty()) {
        return tr("Das Farbschema braucht einen Namen.");
    }
    if (name.size() > kMaxNameLength) {
        return tr("Der Name ist länger als %1 Zeichen.").arg(kMaxNameLength);
    }
    if (reserved(name)) {
        return tr("So heißt schon ein eingebautes Farbschema; bitte einen anderen Namen wählen.");
    }
    if (find(name) && name.compare(except, Qt::CaseInsensitive) != 0) {
        return tr("Ein Farbschema „%1“ gibt es schon.").arg(name);
    }
    return {};
}

QString ScopeSchemes::freeFile(const QString& name, const QString& except) const {
    const QDir dir(folder());
    const QString stem = fileStem(name);
    for (int n = 1;; ++n) {
        const QString path =
            dir.filePath(stem + (n == 1 ? QString() : QStringLiteral("-%1").arg(n)) + QStringLiteral(".json"));
        if (path == except || !QFileInfo::exists(path)) {
            return path;
        }
    }
}

QString ScopeSchemes::write(const Entry& entry) const {
    const QString dir = QFileInfo(entry.file).absolutePath();
    if (!QDir().mkpath(dir)) {
        return tr("Der Ordner %1 lässt sich nicht anlegen.").arg(QDir::toNativeSeparators(dir));
    }
    QJsonArray map;
    for (const QRgb rgb : entry.map) {
        map.append(hex(rgb));
    }
    QJsonObject object{{QStringLiteral("name"), entry.name}, {QStringLiteral("map"), map}};
    if (!entry.author.isEmpty()) {
        object.insert(QStringLiteral("author"), entry.author);
    }
    if (entry.curve.isValid()) {
        object.insert(QStringLiteral("curve"), entry.curve.name(QColor::HexRgb));
    }
    // Own addition to the SDR++ format; other programs pass over it.
    object.insert(QStringLiteral("fill"), entry.fill);
    QSaveFile file(entry.file);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(object).toJson()) < 0 || !file.commit()) {
        return tr("%1 lässt sich nicht schreiben.").arg(QDir::toNativeSeparators(entry.file));
    }
    return {};
}

QString ScopeSchemes::save(const QVariantMap& scheme) {
    ensureLoaded();
    const Entry* old = find(scheme.value(QStringLiteral("name")).toString().trimmed());
    return update(old ? old->name : QString(), scheme);
}

QString ScopeSchemes::update(const QString& original, const QVariantMap& scheme) {
    ensureLoaded();
    Entry entry;
    entry.name = scheme.value(QStringLiteral("name")).toString().trimmed();
    entry.author = scheme.value(QStringLiteral("author")).toString().trimmed();
    for (const QVariant& value : scheme.value(QStringLiteral("map")).toList()) {
        const auto color = colorOf(QJsonValue(value.toString()));
        if (!color) {
            return tr("„%1“ ist keine Farbe im Format #RRGGBB.").arg(value.toString());
        }
        entry.map.push_back(*color);
    }
    if (entry.map.size() < 2 || entry.map.size() > kMaxSchemeColors) {
        return tr("Ein Farbschema hat 2 bis %1 Farben.").arg(kMaxSchemeColors);
    }
    const QString curve = scheme.value(QStringLiteral("curve")).toString();
    if (!curve.isEmpty()) {
        const auto color = colorOf(QJsonValue(curve));
        if (!color) {
            return tr("„%1“ ist keine Farbe im Format #RRGGBB.").arg(curve);
        }
        entry.curve = QColor::fromRgb(*color);
    }
    const QString fill = scheme.value(QStringLiteral("fill")).toString();
    if (!fill.isEmpty() && !knownFill(fill)) {
        return tr("„%1“ ist keine Darstellung des Spektrums (gradient, solid oder line).").arg(fill);
    }
    if (!fill.isEmpty()) {
        entry.fill = fill;
    }
    const Entry* old = original.isEmpty() ? nullptr : find(original);
    if (!original.isEmpty() && !old) {
        return tr("Ein Farbschema „%1“ gibt es nicht.").arg(original);
    }
    if (const QString error = nameError(entry.name, old ? old->name : QString()); !error.isEmpty()) {
        return error;
    }
    entry.file = !old ? freeFile(entry.name, {})
                 : entry.name == old->name ? old->file
                                           : freeFile(entry.name, old->file);
    if (const QString error = write(entry); !error.isEmpty()) {
        return error;
    }
    if (old) {
        if (entry.file != old->file) {
            QFile::remove(old->file);
        }
        *const_cast<Entry*>(old) = std::move(entry);
    } else {
        entries_.push_back(std::move(entry));
    }
    sortEntries();
    Q_EMIT changed();
    return {};
}

QString ScopeSchemes::rename(const QString& from, const QString& to) {
    ensureLoaded();
    const Entry* old = find(from);
    if (!old) {
        return tr("Ein Farbschema „%1“ gibt es nicht.").arg(from);
    }
    const QString name = to.trimmed();
    if (const QString error = nameError(name, old->name); !error.isEmpty()) {
        return error;
    }
    Entry entry = *old;
    entry.name = name;
    entry.file = freeFile(name, old->file);
    if (const QString error = write(entry); !error.isEmpty()) {
        return error;
    }
    if (entry.file != old->file) {
        QFile::remove(old->file);
    }
    *const_cast<Entry*>(old) = std::move(entry);
    sortEntries();
    Q_EMIT changed();
    return {};
}

QString ScopeSchemes::remove(const QString& name) {
    ensureLoaded();
    const Entry* entry = find(name);
    if (!entry) {
        return tr("Ein Farbschema „%1“ gibt es nicht.").arg(name);
    }
    if (QFileInfo::exists(entry->file) && !QFile::remove(entry->file)) {
        return tr("%1 lässt sich nicht löschen.").arg(QDir::toNativeSeparators(entry->file));
    }
    entries_.erase(entries_.begin() + (entry - entries_.data()));
    Q_EMIT changed();
    return {};
}

QVariantMap ScopeSchemes::importFile(const QString& path) {
    ensureLoaded();
    const auto failed = [](const QString& error) { return QVariantMap{{QStringLiteral("error"), error}}; };
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return failed(tr("%1 lässt sich nicht lesen.").arg(QDir::toNativeSeparators(path)));
    }
    const QByteArray data = file.readAll();
    Entry entry;
    const QFileInfo info(path);
    if (info.suffix().compare(QStringLiteral("pal"), Qt::CaseInsensitive) == 0) {
        // WSJT-X/JS8Call: one colour per line, "R;G;B".
        int line = 0;
        for (const QByteArray& raw : data.split('\n')) {
            ++line;
            const QString text = QString::fromUtf8(raw).trimmed();
            if (text.isEmpty()) {
                continue;
            }
            const QStringList parts = text.split(QLatin1Char(';'));
            bool ok = parts.size() == 3;
            int rgb[3] = {};
            for (int i = 0; ok && i < 3; ++i) {
                rgb[i] = parts[i].trimmed().toInt(&ok);
                ok = ok && rgb[i] >= 0 && rgb[i] <= 255;
            }
            if (!ok) {
                return failed(tr("Zeile %1 ist keine Farbe im Format R;G;B.").arg(line));
            }
            entry.map.push_back(qRgb(rgb[0], rgb[1], rgb[2]));
        }
    } else {
        // StyXmtr or SDR++: {name, author, map, curve}.
        QJsonParseError parse{};
        const QJsonObject object = QJsonDocument::fromJson(data, &parse).object();
        if (parse.error != QJsonParseError::NoError) {
            return failed(tr("%1 ist kein gültiges JSON.").arg(info.fileName()));
        }
        entry.name = object.value(QStringLiteral("name")).toString().trimmed();
        entry.author = object.value(QStringLiteral("author")).toString().trimmed();
        for (const QJsonValue value : object.value(QStringLiteral("map")).toArray()) {
            const auto color = colorOf(value);
            if (!color) {
                return failed(tr("„%1“ ist keine Farbe im Format #RRGGBB.").arg(value.toString()));
            }
            entry.map.push_back(*color);
        }
        if (const auto curve = colorOf(object.value(QStringLiteral("curve")))) {
            entry.curve = QColor::fromRgb(*curve);
        }
        if (const QString fill = object.value(QStringLiteral("fill")).toString(); knownFill(fill)) {
            entry.fill = fill;
        }
    }
    if (entry.map.empty()) {
        return failed(tr("%1 enthält keine Farben.").arg(info.fileName()));
    }
    entry.map = completed(entry.map);
    const QString base = (entry.name.isEmpty() ? info.completeBaseName() : entry.name).left(kMaxNameLength - 5);
    entry.name = base;
    for (int n = 2; reserved(entry.name) || find(entry.name); ++n) {
        entry.name = base + QStringLiteral(" (%1)").arg(n);
    }
    entry.file = freeFile(entry.name, {});
    if (const QString error = write(entry); !error.isEmpty()) {
        return failed(error);
    }
    const QString name = entry.name;
    entries_.push_back(std::move(entry));
    sortEntries();
    Q_EMIT changed();
    return {{QStringLiteral("name"), name}, {QStringLiteral("error"), QString()}};
}

QString ScopeSchemes::exportFile(const QString& name, const QString& path) const {
    ensureLoaded();
    const Entry* entry = find(name);
    if (!entry) {
        return tr("Ein Farbschema „%1“ gibt es nicht.").arg(name);
    }
    Entry copy = *entry;
    copy.file = path;
    // The curve as it is shown, so the receiver sees the same.
    copy.curve = userPalette(entry->map, entry->curve).curve;
    return write(copy);
}

} // namespace styxmtr::app
