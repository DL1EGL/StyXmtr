#include "app/bbs_station.h"

#include <algorithm>

#include <QRandomGenerator>

#include "dsp/datalink.h"

namespace styxmtr::app::bbs {

namespace {

// After a transmission the receivers confirm by themselves, so do not offer it at once.
constexpr int kPassOnAfterS = 120;

QDateTime later(const QDateTime& time, double seconds) {
    return time.addMSecs(qint64(seconds * 1'000.0));
}

} // namespace

Station::Station(Store& store, const QString& callsign, std::function<double()> random)
    : store_(store), callsign_(callsign.trimmed().toUpper()), random_(std::move(random)) {
    if (!random_) {
        random_ = [] { return QRandomGenerator::global()->generateDouble(); };
    }
}

bool Station::heard(const QByteArray& data, const QString& transmitter, double snrDb, const QDateTime& now) {
    const std::optional<Message> message = read(data);
    if (!message || !isCallsign(transmitter)) {
        return false;
    }
    const bool me = isMe(transmitter);
    if (!me) {
        heard_[baseCall(transmitter)] = {transmitter, now, snrDb};
    }
    switch (message->kind) {
    case Kind::Direct:
    case Kind::Bulletin:
        heardMessage(*message, transmitter, snrDb, now);
        break;
    case Kind::Ack:
        heardAck(*message, transmitter);
        break;
    case Kind::Request:
        if (!me) {
            heardRequest(*message, transmitter, now);
        }
        break;
    }
    if (!me) {
        offerWaiting(transmitter, now);
    }
    return true;
}

void Station::heardMessage(const Message& message, const QString& transmitter, double snrDb, const QDateTime& now) {
    const bool own = isMe(message.id.author);
    int local = 0;
    if (const Entry* known = store_.find(message)) {
        local = known->local;
    } else {
        if (!own && store_.receivedToday(message.id.author, now) >= kMaxPerDay) {
            return;
        }
        Entry entry;
        entry.message = message;
        entry.own = own;
        entry.read = own;
        entry.via = sameStation(transmitter, message.id.author) ? QString() : transmitter;
        entry.received = now;
        entry.snrDb = snrDb;
        local = store_.add(std::move(entry));
        if (own) {
            store_.sawOwnNumber(message.id.number);
        }
    }
    onAir_[local] = now;
    if (own) {
        store_.change(local, [](Entry& e) { e.heardBack = true; });
    }
    drop([local](const Pending& p) {
        return p.local == local && (p.reason == Reason::Answer || p.reason == Reason::PassOn);
    });
    quiet(message, now);
    if (isMe(transmitter)) {
        return;
    }
    // Confirm it, also once more: then our first confirmation did not get through.
    for (qsizetype place = 0; message.kind == Kind::Direct && place < message.to.size(); ++place) {
        if (isMe(message.to[place])) {
            offer({0, Reason::Ack, local, message.id.author, later(now, kTurnS + kAckSlotS * double(place))});
            break;
        }
    }
}

void Station::heardAck(const Message& message, const QString& transmitter) {
    for (const Id& id : message.wanted) {
        const Entry* entry = store_.find(id);
        if (!entry || !entry->isTo(transmitter)) {
            continue;
        }
        const int local = entry->local;
        if (!entry->ackedBy(transmitter)) {
            store_.change(local, [&](Entry& e) {
                e.acks << baseCall(transmitter);
                e.heardBack = e.heardBack || e.own;
            });
        }
        drop([&](const Pending& p) {
            return p.local == local && sameStation(p.to, transmitter) &&
                   (p.reason == Reason::Answer || p.reason == Reason::PassOn);
        });
    }
}

void Station::heardRequest(const Message& message, const QString& transmitter, const QDateTime& now) {
    if (!message.to.isEmpty() && !isMe(message.to.first())) {
        return;
    }
    QList<const Entry*> found;
    if (message.time.isValid()) {
        for (const auto& [local, entry] : store_.entries()) {
            const Message& m = entry.message;
            if (!entry.deleted && stillValid(entry, now) && m.time >= message.time &&
                !sameStation(m.id.author, transmitter) &&
                std::none_of(message.have.begin(), message.have.end(),
                             [&](const Range& range) { return range.contains(m.id); }) &&
                (m.kind == Kind::Bulletin || (entry.isTo(transmitter) && !entry.ackedBy(transmitter)))) {
                found.push_back(&entry);
            }
        }
    } else {
        for (const Id& id : message.wanted) {
            const Entry* entry = store_.find(id);
            if (entry && !entry->deleted && stillValid(*entry, now)) {
                found.push_back(entry);
            }
        }
    }
    std::sort(found.begin(), found.end(), [](const Entry* a, const Entry* b) {
        return std::pair(a->message.time, a->message.id.number) < std::pair(b->message.time, b->message.id.number);
    });
    found = found.mid(std::max<qsizetype>(0, found.size() - kMaxAnswers));
    for (const Entry* entry : std::as_const(found)) {
        offer({0, Reason::Answer, entry->local, transmitter, now});
    }
    draw(now);
}

void Station::offerWaiting(const QString& transmitter, const QDateTime& now) {
    for (const auto& [local, entry] : store_.entries()) {
        if (entry.deleted || !stillValid(entry, now) || !entry.isTo(transmitter) || entry.ackedBy(transmitter) ||
            dismissed_.contains({local, baseCall(transmitter)})) {
            continue;
        }
        const auto sent = onAir_.find(local);
        if (sent != onAir_.end() && sent->second.secsTo(now) < kPassOnAfterS) {
            continue;
        }
        const bool offered = std::any_of(pending_.begin(), pending_.end(), [local = local](const Pending& p) {
            return p.local == local && (p.reason == Reason::Answer || p.reason == Reason::PassOn);
        });
        if (!offered) {
            offer({0, Reason::PassOn, local, transmitter, now});
        }
    }
}

bool Station::stillValid(const Entry& entry, const QDateTime& now) const {
    return entry.message.id.number > 0 && entry.message.time >= now.addDays(-kValidDays);
}

void Station::draw(const QDateTime& now) {
    // Not before the receivers of a direct message have confirmed it.
    const QDateTime from = quietUntil_.isValid() ? std::max(now, quietUntil_) : now;
    authorsTurn_ = later(from, kTurnS + (kAuthorMaxS - kTurnS) * random_());
    othersTurn_ = later(from, kOthersMinS + (kOthersMaxS - kOthersMinS) * random_());
}

void Station::quiet(const Message& message, const QDateTime& now) {
    if (message.kind == Kind::Direct) {
        const QDateTime until = later(now, kTurnS + kAckSlotS * double(message.to.size()));
        quietUntil_ = quietUntil_.isValid() ? std::max(quietUntil_, until) : until;
    }
}

int Station::offer(Pending pending) {
    drop([&](const Pending& p) {
        return p.reason == pending.reason && p.local == pending.local && p.local != 0 && sameStation(p.to, pending.to);
    });
    pending.id = nextId_++;
    pending_.push_back(pending);
    return pending.id;
}

void Station::drop(const std::function<bool(const Pending&)>& which) {
    pending_.removeIf([&](const Pending& p) {
        if (!which(p)) {
            return false;
        }
        requests_.erase(p.id);
        return true;
    });
}

QList<Pending> Station::pending() const {
    // Own messages live in the store and come back after a restart; negative ids keep
    // them apart from the others.
    QList<Pending> out;
    for (const auto& [local, entry] : store_.entries()) {
        if (entry.waiting()) {
            out.push_back({-local, Reason::Own, local, {}, {}});
        }
    }
    QList<Pending> rest = pending_;
    std::stable_sort(rest.begin(), rest.end(), [](const Pending& a, const Pending& b) { return a.due < b.due; });
    return out + rest;
}

QByteArray Station::release(int id, const QDateTime& now) {
    int local = -id;
    if (id > 0) {
        const auto it = std::find_if(pending_.begin(), pending_.end(), [id](const Pending& p) { return p.id == id; });
        if (it == pending_.end()) {
            return {};
        }
        const Pending pending = *it;
        if (pending.reason == Reason::Request) {
            Message question = requests_[id];
            const bool all = question.wanted.isEmpty();
            if (all) {
                question.time = store_.askSince(now);
                question.have = store_.known(question.time);
            }
            drop([id](const Pending& p) { return p.id == id; });
            if (all) {
                store_.asked();
            }
            return write(question);
        }
        if (pending.reason == Reason::Ack) {
            // One transmission for all that is to be confirmed.
            Message ack;
            ack.kind = Kind::Ack;
            std::set<int> done;
            for (const Pending& p : std::as_const(pending_)) {
                const Entry* entry = p.reason == Reason::Ack ? store_.find(p.local) : nullptr;
                if (entry && ack.wanted.size() < kMaxIds) {
                    ack.wanted.push_back(entry->message.id);
                    done.insert(p.id);
                }
            }
            drop([&](const Pending& p) { return done.contains(p.id); });
            return write(ack);
        }
        local = pending.local;
        drop([id](const Pending& p) { return p.id == id; });
    }
    const Entry* entry = store_.find(local);
    if (!entry || entry->deleted || (entry->waiting() && !store_.number(local, now))) {
        return {};
    }
    const QByteArray data = write(entry->message);
    onAir_[local] = now;
    drop([local](const Pending& p) {
        return p.local == local && (p.reason == Reason::Answer || p.reason == Reason::PassOn);
    });
    // The confirmations come after it is through.
    quiet(entry->message, later(now, dsp::datalink::txSeconds(dsp::datalink::Stage::Qpsk1_2, kFileName,
                                                              std::size_t(data.size()))));
    return data;
}

void Station::dismiss(int id) {
    for (const Pending& p : std::as_const(pending_)) {
        if (p.id == id && p.reason == Reason::PassOn) {
            dismissed_.insert({p.local, baseCall(p.to)});
        }
    }
    drop([id](const Pending& p) { return p.id == id; });
}

int Station::request(const QString& callsign) {
    // A second question for the same replaces the first.
    drop([this](const Pending& p) { return p.reason == Reason::Request && requests_[p.id].wanted.isEmpty(); });
    Message question;
    question.kind = Kind::Request;
    if (!callsign.isEmpty()) {
        question.to << callsign;
    }
    const int id = offer({0, Reason::Request, 0, callsign, {}});
    requests_[id] = question;
    return id;
}

int Station::request(const QList<Id>& wanted) {
    Message question;
    question.kind = Kind::Request;
    question.wanted = wanted.mid(0, kMaxIds);
    const int id = offer({0, Reason::Request, 0, {}, {}});
    requests_[id] = question;
    return id;
}

void Station::setAutoAck(bool on, const QDateTime& now) {
    autoAck_ = on;
    operated(now);
}

void Station::setAutoAnswer(bool on, const QDateTime& now) {
    autoAnswer_ = on;
    operated(now);
}

QByteArray Station::next(const QDateTime& now, bool busy) {
    if (!operated_.isValid() || operated_.addSecs(kUnattendedMinutes * 60) <= now) {
        autoAck_ = false;
        autoAnswer_ = false;
    }
    if (busy) {
        wasBusy_ = true;
        return {};
    }
    if (wasBusy_) {
        // Everyone who waited would start now.
        wasBusy_ = false;
        draw(now);
    }
    const Pending* best = nullptr;
    for (const Pending& p : std::as_const(pending_)) {
        const Entry* entry = store_.find(p.local);
        const bool ack = p.reason == Reason::Ack && autoAck_ && p.due <= now;
        const bool answer = p.reason == Reason::Answer && autoAnswer_ && entry &&
                            (entry->own ? authorsTurn_ : othersTurn_) <= now;
        // Confirmations have their time slot, answers can wait.
        if (ack || (answer && !best)) {
            best = &p;
            if (ack) {
                break;
            }
        }
    }
    return best ? release(best->id, now) : QByteArray();
}

} // namespace styxmtr::app::bbs
