#include "app/console.h"

#include <QBuffer>
#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QVariantMap>
#include <QFont>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QSettings>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <condition_variable>
#include <map>
#include <mutex>
#include <thread>

#ifndef STYXMTR_NO_HIDAPI
#include <hidapi.h>
#endif

#include "app/midi.h"
#include "app/options_plus.h"
#include "app/settings_file.h"
#include "base/log.h"

namespace styxmtr::app {

namespace {

const QString kEnabledKey = QStringLiteral("console/enabled");
const QString kBindingsKey = QStringLiteral("console/bindings");
const QString kTemplateKey = QStringLiteral("console/template");
const std::string kLog = "styxmtr.console";
using Clock = std::chrono::steady_clock;

#if defined(__linux__)
constexpr bool kEnabledByDefault = true;
#else
constexpr bool kEnabledByDefault = false; // Logi Options+ would react as well
#endif

// HID++ collections that carry the long reports (0x11). Under Linux everything
// is one path; Windows and macOS separate the collections.
bool longCollection(int usage) {
    return usage == 0x0202 || usage == 0x1a02;
}

QString deviceName(console::Device device) {
    return device == console::Device::Keypad ? QStringLiteral("Keypad") : QStringLiteral("Dialpad");
}

// A binding as a JSON list (INI and templates): function, element, page, mode.
QJsonArray toJson(const std::vector<midi::Binding>& bindings) {
    QJsonArray list;
    for (const midi::Binding& b : bindings) {
        QJsonObject o;
        o.insert(QStringLiteral("function"), QString::fromStdString(b.function));
        o.insert(QStringLiteral("element"), b.element.number);
        if (b.element.channel > 1) {
            o.insert(QStringLiteral("page"), b.element.channel);
        }
        o.insert(QStringLiteral("mode"), QString::fromStdString(midi::modeName(b.mode)));
        list.append(o);
    }
    return list;
}

std::vector<midi::Binding> fromJson(const QJsonArray& list, int maxPages) {
    std::vector<midi::Binding> bindings;
    for (const QJsonValue& value : list) {
        const QJsonObject o = value.toObject();
        const std::optional<midi::Mode> mode = midi::modeFromName(
            o.value(QStringLiteral("mode")).toString().toStdString());
        const std::string function = o.value(QStringLiteral("function")).toString().toStdString();
        const midi::Function* f = midi::findFunction(function);
        if (!mode || f == nullptr || !midi::fits(*f, *mode)) {
            continue; // unknown or unsuitable: leave out
        }
        const int element = o.value(QStringLiteral("element")).toInt();
        // Pages exist only for image keys; everything else applies on all pages.
        const int page = console::isImageKey(element)
                             ? std::clamp(o.value(QStringLiteral("page")).toInt(1), 1, maxPages)
                             : 1;
        bindings.push_back({function, {midi::Kind::Console, page, element}, *mode});
    }
    return bindings;
}

// Does a function fit an element? Encoders need a relative function, keys a
// button function.
bool suits(const midi::Function& f, int element) {
    return console::isEncoder(element) ? f.relative : f.button;
}

} // namespace

#ifndef STYXMTR_NO_HIDAPI
struct Console::Link {
    struct Handle {
        hid_device* dev = nullptr;
        QString path;
        bool writer = false;
        std::thread reader;
    };

    console::Device device = console::Device::Keypad;
    int id = 0;
    QString key; // first path: the scan recognises the device by it
    std::vector<std::unique_ptr<Handle>> handles;
    std::mutex writeLock;
    std::atomic<bool> stop{false};
    console::Parser parser{console::Device::Keypad};
    bool setUp = false;
    // Setup got no answer (dialpad just woke up ...): retry from this time on.
    std::optional<Clock::time_point> retryAt;
    Clock::time_point lastSeen{};
    // Key images (keypad only): what was sent last, what is still waiting.
    std::array<std::optional<console::Face>, console::kKeyCount> faces;
    std::mutex imageLock;
    std::condition_variable imageWake;
    bool imageAcked = false; // the keypad has acknowledged the last image
    int imageTrouble = 0;    // how often an image has failed so far (for the log only)
    std::map<int, std::vector<std::uint8_t>> images; // only the newest per key
    std::thread sender;

    void queueImage(int slot, std::vector<std::uint8_t> jpeg) {
        {
            const std::lock_guard<std::mutex> lock(imageLock);
            images[slot] = std::move(jpeg);
        }
        imageWake.notify_one();
    }
    // Sends the images in a separate thread: 4 KB over USB must not hold up
    // the UI.
    void startSender() {
        if (sender.joinable()) {
            return;
        }
        sender = std::thread([this] {
            while (true) {
                std::pair<int, std::vector<std::uint8_t>> job;
                {
                    std::unique_lock<std::mutex> lock(imageLock);
                    imageWake.wait(lock, [this] { return stop.load() || !images.empty(); });
                    if (stop) {
                        return;
                    }
                    job = {images.begin()->first, std::move(images.begin()->second)};
                    images.erase(images.begin());
                }
                {
                    const std::lock_guard<std::mutex> lock(imageLock);
                    imageAcked = false;
                }
                bool written = true;
                for (const console::Report& packet : console::imagePackets(job.first, job.second)) {
                    if (!write(packet)) {
                        written = false;
                        break;
                    }
                }
                // The next image only after the acknowledgement (13 ff 02 2b): nine
                // images without a pause made the keypad reboot on the Pi.
                std::unique_lock<std::mutex> lock(imageLock);
                bool acked = false;
                if (written) {
                    acked = imageWake.wait_for(lock, kImageAckWait, [this] { return stop.load() || imageAcked; });
                }
                // Log the first failures (for checking on Windows).
                if ((!written || !acked) && imageTrouble < 5) {
                    ++imageTrouble;
                    log::warning(kLog, "Tastenbild " + std::to_string(job.first + 1) +
                                           (written ? ": keine Quittung" : ": Schreiben fehlgeschlagen"));
                }
                if (stop) {
                    return;
                }
            }
        });
    }
    // From the reader thread: the keypad has accepted an image.
    void imageDone() {
        {
            const std::lock_guard<std::mutex> lock(imageLock);
            imageAcked = true;
        }
        imageWake.notify_all();
    }
    static constexpr std::chrono::milliseconds kImageAckWait{300};
    // Stop all threads and wait until they have finished.
    void halt() {
        {
            const std::lock_guard<std::mutex> lock(imageLock);
            stop = true;
        }
        imageWake.notify_all();
        for (auto& h : handles) {
            if (h->reader.joinable()) {
                h->reader.join();
            }
        }
        if (sender.joinable()) {
            sender.join();
        }
    }

    hid_device* writer() const {
        for (const auto& h : handles) {
            if (h->writer) {
                return h->dev;
            }
        }
        return handles.empty() ? nullptr : handles.front()->dev;
    }
    // Per report ID the path that accepts it: under Windows and macOS every HID
    // collection has its own path, the image reports 0x14 may not go through
    // the collection of the HID++ commands 0x11. First the writer path, then the
    // others; whatever works is used from then on.
    std::map<std::uint8_t, hid_device*> route;
    bool write(const console::Report& report) {
        if (report.empty()) {
            return false;
        }
        const std::lock_guard<std::mutex> lock(writeLock);
        const auto send = [&](hid_device* dev) {
            return dev != nullptr && hid_write(dev, report.data(), report.size()) == int(report.size());
        };
        const auto known = route.find(report[0]);
        if (known != route.end()) {
            return send(known->second);
        }
        std::vector<hid_device*> order{writer()};
        for (const auto& h : handles) {
            if (h->dev != order.front()) {
                order.push_back(h->dev);
            }
        }
        for (hid_device* dev : order) {
            if (send(dev)) {
                route[report[0]] = dev;
                for (const auto& h : handles) {
                    if (h->dev == dev) {
                        char tag[8];
                        std::snprintf(tag, sizeof tag, "0x%02x", report[0]);
                        log::info(kLog, std::string("Bericht ") + tag + " geht über " + h->path.toStdString());
                    }
                }
                return true;
            }
        }
        return false;
    }
    // One call and wait for its answer on `dev`; other reports go to `other`
    // (the image keys should keep working during setup).
    std::optional<console::Params> ask(hid_device* dev, std::uint8_t feature, std::uint8_t function,
                                       const std::vector<std::uint8_t>& params,
                                       const std::function<void(const console::Report&)>& other) {
        if (!write(console::request(feature, function, params))) {
            return std::nullopt;
        }
        const Clock::time_point until = Clock::now() + std::chrono::milliseconds(500);
        unsigned char buf[256];
        while (Clock::now() < until && !stop) {
            const int n = hid_read_timeout(dev, buf, sizeof buf, 50);
            if (n < 0) {
                return std::nullopt;
            }
            if (n == 0) {
                continue;
            }
            const console::Report r(buf, buf + n);
            const std::optional<console::Reply> reply = console::replyOf(r);
            if (reply && reply->feature == feature && reply->function == function) {
                if (reply->error) {
                    return std::nullopt;
                }
                return reply->params;
            }
            if (other) {
                other(r);
            }
        }
        return std::nullopt;
    }
};
#else
struct Console::Link {
    console::Device device = console::Device::Keypad;
};
#endif

std::vector<midi::Binding> Console::defaultBindings() {
    using midi::Kind;
    using midi::Mode;
    const auto b = [](const char* function, int element, Mode mode = Mode::Button) {
        return midi::Binding{function, {Kind::Console, 1, element}, mode};
    };
    const auto p2 = [](const char* function, int key) {
        return midi::Binding{function, {Kind::Console, 2, console::kKey1 + key}, Mode::Button};
    };
    return {
        b("vfo_dyn", console::kKnob, Mode::Delta),
        b("vfo", console::kRoller, Mode::Delta),
        b("memory:1", console::kKey1 + 0),
        b("memory:2", console::kKey1 + 1),
        b("memory:3", console::kKey1 + 2),
        b("switch:NR", console::kKey1 + 3),
        b("op:TOGGLE", console::kKey1 + 4),
        b("op:CPY", console::kKey1 + 5),
        b("op:BAND_DOWN", console::kKey1 + 6),
        b("op:BAND_UP", console::kKey1 + 7),
        b("op:AF_UP", console::kKey1 + 8),
        // Page 2: selections and switches that are needed less often.
        p2("level:MODE", 0),
        p2("level:FILTER", 1),
        p2("level:AGC", 2),
        p2("switch:ANF", 3),
        p2("switch:MUTE", 4),
        p2("switch:SPLIT", 5),
        p2("step:10", 6),
        p2("step:100", 7),
        p2("step:1000", 8),
        b("stepsize:down", console::kDialKey1 + 0),
        b("stepsize:up", console::kDialKey1 + 1),
        b("op:MEM_DOWN", console::kDialKey1 + 2),
        b("op:MEM_UP", console::kDialKey1 + 3),
    };
}

Console::Console(rigctld::RigPort& rig, QObject* parent) : QObject(parent), engine_(rig), rig_(rig) {
    engine_.onLog = [](const std::string& line) { log::info(kLog, line); };
    optionsPlusProbe_ = [] { return optionsPlusRunning(); };
    engine_.onLearned = [this](const midi::Binding&) {
        Q_EMIT learningChanged();
        edited();
    };
    reloadTemplates();
    templateName_ = QSettings().value(kTemplateKey).toString();
    load();
    if (QCoreApplication::instance() != nullptr) {
        QCoreApplication::instance()->installEventFilter(this);
    }
    tick_.setInterval(20);
    connect(&tick_, &QTimer::timeout, this, [this] { engine_.tick(); });
    tick_.start();
    scan_.setInterval(500);
    connect(&scan_, &QTimer::timeout, this, &Console::scan);
    watch_.setInterval(300);
    connect(&watch_, &QTimer::timeout, this, &Console::watch);
    refresh_.setInterval(int(kRefresh.count()));
    connect(&refresh_, &QTimer::timeout, this, &Console::refresh);
    refresh(); // the tab shows the same images, even without a keypad
    // STYXMTR_NO_CONSOLE for test runs (tst_app): StyXmtr then does not grab a
    // connected console that another StyXmtr is currently operating.
    enabled_ = !qEnvironmentVariableIsSet("STYXMTR_NO_CONSOLE") &&
               QSettings().value(kEnabledKey, kEnabledByDefault).toBool();
    if (enabled_) {
        scan();
        scan_.start();
        watch_.start();
    }
    updateRefresh();
}

Console::~Console() {
    closeAll(true);
#ifndef STYXMTR_NO_HIDAPI
    if (hidReady_) {
        hid_exit();
    }
#endif
}

void Console::setEnabled(bool on) {
    if (on == enabled_) {
        return;
    }
    enabled_ = on;
    QSettings().setValue(kEnabledKey, on);
    if (on) {
        scan();
        scan_.start();
        watch_.start();
    } else {
        scan_.stop();
        watch_.stop();
        closeAll(true);
        problem_.clear();
    }
    updateRefresh();
    Q_EMIT changed();
}

bool Console::keypad() const {
    return std::any_of(links_.begin(), links_.end(),
                       [](const auto& l) { return l->device == console::Device::Keypad; });
}

bool Console::dialpad() const {
    return std::any_of(links_.begin(), links_.end(),
                       [](const auto& l) { return l->device == console::Device::Dialpad; });
}

void Console::deliver(const console::Event& event, midi::Clock::time_point at) {
    if (event.pressed || event.delta != 0) {
        Q_EMIT touched(event.element);
    }
    if (event.element == console::kPageLeft || event.element == console::kPageRight) {
        // The page keys belong to the console itself, not to the engine.
        if (event.pressed) {
            turnPage(event.element == console::kPageRight ? 1 : -1);
        }
        return;
    }
    int page = 1;
    if (console::isImageKey(event.element)) {
        if (event.pressed) {
            page = page_;
            pressPage_[event.element] = page;
        } else {
            const auto pressed = pressPage_.find(event.element);
            page = pressed != pressPage_.end() ? pressed->second : page_;
            if (pressed != pressPage_.end()) {
                pressPage_.erase(pressed);
            }
        }
    }
    if (engine_.learning()) {
        // Only what fits the function is learned: a knob does not become a key.
        const midi::Function* f = midi::findFunction(engine_.learnFunction());
        if (f != nullptr && !suits(*f, event.element)) {
            if (event.pressed || event.delta != 0) {
                lastEvent_ = QCoreApplication::translate("styxmtr::app::Console", "%1 passt nicht zu dieser Funktion.")
                                 .arg(QString::fromStdString(console::elementName(event.element)));
                Q_EMIT lastEventChanged();
            }
            return;
        }
    }
    midi::Message m;
    m.kind = midi::Kind::Console;
    m.channel = page;
    m.number = event.element;
    m.value = event.delta;
    m.pressed = event.pressed;
    if (event.delta == 0) {
        // Log keys (VFO-DYN sums up turns per turn): this way the log shows
        // what came from the device.
        std::string function = "frei";
        for (const midi::Binding& b : engine_.bindings()) {
            if (b.element == midi::Element{midi::Kind::Console, page, event.element}) {
                function = b.function;
            }
        }
        log::info(kLog, console::elementName(event.element) + (event.pressed ? " gedrückt" : " losgelassen") + " (" +
                            function + ")");
    }
    engine_.feed(m, at);
    if (event.pressed || event.delta != 0) {
        refresh(); // the key shows right away what it has done
    }
    const QString name = QString::fromStdString(console::elementName(event.element));
    lastEvent_ = event.delta != 0
                     ? QCoreApplication::translate("styxmtr::app::Console", "%1 %2").arg(name).arg(event.delta)
                 : event.pressed ? QCoreApplication::translate("styxmtr::app::Console", "%1 gedrückt").arg(name)
                                 : QCoreApplication::translate("styxmtr::app::Console", "%1 losgelassen").arg(name);
    Q_EMIT lastEventChanged();
}

int Console::pageCount() const {
    int highest = 1;
    for (const midi::Binding& b : engine_.bindings()) {
        if (b.element.kind == midi::Kind::Console && console::isImageKey(b.element.number)) {
            highest = std::max(highest, b.element.channel);
        }
    }
    if (engine_.learning()) {
        ++highest;
    }
    return std::clamp(highest, 1, kMaxPages);
}

void Console::setViewing(bool on) {
    viewing_ = on;
    updateRefresh();
    if (on) {
        refresh();
    }
}

void Console::stopOptionsPlus() {
    const bool stopped = app::stopOptionsPlus();
    log::info(kLog, stopped ? "Logi Options+ angehalten" : "Logi Options+ lässt sich nicht anhalten");
    optionsPlusAt_.reset(); // check right away, not only in 2 s
    if (enabled_) {
        scan();
    } else {
        checkOptionsPlus();
    }
}

bool Console::checkOptionsPlus(midi::Clock::time_point now) {
    if (optionsPlusAt_ && now - *optionsPlusAt_ < kOptionsPlusEvery) {
        return optionsPlus_;
    }
    optionsPlusAt_ = now;
    const bool running = optionsPlusProbe_ && optionsPlusProbe_();
    if (running == optionsPlus_) {
        return optionsPlus_;
    }
    optionsPlus_ = running;
    if (running) {
        // Do not reset the device: Options+ has already diverted the keys
        // itself, a reset would take them away from it again.
        log::info(kLog, "Logi Options+ läuft: Konsole freigegeben");
        closeAll(false);
    } else {
        log::info(kLog, "Logi Options+ beendet: StyXmtr übernimmt die Konsole");
    }
    Q_EMIT changed();
    return optionsPlus_;
}

void Console::updateRefresh() {
    // Only when someone sees the images: on the keypad or in the tab.
    if (enabled_ || viewing_) {
        refresh_.start();
    } else {
        refresh_.stop();
    }
}

int Console::pagesOffered() const {
    return std::min(pageCount() + 1, kMaxPages);
}

void Console::setPage(int page) {
    page = std::clamp(page, 1, pagesOffered());
    if (page == page_) {
        return;
    }
    page_ = page;
    shown_ = {}; // tab: report the bindings of the new page
    Q_EMIT pageChanged();
    refresh();
}

QVariantList Console::keys() const {
    QVariantList out;
    for (int key = 0; key < console::kKeyCount; ++key) {
        const int element = console::kKey1 + key;
        QVariantMap row;
        row.insert(QStringLiteral("element"), element);
        const std::vector<std::uint8_t>& jpeg = jpeg_[std::size_t(key)];
        row.insert(
            QStringLiteral("image"),
            jpeg.empty()
                ? QString()
                : QStringLiteral("data:image/jpeg;base64,") +
                      QString::fromLatin1(
                          QByteArray(reinterpret_cast<const char*>(jpeg.data()), qsizetype(jpeg.size())).toBase64()));
        QString function;
        QString label;
        for (const midi::Binding& b : engine_.bindings()) {
            if (b.element.kind == midi::Kind::Console && b.element.channel == page_ && b.element.number == element) {
                function = QString::fromStdString(b.function);
                const midi::Function* f = midi::findFunction(b.function);
                label = f != nullptr ? Midi::labelOf(*f) : function;
            }
        }
        row.insert(QStringLiteral("function"), function);
        row.insert(QStringLiteral("label"), label);
        out << row;
    }
    return out;
}

QVariantList Console::dial() const {
    QVariantList out;
    std::vector<int> elements{console::kKnob, console::kRoller};
    for (int i = 0; i < console::kDialKeyCount; ++i) {
        elements.push_back(console::kDialKey1 + i);
    }
    for (int element : elements) {
        QVariantMap row;
        row.insert(QStringLiteral("element"), element);
        QString name;
        if (element == console::kKnob) {
            name = QCoreApplication::translate("styxmtr::app::Console", "Großer Knopf");
        } else if (element == console::kRoller) {
            name = QCoreApplication::translate("styxmtr::app::Console", "Roller");
        } else {
            name =
                QCoreApplication::translate("styxmtr::app::Console", "Taste %1").arg(element - console::kDialKey1 + 1);
        }
        row.insert(QStringLiteral("name"), name);
        row.insert(QStringLiteral("encoder"), console::isEncoder(element));
        QString function;
        QString label;
        for (const midi::Binding& b : engine_.bindings()) {
            if (b.element.kind == midi::Kind::Console && b.element.number == element) {
                function = QString::fromStdString(b.function);
                const midi::Function* f = midi::findFunction(b.function);
                label = f != nullptr ? Midi::labelOf(*f) : function;
            }
        }
        row.insert(QStringLiteral("function"), function);
        row.insert(QStringLiteral("label"), label);
        out << row;
    }
    return out;
}

QVariantList Console::functions() const {
    QVariantList out;
    for (const midi::Function& f : midi::functions()) {
        if (!f.button && !f.relative) {
            continue; // only for absolute controls, the console has none
        }
        QVariantMap row;
        row.insert(QStringLiteral("id"), QString::fromStdString(f.id));
        row.insert(QStringLiteral("label"), Midi::labelOf(f));
        row.insert(QStringLiteral("group"), Midi::groupOf(f));
        row.insert(QStringLiteral("button"), f.button);
        row.insert(QStringLiteral("relative"), f.relative);
        out << row;
    }
    return out;
}

bool Console::assign(int element, const QString& function) {
    const bool key = console::isImageKey(element);
    const bool known = key || console::isEncoder(element) ||
                       (element >= console::kDialKey1 && element < console::kDialKey1 + console::kDialKeyCount);
    if (!known) {
        return false; // page keys belong to the console
    }
    const midi::Element target{midi::Kind::Console, key ? page_ : 1, element};
    if (function.isEmpty()) {
        const auto& list = engine_.bindings();
        for (std::size_t i = 0; i < list.size(); ++i) {
            if (list[i].element == target) {
                engine_.unbind(i);
                break;
            }
        }
    } else {
        const midi::Function* f = midi::findFunction(function.toStdString());
        if (f == nullptr || !suits(*f, element)) {
            return false;
        }
        engine_.bind({f->id, target, console::isEncoder(element) ? midi::Mode::Delta : midi::Mode::Button});
    }
    edited();
    return true;
}

void Console::learn(const QString& function) {
    if (midi::findFunction(function.toStdString()) == nullptr) {
        return;
    }
    engine_.learn(function.toStdString());
    Q_EMIT learningChanged();
    Q_EMIT pageChanged(); // while learning there is one more empty page
}

void Console::cancelLearn() {
    engine_.cancelLearn();
    Q_EMIT learningChanged();
    Q_EMIT pageChanged();
}

QString Console::templateFolder() {
    return QDir(settingsFolder()).filePath(QStringLiteral("console"));
}

QString Console::factoryTemplate() {
    return QCoreApplication::translate("styxmtr::app::Console", "StyXmtr ab Werk");
}

QStringList Console::templates() const {
    QStringList names{factoryTemplate()};
    for (const NamedBindings& t : templates_) {
        names << t.name;
    }
    return names;
}

void Console::reloadTemplates() {
    templates_.clear();
    const QDir own(templateFolder());
    for (const QString& file : own.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name)) {
        QFile in(own.filePath(file));
        if (!in.open(QIODevice::ReadOnly)) {
            continue;
        }
        const QJsonObject o = QJsonDocument::fromJson(in.readAll()).object();
        const QString name = o.value(QStringLiteral("name")).toString().trimmed();
        std::vector<midi::Binding> bindings = fromJson(o.value(QStringLiteral("bindings")).toArray(), kMaxPages);
        if (name.isEmpty() || bindings.empty()) {
            log::info(kLog, "Konsolen-Vorlage " + file.toStdString() + " uebergangen");
            continue;
        }
        templates_.push_back({name, std::move(bindings)});
    }
    Q_EMIT templatesChanged();
}

bool Console::applyTemplate(const QString& name) {
    std::vector<midi::Binding> bindings;
    if (name == factoryTemplate()) {
        bindings = defaultBindings();
    } else {
        const auto it = std::find_if(templates_.begin(), templates_.end(),
                                     [&](const NamedBindings& t) { return t.name == name; });
        if (it == templates_.end()) {
            return false;
        }
        bindings = it->bindings;
    }
    engine_.cancelLearn();
    engine_.setBindings(std::move(bindings));
    pressPage_.clear();
    templateName_ = name;
    QSettings().setValue(kTemplateKey, name);
    Q_EMIT templateNameChanged();
    Q_EMIT learningChanged();
    edited();
    return true;
}

QString Console::saveTemplate(const QString& name) {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return QCoreApplication::translate("styxmtr::app::Console", "Bitte einen Namen angeben.");
    }
    if (trimmed == factoryTemplate()) {
        return QCoreApplication::translate("styxmtr::app::Console", "Diesen Namen hat schon die Belegung ab Werk.");
    }
    if (engine_.bindings().empty()) {
        return QCoreApplication::translate("styxmtr::app::Console", "Es ist noch nichts belegt.");
    }
    // File name from the name: only letters, digits, - and _.
    QString file;
    for (const QChar c : trimmed) {
        file += c.isLetterOrNumber() || c == QLatin1Char('-') || c == QLatin1Char('_') ? c : QLatin1Char('_');
    }
    QDir folder(templateFolder());
    if (!folder.exists() && !QDir().mkpath(folder.path())) {
        return QCoreApplication::translate("styxmtr::app::Console", "Der Ordner %1 lässt sich nicht anlegen.")
            .arg(folder.path());
    }
    QJsonObject o;
    o.insert(QStringLiteral("name"), trimmed);
    o.insert(QStringLiteral("bindings"), toJson(engine_.bindings()));
    QFile out(folder.filePath(file + QStringLiteral(".json")));
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return QCoreApplication::translate("styxmtr::app::Console", "%1 lässt sich nicht schreiben.")
            .arg(out.fileName());
    }
    out.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    out.close();
    reloadTemplates();
    templateName_ = trimmed;
    QSettings().setValue(kTemplateKey, trimmed);
    Q_EMIT templateNameChanged();
    Q_EMIT bindingsChanged();
    return {};
}

bool Console::eventFilter(QObject* watched, QEvent* event) {
    if (watched == QCoreApplication::instance() && event->type() == QEvent::LanguageChange) {
        Q_EMIT functionsChanged();
        Q_EMIT bindingsChanged();
        Q_EMIT keysChanged();
        Q_EMIT templatesChanged();
    }
    return QObject::eventFilter(watched, event);
}

void Console::edited() {
    save();
    Q_EMIT bindingsChanged();
    Q_EMIT pageChanged();
    shown_ = {}; // redo the labels in the tab
    refresh();
}

void Console::turnPage(int direction) {
    const int count = pageCount();
    const int next = ((page_ - 1 + direction) % count + count) % count + 1;
    lastEvent_ = QCoreApplication::translate("styxmtr::app::Console", "Seite %1 von %2").arg(next).arg(count);
    Q_EMIT lastEventChanged();
    if (next == page_) {
        return;
    }
    page_ = next;
    shown_ = {};
    Q_EMIT pageChanged();
    refresh();
}

std::array<console::Face, console::kKeyCount> Console::faces() {
    std::array<console::Face, console::kKeyCount> out;
    const int count = pageCount();
    for (int key = 0; key < console::kKeyCount; ++key) {
        const midi::Binding* found = nullptr;
        for (const midi::Binding& b : engine_.bindings()) {
            if (b.element.kind == midi::Kind::Console && b.element.channel == page_ &&
                b.element.number == console::kKey1 + key) {
                found = &b;
                break;
            }
        }
        out[std::size_t(key)] = console::faceOf(engine_, rig_, found);
        if (count > 1) {
            out[std::size_t(key)].page = std::to_string(page_) + "/" + std::to_string(count);
        }
    }
    return out;
}

std::vector<std::uint8_t> Console::render(const console::Face& face) {
    using console::Tone;
    constexpr int size = console::kImageSize;
    // Colours as in the Logitech plugin (Keys.cs).
    QColor background(Qt::black);
    switch (face.tone) {
    case Tone::Offline:
        background = QColor(0x30, 0x30, 0x30);
        break;
    case Tone::Off:
        background = QColor(0x14, 0x21, 0x4d);
        break;
    case Tone::On:
        background = QColor(0xe0, 0x8a, 0x2c);
        break;
    case Tone::OnAir:
        background = QColor(0xc0, 0x20, 0x20);
        break;
    case Tone::Empty:
        break;
    }
    QImage image(size, size, QImage::Format_RGB32);
    image.fill(background);
    if (face.tone != Tone::Empty || !face.page.empty()) {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::TextAntialiasing);
        painter.setPen(Qt::white);
        // Sans serif with lining figures, the obvious choice on each system.
        QFont font = QGuiApplication::font();
        font.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Helvetica Neue"), QStringLiteral("DejaVu Sans"),
                          QStringLiteral("Noto Sans"), QStringLiteral("Liberation Sans"), QStringLiteral("Arial")});
        font.setStyleHint(QFont::SansSerif);
        font.setBold(true);
        constexpr int margin = 6;
        constexpr int pageHeight = 16;
        const QString label = QString::fromStdString(face.label);
        const QString value = QString::fromStdString(face.value);
        const int bottom = size - (face.page.empty() ? margin : pageHeight);
        const QRect labelArea(margin, margin, size - 2 * margin, (value.isEmpty() ? bottom : size / 2 + 4) - margin);
        const QRect valueArea(margin, labelArea.bottom() + 1, size - 2 * margin, bottom - labelArea.bottom() - 1);
        // The largest font size at which everything fits into the area.
        const auto fit = [&](const QString& text, const QRect& area, int largest) {
            const int flags = Qt::AlignCenter | Qt::TextWordWrap;
            for (int px = largest; px >= 10; --px) {
                font.setPixelSize(px);
                const QRect need = QFontMetrics(font).boundingRect(area, flags, text);
                if (need.width() <= area.width() && need.height() <= area.height()) {
                    break;
                }
            }
            painter.setFont(font);
            painter.drawText(area, flags, text);
        };
        if (!face.title.empty()) {
            // Small at the top left the name, large in the middle the number,
            // small at the bottom left the value.
            constexpr int smallHeight = 18;
            const auto small = [&](const QString& text, const QRect& area) {
                const int flags = Qt::AlignLeft | Qt::AlignVCenter;
                for (int px = 14; px >= 9; --px) {
                    font.setPixelSize(px);
                    if (QFontMetrics(font).horizontalAdvance(text) <= area.width()) {
                        break;
                    }
                }
                painter.setFont(font);
                painter.drawText(area, flags, text);
            };
            const QRect titleArea(margin, margin, size - 2 * margin, smallHeight);
            const QRect smallValueArea(margin, bottom - smallHeight, size - 2 * margin, smallHeight);
            const QRect bigArea(margin, titleArea.bottom() + 1, size - 2 * margin,
                                smallValueArea.top() - titleArea.bottom() - 1);
            small(QString::fromStdString(face.title), titleArea);
            fit(label, bigArea, 44);
            if (!value.isEmpty()) {
                small(value, smallValueArea);
            }
        } else {
            if (!label.isEmpty()) {
                fit(label, labelArea, value.isEmpty() ? 30 : 24);
            }
            if (!value.isEmpty()) {
                fit(value, valueArea, 26);
            }
        }
        if (!face.page.empty()) {
            font.setPixelSize(12);
            font.setBold(false);
            painter.setFont(font);
            painter.setPen(QColor(0xc8, 0xc8, 0xc8));
            painter.drawText(QRect(0, size - pageHeight, size - margin, pageHeight), Qt::AlignRight | Qt::AlignVCenter,
                             QString::fromStdString(face.page));
        }
    }
    // Fit into one packet if possible (verified on the device); otherwise a bit coarser.
    const std::size_t oneReport = console::kImageReportLength - 20;
    QByteArray jpeg;
    for (int quality : {90, 75, 60, 45}) {
        jpeg.clear();
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        if (!image.save(&buffer, "JPG", quality)) {
            return {};
        }
        if (std::size_t(jpeg.size()) <= oneReport) {
            break;
        }
    }
    return {jpeg.begin(), jpeg.end()};
}

void Console::lost(console::Device device) {
    // No more release to be expected: release everything, a held PTT too.
    engine_.releaseAll();
    log::info(kLog, deviceName(device).toStdString() + " getrennt");
}

#ifndef STYXMTR_NO_HIDAPI

void Console::scan() {
    if (checkOptionsPlus()) {
        return;
    }
    if (!hidReady_) {
        if (hid_init() != 0) {
            problem_ = QCoreApplication::translate("styxmtr::app::Console", "hidapi startet nicht.");
            Q_EMIT changed();
            return;
        }
        hidReady_ = true;
    }
    // Per device: the paths of the HID++ collection and per path the collection.
    std::map<console::Device, std::vector<std::pair<QString, int>>> found;
    hid_device_info* list = hid_enumerate(console::kVendor, 0);
    for (hid_device_info* d = list; d != nullptr; d = d->next) {
        if (d->usage_page != console::kUsagePage) {
            continue;
        }
        if (d->product_id == console::kKeypadProduct) {
            found[console::Device::Keypad].emplace_back(QString::fromLocal8Bit(d->path), d->usage);
        } else if (d->product_id == console::kDialpadProduct) {
            found[console::Device::Dialpad].emplace_back(QString::fromLocal8Bit(d->path), d->usage);
        }
    }
    hid_free_enumeration(list);

    // First find out what is gone, then close: gone() changes links_.
    std::vector<Link*> vanished;
    for (const auto& link : links_) {
        const auto f = found.find(link->device);
        const bool still = f != found.end() && std::any_of(f->second.begin(), f->second.end(),
                                                           [&](const auto& p) { return p.first == link->key; });
        const bool retry = link->retryAt && Clock::now() >= *link->retryAt;
        if (still && !retry) {
            found.erase(f); // already open
        } else {
            vanished.push_back(link.get());
        }
    }
    for (Link* link : vanished) {
        gone(link);
    }
    for (const auto& [device, entries] : found) {
        std::vector<QString> paths;
        std::vector<int> usages;
        for (const auto& [path, usage] : entries) {
            const auto at = std::find(paths.begin(), paths.end(), path);
            if (at == paths.end()) {
                paths.push_back(path);
                usages.push_back(usage);
            } else if (longCollection(usage)) {
                usages[std::size_t(at - paths.begin())] = usage;
            }
        }
        open(device, paths, usages);
    }
}

void Console::open(console::Device device, const std::vector<QString>& paths, const std::vector<int>& usages) {
    static int nextId = 0;
    auto link = std::make_unique<Link>();
    link->device = device;
    link->id = ++nextId;
    link->key = paths.front();
    link->parser = console::Parser(device);
    link->lastSeen = Clock::now();
    for (std::size_t i = 0; i < paths.size(); ++i) {
        hid_device* dev = hid_open_path(paths[i].toLocal8Bit().constData());
        if (dev == nullptr) {
            const wchar_t* text = hid_error(nullptr);
            const QString why = text != nullptr ? QString::fromWCharArray(text) : QString();
            for (auto& h : link->handles) {
                hid_close(h->dev);
            }
#if defined(__linux__)
            const QString text2 = QCoreApplication::translate("styxmtr::app::Console",
                                                              "%1 gefunden, aber %2 lässt sich nicht öffnen (%3). "
                                                              "Fehlt die udev-Regel für die Konsole?")
                                      .arg(deviceName(device), paths[i], why);
#else
            QString text2 = QCoreApplication::translate("styxmtr::app::Console", "%1 lässt sich nicht öffnen (%2).")
                                .arg(deviceName(device), why);
            if (!inputMonitoringGranted()) {
                // macOS: permission missing. Show the system dialog once per run.
                static bool asked = false;
                if (!asked) {
                    asked = true;
                    requestInputMonitoring();
                }
                text2 = QCoreApplication::translate("styxmtr::app::Console",
                                                    "%1 lässt sich nicht öffnen: macOS verlangt die Freigabe. "
                                                    "Systemeinstellungen > Datenschutz & Sicherheit > "
                                                    "Eingabeüberwachung: StyXmtr einschalten, dann StyXmtr "
                                                    "neu starten.")
                            .arg(deviceName(device));
            }
#endif
            if (text2 == problem_) {
                return; // the same error every 500 ms: report only once
            }
            problem_ = text2;
            log::warning(kLog, problem_.toStdString() + " [" + why.toStdString() + "]");
            Q_EMIT changed();
            return;
        }
        auto h = std::make_unique<Link::Handle>();
        h->dev = dev;
        h->path = paths[i];
        h->writer = longCollection(usages[i]);
        link->handles.push_back(std::move(h));
    }
    if (std::none_of(link->handles.begin(), link->handles.end(), [](const auto& h) { return h->writer; })) {
        link->handles.front()->writer = true;
    }
    Link* raw = link.get();
    const int id = raw->id;
    for (auto& h : raw->handles) {
        hid_device* dev = h->dev;
        const bool writer = h->writer;
        h->reader = std::thread([this, raw, id, dev, writer] {
            const auto post = [this, id](const console::Report& r) {
                const Clock::time_point at = Clock::now(); // arrival, not processing
                QMetaObject::invokeMethod(
                    this,
                    [this, id, r, at] {
                        for (auto& l : links_) {
                            if (l->id == id) {
                                report(l.get(), r, at);
                                return;
                            }
                        }
                    },
                    Qt::QueuedConnection);
            };
            if (writer) {
                const console::Ask ask = [raw, dev, &post](std::uint8_t f, std::uint8_t fn,
                                                           const std::vector<std::uint8_t>& p) {
                    return raw->ask(dev, f, fn, p, post);
                };
                const std::optional<console::Setup> setup = console::setUp(raw->device, ask);
                QMetaObject::invokeMethod(
                    this,
                    [this, id, setup] {
                        for (auto& l : links_) {
                            if (l->id == id) {
                                if (setup) {
                                    ready(l.get(), *setup);
                                } else {
                                    log::warning(kLog, deviceName(l->device).toStdString() +
                                                           " antwortet nicht auf HID++, neuer Versuch in 3 s");
                                    l->retryAt = Clock::now() + kRetry;
                                }
                                return;
                            }
                        }
                    },
                    Qt::QueuedConnection);
            }
            unsigned char buf[256];
            while (!raw->stop) {
                const int n = hid_read_timeout(dev, buf, sizeof buf, 100);
                if (n < 0 && !writer) {
                    // Windows: a collection without input reports (keypad Col03,
                    // images only) cannot be read. That is not an unplugged device
                    // (treating it as one disconnected and reopened the keypad every
                    // half second, and the latching PTT dropped each time). The device
                    // is gone when the writer path no longer reads or the list no
                    // longer contains it (scan).
                    return;
                }
                if (n < 0) {
                    QMetaObject::invokeMethod(
                        this,
                        [this, id] {
                            for (auto& l : links_) {
                                if (l->id == id) {
                                    gone(l.get());
                                    return;
                                }
                            }
                        },
                        Qt::QueuedConnection);
                    return;
                }
                if (n > 0) {
                    if (n >= 4 && buf[0] == 0x13 && buf[1] == 0xff && buf[2] == 0x02 && buf[3] == 0x2b) {
                        raw->imageDone();
                    }
                    post(console::Report(buf, buf + n));
                }
            }
        });
    }
    log::info(kLog, deviceName(device).toStdString() + " offen: " + link->key.toStdString());
    links_.push_back(std::move(link));
    problem_.clear();
    Q_EMIT changed();
}

void Console::report(Link* link, const console::Report& r, Clock::time_point at) {
    link->lastSeen = Clock::now();
    for (const console::Event& e : link->parser.feed(r)) {
        deliver(e, at);
    }
}

void Console::ready(Link* link, const console::Setup& setup) {
    link->parser.setSetup(setup);
    link->setUp = true;
    if (link->device == console::Device::Keypad) {
        link->faces = {}; // resend all images
        link->startSender();
        refresh();
    }
    log::info(kLog, deviceName(link->device).toStdString() + " umgeleitet: " + std::to_string(setup.cids.size()) +
                        " Tasten, " + std::to_string(setup.rollers) + " Drehgeber");
}

void Console::gone(Link* link) {
    const console::Device device = link->device;
    for (const console::Event& e : link->parser.releaseAll()) {
        deliver(e);
    }
    link->halt();
    for (auto& h : link->handles) {
        hid_close(h->dev);
    }
    links_.erase(std::remove_if(links_.begin(), links_.end(), [link](const auto& l) { return l.get() == link; }),
                 links_.end());
    lost(device);
    Q_EMIT changed();
}

void Console::closeAll(bool restoreDevice) {
    for (auto& link : links_) {
        link->halt();
        if (restoreDevice && link->setUp) {
            // Back to factory state: the dialpad then scrolls like a mouse again.
            link->stop = false;
            Link* raw = link.get();
            hid_device* dev = raw->writer();
            console::restore(raw->parser.setup(),
                             [raw, dev](std::uint8_t f, std::uint8_t fn, const std::vector<std::uint8_t>& p) {
                                 return raw->ask(dev, f, fn, p, {});
                             });
        }
        for (auto& h : link->handles) {
            hid_close(h->dev);
        }
    }
    const bool had = !links_.empty();
    links_.clear();
    engine_.releaseAll();
    if (had) {
        Q_EMIT changed();
    }
}

void Console::sendImages() {
    for (auto& link : links_) {
        if (link->device != console::Device::Keypad || !link->setUp) {
            continue;
        }
        for (int key = 0; key < console::kKeyCount; ++key) {
            const std::optional<console::Face>& face = shown_[std::size_t(key)];
            if (!face || jpeg_[std::size_t(key)].empty() || link->faces[std::size_t(key)] == face) {
                continue;
            }
            link->faces[std::size_t(key)] = face;
            link->queueImage(key, jpeg_[std::size_t(key)]);
        }
    }
}

void Console::watch() {
    if (!engine_.pttHeld()) {
        watching_ = false;
        return;
    }
    // While PTT is held: poll for signs of life (HID++ ping). Bluetooth often
    // reports a sleeping dialpad or one out of range as disconnected only after
    // seconds - transmitting must not go on that long.
    const Clock::time_point now = Clock::now();
    if (!watching_) {
        // Silence counts from now on; a device unused for a long time is not silent.
        watching_ = true;
        for (auto& link : links_) {
            link->lastSeen = now;
        }
    }
    for (auto& link : links_) {
        if (now - link->lastSeen > kSilence) {
            log::warning(kLog, deviceName(link->device).toStdString() + " still während PTT: zurück auf Empfang");
            engine_.releaseAll();
            return;
        }
        link->write(console::request(0x00, 1, {0, 0, 0x5a}));
    }
}

#else // STYXMTR_NO_HIDAPI

void Console::scan() {
    if (problem_.isEmpty()) {
        problem_ = QCoreApplication::translate("styxmtr::app::Console",
                                               "Diese Fassung ist ohne Konsole gebaut (libudev-dev fehlte).");
        Q_EMIT changed();
    }
}
void Console::open(console::Device, const std::vector<QString>&, const std::vector<int>&) {}
void Console::report(Link*, const console::Report&, Clock::time_point) {}
void Console::ready(Link*, const console::Setup&) {}
void Console::gone(Link*) {}
void Console::closeAll(bool) {
    engine_.releaseAll();
}
void Console::watch() {}
void Console::sendImages() {}

#endif

void Console::refresh() {
    if (page_ > pagesOffered()) {
        page_ = pagesOffered();
        Q_EMIT pageChanged();
    }
    const std::array<console::Face, console::kKeyCount> now = faces();
    bool changed = false;
    for (int key = 0; key < console::kKeyCount; ++key) {
        const console::Face& face = now[std::size_t(key)];
        if (shown_[std::size_t(key)] == face) {
            continue;
        }
        std::vector<std::uint8_t> jpeg = render(face);
        if (jpeg.empty() && !jpegBroken_) {
            jpegBroken_ = true;
            log::warning(kLog, "Tastenbild: Qt schreibt kein JPEG (Bildformat-Plugin fehlt?)");
        }
        shown_[std::size_t(key)] = face;
        jpeg_[std::size_t(key)] = std::move(jpeg);
        changed = true;
    }
    if (changed) {
        Q_EMIT keysChanged();
    }
    sendImages();
}

void Console::save() {
    QSettings().setValue(kBindingsKey,
                         QString::fromUtf8(QJsonDocument(toJson(engine_.bindings())).toJson(QJsonDocument::Compact)));
}

void Console::load() {
    const QSettings settings;
    if (!settings.contains(kBindingsKey)) {
        engine_.setBindings(defaultBindings());
        return;
    }
    engine_.setBindings(
        fromJson(QJsonDocument::fromJson(settings.value(kBindingsKey).toString().toUtf8()).array(), kMaxPages));
}

} // namespace styxmtr::app
