#include "rig/rig.h"

#include "rig/fake_rig.h"
#include "device/airspyhf_backend.h"
#include "device/rtl_backend.h"
#include "device/synth_backend.h"
#include "rig/pluto_rig.h"

namespace styxmtr::rig {

bool Args::has(std::size_t index, std::string_view name) const {
    return index < args_.items().size() || kw_.find(name) != nullptr;
}

const wire::Value& Args::at(std::size_t index, std::string_view name) const {
    if (index < args_.items().size()) {
        return args_.items()[index];
    }
    if (const wire::Value* value = kw_.find(name)) {
        return *value;
    }
    throw typeError("es fehlt das Argument '" + std::string(name) + "'");
}

const wire::Value& Args::orDefault(std::size_t index, std::string_view name, const wire::Value& fallback) const {
    return has(index, name) ? at(index, name) : fallback;
}

std::shared_ptr<Rig> makeRig(const wire::Value& config, bool allowTx, SweepSink onSweep, bool forceFake) {
    const wire::Value& uri = config.get("uri");
    const std::string text = uri.kind() == wire::Value::Kind::String ? uri.asString() : "";
    if (forceFake || text.rfind("fake:", 0) == 0) {
        return std::make_shared<FakeRig>(allowTx, std::move(onSweep));
    }
    if (text.rfind("synth:", 0) == 0) {
        // The real rig on the synthetic transponder: chain, waterfall and
        // audio without a device.
        return std::make_shared<PlutoRig>(core::Config::fromDict(config), allowTx, std::move(onSweep),
                                          [](const core::Config&) -> std::unique_ptr<device::Backend> {
                                              return std::make_unique<device::SynthBackend>();
                                          });
    }
    core::Config settings = core::Config::fromDict(config);
    if (device::isRtlUri(settings.uri()) || device::isAirspyHfUri(settings.uri())) {
        allowTx = false; // a receiver: no guard, no transmit threads, every key is refused
    }
    return std::make_shared<PlutoRig>(std::move(settings), allowTx, std::move(onSweep));
}

} // namespace styxmtr::rig
