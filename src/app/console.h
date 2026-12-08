// MX Creative Console without Logitech software. StyXmtr opens the keypad (USB)
// and the dialpad (Bluetooth) itself via hidapi, diverts keys and encoders via
// HID++ and feeds them into its own midi::Engine - the same functions, the same
// learning and the same PTT safeguard as with MIDI.
//
// One thread reads per opened device path; the reports go through the event
// loop into the UI thread, where the engine also runs.
// Off by default on Windows and macOS (Logi Options+ would react as well), on
// under Linux. Settings in the INI, group console/.
//
// The image keys show what they do (console_face.h) and have up to eight
// pages. The page keys switch the page; the page is stored in the binding as
// the channel. Dialpad keys and encoders apply on all pages.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "app/console_face.h"
#include "app/console_protocol.h"
#include "app/midi_map.h"

namespace styxmtr::app {

class Console : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Console kommt aus Radio")

    // Use the console; stored in console/enabled.
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    Q_PROPERTY(bool keypad READ keypad NOTIFY changed)
    Q_PROPERTY(bool dialpad READ dialpad NOTIFY changed)
    // Empty if all is well; otherwise what is missing (permissions, library ...).
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    // Logi Options+ is running: StyXmtr leaves the console alone for that long.
    Q_PROPERTY(bool optionsPlus READ optionsPlus NOTIFY changed)
    // The element operated last, e.g. "Bildtaste 3 gedrückt".
    Q_PROPERTY(QString lastEvent READ lastEvent NOTIFY lastEventChanged)
    // The page of the image keys (from 1) and how many there are.
    Q_PROPERTY(int page READ page NOTIFY pageChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY pageChanged)
    // This many pages the tab offers: the assigned ones plus one empty page.
    Q_PROPERTY(int pagesOffered READ pagesOffered NOTIFY pageChanged)

    // -- "Console" tab --
    // The nine image keys of the page: element, image (JPEG as data: URL, the
    // same image as on the device), function, label (function in the UI
    // language, empty = unassigned).
    Q_PROPERTY(QVariantList keys READ keys NOTIFY keysChanged)
    // Knob, roller and the four dialpad keys: element, name, function, label, encoder.
    Q_PROPERTY(QVariantList dial READ dial NOTIFY bindingsChanged)
    // For the selection list: id, label, group, button, relative.
    Q_PROPERTY(QVariantList functions READ functions NOTIFY functionsChanged)
    // The function currently learning (empty = none).
    Q_PROPERTY(QString learning READ learning NOTIFY learningChanged)
    // Templates: the factory ones and user ones from ~/StyXmtr/console.
    Q_PROPERTY(QStringList templates READ templates NOTIFY templatesChanged)
    // The template the binding is based on. Assigning and learning leave it
    // unchanged (otherwise the selection jumped to "factory").
    Q_PROPERTY(QString templateName READ templateName NOTIFY templateNameChanged)
    Q_PROPERTY(QString templateFolder READ templateFolder CONSTANT)

public:
    explicit Console(rigctld::RigPort& rig, QObject* parent = nullptr);
    ~Console() override;

    bool enabled() const { return enabled_; }
    void setEnabled(bool on);
    bool keypad() const;
    bool dialpad() const;
    QString problem() const { return problem_; }
    bool optionsPlus() const { return optionsPlus_; }
    // Is Options+ running? Asks at most every kOptionsPlusEvery; releases the
    // console as soon as it runs and reports the change. true = blocked.
    bool checkOptionsPlus(midi::Clock::time_point now = midi::Clock::now());
    // Stop the Options+ service; StyXmtr takes over afterwards.
    Q_INVOKABLE void stopOptionsPlus();
    // For tst_app: instead of the process list.
    void setOptionsPlusProbe(std::function<bool()> probe) { optionsPlusProbe_ = std::move(probe); }
    static constexpr std::chrono::milliseconds kOptionsPlusEvery{2000};
    QString lastEvent() const { return lastEvent_; }
    int page() const { return page_; }
    // The highest assigned page; while learning one empty page more, so that
    // it can be assigned there.
    int pageCount() const;
    static constexpr int kMaxPages = 8;
    int pagesOffered() const;

    QVariantList keys() const;
    QVariantList dial() const;
    QVariantList functions() const;
    QString learning() const { return QString::fromStdString(engine_.learnFunction()); }
    QStringList templates() const;
    QString templateName() const { return templateName_; }
    static QString templateFolder();
    // The name of the factory binding in the template list.
    static QString factoryTemplate();

    // Show the page (tab and device), 1 to pagesOffered.
    Q_INVOKABLE void setPage(int page);
    // Assign an element; empty function = unassign. Image keys on the page
    // shown. false if the function does not fit the element.
    Q_INVOKABLE bool assign(int element, const QString& function);
    // Learning: the next matching key or turn on the device gets the function.
    Q_INVOKABLE void learn(const QString& function);
    Q_INVOKABLE void cancelLearn();
    // Replace the binding with the template's; false if it does not exist.
    Q_INVOKABLE bool applyTemplate(const QString& name);
    // Store the current binding as a user template; empty if it worked.
    Q_INVOKABLE QString saveTemplate(const QString& name);
    Q_INVOKABLE void reloadTemplates();
    // The tab is open: keep the images up to date even when the console is off.
    Q_INVOKABLE void setViewing(bool on);

    midi::Engine& engine() { return engine_; }
    // The factory binding: knob VFO-DYN, roller VFO, image keys and dialpad
    // keys with frequently used buttons (without PTT).
    static std::vector<midi::Binding> defaultBindings();

    // For tst_app: an event as if it came from the device; a device is gone.
    // at: when the report came from the device. If the UI is briefly busy,
    // press and release would otherwise arrive together and every press would be short.
    void deliver(const console::Event& event, midi::Clock::time_point at = midi::Clock::now());
    void lost(console::Device device);
    // How long a held PTT stays without a sign of life from the device.
    static constexpr std::chrono::milliseconds kSilence{1000};
    // If a device does not answer during setup, the wait until the next attempt.
    static constexpr std::chrono::milliseconds kRetry{3000};

    // The images of the nine image keys on the current page.
    std::array<console::Face, console::kKeyCount> faces();
    // A key image as JPEG (kImageSize square), small enough for one packet;
    // empty if Qt cannot write JPEG.
    static std::vector<std::uint8_t> render(const console::Face& face);
    // The console checks for changed images at most this often.
    static constexpr std::chrono::milliseconds kRefresh{100};

Q_SIGNALS:
    void changed();
    void lastEventChanged();
    void pageChanged();
    void keysChanged();
    void bindingsChanged();
    void templateNameChanged();
    void functionsChanged();
    void learningChanged();
    void templatesChanged();
    // Pressed or turned on the device (page keys too): the image in the tab
    // highlights the element and selects it for assignment.
    void touched(int element);

protected:
    // Language change: report names again (like Midi).
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct Link;

    void scan();
    void open(console::Device device, const std::vector<QString>& paths, const std::vector<int>& reportUsages);
    void closeAll(bool restoreDevice);
    void report(Link* link, const console::Report& report, midi::Clock::time_point at);
    void ready(Link* link, const console::Setup& setup);
    void gone(Link* link);
    void watch();
    void refresh();
    void sendImages();
    void turnPage(int direction);
    void edited(); // binding changed: store, report, redraw images
    void save();
    void load();

    midi::Engine engine_;
    std::vector<std::unique_ptr<Link>> links_;
    bool enabled_ = false;
    bool hidReady_ = false;
    bool watching_ = false; // PTT held, signs of life are being polled
    bool optionsPlus_ = false;
    std::optional<midi::Clock::time_point> optionsPlusAt_;
    std::function<bool()> optionsPlusProbe_;
    QString problem_;
    QString lastEvent_;
    int page_ = 1;
    // What the image keys currently show, and the same as JPEG.
    std::array<std::optional<console::Face>, console::kKeyCount> shown_;
    std::array<std::vector<std::uint8_t>, console::kKeyCount> jpeg_;
    bool jpegBroken_ = false;
    bool viewing_ = false;
    void updateRefresh();
    struct NamedBindings {
        QString name;
        std::vector<midi::Binding> bindings;
    };
    std::vector<NamedBindings> templates_;
    QString templateName_;
    // Page on which an image key was pressed: it is also released there, even
    // if the page was turned in between.
    std::map<int, int> pressPage_;
    QTimer tick_;  // engine: repeat, long press, PTT grace period
    QTimer scan_;  // devices plugged in or out?
    QTimer watch_; // signs of life while PTT is held
    QTimer refresh_; // key images
    rigctld::RigPort& rig_;
};

} // namespace styxmtr::app
