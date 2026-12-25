// What a station of the BBS does with what it hears, and what it could send. It never
// transmits: it hands out the bytes of a transmission, and the caller sends them.
//
// Everything to send waits in pending() until the operator releases it. Two switches let
// next() release some of it by itself: confirming received messages, and answering
// requests, also with messages of others. Both are off at the start and switch
// themselves off when nobody has operated the program for a while, because an
// unattended station needs a licence of its own.
//
// So that several stations do not answer at once: receivers confirm in the order of
// the address, kAckSlotS apart. For answers to a request every station draws a waiting
// time, anew each time the channel gets free, authors a short one and all others a
// longer one. What somebody else sent meanwhile need not be sent again.
//
// Time comes from the caller, always in UTC.
#pragma once

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <utility>

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>

#include "app/bbs_store.h"

namespace styxmtr::app::bbs {

inline constexpr double kAckSlotS = 4.0;
inline constexpr double kTurnS = 0.5; // for the other side to go back to receiving
inline constexpr double kAuthorMaxS = 6.0; // from kTurnS on
inline constexpr double kOthersMinS = 6.0;
inline constexpr double kOthersMaxS = 30.0;
inline constexpr int kUnattendedMinutes = 30;
inline constexpr int kMaxAnswers = 10; // messages for one request

enum class Reason {
    Ack,     // confirm a message
    Answer,  // somebody asked for it
    Request, // our own question
    PassOn,  // its receiver is there and has not confirmed it yet
    Own,     // written here, not sent yet
};

struct Pending {
    int id = 0;
    Reason reason = Reason::Own;
    int local = 0; // the entry it is about; 0 for a request
    QString to;    // Ack: the author, Answer and PassOn: who gets it
    QDateTime due; // Ack: when next() may take it; otherwise since when it is here
};

struct Heard {
    QString callsign; // as last transmitted
    QDateTime time;
    double snrDb = 0.0;
};

class Station {
public:
    // `random` gives numbers from 0 to below 1.
    Station(Store& store, const QString& callsign, std::function<double()> random = {});

    Store& store() const { return store_; }
    const QString& callsign() const { return callsign_; }

    // A file of the data mode came in completely. False if it is no message of the BBS.
    bool heard(const QByteArray& data, const QString& transmitter, double snrDb, const QDateTime& now);
    // Call about once a second while receiving, and next() with it.
    void listening(const QDateTime& now) { store_.listening(now); }
    // By callsign without prefix and suffix.
    const std::map<QString, Heard>& heardStations() const { return heard_; }

    // Own messages first, then the rest in the order it is due.
    QList<Pending> pending() const;
    // The operator releases one: the bytes to transmit now. Empty if it is not there any
    // more or its number could not be stored.
    QByteArray release(int id, const QDateTime& now);
    void dismiss(int id);

    // Puts a question into pending(): what was missed, from everyone or one station.
    int request(const QString& callsign = {});
    int request(const QList<Id>& wanted);

    void setAutoAck(bool on, const QDateTime& now);
    void setAutoAnswer(bool on, const QDateTime& now);
    bool autoAck() const { return autoAck_; }
    bool autoAnswer() const { return autoAnswer_; }
    // The operator did something in the program.
    void operated(const QDateTime& now) { operated_ = now; }
    // What the switches release now, if anything. `busy`: somebody transmits, or we do.
    QByteArray next(const QDateTime& now, bool busy);

private:
    void heardMessage(const Message& message, const QString& transmitter, double snrDb, const QDateTime& now);
    void heardAck(const Message& message, const QString& transmitter);
    void heardRequest(const Message& message, const QString& transmitter, const QDateTime& now);
    void offerWaiting(const QString& transmitter, const QDateTime& now);
    // Replaces one with the same reason, entry and receiver.
    int offer(Pending pending);
    void drop(const std::function<bool(const Pending&)>& which);
    void quiet(const Message& message, const QDateTime& now);
    void draw(const QDateTime& now);
    bool isMe(const QString& callsign) const { return sameStation(callsign, callsign_); }
    bool stillValid(const Entry& entry, const QDateTime& now) const;

    Store& store_;
    QString callsign_;
    std::function<double()> random_;
    std::map<QString, Heard> heard_;
    QList<Pending> pending_;
    std::map<int, Message> requests_; // by the id in pending_
    std::map<int, QDateTime> onAir_;  // when an entry was last transmitted, by anyone
    std::set<std::pair<int, QString>> dismissed_; // passing on: entry and receiver
    QDateTime quietUntil_;            // receivers are confirming
    QDateTime authorsTurn_;           // answers with own messages from then on
    QDateTime othersTurn_;            // and with those of others
    bool wasBusy_ = false;
    QDateTime operated_;
    bool autoAck_ = false;
    bool autoAnswer_ = false;
    int nextId_ = 1;
};

} // namespace styxmtr::app::bbs
