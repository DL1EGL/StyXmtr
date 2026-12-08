#include "rig/hub.h"

#include <vector>

#include "base/log.h"

namespace styxmtr::rig {

using wire::Value;

// The audio of a view: receives like the real audio, transmits only as owner
// of the PTT or while nobody is transmitting.
class HubAudio : public Audio {
public:
    HubAudio(std::shared_ptr<RigHub> hub, int id, std::shared_ptr<Audio> inner)
        : hub_(std::move(hub)), id_(id), inner_(std::move(inner)) {}
    std::string readRx(double timeoutS) override { return inner_->readRx(timeoutS); }
    std::int64_t writeTx(const std::string& pcm, int rateHz) override {
        {
            std::lock_guard lock(hub_->mutex_);
            if (hub_->owner_ != 0 && hub_->owner_ != id_) {
                return std::int64_t(pcm.size() / 2); // someone else is transmitting: silently discarded
            }
        }
        return inner_->writeTx(pcm, rateHz);
    }
    void close() override { inner_->close(); }
    int txRate() const override { return inner_->txRate(); }

private:
    std::shared_ptr<RigHub> hub_;
    const int id_;
    std::shared_ptr<Audio> inner_;
};

class HubView : public Rig {
public:
    HubView(std::shared_ptr<RigHub> hub, int id, bool allowTx, bool primary)
        : hub_(std::move(hub)), id_(id), allowTx_(allowTx), primary_(primary) {}
    ~HubView() override { hub_->detach(id_); }

    Names names() const override { return hub_->rig_->names(); }
    wire::Value get(const std::string& name) override { return hub_->rig_->get(name); }

    wire::Value call(const std::string& name, const Args& args) override {
        if (name == "close") {
            if (primary_) {
                return hub_->rig_->call(name, args);
            }
            releasePtt(); // whoever leaves releases their PTT, and only theirs
            return {};
        }
        if (name == "cw_key") {
            // Like the PTT: whoever keys owns the transmitter;
            // a release by someone else changes nothing.
            const bool down = args.at(0, "down").asBool();
            if (down && !allowTx_) {
                throw refused("Senden ist für dieses Rig nicht freigegeben (allow_tx).");
            }
            {
                std::lock_guard lock(hub_->mutex_);
                if (hub_->owner_ != 0 && hub_->owner_ != id_ && hub_->rig_->transmitting()) {
                    if (down) {
                        throw refused("Ein anderer Teilnehmer sendet gerade.");
                    }
                    return {};
                }
            }
            Value out = hub_->rig_->call(name, args);
            if (down) {
                std::lock_guard lock(hub_->mutex_);
                hub_->owner_ = id_;
            }
            return out;
        }
        if (name == "set_ptt") {
            const bool on = args.at(0, "on").asBool();
            if (on) {
                if (!allowTx_) {
                    throw refused("Senden ist für dieses Rig nicht freigegeben (allow_tx).");
                }
                Value out = hub_->rig_->call(name, args);
                std::lock_guard lock(hub_->mutex_);
                hub_->owner_ = id_;
                return out;
            }
            {
                std::lock_guard lock(hub_->mutex_);
                if (hub_->owner_ != 0 && hub_->owner_ != id_) {
                    return {}; // the PTT belongs to someone else: their transmission continues
                }
            }
            Value out = hub_->rig_->call(name, args);
            std::lock_guard lock(hub_->mutex_);
            if (hub_->owner_ == id_) {
                hub_->owner_ = 0;
            }
            return out;
        }
        if (name == "set_tx" && args.has(0, "key") && args.at(0, "key").kind() == Value::Kind::String &&
            args.at(0, "key").asString() == "tx_tune") {
            // The tune aid also keys the transmitter: it then belongs to this client.
            const bool on = args.at(1, "value").asBool();
            if (on && !allowTx_) {
                throw refused("Senden ist für dieses Rig nicht freigegeben (allow_tx).");
            }
            Value out = hub_->rig_->call(name, args);
            std::lock_guard lock(hub_->mutex_);
            if (on) {
                hub_->owner_ = id_;
            } else if (hub_->owner_ == id_) {
                hub_->owner_ = 0;
            }
            return out;
        }
        if (name == "submit_tx_audio") {
            std::lock_guard lock(hub_->mutex_);
            if (hub_->owner_ != 0 && hub_->owner_ != id_) {
                return Value::integer(std::int64_t(args.at(0, "pcm").asString().size() / 2));
            }
        }
        return hub_->rig_->call(name, args);
    }

    std::shared_ptr<Audio> openAudio(int rateHz, bool withoutVolume = false) override {
        return std::make_shared<HubAudio>(hub_, id_, hub_->rig_->openAudio(rateHz, withoutVolume));
    }

    bool transmitting() override { return hub_->rig_->transmitting(); }

    void releasePtt() override {
        {
            std::lock_guard lock(hub_->mutex_);
            if (hub_->owner_ != 0 && hub_->owner_ != id_) {
                return;
            }
            hub_->owner_ = 0;
        }
        hub_->rig_->releasePtt();
    }

    void close() override {
        if (primary_) {
            hub_->rig_->close();
        } else {
            releasePtt();
        }
    }

private:
    std::shared_ptr<RigHub> hub_;
    const int id_;
    const bool allowTx_;
    const bool primary_;
};

std::shared_ptr<RigHub> RigHub::create(const wire::Value& config, bool allowTx, bool forceFake) {
    std::shared_ptr<RigHub> hub(new RigHub());
    std::weak_ptr<RigHub> weak = hub;
    hub->rig_ = makeRig(
        config, allowTx,
        [weak](Value sweep) {
            if (const auto strong = weak.lock()) {
                strong->publish(sweep);
            }
        },
        forceFake);
    return hub;
}

std::shared_ptr<Rig> RigHub::attach(SweepSink sink, std::string who, bool allowTx, bool primary) {
    int id = 0;
    {
        std::lock_guard lock(mutex_);
        id = nextId_++;
        views_[id] = {std::move(sink), who};
    }
    log::info(log::kService, "Rig geteilt: " + who + " ist dazugekommen");
    return std::make_shared<HubView>(shared_from_this(), id, allowTx, primary);
}

int RigHub::views() const {
    std::lock_guard lock(mutex_);
    return int(views_.size());
}

std::string RigHub::pttOwner() const {
    std::lock_guard lock(mutex_);
    const auto it = views_.find(owner_);
    return it != views_.end() ? it->second.second : std::string();
}

void RigHub::publish(const wire::Value& sweep) {
    std::vector<SweepSink> sinks;
    {
        std::lock_guard lock(mutex_);
        for (const auto& [id, entry] : views_) {
            if (entry.first) {
                sinks.push_back(entry.first);
            }
        }
    }
    for (const SweepSink& sink : sinks) {
        sink(sweep);
    }
}

void RigHub::detach(int id) {
    std::string who;
    {
        std::lock_guard lock(mutex_);
        const auto it = views_.find(id);
        if (it == views_.end()) {
            return;
        }
        who = it->second.second;
        views_.erase(it);
        if (owner_ == id) {
            owner_ = 0;
        }
    }
    log::info(log::kService, "Rig geteilt: " + who + " ist gegangen");
}

} // namespace styxmtr::rig
