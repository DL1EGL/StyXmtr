// The command line of the BBS, after the packet radio mailboxes (F6FBB, LinBPQ): L, R,
// SP, SB, K ... It works on the messages on this computer. What is to be transmitted
// only gets ready here, the operator releases it (Station::pending()).
#pragma once

#include <functional>
#include <optional>

#include <QCoreApplication>
#include <QDateTime>
#include <QString>
#include <QStringList>

#include "app/bbs_station.h"

namespace styxmtr::app::bbs {

class Commands {
    Q_DECLARE_TR_FUNCTIONS(styxmtr::app::bbs::Commands)

public:
    explicit Commands(Station& station) : station_(station) {}

    // One line from the operator, and what to show for it.
    QString enter(const QString& line, const QDateTime& now);
    // What the next line is for.
    enum class Asks { Command, Subject, Text, DeleteRead };
    Asks asks() const { return asks_; }

    // Topics worth a notice; empty = all. Others are kept, but not reported as new.
    void setTopics(const QStringList& topics) { topics_ = topics; }

    // Also for buttons: a message into the outbox. An empty string is success, otherwise
    // it says what is wrong.
    QString compose(Message message, const QDateTime& now, int* local = nullptr);

private:
    using Filter = std::function<bool(const Entry&)>;

    QString command(const QString& line, const QDateTime& now);
    QString list(const QStringList& words, const QString& rest, const QDateTime& now);
    QString listNew();
    QString topics() const;
    QString show(const Filter& filter, int last = 0) const;
    QString readMessages(const QStringList& numbers);
    QString readNew();
    QString readOne(const Entry& entry);
    QString remove(const QStringList& numbers);
    QString send(const QString& verb, const QStringList& to);
    QString reply(const QString& number);
    QString copy(const QStringList& words, const QDateTime& now);
    QString request(const QStringList& words);
    QString heard() const;
    QString missing(const QDateTime& now) const;
    static QString help(const QString& about);

    QString finish(const QDateTime& now);
    // Others' direct messages are kept for passing on, but not shown.
    bool visible(const Entry& entry) const;
    bool interesting(const Entry& entry) const;
    const Entry* entryOf(const QString& number) const;
    QString row(const Entry& entry) const;

    Station& station_;
    QStringList topics_;
    Asks asks_ = Asks::Command;
    Message draft_;
    QStringList draftText_;
};

} // namespace styxmtr::app::bbs
