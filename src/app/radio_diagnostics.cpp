// The diagnostic report from the running program: what only Radio knows -
// connection, registration, audio, MIDI, interfaces - added to what
// app/diagnostics.h collects even without a user interface.
#include "app/radio.h"

#include <QDir>
#include <QJsonDocument>
#include <QJsonValue>
#include <QMetaObject>
#include <QSettings>

#include "app/diagnostics.h"
#include "core/config.h"
#include "device/iio_backend.h"
#include "device/airspyhf_backend.h"
#include "device/rtl_backend.h"
#include "base/log.h"

namespace styxmtr::app {

namespace {

QString line(const QString& name, const QString& value) {
    return name + QStringLiteral(": ") + (value.isEmpty() ? QStringLiteral("–") : value) + QLatin1Char('\n');
}

QString valueText(const QVariant& value) {
    if (value.typeId() == QMetaType::QVariantMap || value.typeId() == QMetaType::QVariantList) {
        return QString::fromUtf8(QJsonDocument::fromVariant(value).toJson(QJsonDocument::Compact));
    }
    if (value.typeId() == QMetaType::QStringList) {
        return value.toStringList().join(QStringLiteral(", "));
    }
    return value.toString();
}

// A map as lines, without the named keys.
QString mapText(const QVariantMap& map, const QStringList& skip = {}) {
    QString out;
    for (auto it = map.cbegin(); it != map.cend(); ++it) {
        if (!skip.contains(it.key())) {
            out += line(it.key(), valueText(it.value()));
        }
    }
    return out.isEmpty() ? QStringLiteral("(nichts)\n") : out;
}

QString listText(const QStringList& list) {
    return list.isEmpty() ? QStringLiteral("keine") : list.join(QStringLiteral(" | "));
}

} // namespace

QString Radio::diagnosticsPath() const {
    return QDir::toNativeSeparators(diagnostics::reportPath());
}

QString Radio::saveDiagnostics(const QString& text) const {
    const QString error = diagnostics::save(text, diagnostics::reportPath());
    if (!error.isEmpty()) {
        log::warning("styxmtr.diagnostics", "Fehlerbericht nicht gespeichert: " + error.toStdString());
    }
    return error;
}

QList<QPair<QString, QString>> Radio::diagnosticsState() const {
    QString connection;
    connection += line(QStringLiteral("Ziel"), uri());
    connection += line(QStringLiteral("Verbunden"), connected_ ? QStringLiteral("ja") : QStringLiteral("nein"));
    connection += line(QStringLiteral("Beschreibung"), describe_);
    connection += line(QStringLiteral("StyXmtr-Bridge"), remoteAddress_.isEmpty() ? QString() : remoteAddress_);
    connection += line(QStringLiteral("Fassung des Dienstes"), serviceVersion_);
    connection += line(QStringLiteral("Letzte Meldung"), errorText_);
    connection += line(QStringLiteral("Radio"), QStringLiteral("%1 (%2, %3)")
                                                        .arg(profiles_.nameOf(profiles_.active(), QSettings()),
                                                             profiles_.active().model, linkKey(profiles_.active().link)));
    // Measured throughput: how much of the sample rate really arrives.
    const auto rateLine = [](const LinkCheck& check) {
        if (check.measuredHz() <= 0.0 || check.wantedHz() <= 0.0) {
            return QString();
        }
        return QStringLiteral("%1 von %2 MS/s (%3 %)%4")
            .arg(check.measuredHz() / 1e6, 0, 'f', 3)
            .arg(check.wantedHz() / 1e6, 0, 'f', 3)
            .arg(100.0 * check.measuredHz() / check.wantedHz(), 0, 'f', 1)
            .arg(check.slow() ? QStringLiteral(", zu langsam") : QString());
    };
    connection += line(QStringLiteral("Empfang kommt an"), rateLine(linkCheck_));
    connection += line(QStringLiteral("Senden kommt an"), rateLine(txLinkCheck_));

    QString sound;
    sound += line(QStringLiteral("Aktiv"), audioDevice());
    sound += line(QStringLiteral("AF-Set"), QString::number(afSet()));
    sound += line(QStringLiteral("Lautsprecher gewählt"), outputDevice());
    sound += line(QStringLiteral("Mikrofon gewählt"), inputDevice());
    sound += line(QStringLiteral("Daten aus/ein"), dataOutputDevice() + QStringLiteral(" / ") + dataInputDevice());
    sound += line(QStringLiteral("CW-Daten aus/ein"),
                  cwDataOutputDevice() + QStringLiteral(" / ") + cwDataInputDevice());
    sound += line(QStringLiteral("Memory-Receiver MR1 bis MR8"), memoryRxOutputs().join(QStringLiteral(" / ")));
    QStringList tciPorts;
    for (const QVariant& entry : memoryRxTci()) {
        const QVariantMap port = entry.toMap();
        tciPorts << (port.value(QStringLiteral("running")).toBool() ? port.value(QStringLiteral("port")).toString()
                                                                    : QStringLiteral("aus"));
    }
    sound += line(QStringLiteral("TCI MR1 bis MR8"), tciPorts.join(QStringLiteral(" / ")));
    sound += line(QStringLiteral("Stumm"), muted() ? QStringLiteral("ja") : QStringLiteral("nein"));
    sound += line(QStringLiteral("Ausgänge"), listText(outputDevices_));
    sound += line(QStringLiteral("Eingänge"), listText(inputDevices_));

    QString midiText;
    if (midi_ != nullptr) {
        midiText += line(QStringLiteral("Eingang"), midi_->input());
        midiText += line(QStringLiteral("Problem"), midi_->problem());
        midiText += line(QStringLiteral("Ausgang"), midi_->output());
        midiText += line(QStringLiteral("Problem am Ausgang"), midi_->outputProblem());
        midiText += line(QStringLiteral("Vorlage"), midi_->templateName());
        midiText += line(QStringLiteral("Eingänge"), listText(midi_->inputs()));
        midiText += line(QStringLiteral("Ausgänge"), listText(midi_->outputs()));
    }

    const QString ports = QStringLiteral("rigctld\n") + mapText(rigctld()) + QStringLiteral("Freigabe\n") +
                          mapText(share(), {QStringLiteral("token")});
    const QString registration = mapText(
        registration_, {QStringLiteral("holder"), QStringLiteral("register_url"), QStringLiteral("download_url")});

    return {
        {QStringLiteral("Verbindung"), connection},
        {QStringLiteral("Registrierung"), registration},
        {QStringLiteral("Zustand des Rigs"), mapText(status_)},
        {QStringLiteral("Ton"), sound},
        {QStringLiteral("MIDI"), midiText},
        {QStringLiteral("Schnittstellen"), ports},
    };
}

void Radio::collectDiagnostics() {
    if (diagnosing_) {
        return;
    }
    if (diagnoser_.joinable()) {
        diagnoser_.join();
    }
    diagnosing_ = true;
    const QList<diagnostics::Section> state = diagnosticsState();
    // If the connection to the Pluto is up on this PC, it proves more than any
    // probe; a second connection or a search on USB would then only interfere.
    const bool busyHere = connected_ && remoteAddress_.isEmpty();
    // Without a connection, query the remembered address of the Pluto on this PC;
    // with the service on the network, the Pluto hangs off another computer.
    std::string probe;
    if (!connected_ && remoteAddress_.isEmpty() && !webRadio()) {
        probe = device::IioBackend::normalizeUri(savedLocalUri().toStdString());
    }
    std::string libiioDir;
    try {
        libiioDir = core::Config::fromDict(config_).text("libiio_dir");
    } catch (const std::exception&) {
    }
    const RadioProfiles::Device kind = RadioProfiles::deviceOf(profiles_.active().model);
    diagnoser_ = std::thread([this, state, busyHere, kind, probe, libiioDir] {
        const QString device =
            busyHere && kind == RadioProfiles::Device::RtlSdr
                ? QStringLiteral("librtlsdr: %1\nMit dem RTL-SDR-Stick verbunden: keine Probe.\n")
                      .arg(QString::fromStdString(device::RtlBackend::libraryText()))
            : busyHere && kind == RadioProfiles::Device::AirspyHf
                ? QStringLiteral("libairspyhf: %1\nMit dem Airspy HF+ verbunden: keine Probe.\n")
                      .arg(QString::fromStdString(device::AirspyHfBackend::libraryText()))
            : kind == RadioProfiles::Device::Web
                ? QStringLiteral("Web-SDR, kein eigenes Gerät: keine Probe.\n")
            : busyHere ? QStringLiteral("libiio: %1\nDirekt mit dem Pluto verbunden: keine Suche, keine Probe.\n")
                           .arg(QString::fromStdString(device::IioBackend::libraryVersion(libiioDir)))
                     : diagnostics::deviceText(probe, libiioDir);
        QMetaObject::invokeMethod(
            this,
            [this, state, device] {
                if (diagnoser_.joinable()) {
                    diagnoser_.join();
                }
                diagnosing_ = false;
                QSettings settings;
                QList<diagnostics::Section> sections = {{QStringLiteral("System"), diagnostics::systemText()}};
                sections += state;
                sections += {
                    {QStringLiteral("Pluto und libiio"), device},
                    {QStringLiteral("Konfiguration"), diagnostics::configText()},
                    {QStringLiteral("Einstellungen"), diagnostics::settingsText(settings)},
                    {QStringLiteral("Protokoll (letzte %1 Zeilen)").arg(diagnostics::kLogLines),
                     diagnostics::logTail(diagnostics::logPath(), diagnostics::kLogLines)},
                };
                const QString report = diagnostics::compose(sections);
                Q_EMIT diagnosticsReady(report);
            },
            Qt::QueuedConnection);
    });
}

} // namespace styxmtr::app
