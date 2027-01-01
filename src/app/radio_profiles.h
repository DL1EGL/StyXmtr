// The radios the operator has defined (Settings > Radio). One is in use.
//
// What belongs to a device (address, clock correction, calibration, maximum
// power, frequency, mode ...) lives under its usual key for the radio in use, so everything that
// reads or writes these settings stays as it is. On changing the radio the
// values are put aside under radios/<id>/values and those of the other radio
// take their place.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

class QSettings;

namespace styxmtr::app {

struct RadioProfile {
    // How StyXmtr reaches the device. Synth is the simulated transponder.
    enum class Link { Synth, Usb, Ethernet, Bridge, Web };

    QString id;
    QString name; // empty: RadioProfiles::suggestedName
    QString model;
    bool receiver = false; // never transmits
    Link link = Link::Usb;
    double lowMhz = 0.0; // receive range at the device, behind a converter
    double highMhz = 0.0;
    bool simplex = false; // hears nothing while transmitting
    // How the amplifier is keyed: "power" (the firmware of the Pluto), "mio" (Pluto Plus,
    // MIO0) or empty: as in the configuration. The USB relays are added to it.
    QString pttOutput;
};

QString linkKey(RadioProfile::Link link);
RadioProfile::Link linkFromKey(const QString& key);

class RadioProfiles {
public:
    static constexpr double kLowMhz = 70.0; // what an AD9361/AD9363 reaches at most
    static constexpr double kHighMhz = 6000.0;
    // A new radio starts low: what hangs behind it is not known yet.
    static constexpr double kNewPowerMaxDbm = -20.0;
    static const QString kSynthId;

    // The models on offer; the first is the default.
    static QStringList models();
    // The Web-SDR is not in public builds (CMake option STYXMTR_WEBSDR): neither offered nor
    // opened. A stored one stays as it is. The tests switch it on for themselves.
    static bool webOffered();
    static void offerWeb(bool on);
    // What a model is driven as. All but the Pluto never transmit; RTL-SDR and Airspy hang
    // on USB, the Web-SDR is a receiver on the Internet (web_rig.h).
    enum class Device { Pluto, RtlSdr, AirspyHf, Web };
    static Device deviceOf(const QString& model);
    static Device deviceAt(const QString& address); // rtl:0, airspyhf:<serial number>, web:<as typed>
    static QString deviceName(Device device);
    static QString addressPrefix(Device device); // empty for the Pluto
    static bool isUsbReceiver(const QString& model) {
        return deviceOf(model) == Device::RtlSdr || deviceOf(model) == Device::AirspyHf;
    }
    static bool isWeb(const QString& model) { return deviceOf(model) == Device::Web; }
    static bool isReceiver(const QString& model) { return deviceOf(model) != Device::Pluto; }
    // Whether the StyXmtr-Bridge can hold this model.
    static bool bridgePossible(const QString& model);
    static double maxRateHz(const QString& model);
    static bool hasMioPtt(const QString& model); // the Pluto Plus with its optocoupler at MIO0
    static double lowestMhz(const QString& model);
    static double highestMhz(const QString& model);
    // The settings that belong to a radio.
    static const QStringList& valueKeys();

    // Reads the radios. The first time there are none: the simulated transponder,
    // the Pluto and, if one was set up, the StyXmtr-Bridge are created from the
    // settings as they are.
    void load(QSettings& settings);

    const QList<RadioProfile>& all() const { return all_; }
    const RadioProfile& active() const;
    const RadioProfile* find(const QString& id) const;

    // Model with address, or with USB.
    static QString suggestedName(const RadioProfile& radio, const QString& address);
    QString nameOf(const RadioProfile& radio, const QSettings& settings) const;
    QString addressOf(const RadioProfile& radio, const QSettings& settings) const;

    // All of these leave the settings of the radio then in use in place.
    void select(QSettings& settings, const QString& id);
    QString add(QSettings& settings);                          // selects the new one
    QString copy(QSettings& settings);                         // of the one in use, selects it
    bool remove(QSettings& settings);                          // the one in use; the next takes over
    void update(QSettings& settings, const RadioProfile& radio); // by its id
    // The radio in use becomes this model. Between Pluto, RTL-SDR, Airspy and Web-SDR nothing of the
    // device before holds: address, range and values are kept aside until it changes back.
    void setModel(QSettings& settings, const QString& model);

private:
    void write(QSettings& settings, const RadioProfile& radio) const;
    void writeList(QSettings& settings) const;
    static void putAside(QSettings& settings, const QString& id);
    static void takeUp(QSettings& settings, const QString& id);
    static void startValues(QSettings& settings, const QString& prefix, Device device);
    QString newId() const;
    QString uniqueName(const QString& wanted, const QSettings& settings) const;

    QList<RadioProfile> all_;
    QString activeId_;
};

} // namespace styxmtr::app
