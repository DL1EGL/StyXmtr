// The radio selector: Radio's side of the defined radios (radio_profiles.h).
#include "app/radio.h"

#include <QSettings>

#include <algorithm>
#include <cmath>

#include "base/log.h"
#include "core/relay_channels.h"

namespace styxmtr::app {

using wire::Value;
using Link = RadioProfile::Link;

namespace {
const std::string kLog = "plutotrx.app";
} // namespace

QVariantList Radio::radios() const {
    const QSettings settings;
    QVariantList out;
    for (const RadioProfile& radio : profiles_.all()) {
        out.append(QVariantMap{{QStringLiteral("id"), radio.id},
                               {QStringLiteral("name"), radio.link == Link::Synth
                                                            ? QString() // named by the page, in its language
                                                            : profiles_.nameOf(radio, settings)}});
    }
    return out;
}

QVariantMap Radio::activeRadio() const {
    const RadioProfile& radio = profiles_.active();
    const QSettings settings;
    return {{QStringLiteral("id"), radio.id},
            {QStringLiteral("name"), radio.name},
            {QStringLiteral("suggested"), RadioProfiles::suggestedName(radio, profiles_.addressOf(radio, settings))},
            {QStringLiteral("model"), radio.model},
            {QStringLiteral("receiver"), radio.receiver},
            {QStringLiteral("link"), linkKey(radio.link)},
            {QStringLiteral("address"), profiles_.addressOf(radio, settings)},
            {QStringLiteral("token"), savedToken()},
            {QStringLiteral("device"), savedLocalUri()},
            {QStringLiteral("low_mhz"), radio.lowMhz},
            {QStringLiteral("high_mhz"), radio.highMhz},
            {QStringLiteral("usb_receiver"), RadioProfiles::isUsbReceiver(radio.model)},
            {QStringLiteral("bridge_possible"), RadioProfiles::bridgePossible(radio.model)},
            {QStringLiteral("device_name"), RadioProfiles::deviceName(RadioProfiles::deviceOf(radio.model))},
            {QStringLiteral("prefix"), RadioProfiles::addressPrefix(RadioProfiles::deviceOf(radio.model))},
            {QStringLiteral("lowest_mhz"), RadioProfiles::lowestMhz(radio.model)},
            {QStringLiteral("simplex"), radio.simplex},
            {QStringLiteral("ptt_output"), pttOutput()},
            {QStringLiteral("mio"), RadioProfiles::hasMioPtt(radio.model)}};
}

QString Radio::pttOutput() const {
    const RadioProfile& radio = profiles_.active();
    if (!radio.pttOutput.isEmpty()) {
        return radio.pttOutput;
    }
    return QString::fromStdString(core::Config::fromDict(config_).text("ptt_output"));
}

// Simplex and the PTT output of the radio in use, into the configuration for open().
void Radio::applyTransmitter(Value& config) const {
    const RadioProfile& radio = profiles_.active();
    if (!targetFromRadio_ || radio.link == Link::Synth) {
        return;
    }
    config.set("simplex", Value::boolean(radio.simplex && !radio.receiver));
    config.set("ptt_output", Value::string(radio.receiver ? std::string("power") : pttOutput().toStdString()));
}

// Switches the PTT pin of the Pluto Plus for half a second, without RF. Only while
// disconnected: the rig holds it otherwise. Logging in at the Pluto takes seconds.
void Radio::checkPttOutput() {
    if (pttChecking_ || connected_ || busy_ || calibrating_ || !pttCheckPossible()) {
        return;
    }
    if (pttChecker_.joinable()) {
        pttChecker_.join();
    }
    pttChecking_ = true;
    pttCheckText_.clear();
    pttCheckGood_ = false;
    Q_EMIT pttCheckChanged();
    pttChecker_ = std::thread([this, config = config_, switchFor = pttPinFor_] {
        QString error;
        try {
            const auto pin = switchFor(core::Config::fromDict(config));
            pin->test(0.5);
            pin->close();
        } catch (const std::exception& failure) {
            error = QString::fromStdString(failure.what());
        }
        QMetaObject::invokeMethod(
            this,
            [this, error] {
                pttChecker_.join();
                pttChecking_ = false;
                pttCheckGood_ = error.isEmpty();
                pttCheckText_ = error;
                log::info(kLog, "PTT-Ausgang geprüft: " +
                                    (error.isEmpty() ? std::string("in Ordnung") : error.toStdString()));
                Q_EMIT pttCheckChanged();
            },
            Qt::QueuedConnection);
    });
}

bool Radio::pttCheckPossible() const {
    const RadioProfile& radio = profiles_.active();
    return !radio.receiver && (radio.link == Link::Usb || radio.link == Link::Ethernet) &&
           pttOutput() == QLatin1String("mio");
}

void Radio::forgetPttCheck() {
    pttCheckText_.clear();
    pttCheckGood_ = false;
    Q_EMIT pttCheckChanged();
}

bool Radio::radioMayChange() {
    if (transmit_->onAir()) {
        setError(QStringLiteral("Während des Sendens lässt sich das Radio nicht wechseln."));
        return false;
    }
    if (busy_ || calibrating_ || pttChecking_) {
        setError(QStringLiteral("Das Radio lässt sich gerade nicht wechseln: StyXmtr verbindet oder misst."));
        return false;
    }
    return true;
}

// Everything that belongs to the radio in use has to be written or dropped now.
void Radio::beforeRadioChange() {
    reconnectTimer_.stop();
    close();
    setError({});
    xoWritePending_ = false;
    // A finished measurement must not be applied to another device.
    calibrationProgress_.clear();
    calibrationReport_.clear();
    calibrationError_.clear();
    calibrationApplied_ = false;
    txCalibrationTimer_.stop();
    txCalibration_.clear();
    txCalibrationRestore_.clear();
}

void Radio::radioWasChanged() {
    log::info(kLog, "Radio: " + (profiles_.active().link == Link::Synth
                                     ? std::string("Nachgebauter Transponder")
                                     : profiles_.nameOf(profiles_.active(), QSettings()).toStdString()));
    savedFrequencyHz_ = 0.0; // that was the other radio: write the frequency of this one in any case
    forgetPttCheck();
    useActiveRadio();
    // The relays belong to the radio: none of the old one stays on.
    for (int number = 1; number <= core::kGpoCount; ++number) {
        relayHub_->setGpo(number, false);
    }
    configureLocalRelays();
    refreshPttRelays();
    Q_EMIT gpoChanged();
    Q_EMIT stationChanged();
    Q_EMIT xoChanged();
    Q_EMIT calibrationChanged();
    Q_EMIT txCalibrationChanged();
    Q_EMIT powerMaxDbmChanged();
    Q_EMIT txBufferMsChanged();
    Q_EMIT sampleRateHzChanged();
}

void Radio::useActiveRadio() {
    const RadioProfile& radio = profiles_.active();
    transmit_->setAllowed(mayTransmit(), receiveOnly());
    const bool direct = radio.link == Link::Usb || radio.link == Link::Ethernet;
    config_.set("uri", Value::string(direct ? savedLocalUri().trimmed().toStdString() : std::string()));
    const bool bridge = radio.link == Link::Bridge;
    targetFromRadio_ = true;
    setRemote(bridge ? savedAddress() : QString(), bridge ? savedToken() : QString());
    if (hearsNoOwnSignal()) {
        hamdrm_->setSelfTest(false); // needs the way back from the satellite
        altModem_->setSelfTest(false);
    }
    Q_EMIT radiosChanged();
}

bool Radio::selectRadio(const QString& id) {
    if (profiles_.find(id) == nullptr) {
        return false;
    }
    if (id == profiles_.active().id && targetFromRadio_) {
        return true;
    }
    if (!radioMayChange()) {
        Q_EMIT radiosChanged(); // the choice shows the radio in use again
        return false;
    }
    beforeRadioChange();
    QSettings settings;
    profiles_.select(settings, id);
    radioWasChanged();
    return true;
}

bool Radio::addRadio() {
    if (!radioMayChange()) {
        return false;
    }
    beforeRadioChange();
    QSettings settings;
    profiles_.add(settings);
    radioWasChanged();
    return true;
}

bool Radio::copyRadio() {
    if (profiles_.active().link == Link::Synth || !radioMayChange()) {
        return false;
    }
    beforeRadioChange();
    QSettings settings;
    profiles_.copy(settings);
    radioWasChanged();
    return true;
}

bool Radio::removeRadio() {
    if (profiles_.active().link == Link::Synth || !radioMayChange()) {
        return false;
    }
    beforeRadioChange();
    QSettings settings;
    profiles_.remove(settings);
    radioWasChanged();
    return true;
}

bool Radio::updateRadio(const QVariantMap& change) {
    RadioProfile radio = profiles_.active();
    if (radio.link == Link::Synth) {
        return false;
    }
    const auto has = [&](const char* key) { return change.contains(QLatin1String(key)); };
    const auto text = [&](const char* key) { return change.value(QLatin1String(key)).toString().trimmed(); };
    const QString model = RadioProfiles::models().contains(text("model")) ? text("model") : radio.model;
    const RadioProfiles::Device device = RadioProfiles::deviceOf(model);
    const bool usbReceiver = device != RadioProfiles::Device::Pluto;
    const bool otherKind = device != RadioProfiles::deviceOf(radio.model);
    const bool atDevice = otherKind ||
                          std::any_of(change.keyBegin(), change.keyEnd(),
                                      [](const QString& key) {
                                          return key != QLatin1String("name") && key != QLatin1String("model");
                                      }) ||
                          (RadioProfiles::hasMioPtt(radio.model) && !RadioProfiles::hasMioPtt(model) &&
                           pttOutput() == QLatin1String("mio")); // the pin goes with the model
    if (atDevice && (connected_ || busy_ || calibrating_ || pttChecking_)) {
        setError(QStringLiteral("Zum Ändern des Radios bitte zuerst trennen."));
        Q_EMIT radiosChanged(); // the fields show the stored values again
        return false;
    }
    if (model != radio.model) {
        if (otherKind) {
            beforeRadioChange();
        }
        QSettings settings;
        profiles_.setModel(settings, model);
        radio = profiles_.active();
        if (otherKind) {
            radioWasChanged();
        }
    }
    if (has("receiver") && !usbReceiver) {
        radio.receiver = change.value(QStringLiteral("receiver")).toBool();
    }
    if (const Link link = linkFromKey(text("link")); has("link") && link != Link::Synth) {
        // A receiver on USB has no network socket, but a bridge can hold it.
        if (!usbReceiver || link == Link::Usb || (link == Link::Bridge && RadioProfiles::bridgePossible(model))) {
            radio.link = link;
        }
    }
    if (has("simplex")) {
        radio.simplex = change.value(QStringLiteral("simplex")).toBool();
    }
    if (const QString output = text("ptt_output");
        output == QLatin1String("power") || (output == QLatin1String("mio") && RadioProfiles::hasMioPtt(model))) {
        radio.pttOutput = output;
    }
    if (has("low_mhz") || has("high_mhz")) {
        const double low = change.value(QStringLiteral("low_mhz"), radio.lowMhz).toDouble();
        const double high = change.value(QStringLiteral("high_mhz"), radio.highMhz).toDouble();
        const double lowest = RadioProfiles::lowestMhz(radio.model);
        const double highest = RadioProfiles::highestMhz(radio.model);
        if (!(low >= lowest && high <= highest && low < high)) {
            setError(QStringLiteral("Der Frequenzbereich muss zwischen %1 und %2 MHz liegen, von kleiner als bis.")
                         .arg(lowest)
                         .arg(highest));
            Q_EMIT radiosChanged();
            return false;
        }
        radio.lowMhz = low;
        radio.highMhz = high;
    }
    // "00000001" alone is enough for a receiver on USB.
    const auto deviceAddress = [&](const char* key) {
        const QString address = text(key);
        return address.isEmpty() || address.contains(QLatin1Char(':')) ? address
                                                                       : RadioProfiles::addressPrefix(device) + address;
    };
    const bool bridge = radio.link == Link::Bridge;
    if (bridge && has("address") && RadioProfiles::deviceAt(text("address")) != RadioProfiles::Device::Pluto) {
        setError(
            QStringLiteral("Hier steht die Adresse der StyXmtr-Bridge. %1 gehört unter „Gerät“.").arg(text("address")));
        Q_EMIT radiosChanged();
        return false;
    }
    for (const char* key : {"address", "device"}) {
        if (bridge && std::string_view(key) == "address") {
            continue; // a computer, not a device
        }
        const QString address = deviceAddress(key);
        const RadioProfiles::Device named = RadioProfiles::deviceAt(address);
        if (has(key) && !address.isEmpty() && named != device && !address.startsWith(QLatin1String("fake:"))) {
            setError(usbReceiver ? QStringLiteral("Ein %1 hat eine Adresse wie %20 oder %2<Seriennummer>.")
                                       .arg(RadioProfiles::deviceName(device), RadioProfiles::addressPrefix(device))
                                 : QStringLiteral("Für diese Adresse bitte das Modell %1 wählen.")
                                       .arg(RadioProfiles::deviceName(named)));
            Q_EMIT radiosChanged();
            return false;
        }
    }
    QSettings settings;
    if (has("address")) {
        settings.setValue(bridge ? QStringLiteral("remote/address") : QStringLiteral("local/uri"),
                          bridge ? text("address") : deviceAddress("address"));
    }
    if (has("token")) {
        settings.setValue(QStringLiteral("remote/token"), text("token"));
    }
    if (has("device")) {
        settings.setValue(QStringLiteral("local/uri"), deviceAddress("device"));
    }
    if (has("name")) {
        // The suggestion is not a name of its own: it follows model and address.
        const QString suggested = RadioProfiles::suggestedName(radio, profiles_.addressOf(radio, settings));
        radio.name = text("name") == suggested ? QString() : text("name");
    }
    profiles_.update(settings, radio);
    if (atDevice) {
        forgetPttCheck();
        useActiveRadio();
    } else {
        Q_EMIT radiosChanged();
    }
    return true;
}

} // namespace styxmtr::app
