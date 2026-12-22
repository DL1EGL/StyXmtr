#include "app/midi.h"

#include <QCoreApplication>
#include <QEvent>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QSettings>
#include <QVariantMap>

#include <RtMidi.h>

#include "app/settings_file.h"
#include "base/log.h"

namespace styxmtr::app {

namespace {

const QString kInputKey = QStringLiteral("midi/input");
const QString kOutputKey = QStringLiteral("midi/output");
const QString kTemplateKey = QStringLiteral("midi/template");
const QString kOnValueKey = QStringLiteral("midi/on_value");
const QString kBindingsKey = QStringLiteral("midi/bindings");
const std::string kLog = "styxmtr.midi";

// The fixed names of the function list (midi_map.cpp) and their groups, so that
// lupdate finds them. Whatever is missing here stays German - tst_app checks
// that every fixed name of the list is here.
// Translation uses QCoreApplication::translate with a fixed context instead of
// tr(): lupdate does not understand "namespace styxmtr::app {" and would
// otherwise file the texts under "Midi", where Qt never looks for them.
const char* const kTexts[] = {
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Lautstärke"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "HF-Verstärkung"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Rauschsperre"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "NR-Level"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "AGC"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Leistung"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Mikrofon"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Kompression"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "VOX-Delay"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Anti-VOX"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Betriebsart"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Band"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Filter"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Filterbreite"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "NR-Art"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "FM-Hub"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Höchstleistung"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Clipping"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "TBW"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Präsenz"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Hochpass"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Mute-Tiefe"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Roger-Peep"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Roger-Peep-Art"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "CW-ID"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "QTOC-Decode"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Memory-Receiver"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Roger-Peep-Pegel"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "CW-ID-Pegel"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Tune-Signal"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Tune-PWR"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "VOX-Schwelle"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "EQ Low Cut"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Voice-Keyer-Pause"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Scope-Modus"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Span"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Kanten"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Ref.-Pegel"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Umfang"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Auflösung"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Speed"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Fenster"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Peak"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Zoom"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Zoom-Lage"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "NR"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Auto-Notch"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "AF Mute"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Kompressor"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "VOX"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "RIT"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "XIT"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Auto-RIT"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Auto-VFO"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "TX-Tune"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Clip auf Hüllkurve"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "RX-Mute"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Mic +20 dB"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Mic-Mute"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "EQ"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Voice-Keyer Wiederholen"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "A = B"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "A ⇄ B"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "VFO A/B"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Schritt höher"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Schritt tiefer"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Band auf"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Band ab"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "B = A"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Bake automatisch"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "EQ flach"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Speicher auf"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Speicher ab"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "QTOC senden"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "QTOC Apply"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Lautstärke +5 %"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Lautstärke −5 %"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "AF-Set 1"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "AF-Set 2"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Tune 1000-Hz-Ton"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Tune zwei Töne"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Tune Pulston"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Tune Rauschen"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Tune Sprachrauschen"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Squelch"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Squelch-Art"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Record"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Play"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "IQ Record"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "IQ Play"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Baken-Sync."),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Detail"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "MM-Bake"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "S-Plot"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Memory"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "FreeDV"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Bandscope"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Anzeigen durchschalten"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Bereiche durchschalten"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Datum"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Uhrzeit UTC"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Ortszeit"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Uhr"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "VFO-DYN (1 Hz bis 1 kHz nach Drehtempo)"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "VFO (eigener Schritt)"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "VFO STEP UP"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "VFO STEP DOWN"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "PTT (halten)"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "PTT (rastend)"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "VFO A"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "VFO B"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "RIT-Ablage"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "XIT-Ablage"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Split"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Voice-Keyer Stopp"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "VFO"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Empfang"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Senden"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Audio"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Scope"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Voice-Keyer"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Speicher"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Tune"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Recording"),
    QT_TRANSLATE_NOOP("styxmtr::app::Midi", "Bereiche"),
};

QString kindName(midi::Kind kind) {
    return kind == midi::Kind::Note        ? QStringLiteral("note")
           : kind == midi::Kind::PitchBend ? QStringLiteral("pitch")
                                           : QStringLiteral("cc");
}

std::optional<midi::Kind> kindFromName(const QString& name) {
    if (name == QLatin1String("note")) {
        return midi::Kind::Note;
    }
    if (name == QLatin1String("cc")) {
        return midi::Kind::Control;
    }
    if (name == QLatin1String("pitch")) {
        return midi::Kind::PitchBend;
    }
    return std::nullopt;
}

} // namespace

bool Midi::translatable(const QString& german) {
    for (const char* text : kTexts) {
        if (german == QString::fromUtf8(text)) {
            return true;
        }
    }
    return false;
}

QString Midi::labelOf(const midi::Function& function) {
    const QString id = QString::fromStdString(function.id);
    const QString arg = id.section(QLatin1Char(':'), 1);
    if (id.startsWith(QLatin1String("step:"))) {
        const QString hz = QString::fromStdString(function.label).section(QLatin1Char(' '), 1);
        return QCoreApplication::translate("styxmtr::app::Midi", "Schritt %1").arg(hz);
    }
    if (id.startsWith(QLatin1String("mode:"))) {
        return QCoreApplication::translate("styxmtr::app::Midi", "Betriebsart %1").arg(arg);
    }
    if (id.startsWith(QLatin1String("voice:")) && arg != QLatin1String("stop")) {
        return QCoreApplication::translate("styxmtr::app::Midi", "Voice-Keyer M%1").arg(arg);
    }
    if (id.startsWith(QLatin1String("memory:"))) {
        return QCoreApplication::translate("styxmtr::app::Midi", "Speicher %1").arg(arg);
    }
    if (id.startsWith(QLatin1String("store:"))) {
        return QCoreApplication::translate("styxmtr::app::Midi", "Speicher %1 ablegen").arg(arg);
    }
    if (id.startsWith(QLatin1String("mr:"))) {
        return QCoreApplication::translate("styxmtr::app::Midi", "MR%1 an/aus").arg(arg);
    }
    if (id.startsWith(QLatin1String("mr_audio:"))) {
        return QCoreApplication::translate("styxmtr::app::Midi", "MR%1 Ton an/aus").arg(arg);
    }
    if (id.startsWith(QLatin1String("mr_"))) {
        return QString::fromStdString(function.label); // "VFO > MR1", the same in every language
    }
    if (id.startsWith(QLatin1String("level:EQ_")) && arg.mid(3).toInt() > 0) {
        return QCoreApplication::translate("styxmtr::app::Midi", "EQ Band %1").arg(arg.mid(3));
    }
    return QCoreApplication::translate("styxmtr::app::Midi", function.label.c_str());
}

QString Midi::groupOf(const midi::Function& function) {
    return QCoreApplication::translate("styxmtr::app::Midi", function.group.c_str());
}

QString Midi::describe(const midi::Element& element) {
    switch (element.kind) {
    case midi::Kind::Note:
        return QCoreApplication::translate("styxmtr::app::Midi", "Note %1, Kanal %2")
            .arg(element.number)
            .arg(element.channel);
    case midi::Kind::PitchBend:
        return QCoreApplication::translate("styxmtr::app::Midi", "Pitch Bend, Kanal %1").arg(element.channel);
    default:
        return QCoreApplication::translate("styxmtr::app::Midi", "CC %1, Kanal %2")
            .arg(element.number)
            .arg(element.channel);
    }
}

Midi::Midi(rigctld::RigPort& rig, QObject* parent) : QObject(parent), engine_(rig) {
    engine_.onLearned = [this](const midi::Binding&) {
        save();
        Q_EMIT learningChanged();
        Q_EMIT bindingsChanged();
    };
    load();
    if (QCoreApplication::instance() != nullptr) {
        QCoreApplication::instance()->installEventFilter(this);
    }
    reloadTemplates();
    templateName_ = QSettings().value(kTemplateKey).toString();
    engine_.setOnValue(QSettings().value(kOnValueKey, 127).toInt());
    // 20 ms: repeat while held (a step every 100 ms), long press, PTT grace period.
    tick_.setInterval(20);
    connect(&tick_, &QTimer::timeout, this, [this] {
        const bool was = engine_.learning();
        engine_.tick();
        if (was && !engine_.learning()) {
            Q_EMIT learningChanged();
        }
    });
    tick_.start();
    // Look for devices every 0.5 s: a controller that is plugged in is opened
    // automatically, one that is unplugged releases everything at once, including a held PTT.
    scan_.setInterval(500);
    connect(&scan_, &QTimer::timeout, this, &Midi::refreshInputs);
    // Feedback: every 50 ms, only what has changed.
    feedback_.setInterval(50);
    connect(&feedback_, &QTimer::timeout, this, &Midi::sendFeedback);
    input_ = QSettings().value(kInputKey).toString();
    output_ = QSettings().value(kOutputKey).toString();
    if (!input_.isEmpty() || !output_.isEmpty()) {
        refreshInputs();
        scan_.start();
    }
}

Midi::~Midi() {
    close();
    closeOutput();
}

void Midi::refreshInputs() {
    QStringList found;
    try {
        if (!in_) {
            in_ = std::make_unique<RtMidiIn>();
        }
        const unsigned int count = in_->getPortCount();
        for (unsigned int i = 0; i < count; ++i) {
            found << QString::fromStdString(in_->getPortName(i)).trimmed();
        }
    } catch (const RtMidiError& error) {
        problem_ = QString::fromStdString(error.getMessage());
    }
    if (found != inputs_) {
        inputs_ = found;
        Q_EMIT inputsChanged();
    }
    QStringList foundOut;
    try {
        if (!out_) {
            out_ = std::make_unique<RtMidiOut>();
        }
        const unsigned int count = out_->getPortCount();
        for (unsigned int i = 0; i < count; ++i) {
            foundOut << QString::fromStdString(out_->getPortName(i)).trimmed();
        }
    } catch (const RtMidiError& error) {
        outputProblem_ = QString::fromStdString(error.getMessage());
    }
    if (foundOut != outputs_) {
        outputs_ = foundOut;
        Q_EMIT outputsChanged();
    }
    const bool outPresent = !output_.isEmpty() && outputs_.contains(output_);
    if (outPresent && outputOpened_ != output_) {
        openOutput();
    } else if (!outPresent && !outputOpened_.isEmpty()) {
        closeOutput();
        outputProblem_ = QCoreApplication::translate("styxmtr::app::Midi", "%1 ist nicht angeschlossen.").arg(output_);
        Q_EMIT outputChanged();
    }
    // Has the chosen input appeared or disappeared?
    const bool present = !input_.isEmpty() && inputs_.contains(input_);
    if (present && opened_ != input_) {
        open();
    } else if (!present && !opened_.isEmpty()) {
        close();
        problem_ = QCoreApplication::translate("styxmtr::app::Midi", "%1 ist nicht angeschlossen.").arg(input_);
        Q_EMIT inputChanged();
    }
}

void Midi::setInput(const QString& name) {
    if (name == input_) {
        return;
    }
    input_ = name;
    QSettings().setValue(kInputKey, name);
    close();
    problem_.clear();
    if (name.isEmpty() && output_.isEmpty()) {
        scan_.stop();
    } else {
        refreshInputs();
        scan_.start();
    }
    Q_EMIT inputChanged();
}

void Midi::setOutput(const QString& name) {
    if (name == output_) {
        return;
    }
    output_ = name;
    QSettings().setValue(kOutputKey, name);
    closeOutput();
    outputProblem_.clear();
    if (name.isEmpty() && input_.isEmpty()) {
        scan_.stop();
    } else {
        refreshInputs();
        scan_.start();
    }
    Q_EMIT outputChanged();
}

void Midi::openOutput() {
    closeOutput();
    try {
        if (!out_) {
            out_ = std::make_unique<RtMidiOut>();
        }
        const unsigned int count = out_->getPortCount();
        for (unsigned int i = 0; i < count; ++i) {
            if (QString::fromStdString(out_->getPortName(i)).trimmed() == output_) {
                out_->openPort(i, "StyXmtr");
                outputOpened_ = output_;
                outputProblem_.clear();
                engine_.resetFeedback(); // everything once from scratch: the controller knows nothing
                feedback_.start();
                log::info(kLog, "MIDI-Ausgang offen: " + output_.toStdString());
                Q_EMIT outputChanged();
                return;
            }
        }
        outputProblem_ = QCoreApplication::translate("styxmtr::app::Midi", "%1 ist nicht angeschlossen.").arg(output_);
    } catch (const RtMidiError& error) {
        outputProblem_ = QString::fromStdString(error.getMessage());
    }
    Q_EMIT outputChanged();
}

void Midi::closeOutput() {
    feedback_.stop();
    if (out_ && out_->isPortOpen()) {
        out_->closePort();
    }
    outputOpened_.clear();
}

void Midi::sendFeedback() {
    if (!out_ || !out_->isPortOpen()) {
        return;
    }
    try {
        for (const std::vector<unsigned char>& bytes : engine_.feedback()) {
            out_->sendMessage(&bytes);
        }
    } catch (const RtMidiError& error) {
        outputProblem_ = QString::fromStdString(error.getMessage());
        closeOutput();
        Q_EMIT outputChanged();
    }
}

void Midi::open() {
    close();
    try {
        if (!in_) {
            in_ = std::make_unique<RtMidiIn>();
        }
        const unsigned int count = in_->getPortCount();
        for (unsigned int i = 0; i < count; ++i) {
            if (QString::fromStdString(in_->getPortName(i)).trimmed() == input_) {
                in_->openPort(i, "StyXmtr");
                in_->ignoreTypes(true, true, true); // SysEx, Uhr, Active Sensing
                in_->setCallback(&Midi::callback, this);
                opened_ = input_;
                problem_.clear();
                if (engine_.bindings().empty()) {
                    // Nothing bound yet: apply a matching template automatically.
                    if (const midi::Template* tpl = midi::matchTemplate(templates_, input_.toStdString())) {
                        applyTemplate(QString::fromStdString(tpl->name));
                        log::info(kLog, "MIDI-Vorlage von selbst: " + tpl->name);
                    }
                }
                log::info(kLog, "MIDI-Eingang offen: " + input_.toStdString());
                Q_EMIT inputChanged();
                return;
            }
        }
        problem_ = QCoreApplication::translate("styxmtr::app::Midi", "%1 ist nicht angeschlossen.").arg(input_);
    } catch (const RtMidiError& error) {
        problem_ = QString::fromStdString(error.getMessage());
    }
    Q_EMIT inputChanged();
}

void Midi::close() {
    engine_.releaseAll(); // no release is to be expected any more
    if (in_ && in_->isPortOpen()) {
        in_->cancelCallback();
        in_->closePort();
    }
    opened_.clear();
}

// In the RtMidi thread: only copy and pass on.
void Midi::callback(double, std::vector<unsigned char>* bytes, void* self) {
    if (bytes == nullptr || self == nullptr) {
        return;
    }
    auto* midi = static_cast<Midi*>(self);
    QMetaObject::invokeMethod(midi, [midi, copy = *bytes] { midi->received(copy); }, Qt::QueuedConnection);
}

void Midi::inject(int status, int data1, int data2) {
    received(
        {static_cast<unsigned char>(status), static_cast<unsigned char>(data1), static_cast<unsigned char>(data2)});
}

void Midi::received(const std::vector<unsigned char>& bytes) {
    const std::optional<midi::Message> message = midi::parse(bytes);
    if (!message) {
        return;
    }
    lastMessage_ = describe(midi::elementOf(*message)) +
                   QCoreApplication::translate("styxmtr::app::Midi", ", Wert %1").arg(message->value);
    Q_EMIT lastMessageChanged();
    const bool was = engine_.learning();
    engine_.feed(*message);
    if (was && !engine_.learning()) {
        Q_EMIT learningChanged();
    }
}

void Midi::learn(const QString& function) {
    if (midi::findFunction(function.toStdString()) == nullptr) {
        return;
    }
    engine_.learn(function.toStdString());
    Q_EMIT learningChanged();
}

void Midi::cancelLearn() {
    engine_.cancelLearn();
    Q_EMIT learningChanged();
}

bool Midi::eventFilter(QObject* watched, QEvent* event) {
    if (watched == QCoreApplication::instance() && event->type() == QEvent::LanguageChange) {
        Q_EMIT functionsChanged();
        Q_EMIT bindingsChanged();
    }
    return QObject::eventFilter(watched, event);
}

QString Midi::templateFolder() {
    return QDir(settingsFolder()).filePath(QStringLiteral("MIDI"));
}

QStringList Midi::templates() const {
    QStringList names;
    for (const midi::Template& tpl : templates_) {
        names << QString::fromStdString(tpl.name);
    }
    return names;
}

void Midi::reloadTemplates() {
    templates_.clear();
    const auto read = [this](const QString& path) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            return;
        }
        std::string why;
        std::optional<midi::Template> tpl = midi::parseTemplate(file.readAll().toStdString(), &why);
        if (!tpl) {
            log::info(kLog, "MIDI-Vorlage " + path.toStdString() + " uebergangen: " + why);
            return;
        }
        // A user template with the name of a bundled one replaces it.
        templates_.erase(std::remove_if(templates_.begin(), templates_.end(),
                                        [&](const midi::Template& t) { return t.name == tpl->name; }),
                         templates_.end());
        templates_.push_back(std::move(*tpl));
    };
    const QStringList filters{QStringLiteral("*.json")};
    for (const QString& name : QDir(QStringLiteral(":/midi")).entryList(filters, QDir::Files, QDir::Name)) {
        read(QStringLiteral(":/midi/") + name);
    }
    const QDir own(templateFolder());
    for (const QString& name : own.entryList(filters, QDir::Files, QDir::Name)) {
        read(own.filePath(name));
    }
    std::sort(templates_.begin(), templates_.end(), [](const midi::Template& a, const midi::Template& b) {
        return QString::fromStdString(a.name).compare(QString::fromStdString(b.name), Qt::CaseInsensitive) < 0;
    });
    Q_EMIT templatesChanged();
}

bool Midi::applyTemplate(const QString& name) {
    const auto it = std::find_if(templates_.begin(), templates_.end(),
                                 [&](const midi::Template& t) { return QString::fromStdString(t.name) == name; });
    if (it == templates_.end()) {
        return false;
    }
    engine_.cancelLearn();
    engine_.setBindings(it->bindings);
    engine_.setOnValue(it->onValue);
    templateName_ = name;
    QSettings().setValue(kTemplateKey, name);
    QSettings().setValue(kOnValueKey, it->onValue);
    save();
    Q_EMIT learningChanged();
    Q_EMIT bindingsChanged();
    return true;
}

QString Midi::saveTemplate(const QString& name) {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return QCoreApplication::translate("styxmtr::app::Midi", "Bitte einen Namen angeben.");
    }
    if (engine_.bindings().empty()) {
        return QCoreApplication::translate("styxmtr::app::Midi", "Es ist noch nichts belegt.");
    }
    // File name from the name: only letters, digits, - and _.
    QString file;
    for (const QChar c : trimmed) {
        file += c.isLetterOrNumber() || c == QLatin1Char('-') || c == QLatin1Char('_') ? c : QLatin1Char('_');
    }
    QDir folder(templateFolder());
    if (!folder.exists() && !QDir().mkpath(folder.path())) {
        return QCoreApplication::translate("styxmtr::app::Midi", "Der Ordner %1 lässt sich nicht anlegen.")
            .arg(folder.path());
    }
    midi::Template tpl;
    tpl.name = trimmed.toStdString();
    tpl.match = input_.toStdString();
    tpl.onValue = engine_.onValue();
    tpl.bindings = engine_.bindings();
    QFile out(folder.filePath(file + QStringLiteral(".json")));
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return QCoreApplication::translate("styxmtr::app::Midi", "%1 lässt sich nicht schreiben.").arg(out.fileName());
    }
    out.write(QByteArray::fromStdString(midi::templateJson(tpl)));
    out.close();
    reloadTemplates();
    templateName_ = trimmed;
    QSettings().setValue(kTemplateKey, trimmed);
    Q_EMIT bindingsChanged();
    return {};
}

void Midi::remove(int index) {
    engine_.unbind(std::size_t(index));
    save();
    Q_EMIT bindingsChanged();
}

void Midi::setMode(int index, const QString& mode) {
    const std::optional<midi::Mode> parsed = midi::modeFromName(mode.toStdString());
    if (!parsed || index < 0 || std::size_t(index) >= engine_.bindings().size()) {
        return;
    }
    engine_.setMode(std::size_t(index), *parsed);
    save();
    Q_EMIT bindingsChanged();
}

QVariantList Midi::bindings() const {
    QVariantList out;
    for (const midi::Binding& b : engine_.bindings()) {
        const midi::Function* f = midi::findFunction(b.function);
        QStringList modes;
        if (f != nullptr) {
            for (midi::Mode m : {midi::Mode::Button, midi::Mode::Absolute, midi::Mode::TwosComplement,
                                 midi::Mode::Offset64, midi::Mode::SignBit}) {
                // A button stays a button, a knob stays a knob.
                const bool button = b.element.kind == midi::Kind::Note || m == midi::Mode::Button;
                if (midi::fits(*f, m) && (b.element.kind != midi::Kind::Note || button) &&
                    (b.element.kind != midi::Kind::PitchBend || m == midi::Mode::Absolute)) {
                    modes << QString::fromStdString(midi::modeName(m));
                }
            }
        }
        QVariantMap row;
        row.insert(QStringLiteral("function"), QString::fromStdString(b.function));
        row.insert(QStringLiteral("label"), f != nullptr ? labelOf(*f) : QString::fromStdString(b.function));
        row.insert(QStringLiteral("element"), describe(b.element));
        row.insert(QStringLiteral("mode"), QString::fromStdString(midi::modeName(b.mode)));
        row.insert(QStringLiteral("modes"), modes);
        out << row;
    }
    return out;
}

QVariantList Midi::functions() const {
    QVariantList out;
    for (const midi::Function& f : midi::functions()) {
        QVariantMap row;
        row.insert(QStringLiteral("id"), QString::fromStdString(f.id));
        row.insert(QStringLiteral("label"), labelOf(f));
        row.insert(QStringLiteral("group"), groupOf(f));
        out << row;
    }
    return out;
}

void Midi::save() {
    QJsonArray list;
    for (const midi::Binding& b : engine_.bindings()) {
        QJsonObject o;
        o.insert(QStringLiteral("function"), QString::fromStdString(b.function));
        o.insert(QStringLiteral("kind"), kindName(b.element.kind));
        o.insert(QStringLiteral("channel"), b.element.channel);
        o.insert(QStringLiteral("number"), b.element.number);
        o.insert(QStringLiteral("mode"), QString::fromStdString(midi::modeName(b.mode)));
        list.append(o);
    }
    QSettings().setValue(kBindingsKey, QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact)));
}

void Midi::load() {
    std::vector<midi::Binding> bindings;
    const QJsonArray list = QJsonDocument::fromJson(QSettings().value(kBindingsKey).toString().toUtf8()).array();
    for (const QJsonValue& value : list) {
        const QJsonObject o = value.toObject();
        const std::optional<midi::Kind> kind = kindFromName(o.value(QStringLiteral("kind")).toString());
        const std::optional<midi::Mode> mode = midi::modeFromName(
            o.value(QStringLiteral("mode")).toString().toStdString());
        const std::string function = o.value(QStringLiteral("function")).toString().toStdString();
        if (!kind || !mode || midi::findFunction(function) == nullptr) {
            continue; // unknown (older or foreign file): leave out
        }
        bindings.push_back(
            {function,
             {*kind, o.value(QStringLiteral("channel")).toInt(1), o.value(QStringLiteral("number")).toInt()},
             *mode});
    }
    engine_.setBindings(std::move(bindings));
}

} // namespace styxmtr::app
