// The rig behind the wire protocol: what LogRunner calls by name (contract/api.json).
//
// The session knows only this interface. Behind it is either the
// fake (fake_rig.h) or the real device.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "wire/value.h"

namespace styxmtr::rig {

// An error that travels over the wire protocol with its type ("err"). `type` is
// one of PASSED_EXCEPTIONS (contract/WIRE_PROTOCOL.md, "Errors").
class RigException : public std::runtime_error {
public:
    RigException(std::string type, const std::string& message) : std::runtime_error(message), type_(std::move(type)) {}
    const std::string& type() const { return type_; }

private:
    std::string type_;
};

inline RigException refused(const std::string& message) {
    return {"RigRefused", message};
}
inline RigException rigError(const std::string& message) {
    return {"RigError", message};
}
inline RigException valueError(const std::string& message) {
    return {"ValueError", message};
}
inline RigException typeError(const std::string& message) {
    return {"TypeError", message};
}
inline RigException attributeError(const std::string& message) {
    return {"AttributeError", message};
}

// Arguments of a call: positional or keyword, as in Python.
class Args {
public:
    Args(const wire::Value& args, const wire::Value& kw) : args_(args), kw_(kw) {}
    bool has(std::size_t index, std::string_view name) const;
    // Throws TypeError if the argument is missing.
    const wire::Value& at(std::size_t index, std::string_view name) const;
    const wire::Value& orDefault(std::size_t index, std::string_view name, const wire::Value& fallback) const;

private:
    const wire::Value& args_;
    const wire::Value& kw_;
};

// Audio to LogRunner: 16-bit samples, mono, at the rate given to audio_open.
class Audio {
public:
    virtual ~Audio() = default;
    virtual std::string readRx(double timeoutS) = 0;
    virtual std::int64_t writeTx(const std::string& pcm, int rateHz) = 0;
    virtual void close() = 0;
    virtual int txRate() const = 0;
};

struct Names {
    std::vector<std::string> methods;
    std::vector<std::string> attrs;
};

// Called from the processing thread as soon as a pass is finished. Must
// not block.
using SweepSink = std::function<void(wire::Value sweep)>;

class Rig {
public:
    virtual ~Rig() = default;
    virtual Names names() const = 0;
    // Throws RigException. A name that does not exist: AttributeError.
    virtual wire::Value call(const std::string& name, const Args& args) = 0;
    virtual wire::Value get(const std::string& name) = 0;
    // withoutVolume: the receive audio without AF gain; StyXmtr applies the
    // volume itself after the tap for Recording. LogRunner guests
    // ask without it and get the audio with AF gain applied.
    virtual std::shared_ptr<Audio> openAudio(int rateHz, bool withoutVolume = false) = 0;
    // For guards and cleanup; these do not throw.
    virtual bool transmitting() = 0;
    virtual void releasePtt() = 0;
    virtual void close() = 0;
    // Empty while it can be used; otherwise why the device broke off by itself.
    virtual std::string gone() { return {}; }
};

// The rig for LogRunner's configuration (Config.to_dict() of plutotrx).
// The fake is selected by uri "fake:" or `forceFake`.
std::shared_ptr<Rig> makeRig(const wire::Value& config, bool allowTx, SweepSink onSweep, bool forceFake);

} // namespace styxmtr::rig
