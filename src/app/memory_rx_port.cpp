#include "app/memory_rx_port.h"
#include "app/radio.h"

#include <cmath>
#include <optional>
#include <string>
#include <utility>

namespace styxmtr::app {

namespace {

// What the receiver holds belongs to the window (MemoryRxColumn.qml): it is read from
// Radio::memoryReceivers() and changed through Radio::memoryReceiverChange, which the
// window applies before the call returns.
class MemoryRxPort : public rigctld::RigPort {
public:
    MemoryRxPort(Radio& radio, int slot) : radio_(radio), slot_(slot) {}

    rigctld::Reading reading() override {
        rigctld::Reading out;
        const QVariantMap receiver = held();
        // Off, empty or no rig: for the program a radio that is switched off.
        out.connected = radio_.connected() && receiver.value(QStringLiteral("on")).toBool();
        if (const auto hz = std::llround(receiver.value(QStringLiteral("hz")).toDouble()); hz > 0) {
            out.freqHz = hz;
        }
        if (const QString mode = receiver.value(QStringLiteral("mode")).toString(); !mode.isEmpty()) {
            out.mode = rigctld::hamlibName(mode.toStdString());
        }
        out.tx = false;
        return out;
    }

    std::string setFrequency(std::int64_t hz) override {
        if (held().isEmpty()) {
            return kEmpty;
        }
        change({{QStringLiteral("hz"), double(hz)}});
        return {};
    }

    std::string setMode(const std::string& hamlibMode) override {
        const std::optional<std::string> mode = rigctld::rigModeFor(hamlibMode);
        if (!mode || *mode == "WFM") {
            return "Betriebsart " + hamlibMode + " gibt es im Memory-Receiver nicht";
        }
        const QVariantMap receiver = held();
        if (receiver.isEmpty()) {
            return kEmpty;
        }
        const QString name = QString::fromStdString(*mode);
        if (receiver.value(QStringLiteral("mode")).toString() == name) {
            return {};
        }
        // The filter belongs to the mode it was stored in; the data modes take neither
        // NR nor squelch either, like a VFO stored in them.
        QVariantMap values{{QStringLiteral("mode"), name}};
        values.insert(QStringLiteral("filter"), QVariant());
        values.insert(QStringLiteral("filter_width"), QVariant());
        if (Radio::isDataMode(name)) {
            for (const char* key : {"nr_mode", "nr_level", "squelch", "squelch_mode", "squelch_on"}) {
                values.insert(QString::fromLatin1(key), QVariant());
            }
        }
        change(values);
        return {};
    }

    std::string setPtt(bool on) override { return on ? "Der Memory-Receiver sendet nicht" : std::string(); }

    QVariant control(const std::string& key) override {
        if (key == "rx/nr_on") {
            const QString mode = held().value(QStringLiteral("nr_mode")).toString();
            return !mode.isEmpty() && mode != QLatin1String("off");
        }
        if (key == "rx/squelch_on") {
            return held().value(QStringLiteral("squelch_on")).toBool();
        }
        if (key == "rx/squelch") {
            return held().value(QStringLiteral("squelch"), 0.0).toDouble();
        }
        const QVariantMap live = radio_.auxSlots().value(slot_).toMap();
        if (key == "rx/filter_low" || key == "rx/filter_high") {
            const QVariant edge = live.value(QString::fromStdString(key.substr(3)));
            return edge.isNull() ? QVariant() : edge;
        }
        if (key == "meter/db_over_s9") {
            const QVariant above = live.value(QStringLiteral("s_meter")).toMap().value(QStringLiteral("db_vs_beacon"));
            return above.isNull() ? QVariant() : above;
        }
        return {};
    }

    rigctld::Outcome setControl(const std::string& key, const QVariant& value) override {
        const QVariantMap receiver = held();
        if (receiver.isEmpty() || Radio::isDataMode(receiver.value(QStringLiteral("mode")).toString())) {
            return rigctld::Outcome::Rejected; // the audio for a data program stays as it is
        }
        if (key == "rx/nr_on") {
            change({{QStringLiteral("nr_mode"), value.toBool() ? QStringLiteral("omlsa") : QStringLiteral("off")}});
        } else if (key == "rx/squelch_on") {
            change({{QStringLiteral("squelch_on"), value.toBool()}});
        } else if (key == "rx/squelch") {
            change({{QStringLiteral("squelch"), value.toDouble()}});
        } else if (key == "rx/filter_width") {
            // The width applies on top of a filter slot.
            const QString filter = receiver.value(QStringLiteral("filter")).toString();
            change({{QStringLiteral("filter"), filter.isEmpty() ? QStringLiteral("fil2") : filter},
                    {QStringLiteral("filter_width"), value.toDouble()}});
        } else {
            return rigctld::Outcome::Unavailable;
        }
        return rigctld::Outcome::Ok;
    }

private:
    static constexpr const char* kEmpty = "Der Memory-Receiver ist leer, erst den VFO darin speichern";

    QVariantMap held() const { return radio_.memoryReceivers().value(slot_).toMap(); }
    void change(const QVariantMap& values) { Q_EMIT radio_.memoryReceiverChange(slot_, values); }

    Radio& radio_;
    const int slot_;
};

} // namespace

std::unique_ptr<rigctld::RigPort> makeMemoryRxPort(Radio& radio, int slot) {
    return std::make_unique<MemoryRxPort>(radio, slot);
}

} // namespace styxmtr::app
