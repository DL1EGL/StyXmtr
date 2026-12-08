#include "app/rig_client.h"

#include <algorithm>

namespace styxmtr::app {

using wire::Value;

LocalRig::LocalRig(const Value& config, SweepCallback onSweep, bool allowTx)
    : rig_(rig::makeRig(config, allowTx, std::move(onSweep), false)), names_(rig_->names()) {}

LocalRig::LocalRig(std::shared_ptr<rig::Rig> rig) : rig_(std::move(rig)), names_(rig_->names()) {}

LocalRig::~LocalRig() {
    close();
}

void LocalRig::open() {
    call("open");
    if (!audio_) {
        // The rate of the chain - nothing to convert; without AF gain, which is set
        // by the audio output behind the tap for Recording.
        audio_ = rig_->openAudio(48'000, true);
    }
}

Value LocalRig::call(const std::string& name, std::vector<Value> args) {
    const Value list = Value::list(std::move(args));
    const Value kw = Value::map();
    return rig_->call(name, rig::Args(list, kw));
}

Value LocalRig::get(const std::string& name) {
    return rig_->get(name);
}

bool LocalRig::has(const std::string& name) const {
    return std::find(names_.methods.begin(), names_.methods.end(), name) != names_.methods.end() ||
           std::find(names_.attrs.begin(), names_.attrs.end(), name) != names_.attrs.end();
}

std::string LocalRig::readAudio(double timeoutS) {
    return audio_ ? audio_->readRx(timeoutS) : std::string();
}

void LocalRig::writeTx(const std::string& pcm, int rateHz) {
    if (audio_) {
        audio_->writeTx(pcm, rateHz);
    }
}

void LocalRig::close() {
    if (audio_) {
        audio_->close();
        audio_.reset();
    }
    if (rig_) {
        rig_->releasePtt();
        rig_->close();
    }
}

} // namespace styxmtr::app
