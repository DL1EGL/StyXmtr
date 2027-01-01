#include "app/radio_profiles.h"

#include <QRegularExpression>
#include <QSettings>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <utility>

namespace styxmtr::app {

namespace {

const QString kOrder = QStringLiteral("radios/order");
const QString kActive = QStringLiteral("radios/active");
const QString kLocalUri = QStringLiteral("local/uri");
const QString kRemoteAddress = QStringLiteral("remote/address");
const QString kRemoteToken = QStringLiteral("remote/token");
const QString kFrequency = QStringLiteral("radio/frequency_hz");
const QString kMode = QStringLiteral("radio/mode");
const QString kBeaconPin = QStringLiteral("radio/beacon_pin"); // by hand, the error of this one receiver
const QString kUsbUri = QStringLiteral("ip:192.168.2.1"); // the Pluto as a network device on USB

#ifdef STYXMTR_WEBSDR
bool webOnOffer = true;
#else
bool webOnOffer = false;
#endif

// The models that only receive: model, reach at the device and the highest sample rate offered.
struct ReceiverOnly {
    RadioProfiles::Device device;
    QString model;
    QString name; // in messages
    QString prefix;
    QString key; // where the values are kept while the radio is another device
    double lowMhz;
    double highMhz;
    double maxRateHz;
    bool atBridge; // offered at the StyXmtr-Bridge as well
};
// RTL-SDR: the reach of the R820T2 and R828D; at 3.072 MS/s one lost a quarter of the
// samples (29 Dec 2026). Airspy: nothing between 31 and 60 MHz (core/bands.cpp), and
// 768 kS/s is all it has that StyXmtr can use.
const ReceiverOnly kReceivers[] = {
    {RadioProfiles::Device::RtlSdr, QStringLiteral("RTL-SDR"), QStringLiteral("RTL-SDR"), QStringLiteral("rtl:"),
     QStringLiteral("stick"), 24.0, 1766.0, 2'304'000.0, true},
    {RadioProfiles::Device::AirspyHf, QStringLiteral("Airspy HF+ Discovery"), QStringLiteral("Airspy HF+"),
     QStringLiteral("airspyhf:"), QStringLiteral("airspyhf"), 0.0005, 260.0, 768'000.0, false},
    // What it can tune in, the receiver says when it is connected.
    {RadioProfiles::Device::Web, QStringLiteral("Web-SDR"), QStringLiteral("Web-SDR"), QStringLiteral("web:"),
     QStringLiteral("web"), 0.01, 12'000.0, std::numeric_limits<double>::infinity(), false}};

const ReceiverOnly* receiverOnly(RadioProfiles::Device device) {
    const auto it = std::find_if(std::begin(kReceivers), std::end(kReceivers),
                                 [&](const ReceiverOnly& one) { return one.device == device; });
    return it != std::end(kReceivers) ? &*it : nullptr;
}

const std::pair<RadioProfile::Link, const char*> kLinks[] = {{RadioProfile::Link::Synth, "synth"},
                                                             {RadioProfile::Link::Usb, "usb"},
                                                             {RadioProfile::Link::Ethernet, "ethernet"},
                                                             {RadioProfile::Link::Bridge, "bridge"},
                                                             {RadioProfile::Link::Web, "web"}};

QString base(const QString& id) {
    return QStringLiteral("radios/%1/").arg(id);
}

QString valueKey(const QString& id, const QString& key) {
    return base(id) + QStringLiteral("values/") + key;
}

} // namespace

const QString RadioProfiles::kSynthId = QStringLiteral("synth");

QString linkKey(RadioProfile::Link link) {
    for (const auto& [value, key] : kLinks) {
        if (value == link) {
            return QString::fromLatin1(key);
        }
    }
    return {};
}

RadioProfile::Link linkFromKey(const QString& wanted) {
    for (const auto& [value, key] : kLinks) {
        if (wanted == QLatin1String(key)) {
            return value;
        }
    }
    return RadioProfile::Link::Usb;
}

QStringList RadioProfiles::models() {
    QStringList list = {QStringLiteral("ADALM-Pluto"), QStringLiteral("Pluto Plus"), QStringLiteral("LibreSDR")};
    for (const ReceiverOnly& one : kReceivers) {
        if (one.device != Device::Web || webOffered()) {
            list << one.model;
        }
    }
    return list;
}

bool RadioProfiles::webOffered() {
    return webOnOffer;
}

void RadioProfiles::offerWeb(bool on) {
    webOnOffer = on;
}

RadioProfiles::Device RadioProfiles::deviceOf(const QString& model) {
    for (const ReceiverOnly& one : kReceivers) {
        if (model == one.model) {
            return one.device;
        }
    }
    return Device::Pluto;
}

RadioProfiles::Device RadioProfiles::deviceAt(const QString& address) {
    for (const ReceiverOnly& one : kReceivers) {
        if (address.trimmed().startsWith(one.prefix, Qt::CaseInsensitive)) {
            return one.device;
        }
    }
    return Device::Pluto;
}

QString RadioProfiles::deviceName(Device device) {
    const ReceiverOnly* one = receiverOnly(device);
    return one != nullptr ? one->name : QStringLiteral("Pluto");
}

QString RadioProfiles::addressPrefix(Device device) {
    const ReceiverOnly* one = receiverOnly(device);
    return one != nullptr ? one->prefix : QString();
}

bool RadioProfiles::bridgePossible(const QString& model) {
    const ReceiverOnly* one = receiverOnly(deviceOf(model));
    return one == nullptr || one->atBridge;
}

double RadioProfiles::maxRateHz(const QString& model) {
    const ReceiverOnly* one = receiverOnly(deviceOf(model));
    return one != nullptr ? one->maxRateHz : std::numeric_limits<double>::infinity();
}

bool RadioProfiles::hasMioPtt(const QString& model) {
    return model == QLatin1String("Pluto Plus");
}

double RadioProfiles::lowestMhz(const QString& model) {
    const ReceiverOnly* one = receiverOnly(deviceOf(model));
    return one != nullptr ? one->lowMhz : kLowMhz;
}

double RadioProfiles::highestMhz(const QString& model) {
    const ReceiverOnly* one = receiverOnly(deviceOf(model));
    return one != nullptr ? one->highMhz : kHighMhz;
}

const QStringList& RadioProfiles::valueKeys() {
    static const QStringList list = {
        kLocalUri,
        kRemoteAddress,
        kFrequency,
        kMode,
        kBeaconPin,
        QStringLiteral("rx_settings/filter_width"), // set by hand, it fits the mode
        kRemoteToken,
        QStringLiteral("rig/sample_rate_hz"),
        QStringLiteral("calibration/gain_db"),
        QStringLiteral("calibration/noise_dbfs_per_hz"),
        QStringLiteral("calibration/rate_hz"),
        QStringLiteral("calibration/when"),
        QStringLiteral("calibration/noise_profile"),
        QStringLiteral("station/xo_ppm"),
        QStringLiteral("station/xo_apply"),
        QStringLiteral("station/lnb_mhz"),
        QStringLiteral("station/tx_converter_mhz"),
        QStringLiteral("station/rx_offset_on"),
        QStringLiteral("station/rx_offset_hz"),
        QStringLiteral("station/tx_offset_on"),
        QStringLiteral("station/tx_offset_hz"),
        QStringLiteral("station/beacon_correction"), // off with one radio must not leave another unlocked
        QStringLiteral("station/mode_2r2t"),
        QStringLiteral("station/rx_antenna"),
        QStringLiteral("station/tx_antenna"),
        QStringLiteral("rx_settings/rf_gain"),
        QStringLiteral("rx_settings/agc"),
        QStringLiteral("rx_settings/dsp_agc"),
        QStringLiteral("rx_settings/dsp_gain"),
        QStringLiteral("rx_settings/level_offset_db"),
        QStringLiteral("tx/power_max_dbm"),
        QStringLiteral("tx/buffer_ms"),
        QStringLiteral("tx_settings/rf_power"),
        QStringLiteral("tx_settings/tx_tune_power"),
        QStringLiteral("ptt/relays"),
        QStringLiteral("ptt/relays_net"),
    };
    return list;
}

void RadioProfiles::load(QSettings& settings) {
    all_.clear();
    for (const QString& id : settings.value(kOrder).toStringList()) {
        RadioProfile radio;
        radio.id = id;
        const auto read = [&](const char* key) { return settings.value(base(id) + QLatin1String(key)); };
        radio.name = read("name").toString();
        radio.model = read("model").toString();
        radio.receiver = read("receiver").toBool();
        radio.link = id == kSynthId ? RadioProfile::Link::Synth : linkFromKey(read("link").toString());
        radio.lowMhz = read("low_mhz").toDouble();
        radio.highMhz = read("high_mhz").toDouble();
        radio.simplex = read("simplex").toBool();
        radio.pttOutput = read("ptt_output").toString();
        if (!isWeb(radio.model) && !models().contains(radio.model)) {
            radio.model = models().first();
        }
        if (isWeb(radio.model)) {
            radio.receiver = true;
            radio.link = RadioProfile::Link::Web;
        } else if (radio.link == RadioProfile::Link::Web) {
            radio.link = RadioProfile::Link::Usb;
        }
        if (isUsbReceiver(radio.model)) {
            radio.receiver = true;
            if (radio.link != RadioProfile::Link::Bridge || !bridgePossible(radio.model)) {
                radio.link = RadioProfile::Link::Usb;
            }
        }
        const double lowest = lowestMhz(radio.model);
        const double highest = highestMhz(radio.model);
        if (!(radio.lowMhz >= lowest && radio.highMhz <= highest && radio.lowMhz < radio.highMhz)) {
            radio.lowMhz = lowest;
            radio.highMhz = highest;
        }
        all_.append(radio);
    }
    activeId_ = settings.value(kActive).toString();
    if (find(kSynthId) != nullptr) {
        if (find(activeId_) == nullptr) {
            activeId_ = kSynthId;
        }
        return;
    }

    all_.clear();
    const QString last = settings.value(QStringLiteral("connection/last")).toString();
    const auto create = [&](const QString& id, RadioProfile::Link link) {
        RadioProfile radio;
        radio.id = id;
        radio.model = models().first();
        radio.link = link;
        radio.lowMhz = kLowMhz;
        radio.highMhz = kHighMhz;
        all_.append(radio);
        write(settings, radio);
        putAside(settings, id);
    };
    create(kSynthId, RadioProfile::Link::Synth);
    const QString uri = settings.value(kLocalUri, kUsbUri).toString();
    settings.setValue(kLocalUri, uri);
    create(QStringLiteral("r1"), uri == kUsbUri || uri.startsWith(QLatin1String("usb:"))
                                     ? RadioProfile::Link::Usb
                                     : RadioProfile::Link::Ethernet);
    const bool bridge = !settings.value(kRemoteAddress).toString().isEmpty();
    if (bridge) {
        create(QStringLiteral("r2"), RadioProfile::Link::Bridge);
    }
    activeId_ = last == QLatin1String("local")              ? QStringLiteral("r1")
                : last == QLatin1String("remote") && bridge ? QStringLiteral("r2")
                                                            : kSynthId;
    settings.remove(QStringLiteral("connection/last"));
    writeList(settings);
}

const RadioProfile* RadioProfiles::find(const QString& id) const {
    const auto it = std::find_if(all_.begin(), all_.end(), [&](const RadioProfile& radio) { return radio.id == id; });
    return it != all_.end() ? &*it : nullptr;
}

const RadioProfile& RadioProfiles::active() const {
    return *find(activeId_);
}

QString RadioProfiles::addressOf(const RadioProfile& radio, const QSettings& settings) const {
    const QString key = radio.link == RadioProfile::Link::Bridge ? kRemoteAddress : kLocalUri;
    return settings.value(radio.id == activeId_ ? key : valueKey(radio.id, key)).toString();
}

QString RadioProfiles::suggestedName(const RadioProfile& radio, const QString& address) {
    if (radio.link == RadioProfile::Link::Usb) {
        return radio.model + QStringLiteral(" USB");
    }
    QString plain = address.trimmed();
    if (plain.startsWith(QLatin1String("ip:"), Qt::CaseInsensitive)) {
        plain = plain.mid(3);
    } else if (radio.link == RadioProfile::Link::Web) {
        plain.remove(
            QRegularExpression(QStringLiteral("^web:(https?://)?"), QRegularExpression::CaseInsensitiveOption));
    }
    return (radio.model + QLatin1Char(' ') + plain).trimmed();
}

QString RadioProfiles::nameOf(const RadioProfile& radio, const QSettings& settings) const {
    if (!radio.name.isEmpty()) {
        return radio.name;
    }
    // Several radios without a name may look alike: from the second on with a number.
    const QString suggested = suggestedName(radio, addressOf(radio, settings));
    int number = 1;
    for (const RadioProfile& other : all_) {
        if (other.id == radio.id) {
            break;
        }
        if (other.link != RadioProfile::Link::Synth && other.name.isEmpty() &&
            suggestedName(other, addressOf(other, settings)) == suggested) {
            ++number;
        }
    }
    return number > 1 ? QStringLiteral("%1 (%2)").arg(suggested).arg(number) : suggested;
}

QString RadioProfiles::uniqueName(const QString& wanted, const QSettings& settings) const {
    const auto taken = [&](const QString& name) {
        return std::any_of(all_.begin(), all_.end(),
                           [&](const RadioProfile& radio) { return nameOf(radio, settings) == name; });
    };
    QString name = wanted;
    for (int number = 2; taken(name); ++number) {
        name = QStringLiteral("%1 (%2)").arg(wanted).arg(number);
    }
    return name;
}

QString RadioProfiles::newId() const {
    int number = 1;
    while (find(QStringLiteral("r%1").arg(number)) != nullptr) {
        ++number;
    }
    return QStringLiteral("r%1").arg(number);
}

void RadioProfiles::write(QSettings& settings, const RadioProfile& radio) const {
    const auto put = [&](const char* key, const QVariant& value) {
        settings.setValue(base(radio.id) + QLatin1String(key), value);
    };
    put("name", radio.name);
    put("model", radio.model);
    put("receiver", radio.receiver);
    put("link", linkKey(radio.link));
    put("low_mhz", radio.lowMhz);
    put("high_mhz", radio.highMhz);
    put("simplex", radio.simplex);
    put("ptt_output", radio.pttOutput);
}

void RadioProfiles::writeList(QSettings& settings) const {
    QStringList order;
    for (const RadioProfile& radio : all_) {
        order << radio.id;
    }
    settings.setValue(kOrder, order);
    settings.setValue(kActive, activeId_);
}

// A key that is not set stays unset: then the configuration applies.
void RadioProfiles::putAside(QSettings& settings, const QString& id) {
    for (const QString& key : valueKeys()) {
        if (settings.contains(key)) {
            settings.setValue(valueKey(id, key), settings.value(key));
        } else {
            settings.remove(valueKey(id, key));
        }
    }
}

void RadioProfiles::takeUp(QSettings& settings, const QString& id) {
    for (const QString& key : valueKeys()) {
        if (settings.contains(valueKey(id, key))) {
            settings.setValue(key, settings.value(valueKey(id, key)));
        } else if (key != kFrequency && key != kMode) { // never tuned: it goes on where the other one was
            settings.remove(key);
        }
    }
}

void RadioProfiles::select(QSettings& settings, const QString& id) {
    if (id == activeId_ || find(id) == nullptr) {
        return;
    }
    putAside(settings, activeId_);
    takeUp(settings, id);
    activeId_ = id;
    writeList(settings);
}

QString RadioProfiles::add(QSettings& settings) {
    RadioProfile radio;
    radio.id = newId();
    radio.model = models().first();
    radio.lowMhz = kLowMhz;
    radio.highMhz = kHighMhz;
    radio.pttOutput = QStringLiteral("power");
    settings.remove(QStringLiteral("radios/%1").arg(radio.id));
    all_.append(radio);
    write(settings, radio);
    startValues(settings, valueKey(radio.id, QString()), Device::Pluto);
    select(settings, radio.id);
    return radio.id;
}

// What a radio nobody has set up yet begins with; prefix is where its values live.
void RadioProfiles::startValues(QSettings& settings, const QString& prefix, Device device) {
    settings.setValue(prefix + kLocalUri, device == Device::Pluto ? kUsbUri
                                          : device == Device::Web ? QString() // there is no first one
                                                                  : addressPrefix(device) + QLatin1Char('0'));
    settings.setValue(prefix + QStringLiteral("tx/power_max_dbm"), kNewPowerMaxDbm);
    settings.setValue(prefix + QStringLiteral("tx/buffer_ms"), 300.0);
    settings.setValue(prefix + QStringLiteral("rig/sample_rate_hz"), 768'000.0);
}

void RadioProfiles::setModel(QSettings& settings, const QString& model) {
    RadioProfile radio = active();
    const Device before = deviceOf(radio.model);
    const Device now = deviceOf(model);
    if (hasMioPtt(radio.model) && !hasMioPtt(model)) {
        radio.pttOutput = QStringLiteral("power"); // the pin is something else there
    }
    radio.model = model;
    if (now != before) {
        if (now != Device::Pluto) {
            radio.receiver = true; // and it stays one, should the model change back
        }
        if (now == Device::Web) {
            radio.link = RadioProfile::Link::Web;
        } else if (before == Device::Web ||
                   (now != Device::Pluto && (radio.link != RadioProfile::Link::Bridge || !bridgePossible(model)))) {
            radio.link = RadioProfile::Link::Usb;
        }
        radio.lowMhz = lowestMhz(model);
        radio.highMhz = highestMhz(model);
        const auto keptFor = [&](Device device) {
            const ReceiverOnly* one = receiverOnly(device);
            return radio.id + QLatin1Char('/') + (one != nullptr ? one->key : QStringLiteral("pluto"));
        };
        const QVariant bridge = settings.value(kRemoteAddress);
        const QVariant token = settings.value(kRemoteToken);
        putAside(settings, keptFor(before));
        takeUp(settings, keptFor(now));
        // The same bridge with another device at it.
        if (radio.link == RadioProfile::Link::Bridge && settings.value(kRemoteAddress).toString().isEmpty()) {
            settings.setValue(kRemoteAddress, bridge);
            settings.setValue(kRemoteToken, token);
        }
        if (!settings.contains(kLocalUri)) {
            startValues(settings, QString(), now);
        }
    }
    update(settings, radio);
}

QString RadioProfiles::copy(QSettings& settings) {
    if (active().link == RadioProfile::Link::Synth) {
        return {};
    }
    RadioProfile radio = active();
    if (!radio.name.isEmpty()) {
        radio.name = uniqueName(radio.name, settings);
    }
    radio.id = newId();
    settings.remove(QStringLiteral("radios/%1").arg(radio.id));
    all_.append(radio);
    write(settings, radio);
    putAside(settings, radio.id);
    // These were measured at one particular device.
    settings.remove(valueKey(radio.id, kBeaconPin));
    settings.remove(valueKey(radio.id, QStringLiteral("calibration")));
    settings.remove(valueKey(radio.id, QStringLiteral("station/xo_ppm")));
    settings.remove(valueKey(radio.id, QStringLiteral("station/xo_apply")));
    select(settings, radio.id);
    return radio.id;
}

bool RadioProfiles::remove(QSettings& settings) {
    if (active().link == RadioProfile::Link::Synth) {
        return false;
    }
    const QString gone = activeId_;
    qsizetype index = 0;
    while (all_[index].id != gone) {
        ++index;
    }
    all_.removeAt(index);
    activeId_ = all_[std::min(index, all_.size() - 1)].id;
    takeUp(settings, activeId_);
    settings.remove(QStringLiteral("radios/%1").arg(gone));
    writeList(settings);
    return true;
}

void RadioProfiles::update(QSettings& settings, const RadioProfile& radio) {
    for (RadioProfile& known : all_) {
        if (known.id == radio.id) {
            known = radio;
            write(settings, radio);
        }
    }
}

} // namespace styxmtr::app
