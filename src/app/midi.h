// MIDI controller for the user interface: choose an input, learn, remember
// bindings. The logic lives in midi_map; this holds RtMidi, the settings
// (INI, group midi/) and what QML displays.
//
// RtMidi calls back in its own thread; every message goes through the event
// loop into the UI thread, where the rigctld server also operates the rig.
#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <memory>

#include "app/midi_map.h"

class RtMidiIn;
class RtMidiOut;

namespace styxmtr::app {

class Midi : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Midi kommt aus Radio")

    // The MIDI inputs as the system reports them.
    Q_PROPERTY(QStringList inputs READ inputs NOTIFY inputsChanged)
    // The chosen input (empty = off); saved in midi/input.
    Q_PROPERTY(QString input READ input WRITE setInput NOTIFY inputChanged)
    // Empty if all is well; otherwise why the input is not open.
    Q_PROPERTY(QString problem READ problem NOTIFY inputChanged)
    // The MIDI outputs (LEDs and light rings on the controller).
    Q_PROPERTY(QStringList outputs READ outputs NOTIFY outputsChanged)
    // The chosen output (empty = no feedback); saved in midi/output.
    Q_PROPERTY(QString output READ output WRITE setOutput NOTIFY outputChanged)
    Q_PROPERTY(QString outputProblem READ outputProblem NOTIFY outputChanged)
    // Templates: bundled ones and the user's own from ~/StyXmtr/midi, by name.
    Q_PROPERTY(QStringList templates READ templates NOTIFY templatesChanged)
    // The template applied last (empty = none); saved in midi/template.
    Q_PROPERTY(QString templateName READ templateName NOTIFY bindingsChanged)
    // Folder of the user's own templates, for display.
    Q_PROPERTY(QString templateFolder READ templateFolder CONSTANT)
    // The message received last, e.g. "CC 1, Kanal 1, Wert 65".
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY lastMessageChanged)
    // Per binding: function, label, element, mode, modes (the fitting kinds).
    Q_PROPERTY(QVariantList bindings READ bindings NOTIFY bindingsChanged)
    // For the selection list: id, label, group.
    // Reported again when the language changes (names in the UI language).
    Q_PROPERTY(QVariantList functions READ functions NOTIFY functionsChanged)
    // The function currently learning (empty = none).
    Q_PROPERTY(QString learning READ learning NOTIFY learningChanged)

public:
    explicit Midi(rigctld::RigPort& rig, QObject* parent = nullptr);
    ~Midi() override;

    QStringList inputs() const { return inputs_; }
    QString input() const { return input_; }
    void setInput(const QString& name);
    QString problem() const { return problem_; }
    QStringList outputs() const { return outputs_; }
    QString output() const { return output_; }
    void setOutput(const QString& name);
    QString outputProblem() const { return outputProblem_; }
    QStringList templates() const;
    QString templateName() const { return templateName_; }
    static QString templateFolder();
    QString lastMessage() const { return lastMessage_; }
    QVariantList bindings() const;
    QVariantList functions() const;
    QString learning() const { return QString::fromStdString(engine_.learnFunction()); }

    Q_INVOKABLE void refreshInputs();
    // Replace the bindings with those of the template; false if it does not exist.
    Q_INVOKABLE bool applyTemplate(const QString& name);
    // Store the current bindings as the user's own template (match = chosen
    // input). Empty if it worked, otherwise why not.
    Q_INVOKABLE QString saveTemplate(const QString& name);
    Q_INVOKABLE void reloadTemplates();
    Q_INVOKABLE void learn(const QString& function);
    Q_INVOKABLE void cancelLearn();
    Q_INVOKABLE void remove(int index);
    Q_INVOKABLE void setMode(int index, const QString& mode);
    // For tests and on-screen controllers: three raw bytes, as if they came from the device.
    Q_INVOKABLE void inject(int status, int data1, int data2);

    midi::Engine& engine() { return engine_; }

    // In the UI language; the list itself is German.
    static QString labelOf(const midi::Function& function);
    static QString groupOf(const midi::Function& function);
    static QString describe(const midi::Element& element); // "CC 1, Kanal 1"
    // Is this fixed name in the list for lupdate? (for the test)
    static bool translatable(const QString& german);

Q_SIGNALS:
    void inputsChanged();
    void inputChanged();
    void outputsChanged();
    void outputChanged();
    void templatesChanged();
    void functionsChanged();
    void lastMessageChanged();
    void bindingsChanged();
    void learningChanged();

protected:
    // Language change (QEvent::LanguageChange to the application): report names again.
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void open();
    void close();
    void openOutput();
    void closeOutput();
    void sendFeedback();
    void received(const std::vector<unsigned char>& bytes);
    void save();
    void load();
    static void callback(double stamp, std::vector<unsigned char>* bytes, void* self);

    midi::Engine engine_;
    std::unique_ptr<RtMidiIn> in_;
    std::unique_ptr<RtMidiOut> out_;
    QStringList outputs_;
    QString output_;
    QString outputOpened_;
    QString outputProblem_;
    QTimer feedback_; // at most 20 times per second to the controller
    std::vector<midi::Template> templates_;
    QString templateName_;
    QStringList inputs_;
    QString input_;
    QString opened_;
    QString problem_;
    QString lastMessage_;
    QTimer tick_;  // finish learning, repeat, long press, PTT grace period
    QTimer scan_;  // devices plugged in or unplugged?
};

} // namespace styxmtr::app
