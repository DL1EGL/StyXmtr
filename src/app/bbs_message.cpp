#include "app/bbs_message.h"

#include <algorithm>

#include <QRegularExpression>
#include <QStringDecoder>
#include <QTimeZone>

namespace styxmtr::app::bbs {

namespace {

constexpr qsizetype kCallsignMax = 12; // as in the blocks of the data mode

// The part of a callsign that names the station: up to three characters, a digit, and
// a letter at the end. QO100 is none, so topics and callsigns stay apart.
const QRegularExpression& stationPart() {
    static const QRegularExpression re(QStringLiteral("\\A(?=[0-9]*[A-Z])[A-Z0-9]{1,3}[0-9][A-Z0-9]{0,5}[A-Z]\\z"));
    return re;
}

QString clean(const QString& text, bool keepBreaks) {
    QList<uint> out;
    const QList<uint> in = QString(text).replace(QLatin1String("\r\n"), QLatin1String("\n")).toUcs4();
    for (const uint c : in) {
        const QChar::Category category = QChar::category(char32_t(c));
        if (c == '\n' && keepBreaks) {
            out.push_back(c);
        } else if (category == QChar::Other_Control || category == QChar::Separator_Line ||
                   category == QChar::Separator_Paragraph) {
            out.push_back(' ');
        } else if (category != QChar::Other_Format && category != QChar::Other_Surrogate) {
            out.push_back(c);
        }
    }
    return QString::fromUcs4(reinterpret_cast<const char32_t*>(out.constData()), out.size());
}

bool goodNumber(int number) {
    return number >= 1 && number <= kMaxNumber;
}

bool allCallsigns(const QStringList& to) {
    return std::all_of(to.begin(), to.end(), isCallsign);
}

bool goodId(const Id& id) {
    return isCallsign(id.author) && goodNumber(id.number);
}

bool hasText(Kind kind) {
    return kind == Kind::Direct || kind == Kind::Bulletin;
}

// Whether it may exist at all, with the given limit for the text.
bool good(const Message& m, int maxText) {
    const bool idsGood = std::all_of(m.wanted.begin(), m.wanted.end(), goodId);
    switch (m.kind) {
    case Kind::Direct:
        if (m.to.isEmpty() || m.to.size() > kMaxTo || !allCallsigns(m.to)) {
            return false;
        }
        break;
    case Kind::Bulletin:
        if (m.to.size() != 1 || !isTopic(m.to.first())) {
            return false;
        }
        break;
    case Kind::Ack:
        return !m.wanted.isEmpty() && m.wanted.size() <= kMaxIds && idsGood;
    case Kind::Request:
        // Either a time or single messages.
        if (m.time.isValid()) {
            return m.wanted.isEmpty() && m.to.size() <= 1 && allCallsigns(m.to) && m.have.size() <= kMaxHave;
        }
        return !m.wanted.isEmpty() && m.wanted.size() <= kMaxIds && idsGood && m.to.isEmpty() && m.have.isEmpty();
    }
    return goodId(m.id) && m.time.isValid() && !(m.subject.isEmpty() && m.text.isEmpty()) &&
           m.subject.size() <= kMaxSubject && m.text.toUtf8().size() <= maxText;
}

char letter(Kind kind) {
    switch (kind) {
    case Kind::Direct:
        return 'P';
    case Kind::Bulletin:
        return 'B';
    case Kind::Ack:
        return 'A';
    case Kind::Request:
        break;
    }
    return 'Q';
}

std::optional<Kind> kindOf(const QString& text) {
    for (const Kind kind : {Kind::Direct, Kind::Bulletin, Kind::Ack, Kind::Request}) {
        if (text == QLatin1Char(letter(kind))) {
            return kind;
        }
    }
    return {};
}

} // namespace

std::optional<Id> Id::fromText(const QString& text) {
    static const QRegularExpression re(QStringLiteral("\\A([A-Z0-9/]+)-([0-9]{1,6})\\z"));
    const QRegularExpressionMatch match = re.match(text);
    const Id id{match.captured(1), match.captured(2).toInt()};
    return match.hasMatch() && goodId(id) ? std::optional(id) : std::nullopt;
}

QString Range::text() const {
    const QString first = Id{author, from}.text();
    return from == to ? first : first + QLatin1Char(':') + QString::number(to);
}

std::optional<Range> Range::fromText(const QString& text) {
    static const QRegularExpression number(QStringLiteral("\\A[0-9]{1,6}\\z"));
    const std::optional<Id> first = Id::fromText(text.section(QLatin1Char(':'), 0, 0));
    if (!first) {
        return {};
    }
    Range range{first->author, first->number, first->number};
    if (text.contains(QLatin1Char(':'))) {
        const QString last = text.section(QLatin1Char(':'), 1);
        range.to = number.match(last).hasMatch() ? last.toInt() : 0;
    }
    return range.to >= range.from ? std::optional(range) : std::nullopt;
}

bool Range::contains(const Id& id) const {
    return id.number >= from && id.number <= to && sameStation(id.author, author);
}

QByteArray write(const Message& m) {
    if (!good(m, kMaxHeard)) {
        return {};
    }
    QStringList head{QStringLiteral("B1"), QString(QLatin1Char(letter(m.kind)))};
    if (hasText(m.kind)) {
        head << m.id.text() << timeText(m.time) << m.to.join(QLatin1Char(','));
        return (head.join(QLatin1Char(' ')) + QLatin1Char('\n') + cleanLine(m.subject) + QLatin1Char('\n') +
                cleanText(m.text))
            .toUtf8();
    }
    if (m.time.isValid()) {
        head << timeText(m.time) << m.to;
        for (const Range& range : m.have) {
            head << range.text();
        }
    }
    for (const Id& id : m.wanted) {
        head << id.text();
    }
    return head.join(QLatin1Char(' ')).toUtf8();
}

std::optional<Message> read(const QByteArray& data) {
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    const QString all = utf8(data);
    if (utf8.hasError()) {
        return {};
    }
    const QStringList head = all.section(QLatin1Char('\n'), 0, 0).split(QLatin1Char(' '));
    const std::optional<Kind> kind = head.size() >= 3 && head[0] == QLatin1String("B1") ? kindOf(head[1]) : std::nullopt;
    if (!kind) {
        return {};
    }
    Message m;
    m.kind = *kind;
    if (hasText(m.kind)) {
        const std::optional<Id> id = Id::fromText(head[2]);
        const std::optional<QDateTime> time = head.size() == 5 ? timeFromText(head[3]) : std::nullopt;
        if (!id || !time) {
            return {};
        }
        m.id = *id;
        m.time = *time;
        m.to = head[4].split(QLatin1Char(','));
        m.subject = cleanLine(all.section(QLatin1Char('\n'), 1, 1));
        m.text = cleanText(all.section(QLatin1Char('\n'), 2));
    } else {
        qsizetype at = 2;
        if (m.kind == Kind::Request) {
            if (const std::optional<QDateTime> time = timeFromText(head[2])) {
                m.time = *time;
                for (at = 3; at < head.size(); ++at) {
                    if (const std::optional<Range> range = Range::fromText(head[at])) {
                        m.have.push_back(*range);
                    } else if (m.have.isEmpty()) {
                        m.to << head[at]; // the station asked comes first
                    } else {
                        return {};
                    }
                }
            }
        }
        for (; at < head.size(); ++at) {
            const std::optional<Id> id = Id::fromText(head[at]);
            if (!id) {
                return {};
            }
            m.wanted.push_back(*id);
        }
    }
    return good(m, kMaxHeard) ? std::optional(m) : std::nullopt;
}

QString timeText(const QDateTime& utc) {
    return utc.toUTC().toString(QStringLiteral("yyMMddHHmm"));
}

std::optional<QDateTime> timeFromText(const QString& text) {
    static const QRegularExpression re(QStringLiteral("\\A[0-9]{10}\\z"));
    if (!re.match(text).hasMatch()) {
        return {};
    }
    const auto two = [&text](qsizetype at) { return QStringView(text).mid(at, 2).toInt(); };
    const QDate date(2000 + two(0), two(2), two(4));
    const QTime time(two(6), two(8));
    if (!date.isValid() || !time.isValid()) {
        return {};
    }
    return QDateTime(date, time, QTimeZone::UTC);
}

bool isCallsign(const QString& text) {
    static const QRegularExpression extra(QStringLiteral("\\A[A-Z0-9]{1,4}\\z"));
    const QStringList parts = text.split(QLatin1Char('/'));
    if (text.size() > kCallsignMax || parts.size() > 3) {
        return false;
    }
    const QString station = baseCall(text);
    if (station.isEmpty()) {
        return false;
    }
    // Once the station itself, the rest short.
    bool found = false;
    for (const QString& part : parts) {
        if (!found && part == station) {
            found = true;
        } else if (!extra.match(part).hasMatch()) {
            return false;
        }
    }
    return found;
}

QString baseCall(const QString& callsign) {
    // The longest part that can be a station: in OE1X/DL1ABC the second.
    QString best;
    for (const QString& part : callsign.split(QLatin1Char('/'))) {
        if (part.size() > best.size() && stationPart().match(part).hasMatch()) {
            best = part;
        }
    }
    return best;
}

bool sameStation(const QString& a, const QString& b) {
    const QString base = baseCall(a);
    return !base.isEmpty() && base == baseCall(b);
}

bool isTopic(const QString& text) {
    static const QRegularExpression re(QStringLiteral("\\A[A-Z0-9]{1,8}\\z"));
    return re.match(text).hasMatch() && !isCallsign(text);
}

QString cleanLine(const QString& text) {
    return clean(text, false).simplified();
}

QString cleanText(const QString& text) {
    return clean(text, true).trimmed();
}

} // namespace styxmtr::app::bbs
