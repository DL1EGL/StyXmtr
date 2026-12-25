#include "app/bbs_store.h"

#include <algorithm>
#include <set>
#include <utility>
#include <vector>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

namespace styxmtr::app::bbs {

namespace {

QString iso(const QDateTime& time) {
    return time.isValid() ? time.toUTC().toString(Qt::ISODate) : QString();
}

QDateTime fromIso(const QJsonValue& value) {
    return QDateTime::fromString(value.toString(), Qt::ISODate).toUTC();
}

QJsonObject toJson(const Entry& e) {
    return {
        {QStringLiteral("n"), e.local},
        {QStringLiteral("kind"), e.message.kind == Kind::Direct ? QStringLiteral("P") : QStringLiteral("B")},
        {QStringLiteral("author"), e.message.id.author},
        {QStringLiteral("number"), e.message.id.number},
        {QStringLiteral("time"), iso(e.message.time)},
        {QStringLiteral("to"), QJsonArray::fromStringList(e.message.to)},
        {QStringLiteral("subject"), e.message.subject},
        {QStringLiteral("text"), e.message.text},
        {QStringLiteral("own"), e.own},
        {QStringLiteral("read"), e.read},
        {QStringLiteral("deleted"), e.deleted},
        {QStringLiteral("via"), e.via},
        {QStringLiteral("received"), iso(e.received)},
        {QStringLiteral("snr"), e.snrDb},
        {QStringLiteral("heardBack"), e.heardBack},
        {QStringLiteral("acks"), QJsonArray::fromStringList(e.acks)},
    };
}

QStringList strings(const QJsonValue& value) {
    QStringList out;
    const QJsonArray array = value.toArray();
    for (const QJsonValue& v : array) {
        out << v.toString();
    }
    return out;
}

std::optional<Entry> fromJson(const QJsonObject& o) {
    Entry e;
    e.local = o[QStringLiteral("n")].toInt();
    const QString kind = o[QStringLiteral("kind")].toString();
    e.message.kind = kind == QLatin1String("P") ? Kind::Direct : Kind::Bulletin;
    e.message.id = {o[QStringLiteral("author")].toString(), o[QStringLiteral("number")].toInt()};
    e.message.time = fromIso(o[QStringLiteral("time")]);
    e.message.to = strings(o[QStringLiteral("to")]);
    e.message.subject = o[QStringLiteral("subject")].toString();
    e.message.text = o[QStringLiteral("text")].toString();
    e.own = o[QStringLiteral("own")].toBool();
    e.read = o[QStringLiteral("read")].toBool();
    e.deleted = o[QStringLiteral("deleted")].toBool();
    e.via = o[QStringLiteral("via")].toString();
    e.received = fromIso(o[QStringLiteral("received")]);
    e.snrDb = o[QStringLiteral("snr")].toDouble();
    e.heardBack = o[QStringLiteral("heardBack")].toBool();
    e.acks = strings(o[QStringLiteral("acks")]);
    if (e.local < 1 || (kind != QLatin1String("P") && kind != QLatin1String("B")) ||
        !isCallsign(e.message.id.author)) {
        return {};
    }
    return e;
}

QByteArray lineOf(const QJsonObject& object) {
    return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}

} // namespace

bool Entry::isTo(const QString& callsign) const {
    return message.kind == Kind::Direct &&
           std::any_of(message.to.begin(), message.to.end(),
                       [&](const QString& to) { return sameStation(to, callsign); });
}

bool Entry::ackedBy(const QString& callsign) const {
    return std::any_of(acks.begin(), acks.end(), [&](const QString& ack) { return sameStation(ack, callsign); });
}

Store::Store(const QString& path) : path_(path) {
    load();
}

void Store::load() {
    QFile file(path_);
    if (path_.isEmpty() || !file.exists()) {
        return;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        saved_ = false;
        return;
    }
    const QByteArray all = file.readAll();
    file.close();
    openLine_ = !all.isEmpty() && !all.endsWith('\n');
    std::size_t lines = 0;
    bool meta = false;
    const QList<QByteArray> split = all.split('\n');
    for (const QByteArray& line : split) {
        if (line.trimmed().isEmpty()) {
            continue;
        }
        ++lines;
        const QJsonObject o = QJsonDocument::fromJson(line).object();
        if (o.contains(QStringLiteral("next"))) {
            meta = true;
            // Never back, whatever the order of the lines.
            nextNumber_ = std::max(nextNumber_, o[QStringLiteral("next")].toInt());
            nextLocal_ = std::max(nextLocal_, o[QStringLiteral("nextLocal")].toInt());
            listed_ = o[QStringLiteral("listed")].toInt();
            listened_ = fromIso(o[QStringLiteral("listened")]);
            gapFrom_ = fromIso(o[QStringLiteral("gapFrom")]);
            gapAsked_ = o[QStringLiteral("gapAsked")].toBool();
        } else if (o.contains(QStringLiteral("gone"))) {
            entries_.erase(o[QStringLiteral("gone")].toInt());
        } else if (const std::optional<Entry> entry = fromJson(o)) {
            entries_[entry->local] = *entry;
        } else {
            ++damaged_;
        }
    }
    listenedSaved_ = listened_;
    for (const auto& [local, entry] : entries_) {
        nextLocal_ = std::max(nextLocal_, local + 1);
        if (entry.own) {
            nextNumber_ = std::max(nextNumber_, entry.message.id.number + 1);
        }
    }
    if (damaged_ == 0 && lines > entries_.size() + (meta ? 1U : 0U)) {
        saved_ = rewrite();
    }
}

bool Store::rewrite() {
    QSaveFile file(path_);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.write(lineOf(metaLine()));
    for (const auto& [local, entry] : entries_) {
        file.write(lineOf(toJson(entry)));
    }
    if (!file.commit()) {
        return false;
    }
    openLine_ = false;
    return true;
}

bool Store::append(const QJsonObject& line) {
    if (path_.isEmpty()) {
        return true;
    }
    QDir().mkpath(QFileInfo(path_).absolutePath());
    QFile file(path_);
    saved_ = file.open(QIODevice::Append);
    if (saved_) {
        const QByteArray bytes = (openLine_ ? QByteArray("\n") : QByteArray()) + lineOf(line);
        const qint64 written = file.write(bytes);
        saved_ = written == bytes.size() && file.flush();
        openLine_ = !saved_ && (openLine_ || written > 0);
    }
    return saved_;
}

QJsonObject Store::metaLine() const {
    return {
        {QStringLiteral("next"), nextNumber_},         {QStringLiteral("nextLocal"), nextLocal_},
        {QStringLiteral("listed"), listed_},           {QStringLiteral("listened"), iso(listened_)},
        {QStringLiteral("gapFrom"), iso(gapFrom_)},    {QStringLiteral("gapAsked"), gapAsked_},
    };
}

void Store::saveMeta() {
    listenedSaved_ = listened_;
    append(metaLine());
}

const Entry* Store::find(int local) const {
    const auto it = entries_.find(local);
    return it == entries_.end() ? nullptr : &it->second;
}

const Entry* Store::find(const Id& id) const {
    const Entry* best = nullptr;
    for (const auto& [local, entry] : entries_) {
        const Message& m = entry.message;
        if (m.id.number == id.number && id.number > 0 && sameStation(m.id.author, id.author) &&
            (!best || m.time >= best->message.time)) {
            best = &entry;
        }
    }
    return best;
}

const Entry* Store::find(const Message& message) const {
    const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const auto& pair) {
        const Message& m = pair.second.message;
        return m.id.number > 0 && m.id.number == message.id.number && m.time == message.time &&
               sameStation(m.id.author, message.id.author);
    });
    return it == entries_.end() ? nullptr : &it->second;
}

int Store::add(Entry entry) {
    entry.local = nextLocal_++;
    append(toJson(entry));
    const int local = entry.local;
    entries_[local] = std::move(entry);
    return local;
}

void Store::change(int local, const std::function<void(Entry&)>& edit) {
    const auto it = entries_.find(local);
    if (it == entries_.end()) {
        return;
    }
    const QJsonObject before = toJson(it->second);
    edit(it->second);
    const QJsonObject after = toJson(it->second);
    if (after != before) {
        append(after);
    }
}

void Store::remove(int local) {
    const Entry* entry = find(local);
    if (!entry) {
        return;
    }
    if (entry->waiting()) {
        entries_.erase(local);
        append({{QStringLiteral("gone"), local}});
        return;
    }
    change(local, [](Entry& e) {
        e.deleted = true;
        e.read = true;
        e.message.subject.clear();
        e.message.text.clear();
    });
}

bool Store::number(int local, const QDateTime& now) {
    const Entry* entry = find(local);
    if (!entry || !entry->waiting() || nextNumber_ > kMaxNumber) {
        return false;
    }
    const int number = nextNumber_++;
    saveMeta();
    if (!saved_) {
        return false;
    }
    change(local, [&](Entry& e) {
        e.message.id.number = number;
        // Only minutes go on the air, and the time is part of the name.
        e.message.time = timeFromText(timeText(now)).value_or(QDateTime());
    });
    return true;
}

void Store::sawOwnNumber(int number) {
    if (number >= nextNumber_ && number < kMaxNumber) {
        nextNumber_ = number + 1;
        saveMeta();
    }
}

int Store::receivedToday(const QString& author, const QDateTime& now) const {
    return int(std::count_if(entries_.begin(), entries_.end(), [&](const auto& pair) {
        const Entry& e = pair.second;
        return !e.own && sameStation(e.message.id.author, author) && e.received > now.addDays(-1);
    }));
}

QList<Id> Store::missing(const QDateTime& now) const {
    // Per author the messages in the order they were sent.
    std::map<QString, QList<const Entry*>> authors;
    for (const auto& [local, entry] : entries_) {
        if (!entry.own) {
            authors[baseCall(entry.message.id.author)].push_back(&entry);
        }
    }
    QList<Id> out;
    for (auto& [author, list] : authors) {
        std::sort(list.begin(), list.end(), [](const Entry* a, const Entry* b) {
            return std::pair(a->message.time, a->message.id.number) < std::pair(b->message.time, b->message.id.number);
        });
        QList<Id> gaps;
        int last = 0;
        for (const Entry* entry : std::as_const(list)) {
            const int number = entry->message.id.number;
            if (number <= last) {
                gaps.clear(); // the author started anew, nobody has the old ones to offer
            } else if (last > 0 && entry->message.time > now.addDays(-kValidDays)) {
                for (int n = std::max(last + 1, number - kMaxMissing); n < number; ++n) {
                    gaps.push_back({author, n});
                }
            }
            last = number;
        }
        out += gaps.mid(std::max<qsizetype>(0, gaps.size() - kMaxMissing));
    }
    return out;
}

QList<Range> Store::known(const QDateTime& since) const {
    std::map<QString, std::set<int>> numbers;
    std::map<QString, int> latest;
    for (const auto& [local, entry] : entries_) {
        const Message& m = entry.message;
        if (!entry.own && m.time >= since) {
            const QString author = baseCall(m.id.author);
            numbers[author].insert(m.id.number);
            latest[author] = local;
        }
    }
    std::vector<std::pair<int, QString>> order;
    for (const auto& [author, local] : latest) {
        order.emplace_back(-local, author);
    }
    std::sort(order.begin(), order.end());
    QList<Range> out;
    for (const auto& [local, author] : order) {
        QList<Range> ranges;
        for (const int number : numbers[author]) {
            if (!ranges.isEmpty() && ranges.last().to == number - 1) {
                ranges.last().to = number;
            } else {
                ranges.push_back({author, number, number});
            }
        }
        out += ranges;
    }
    return out.mid(0, kMaxHave);
}

void Store::setLastListed(int local) {
    if (local != listed_) {
        listed_ = local;
        saveMeta();
    }
}

void Store::listening(const QDateTime& now) {
    const bool first = !listened_.isValid();
    if (first || listened_.addSecs(kGapMinutes * 60) < now) {
        // An older gap nobody was asked about yet still counts.
        if (!gapFrom_.isValid() || gapAsked_) {
            gapFrom_ = first ? now.addDays(-kValidDays) : listened_;
            gapAsked_ = false;
        }
        listened_ = now;
        saveMeta();
        return;
    }
    listened_ = now;
    if (!listenedSaved_.isValid() || listenedSaved_.addSecs(kGapMinutes * 60) <= now || listenedSaved_ > now) {
        saveMeta();
    }
}

QDateTime Store::askSince(const QDateTime& now) const {
    const QDateTime from = gapFrom_.isValid() ? gapFrom_ : now.addDays(-1);
    return std::max(from, now.addDays(-kValidDays));
}

void Store::asked() {
    if (!gapAsked_) {
        gapAsked_ = true;
        saveMeta();
    }
}

} // namespace styxmtr::app::bbs
