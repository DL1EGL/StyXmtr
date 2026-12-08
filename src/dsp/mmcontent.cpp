#include "dsp/mmcontent.h"

#include <QByteArray>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <stdexcept>
#include <cstdio>
#include <fstream>
#include <system_error>

#include "core/numtext.h"
#include "dsp/zipread.h"
#include "base/log.h"

namespace styxmtr::dsp::mmcontent {

using wire::Value;
namespace fs = std::filesystem;

namespace {

// str.isspace() for the Latin-1 characters.
bool pyWhitespace(unsigned char c) {
    return c == ' ' || (c >= 0x09 && c <= 0x0D) || (c >= 0x1C && c <= 0x1F) || c == 0x85 || c == 0xA0;
}

std::string strip(const std::string& s) {
    std::size_t a = 0;
    std::size_t b = s.size();
    while (a < b && pyWhitespace(static_cast<unsigned char>(s[a]))) {
        ++a;
    }
    while (b > a && pyWhitespace(static_cast<unsigned char>(s[b - 1]))) {
        --b;
    }
    return s.substr(a, b - a);
}

std::string untilNul(const Bytes& b) {
    const auto end = std::find(b.begin(), b.end(), std::uint8_t(0));
    return std::string(b.begin(), end);
}

std::string lstripD9(std::string s) {
    std::size_t i = 0;
    while (i < s.size() && static_cast<unsigned char>(s[i]) == 0xD9) {
        ++i;
    }
    return s.substr(i);
}

// Python's float(), as far as it occurs here: a number with sign and decimal point.
std::optional<double> pyFloat(const std::string& text) {
    std::string t = strip(text);
    if (!t.empty() && t.front() == '+') {
        t.erase(t.begin());
    }
    if (t.empty()) {
        return std::nullopt;
    }
    try {
        std::size_t used = 0;
        const double v = numtext::parseDouble(t, &used);
        if (used != t.size()) {
            return std::nullopt;
        }
        return v;
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

std::optional<Value> parseSpot(const Bytes& raw) {
    const std::string text = strip(lstripD9(untilNul(raw)));
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (true) {
        const std::size_t tilde = text.find('~', start);
        parts.push_back(text.substr(start, tilde == std::string::npos ? std::string::npos : tilde - start));
        if (tilde == std::string::npos) {
            break;
        }
        start = tilde + 1;
    }
    if (parts.size() != 6) {
        return std::nullopt;
    }
    Value spot = Value::map();
    spot.set("spotter", Value::string(latin1ToUtf8(parts[0])));
    const std::optional<double> freq = pyFloat(parts[1]);
    spot.set("freq_khz", freq ? Value::number(*freq) : Value::null());
    spot.set("dx", Value::string(latin1ToUtf8(parts[2])));
    spot.set("comment", Value::string(latin1ToUtf8(parts[3])));
    spot.set("time", Value::string(latin1ToUtf8(parts[4])));
    spot.set("locator", Value::string(latin1ToUtf8(parts[5])));
    return spot;
}

std::string hex4(int value) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%04x", value);
    return buf;
}

QString toQString(const fs::path& p) {
    return QString::fromStdWString(p.wstring());
}

void writeBytes(const fs::path& target, const Bytes& data) {
    std::ofstream out(target, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw std::system_error(std::make_error_code(std::errc::io_error), target.string());
    }
    out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    if (!out) {
        throw std::system_error(std::make_error_code(std::errc::io_error), target.string());
    }
}

// Store an incomplete file: write next to it first, then swap.
void writePartial(const fs::path& path, const FileInfo& info) {
    fs::create_directories(path.parent_path());
    QJsonObject parts;
    for (const auto& [counter, payload] : info.parts) {
        const QByteArray raw(reinterpret_cast<const char*>(payload.data()), qsizetype(payload.size()));
        parts.insert(QString::number(counter), QString::fromLatin1(raw.toBase64()));
    }
    QJsonObject doc;
    doc.insert(QStringLiteral("name"), QString::fromLatin1(info.name.data(), qsizetype(info.name.size())));
    doc.insert(QStringLiteral("size"), info.size);
    doc.insert(QStringLiteral("type"), info.fileType);
    doc.insert(QStringLiteral("id"), info.fileId);
    doc.insert(QStringLiteral("last_seen"), info.lastSeen);
    doc.insert(QStringLiteral("parts"), parts);
    fs::path tmp = path;
    tmp.replace_extension(".tmp");
    QFile file(toQString(tmp));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        throw std::system_error(std::make_error_code(std::errc::io_error), tmp.string());
    }
    file.write(QJsonDocument(doc).toJson(QJsonDocument::Compact));
    file.close();
    fs::rename(tmp, path);
}

// Read a stored incomplete file; nothing if it is not consistent.
std::optional<FileInfo> readPartial(const fs::path& path) {
    QFile file(toQString(path));
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        return std::nullopt;
    }
    const QJsonObject o = doc.object();
    for (const char* key : {"name", "size", "type", "id", "last_seen", "parts"}) {
        if (!o.contains(QLatin1String(key))) {
            return std::nullopt;
        }
    }
    FileInfo info;
    const QString name = o.value(QStringLiteral("name")).toString();
    for (QChar c : name) {
        if (c.unicode() > 0xFF) {
            return std::nullopt;
        }
        info.name.push_back(char(c.unicode()));
    }
    info.size = o.value(QStringLiteral("size")).toInt();
    info.fileType = o.value(QStringLiteral("type")).toInt();
    info.fileId = o.value(QStringLiteral("id")).toInt();
    info.lastSeen = o.value(QStringLiteral("last_seen")).toDouble();
    if (!(info.size > 0 && info.size <= kMaxFileBytes) || !o.value(QStringLiteral("parts")).isObject()) {
        return std::nullopt;
    }
    const QJsonObject parts = o.value(QStringLiteral("parts")).toObject();
    for (auto it = parts.begin(); it != parts.end(); ++it) {
        bool ok = false;
        const int counter = it.key().toInt(&ok);
        if (!ok || !it.value().isString()) {
            return std::nullopt;
        }
        const auto decoded = QByteArray::fromBase64Encoding(it.value().toString().toLatin1(),
                                                            QByteArray::AbortOnBase64DecodingErrors);
        if (!decoded) {
            return std::nullopt;
        }
        const int expected = counter == 0 ? kFirstData : kNextData;
        if (counter < 0 || counter >= info.frames() || decoded.decoded.size() != expected) {
            return std::nullopt;
        }
        info.parts[counter] = Bytes(decoded.decoded.begin(), decoded.decoded.end());
    }
    if (info.parts.empty() || int(info.parts.size()) >= info.frames()) {
        return std::nullopt;
    }
    return info;
}

// zipfile.BadZipFile and ValueError: the ZIP itself is broken (unlike a write
// error, which passes through as OSError).
struct BadZip : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Unpack a ZIP: check the declared sizes first, then the checksums (testzip).
// Throws if it is not a readable ZIP.
std::vector<std::string> unzip(const fs::path& folder, const Bytes& data, const std::string& fallback) {
    const auto all = zipread::entries(data);
    if (!all) {
        throw BadZip("kein ZIP");
    }
    std::vector<zipread::Entry> files;
    std::uint64_t total = 0;
    for (const auto& e : *all) {
        if (!e.isDir()) {
            files.push_back(e);
            total += e.fileSize;
        }
    }
    if (total > kMaxUnpackedBytes) {
        throw BadZip("zu gross zum Auspacken");
    }
    std::vector<Bytes> contents;
    for (const auto& e : *all) {
        const auto content = zipread::read(data, e);
        if (!content) {
            throw BadZip("Prüfsumme falsch: " + e.name);
        }
        if (!e.isDir()) {
            contents.push_back(*content);
        }
    }
    std::vector<std::string> out;
    for (std::size_t i = 0; i < files.size(); ++i) {
        const fs::path target = folder / safeName(files[i].name, fallback, files[i].utf8Name);
        writeBytes(target, contents[i]);
        out.push_back(target.string());
    }
    return out;
}

// Store a finished file; a ZIP is unpacked, anything else is stored as it is.
std::vector<std::string> saveFile(const fs::path& folder, const FileInfo& info, const Bytes& data) {
    const std::string fallback = "file_" + hex4(info.fileId);
    if (data.size() >= 4 && data[0] == 'P' && data[1] == 'K' && data[2] == 3 && data[3] == 4) {
        try {
            return unzip(folder, data, fallback);
        } catch (const BadZip& error) {
            log::info(log::kRig,
                      "Multimedia-Bake: " + latin1ToUtf8(info.name) + " ist kein lesbares ZIP (" + error.what() + ")");
        }
    }
    const fs::path target = folder / safeName(info.name, fallback);
    writeBytes(target, data);
    return {target.string()};
}

} // namespace

std::string latin1ToUtf8(const std::string& text) {
    std::string out;
    for (unsigned char c : text) {
        if (c < 0x80) {
            out.push_back(char(c));
        } else {
            out.push_back(char(0xC0 | (c >> 6)));
            out.push_back(char(0x80 | (c & 0x3F)));
        }
    }
    return out;
}

std::vector<int> unpack6(const Bytes& data, int count) {
    std::vector<int> out;
    for (int i = 0; i < count; ++i) {
        int v = 0;
        for (int b = 0; b < 6; ++b) {
            const int bit = 6 * i + b;
            const std::size_t byte = std::size_t(bit / 8);
            if (byte < data.size() && ((data[byte] >> (bit % 8)) & 1) != 0) {
                v |= 1 << b;
            }
        }
        out.push_back(v);
    }
    return out;
}

std::string safeName(const std::string& name, const std::string& fallback, bool utf8) {
    std::string n = name;
    std::replace(n.begin(), n.end(), '\\', '/');
    const std::size_t slash = n.rfind('/');
    if (slash != std::string::npos) {
        n = n.substr(slash + 1);
    }
    // Every character except A-Z a-z 0-9 . _ - becomes "_" (for UTF-8 per character, not per byte).
    std::string out;
    for (std::size_t i = 0; i < n.size(); ++i) {
        const auto c = static_cast<unsigned char>(n[i]);
        if (utf8 && (c & 0xC0) == 0x80) {
            continue; // continuation byte of a UTF-8 character
        }
        const bool ok = std::isalnum(c) != 0 && c < 0x80;
        out.push_back(ok || c == '.' || c == '_' || c == '-' ? char(c) : '_');
    }
    const std::size_t lead = out.find_first_not_of('.');
    out = lead == std::string::npos ? std::string() : out.substr(lead);
    if (out.size() > 64) {
        out.resize(64);
    }
    return out.empty() ? fallback : out;
}

int framesFor(int size) {
    if (size <= kFirstData) {
        return 1;
    }
    return 1 + (size - kFirstData + kNextData - 1) / kNextData;
}

// -- FileCollector -----------------------------------------------------------------

FileCollector::FileCollector(std::optional<fs::path> storeDir, double now) : storeDir_(std::move(storeDir)) {
    load(now);
}

void FileCollector::add(const hsframe::Frame& frame, double now) {
    if (frame.position == hsframe::kPosFirst || frame.position == hsframe::kPosSingle) {
        first(frame, now);
        return;
    }
    if (!run_ || !continues(*run_, frame, now)) {
        closeRun();
        run_ = Run{std::nullopt, frame.counter, now, {}};
    }
    run_->lastCounter = frame.counter;
    run_->lastTime = now;
    if (!run_->key) {
        run_->parts[frame.counter] = frame.payload;
    } else {
        FileInfo& f = info(*run_->key);
        store(f, frame.counter, frame.payload, now);
        // With every new piece, a left-over run may turn out to match.
        adoptOrphans(f, now);
    }
    if (frame.position == hsframe::kPosLast) {
        closeRun();
    }
    saveDue(now);
}

bool FileCollector::continues(const Run& run, const hsframe::Frame& frame, double now) const {
    if (frame.counter <= run.lastCounter || now - run.lastTime > kRunGapS) {
        return false;
    }
    return !run.key || frame.counter < files_.at(*run.key).frames();
}

void FileCollector::first(const hsframe::Frame& frame, double now) {
    const Bytes& p = frame.payload;
    const std::string name = untilNul(Bytes(p.begin(), p.begin() + 50));
    const int fileId = p[50] << 8 | p[51];
    const int size = p[52] << 16 | p[53] << 8 | p[54];
    closeRun();
    if (!(size > 0 && size <= kMaxFileBytes)) {
        log::info(log::kRig,
                  "Multimedia-Bake: Datei '" + latin1ToUtf8(name) + "' mit unmöglicher Grösse " + std::to_string(size));
        return;
    }
    const Key key(fileId, size);
    if (!files_.count(key)) {
        FileInfo f;
        f.name = name;
        f.size = size;
        f.fileType = frame.frameType;
        f.fileId = fileId;
        files_.emplace(key, f);
        order_.push_back(key);
    }
    run_ = Run{key, 0, now, {}};
    FileInfo& f = info(key);
    store(f, 0, Bytes(p.begin() + 55, p.begin() + 55 + kFirstData), now);
    adoptOrphans(f, now);
    saveDue(now);
}

void FileCollector::store(FileInfo& f, int counter, const Bytes& payload, double now) {
    f.lastSeen = now;
    if (f.complete || counter >= f.frames()) {
        return;
    }
    if (f.parts.count(counter)) {
        return;
    }
    f.parts[counter] = payload;
    dirty_.insert(Key(f.fileId, f.size));
    if (int(f.parts.size()) == f.frames()) {
        finish(f);
    }
}

void FileCollector::closeRun() {
    std::optional<Run> run;
    run.swap(run_);
    if (run && !run->key && !run->parts.empty()) {
        orphans_.push_back(*run);
        while (orphans_.size() > kKeepOrphans) {
            orphans_.pop_front();
        }
        for (const Key& key : order_) {
            adoptOrphans(info(key), run->lastTime);
        }
    }
}

// Adopt runs without a header when one piece matches the file.
void FileCollector::adoptOrphans(FileInfo& f, double now) {
    const std::deque<Run> snapshot = orphans_;
    for (const Run& run : snapshot) {
        bool common = false;
        bool differs = false;
        for (const auto& [counter, payload] : run.parts) {
            const auto it = f.parts.find(counter);
            if (it != f.parts.end()) {
                common = true;
                differs = differs || it->second != payload;
            }
        }
        if (!common || differs) {
            continue;
        }
        // Remove from the list (the first equal one, like deque.remove).
        for (auto it = orphans_.begin(); it != orphans_.end(); ++it) {
            if (it->parts == run.parts && it->lastCounter == run.lastCounter && it->lastTime == run.lastTime) {
                orphans_.erase(it);
                break;
            }
        }
        for (const auto& [counter, payload] : run.parts) {
            store(f, counter, payload, now);
        }
    }
}

void FileCollector::finish(FileInfo& f) {
    Bytes data;
    for (int i = 0; i < f.frames(); ++i) {
        const Bytes& part = f.parts.at(i);
        data.insert(data.end(), part.begin(), part.end());
    }
    data.resize(std::min(data.size(), std::size_t(f.size)));
    f.complete = true;
    const Key key(f.fileId, f.size);
    dirty_.erase(key);
    if (!storeDir_) {
        return;
    }
    std::error_code ignored;
    fs::remove(partialPath(key), ignored);
    try {
        fs::create_directories(*storeDir_);
        f.saved = saveFile(*storeDir_, f, data);
        std::string where;
        for (const std::string& s : f.saved) {
            where += (where.empty() ? "" : ", ") + s;
        }
        log::info(log::kRig, "Multimedia-Bake: " + latin1ToUtf8(f.name) + " vollständig (" + std::to_string(f.size) +
                                 " Byte) -> " + where);
    } catch (const std::exception& error) {
        log::warning(log::kRig, "Multimedia-Bake: " + latin1ToUtf8(f.name) + " nicht zu speichern: " + error.what());
    }
}

fs::path FileCollector::partialPath(const Key& key) const {
    const fs::path folder = storeDir_ ? *storeDir_ : fs::path();
    return folder / kPartialDir / (hex4(key.first) + "_" + std::to_string(key.second) + ".json");
}

void FileCollector::saveDue(double now) {
    if (!dirty_.empty() && now - savedAt_ >= kSaveEveryS) {
        flush(now);
    }
}

void FileCollector::flush(double now) {
    savedAt_ = now;
    std::set<Key> dirty;
    dirty.swap(dirty_);
    if (!storeDir_) {
        return;
    }
    for (const Key& key : dirty) {
        const auto it = files_.find(key);
        if (it == files_.end() || it->second.complete) {
            continue;
        }
        try {
            writePartial(partialPath(key), it->second);
        } catch (const std::exception& error) {
            log::warning(log::kRig, "Multimedia-Bake: " + latin1ToUtf8(it->second.name) +
                                        " nicht zwischenzuspeichern: " + error.what());
        }
    }
}

void FileCollector::load(double now) {
    if (!storeDir_) {
        return;
    }
    const fs::path folder = *storeDir_ / kPartialDir;
    std::vector<fs::path> paths;
    std::error_code ec;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() == ".json") {
            paths.push_back(it->path());
        }
    }
    std::sort(paths.begin(), paths.end());
    for (const fs::path& path : paths) {
        const std::optional<FileInfo> f = readPartial(path);
        if (!f || now - f->lastSeen > kKeepPartialS) {
            std::error_code ignored;
            fs::remove(path, ignored);
            continue;
        }
        const Key key(f->fileId, f->size);
        if (!files_.count(key)) {
            order_.push_back(key);
        }
        files_[key] = *f;
    }
    if (!files_.empty()) {
        log::info(log::kRig, "Multimedia-Bake: " + std::to_string(files_.size()) + " angefangene Dateien eingelesen");
    }
}

wire::Value FileCollector::status() const {
    std::vector<const FileInfo*> list;
    for (const Key& key : order_) {
        list.push_back(&files_.at(key));
    }
    std::stable_sort(list.begin(), list.end(),
                     [](const FileInfo* a, const FileInfo* b) { return -a->lastSeen < -b->lastSeen; });
    Value out = Value::list();
    for (const FileInfo* f : list) {
        Value item = Value::map();
        item.set("name", Value::string(latin1ToUtf8(f->name)));
        item.set("size", Value::integer(f->size));
        item.set("type", Value::integer(f->fileType));
        item.set("frames", Value::integer(f->frames()));
        item.set("have", Value::integer(std::int64_t(f->parts.size())));
        item.set("complete", Value::boolean(f->complete));
        Value saved = Value::list();
        for (const std::string& s : f->saved) {
            saved.append(Value::string(s));
        }
        item.set("saved", saved);
        item.set("last_seen", Value::number(f->lastSeen));
        out.append(item);
    }
    return out;
}

// -- BeaconContent -------------------------------------------------------------------

BeaconContent::BeaconContent(std::optional<fs::path> storeDir, std::optional<double> loadNow)
    : files_(std::move(storeDir),
             loadNow ? *loadNow
                     : std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count()) {}

void BeaconContent::add(const hsframe::Frame& frame, double now) {
    std::lock_guard lock(mutex_);
    ++frames_;
    ++byType_[frame.frameType];
    if (frame.frameType == hsframe::kTypeExternal) {
        external(frame.payload, now);
    } else if (hsframe::isFileType(frame.frameType)) {
        files_.add(frame, now);
    }
}

void BeaconContent::external(const Bytes& payload, double now) {
    if (payload.empty()) {
        return;
    }
    const int sub = payload[0];
    const Bytes body(payload.begin() + 1, payload.end());
    if (sub == kSubNb || sub == kSubWb) {
        const bool nb = sub == kSubNb;
        Value spectrum = Value::map();
        spectrum.set("start_hz", Value::number(nb ? kNbStartHz : kWbStartHz));
        spectrum.set("step_hz", Value::number(nb ? kNbStepHz : kWbStepHz));
        Value values = Value::list();
        for (int v : unpack6(body, nb ? kNbValues : kWbValues)) {
            values.append(Value::integer(v));
        }
        spectrum.set("values", values);
        spectrum.set("received", Value::number(now));
        (nb ? nb_ : wb_) = spectrum;
    } else if (sub == kSubDx || sub == kSubSkimmer) {
        const std::string text = untilNul(body);
        const std::pair<int, Bytes> seen(sub, Bytes(text.begin(), text.end()));
        // Like HSModem: the same line only once.
        if (std::find(seenText_.begin(), seenText_.end(), seen) != seenText_.end()) {
            return;
        }
        seenText_.push_back(seen);
        while (seenText_.size() > kKeepLines) {
            seenText_.pop_front();
        }
        if (sub == kSubDx) {
            std::optional<Value> spot = parseSpot(body);
            if (spot) {
                spot->set("received", Value::number(now));
                spots_.push_back(*spot);
                while (spots_.size() > kKeepLines) {
                    spots_.pop_front();
                }
            }
        } else {
            Value line = Value::map();
            line.set("text", Value::string(latin1ToUtf8(lstripD9(text))));
            line.set("received", Value::number(now));
            skimmer_.push_back(line);
            while (skimmer_.size() > kKeepLines) {
                skimmer_.pop_front();
            }
        }
    }
}

void BeaconContent::flush() {
    flush(std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count());
}

void BeaconContent::flush(double now) {
    std::lock_guard lock(mutex_);
    files_.flush(now);
}

wire::Value BeaconContent::status() const {
    std::lock_guard lock(mutex_);
    Value out = Value::map();
    out.set("frames", Value::integer(frames_));
    Value byType = Value::map();
    for (const auto& [type, count] : byType_) {
        byType.set(std::to_string(type), Value::integer(count));
    }
    out.set("frames_by_type", byType);
    Value spots = Value::list();
    for (const Value& s : spots_) {
        spots.append(s);
    }
    out.set("spots", spots);
    Value skimmer = Value::list();
    for (const Value& s : skimmer_) {
        skimmer.append(s);
    }
    out.set("skimmer", skimmer);
    out.set("nb", nb_ ? *nb_ : Value::null());
    out.set("wb", wb_ ? *wb_ : Value::null());
    out.set("files", files_.status());
    return out;
}

} // namespace styxmtr::dsp::mmcontent
