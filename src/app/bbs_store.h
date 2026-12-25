// Where the BBS keeps its messages: every station has its own copy of the board.
//
// One text file, one JSON object per line. Changes are only ever appended, the last line
// about a message counts. That way a crash costs one line at most. Loading writes the
// file anew without the outdated lines, but never one with lines it could not read.
#pragma once

#include <functional>
#include <map>
#include <optional>

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include "app/bbs_message.h"

namespace styxmtr::app::bbs {

inline constexpr int kValidDays = 14;    // so long a message is asked for and passed on
inline constexpr int kMaxPerDay = 50;    // received from one author
inline constexpr int kMaxMissing = 20;   // named per author
inline constexpr int kGapMinutes = 10;   // without listening, then something may be missing

struct Entry {
    int local = 0;   // the number on this computer, for R 12
    Message message; // Direct or Bulletin; id.number 0 = own, not sent yet
    bool own = false;
    bool read = false;
    bool deleted = false; // only its name is kept, or it would come back
    QString via;          // who transmitted it, if not the author
    QDateTime received;
    double snrDb = 0.0;
    bool heardBack = false; // own: it came back from the transponder, or somebody has it
    QStringList acks;       // who confirmed it

    bool waiting() const { return own && message.id.number == 0; }
    bool isTo(const QString& callsign) const; // direct, to this station
    bool ackedBy(const QString& callsign) const;
};

class Store {
public:
    // Reads the file, which need not exist yet. An empty path keeps nothing.
    explicit Store(const QString& path);

    // False if the file could not be written the last time; the messages are still here.
    bool saved() const { return saved_; }
    // Lines the file had that could not be read.
    int damagedLines() const { return damaged_; }

    const std::map<int, Entry>& entries() const { return entries_; }
    const Entry* find(int local) const;
    // The newest with this name: after a new installation an author starts at 1 again.
    const Entry* find(const Id& id) const;
    // Exactly this one.
    const Entry* find(const Message& message) const;

    int add(Entry entry); // gives the local number
    void change(int local, const std::function<void(Entry&)>& edit);
    // A message that never went out disappears, of others the name stays.
    void remove(int local);

    // Gives an own message its number and time. The number is on the disk before this
    // returns true, so that it is never used twice.
    bool number(int local, const QDateTime& now);
    // An own message came back that is not known here: do not use its number again.
    void sawOwnNumber(int number);

    // Received from this author within the last day.
    int receivedToday(const QString& author, const QDateTime& now) const;
    // Numbers that must exist, because later ones do.
    QList<Id> missing(const QDateTime& now) const;

    // What is here from this time on, the authors heard last first, at most kMaxHave.
    QList<Range> known(const QDateTime& since) const;

    int lastListed() const { return listed_; }
    void setLastListed(int local);

    // Call regularly while receiving. Notices the times without reception.
    void listening(const QDateTime& now);
    // Since when to ask for messages.
    QDateTime askSince(const QDateTime& now) const;
    void asked(); // the request is out

private:
    void load();
    bool append(const QJsonObject& line);
    void saveMeta();
    QJsonObject metaLine() const;
    bool rewrite();

    QString path_;
    std::map<int, Entry> entries_;
    int nextLocal_ = 1;
    int nextNumber_ = 1;
    int listed_ = 0;
    QDateTime listened_;      // the last time, exact
    QDateTime listenedSaved_; // as it is in the file
    QDateTime gapFrom_;
    bool gapAsked_ = false;
    int damaged_ = 0;
    bool saved_ = true;
    bool openLine_ = false; // the file ends within a line
};

} // namespace styxmtr::app::bbs
