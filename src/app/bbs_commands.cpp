#include "app/bbs_commands.h"

#include <algorithm>
#include <map>

namespace styxmtr::app::bbs {

namespace {

constexpr int kListLast = 10;

QString shortTime(const QDateTime& utc) {
    return utc.toUTC().toString(QStringLiteral("dd.MM. HH:mm"));
}

} // namespace

QString Commands::enter(const QString& line, const QDateTime& now) {
    station_.operated(now);
    const QString word = line.trimmed().toUpper();
    switch (asks_) {
    case Asks::Command:
        return command(line.simplified(), now);
    case Asks::Subject:
        if (word == QLatin1String("/AB")) {
            break;
        }
        draft_.subject = cleanLine(line);
        if (draft_.subject.size() > kMaxSubject) {
            return tr("Der Betreff ist zu lang, höchstens %1 Zeichen. Betreff:").arg(kMaxSubject);
        }
        asks_ = Asks::Text;
        return tr("Text, Ende mit /EX, Abbruch mit /AB:");
    case Asks::Text:
        if (word == QLatin1String("/AB")) {
            break;
        }
        if (word == QLatin1String("/EX")) {
            return finish(now);
        }
        // Refused line by line, so that nothing already written is lost.
        if (cleanText((draftText_ + QStringList{line}).join(QLatin1Char('\n'))).toUtf8().size() > kMaxText) {
            return tr("Diese Zeile passt nicht mehr, höchstens %1 Byte. Kürzer schreiben oder /EX:").arg(kMaxText);
        }
        draftText_ << line;
        return {};
    case Asks::DeleteRead: {
        asks_ = Asks::Command;
        if (word != QLatin1String("J") && word != QLatin1String("Y")) {
            return tr("Nichts gelöscht.");
        }
        QList<int> gone;
        for (const auto& [local, entry] : station_.store().entries()) {
            if (!entry.deleted && entry.read && entry.isTo(station_.callsign())) {
                gone << local;
            }
        }
        for (const int local : std::as_const(gone)) {
            station_.store().remove(local);
        }
        return tr("%1 gelöscht.").arg(gone.size());
    }
    }
    asks_ = Asks::Command;
    draftText_.clear();
    return tr("Abgebrochen.");
}

QString Commands::command(const QString& line, const QDateTime& now) {
    QString text = line;
    // L<DL1ABC is as good as L< DL1ABC.
    if (text.size() > 2 && text[0].toUpper() == QLatin1Char('L') &&
        (text[1] == QLatin1Char('<') || text[1] == QLatin1Char('>'))) {
        text.insert(2, QLatin1Char(' '));
        text = text.simplified();
    }
    const QStringList words = text.toUpper().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (words.isEmpty()) {
        return {};
    }
    const QString verb = words.first();
    const QStringList rest = words.mid(1);
    if (verb.startsWith(QLatin1Char('L'))) {
        return list(words, text.section(QLatin1Char(' '), 1), now);
    }
    if (verb == QLatin1String("R")) {
        return readMessages(rest);
    }
    if (verb == QLatin1String("RM") || verb == QLatin1String("RN")) {
        return readNew();
    }
    if (verb == QLatin1String("K")) {
        return remove(rest);
    }
    if (verb == QLatin1String("KM")) {
        asks_ = Asks::DeleteRead;
        return tr("Alle gelesenen Nachrichten an dich löschen? (J/N)");
    }
    if (verb == QLatin1String("S") || verb == QLatin1String("SP") || verb == QLatin1String("SB")) {
        return send(verb, rest);
    }
    if (verb == QLatin1String("SR")) {
        return reply(rest.value(0));
    }
    if (verb == QLatin1String("SC")) {
        return copy(rest, now);
    }
    if (verb == QLatin1String("REQ")) {
        return request(rest);
    }
    if (verb == QLatin1String("J")) {
        return heard();
    }
    if (verb == QLatin1String("H") || verb == QLatin1String("?") || verb == QLatin1String("HELP")) {
        return help(rest.value(0));
    }
    if (verb == QLatin1String("B") || verb == QLatin1String("BYE")) {
        return tr("Hier gibt es keine Verbindung, die du trennen müsstest.");
    }
    return tr("%1 kenne ich nicht. H zeigt alle Befehle.").arg(verb);
}

bool Commands::visible(const Entry& entry) const {
    return !entry.deleted && (entry.own || entry.message.kind == Kind::Bulletin || entry.isTo(station_.callsign()));
}

bool Commands::interesting(const Entry& entry) const {
    return visible(entry) && !entry.own &&
           (entry.message.kind == Kind::Direct || topics_.isEmpty() || topics_.contains(entry.message.to.value(0)));
}

const Entry* Commands::entryOf(const QString& number) const {
    const Entry* entry = station_.store().find(number.toInt());
    return entry && visible(*entry) ? entry : nullptr;
}

QString Commands::row(const Entry& e) const {
    QString state = e.read ? QStringLiteral("Y") : QStringLiteral("N");
    if (e.waiting()) {
        state = tr("wartet");
    } else if (e.own && e.message.kind == Kind::Direct && !e.acks.isEmpty()) {
        state = tr("%1 von %2 bestätigt").arg(e.acks.size()).arg(e.message.to.size());
    } else if (e.own) {
        state = e.heardBack ? tr("ausgesendet") : tr("gesendet");
    }
    QString from = e.message.id.author;
    if (!e.via.isEmpty()) {
        from = tr("%1 über %2").arg(from, e.via);
    }
    const QString kind = e.message.kind == Kind::Direct ? QStringLiteral("P") : QStringLiteral("B");
    const QString time = e.message.time.isValid() ? shortTime(e.message.time) : QStringLiteral("-");
    return QStringList{QString::number(e.local),
                       kind,
                       state,
                       time,
                       from,
                       e.message.to.join(QLatin1Char(' ')),
                       e.message.subject}
        .join(QStringLiteral("  "));
}

QString Commands::show(const Filter& filter, int last) const {
    QStringList rows;
    for (const auto& [local, entry] : station_.store().entries()) {
        if (visible(entry) && filter(entry)) {
            rows << row(entry);
        }
    }
    if (last > 0) {
        rows = rows.mid(std::max<qsizetype>(0, rows.size() - last));
    }
    return rows.isEmpty() ? tr("Keine Nachrichten.") : rows.join(QLatin1Char('\n'));
}

QString Commands::list(const QStringList& words, const QString& rest, const QDateTime& now) {
    const QString verb = words.first();
    const QString about = words.value(1);
    const QString& me = station_.callsign();
    if (verb == QLatin1String("L") && about.isEmpty()) {
        const QString gaps = missing(now);
        return listNew() + (gaps.isEmpty() ? QString() : QLatin1Char('\n') + gaps);
    }
    if (verb == QLatin1String("LM")) {
        return show([&](const Entry& e) { return e.isTo(me); });
    }
    if (verb == QLatin1String("LN")) {
        return show([&](const Entry& e) { return e.isTo(me) && !e.read; });
    }
    if (verb == QLatin1String("LB")) {
        return show([](const Entry& e) { return e.message.kind == Kind::Bulletin; });
    }
    if (verb == QLatin1String("LC")) {
        return about.isEmpty() ? topics() : show([&](const Entry& e) {
            return e.message.kind == Kind::Bulletin && e.message.to.value(0) == about;
        });
    }
    if (verb == QLatin1String("LL")) {
        const int count = about.toInt();
        return show([](const Entry&) { return true; }, count > 0 ? count : kListLast);
    }
    if (verb == QLatin1String("L<") && isCallsign(about)) {
        return show([&](const Entry& e) { return sameStation(e.message.id.author, about); });
    }
    if (verb == QLatin1String("L>") && !about.isEmpty()) {
        return show([&](const Entry& e) { return e.isTo(about) || e.message.to.contains(about); });
    }
    if (verb == QLatin1String("LS") && !rest.isEmpty()) {
        return show([&](const Entry& e) { return e.message.subject.contains(rest, Qt::CaseInsensitive); });
    }
    return help(QStringLiteral("L"));
}

QString Commands::listNew() {
    Store& store = station_.store();
    const int last = store.lastListed();
    const QString out = show([&](const Entry& e) { return e.local > last && interesting(e); });
    if (!store.entries().empty()) {
        store.setLastListed(std::max(last, store.entries().rbegin()->first));
    }
    return out;
}

QString Commands::topics() const {
    std::map<QString, int> count;
    for (const auto& [local, entry] : station_.store().entries()) {
        if (!entry.deleted && entry.message.kind == Kind::Bulletin) {
            ++count[entry.message.to.value(0)];
        }
    }
    QStringList rows;
    for (const auto& [topic, number] : count) {
        rows << QStringLiteral("%1  %2").arg(topic).arg(number);
    }
    return rows.isEmpty() ? tr("Keine Nachrichten.") : rows.join(QLatin1Char('\n'));
}

QString Commands::missing(const QDateTime& now) const {
    QStringList rows;
    const QList<Id> gaps = station_.store().missing(now);
    for (const Id& id : gaps) {
        rows << tr("%1 fehlt. Nachholen mit REQ %1").arg(id.text());
    }
    return rows.join(QLatin1Char('\n'));
}

QString Commands::readOne(const Entry& entry) {
    QStringList out{row(entry), QString(), entry.message.text};
    if (!entry.read) {
        station_.store().change(entry.local, [](Entry& e) { e.read = true; });
    }
    return out.join(QLatin1Char('\n'));
}

QString Commands::readMessages(const QStringList& numbers) {
    if (numbers.isEmpty()) {
        return help(QStringLiteral("R"));
    }
    QStringList out;
    for (const QString& number : numbers) {
        const Entry* entry = entryOf(number);
        out << (entry ? readOne(*entry) : tr("Nachricht %1 gibt es nicht.").arg(number));
    }
    return out.join(QStringLiteral("\n\n"));
}

QString Commands::readNew() {
    QStringList out;
    for (const auto& [local, entry] : station_.store().entries()) {
        if (!entry.deleted && !entry.read && entry.isTo(station_.callsign())) {
            out << readOne(entry);
        }
    }
    return out.isEmpty() ? tr("Keine Nachrichten.") : out.join(QStringLiteral("\n\n"));
}

QString Commands::remove(const QStringList& numbers) {
    if (numbers.isEmpty()) {
        return help(QStringLiteral("K"));
    }
    QStringList out;
    for (const QString& number : numbers) {
        if (const Entry* entry = entryOf(number)) {
            station_.store().remove(entry->local);
            out << tr("Nachricht %1 gelöscht.").arg(number);
        } else {
            out << tr("Nachricht %1 gibt es nicht.").arg(number);
        }
    }
    return out.join(QLatin1Char('\n'));
}

QString Commands::send(const QString& verb, const QStringList& to) {
    if (to.contains(QStringLiteral("@"))) {
        return tr("Eine andere Station mit dem Zustellen beauftragen geht noch nicht.");
    }
    if (to.isEmpty()) {
        return help(QStringLiteral("S"));
    }
    Message message;
    const bool direct = verb == QLatin1String("SP") || (verb == QLatin1String("S") && isCallsign(to.first()));
    message.kind = direct ? Kind::Direct : Kind::Bulletin;
    message.to = to;
    if (direct) {
        for (const QString& callsign : to) {
            if (!isCallsign(callsign)) {
                return tr("%1 ist kein Rufzeichen.").arg(callsign);
            }
        }
        if (to.size() > kMaxTo) {
            return tr("Höchstens %1 Rufzeichen.").arg(kMaxTo);
        }
    } else if (to.size() != 1 || !isTopic(to.first())) {
        return tr("Ein Thema ist ein Wort aus A bis Z und 0 bis 9, höchstens %1 Zeichen.").arg(kMaxTopic);
    }
    draft_ = message;
    draftText_.clear();
    asks_ = Asks::Subject;
    return tr("Betreff:");
}

QString Commands::reply(const QString& number) {
    const Entry* entry = entryOf(number);
    if (!entry) {
        return tr("Nachricht %1 gibt es nicht.").arg(number);
    }
    if (entry->own) {
        return tr("Das ist deine eigene Nachricht.");
    }
    draft_ = {};
    draft_.to = {entry->message.id.author};
    const QString re = QStringLiteral("Re: ");
    draft_.subject = entry->message.subject.startsWith(re, Qt::CaseInsensitive) ? entry->message.subject
                                                                                 : re + entry->message.subject;
    draft_.subject.truncate(kMaxSubject);
    draftText_.clear();
    asks_ = Asks::Text;
    return tr("An %1, Betreff „%2“. Text, Ende mit /EX, Abbruch mit /AB:").arg(draft_.to.first(), draft_.subject);
}

QString Commands::copy(const QStringList& words, const QDateTime& now) {
    if (words.size() < 2) {
        return help(QStringLiteral("SC"));
    }
    const Entry* entry = entryOf(words.first());
    if (!entry || entry->waiting()) {
        return tr("Nachricht %1 gibt es nicht.").arg(words.first());
    }
    // A message of its own that names the original: the address belongs to what was sent.
    Message message;
    message.to = words.mid(1);
    message.subject = entry->message.subject;
    message.text = QStringLiteral("[%1, %2 UTC]\n").arg(entry->message.id.text(), shortTime(entry->message.time)) +
                   entry->message.text;
    int local = 0;
    const QString wrong = compose(message, now, &local);
    return wrong.isEmpty() ? tr("Nachricht %1 liegt im Ausgang.").arg(local) : wrong;
}

QString Commands::finish(const QDateTime& now) {
    draft_.text = draftText_.join(QLatin1Char('\n'));
    int local = 0;
    const QString wrong = compose(draft_, now, &local);
    asks_ = Asks::Command;
    draftText_.clear();
    return wrong.isEmpty() ? tr("Nachricht %1 liegt im Ausgang.").arg(local) : wrong;
}

QString Commands::compose(Message message, const QDateTime& now, int* local) {
    if (!isCallsign(station_.callsign())) {
        return tr("Erst das eigene Rufzeichen eintragen.");
    }
    message.subject = cleanLine(message.subject);
    message.text = cleanText(message.text);
    QStringList to;
    for (const QString& callsign : std::as_const(message.to)) {
        const bool twice = std::any_of(to.begin(), to.end(), [&](const QString& t) { return sameStation(t, callsign); });
        if (message.kind == Kind::Direct && sameStation(callsign, station_.callsign())) {
            return tr("%1 bist du selbst.").arg(callsign);
        }
        if (!twice) {
            to << callsign;
        }
    }
    message.to = to;
    message.id = {station_.callsign(), 1};
    message.time = now;
    if (message.subject.isEmpty() && message.text.isEmpty()) {
        return tr("Die Nachricht ist leer.");
    }
    if (write(message).isEmpty()) {
        return tr("So lässt sich die Nachricht nicht senden: Adresse, Betreff oder Länge passt nicht.");
    }
    // Number and time come with the transmission.
    message.id.number = 0;
    message.time = {};
    Entry entry;
    entry.message = message;
    entry.own = true;
    entry.read = true;
    entry.received = now;
    const int added = station_.store().add(std::move(entry));
    if (local) {
        *local = added;
    }
    return {};
}

QString Commands::request(const QStringList& words) {
    if (words.isEmpty()) {
        station_.request();
    } else if (words.size() == 1 && isCallsign(words.first())) {
        station_.request(words.first());
    } else {
        QList<Id> wanted;
        for (const QString& word : words) {
            const std::optional<Id> id = Id::fromText(word);
            if (!id || wanted.size() == kMaxIds) {
                return help(QStringLiteral("REQ"));
            }
            wanted << *id;
        }
        station_.request(wanted);
    }
    return tr("Die Anfrage liegt bereit. Send schickt sie ab.");
}

QString Commands::heard() const {
    QList<Heard> all;
    for (const auto& [base, station] : station_.heardStations()) {
        all << station;
    }
    std::sort(all.begin(), all.end(), [](const Heard& a, const Heard& b) { return a.time > b.time; });
    QStringList rows;
    for (const Heard& h : std::as_const(all)) {
        rows << QStringLiteral("%1  %2  %3 dB").arg(h.callsign, shortTime(h.time)).arg(qRound(h.snrDb));
    }
    return rows.isEmpty() ? tr("Noch niemanden gehört.") : rows.join(QLatin1Char('\n'));
}

QString Commands::help(const QString& about) {
    const QList<std::pair<QString, QString>> all{
        {QStringLiteral("L"), tr("L  neue Nachrichten seit dem letzten L")},
        {QStringLiteral("L"), tr("LM  an mich, LN  neu an mich, LB  alle Bulletins")},
        {QStringLiteral("L"), tr("LC  Themen, LC QO100  ein Thema")},
        {QStringLiteral("L"), tr("LL 10  die letzten zehn")},
        {QStringLiteral("L"), tr("L< DL1ABC  von, L> DL1ABC  an, LS Wort  Betreff")},
        {QStringLiteral("R"), tr("R 12 15  Nachrichten lesen, RM  neue an mich lesen")},
        {QStringLiteral("K"), tr("K 12  löschen, KM  alle gelesenen an mich löschen")},
        {QStringLiteral("S"), tr("SP DL1ABC DB2XYZ  direkte Nachricht, höchstens fünf Rufzeichen")},
        {QStringLiteral("S"), tr("SB QO100  Bulletin zu einem Thema")},
        {QStringLiteral("S"), tr("SR 12  antworten")},
        {QStringLiteral("S"), tr("SC 12 DB2XYZ  Kopie an ein weiteres Rufzeichen")},
        {QStringLiteral("REQ"), tr("REQ  Verpasstes von allen, REQ DL1ABC  von einer Station")},
        {QStringLiteral("REQ"), tr("REQ DL1ABC-42  genau diese Nachricht")},
        {QStringLiteral("J"), tr("J  gehörte Stationen")},
        {QStringLiteral("H"), tr("H  Hilfe, H SP  zu einem Befehl")},
    };
    QStringList out;
    for (const auto& [group, line] : all) {
        if (about.isEmpty() || (about != QLatin1String("REQ") && about.startsWith(group)) || about == group) {
            out << line;
        }
    }
    return out.isEmpty() ? tr("%1 kenne ich nicht. H zeigt alle Befehle.").arg(about) : out.join(QLatin1Char('\n'));
}

} // namespace styxmtr::app::bbs
