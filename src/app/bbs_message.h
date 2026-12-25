// The messages of the BBS: what they contain and how they look on the air.
//
// A message is readable text in UTF-8 and travels as a small file through the own data
// mode (dsp/datalink.h). The first line says what it is, then follow subject and text:
//
//     B1 P DL1EGL-42 2612251430 DL1ABC,DB2XYZ     direct message, five callsigns at most
//     B1 B DL1EGL-43 2612251431 QO100             bulletin on a topic
//     B1 A DL1EGL-42 DL1EGL-44                    received these, ten at most
//     B1 Q 2612241800                             asks everyone for all since then ...
//     B1 Q 2612241800 DL1ABC                      ... or one station
//     B1 Q 2612241800 DL1EGL-40:44 DL1ABC-7       ... except these, which are here
//     B1 Q DL1ABC-42                              asks for single messages, ten at most
//
// Times are UTC, yyMMddHHmm. Who transmits stands in every block of the data mode; the
// author stands in the message, because others may pass it on, unchanged.
#pragma once

#include <optional>

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

namespace styxmtr::app::bbs {

inline constexpr int kMaxTo = 5;
inline constexpr int kMaxIds = 10;
inline constexpr int kMaxHave = 15; // so that a request stays within one short block
inline constexpr int kMaxSubject = 60;  // characters
inline constexpr int kMaxText = 1'000;  // bytes in UTF-8, for what is written here
inline constexpr int kMaxHeard = 1'100; // and for what is accepted: copies carry a line more
inline constexpr int kMaxNumber = 999'999;
inline constexpr int kMaxTopic = 8;
inline constexpr const char* kFileName = "m.bbs"; // for the data mode

enum class Kind { Direct, Bulletin, Ack, Request };

// Names a message everywhere: its author counts upwards.
struct Id {
    QString author;
    int number = 0;

    QString text() const { return author + QLatin1Char('-') + QString::number(number); }
    static std::optional<Id> fromText(const QString& text); // upper case only
    bool operator==(const Id&) const = default;
};

// Consecutive messages of one author.
struct Range {
    QString author;
    int from = 0;
    int to = 0;

    QString text() const; // DL1EGL-40:44, or DL1EGL-40 for a single one
    static std::optional<Range> fromText(const QString& text);
    bool contains(const Id& id) const;
};

struct Message {
    Kind kind = Kind::Direct;
    Id id;            // Direct, Bulletin
    QDateTime time;   // Direct, Bulletin: first sent; Request: since when, or invalid
    QStringList to;   // callsigns, or the one topic; Request: the station asked, or empty
    QString subject;  // Direct, Bulletin
    QString text;     // Direct, Bulletin
    QList<Id> wanted; // Ack, Request
    QList<Range> have; // Request with a time: what need not be sent
};

// Empty if something is missing, too long or not allowed.
QByteArray write(const Message& message);
// Nothing if it is not a message of this version in every detail. The bytes come from
// the air: control characters and those that turn the direction of text are taken out.
std::optional<Message> read(const QByteArray& data);

QString timeText(const QDateTime& utc);
std::optional<QDateTime> timeFromText(const QString& text);

// Upper case, with a prefix or suffix if there is one: DL1ABC, OE/DL1ABC, DL1ABC/P.
bool isCallsign(const QString& text);
// Without prefix and suffix. DL1ABC/P is the same station as DL1ABC.
QString baseCall(const QString& callsign);
bool sameStation(const QString& a, const QString& b);
bool isTopic(const QString& text);

QString cleanLine(const QString& text);
QString cleanText(const QString& text); // keeps the line breaks

} // namespace styxmtr::app::bbs
