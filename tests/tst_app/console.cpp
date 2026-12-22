// tst_app: MX Console and the shared rig.
#include "tst_app.h"

namespace {

// A stub of the console for console::setUp: answers like the Keypad and Dialpad did on
// the Pi and records every call.
struct FakeHidpp {
    app::console::Device device;
    std::vector<std::string> calls;
    std::optional<app::console::Params> operator()(std::uint8_t f, std::uint8_t fn,
                                                   const std::vector<std::uint8_t>& p) {
        using app::console::Params;
        std::string line = std::to_string(f) + "/" + std::to_string(fn);
        for (std::uint8_t b : p) {
            line += " " + std::to_string(b);
        }
        calls.push_back(line);
        const bool keypad = device == app::console::Device::Keypad;
        const std::uint8_t reprog = keypad ? 0x0b : 0x0a;
        Params r{};
        if (f == 0 && fn == 0) { // getFeature
            const int id = (p[0] << 8) | p[1];
            r[0] = id == 0x1b04 ? reprog : id == 0x4610 && !keypad ? 0x0d : 0;
            return r;
        }
        if (f == reprog && fn == 0) {
            r[0] = keypad ? 2 : 4;
            return r;
        }
        if (f == reprog && fn == 1) {
            const std::uint16_t cids[] = {0x01a1, 0x01a2, 0x0053, 0x0056, 0x0059, 0x005a};
            const std::uint16_t cid = cids[(keypad ? 0 : 2) + p[0]];
            r = {std::uint8_t(cid >> 8), std::uint8_t(cid & 0xff), 0, 0, 0x31, 0, 1, 1};
            return r;
        }
        if (f == 0x0d && fn == 0) {
            r[0] = 2; // two encoders
            return r;
        }
        return r; // setting: echo is enough
    }
};

app::console::Report hex(const char* text) {
    app::console::Report out;
    for (const QByteArray& part : QByteArray(text).split(' ')) {
        out.push_back(std::uint8_t(part.toUInt(nullptr, 16)));
    }
    return out;
}

} // namespace

// On connecting StyXmtr looks up the features, diverts all divertable buttons and both
// encoders, and restores them on closing.
void TstApp::consoleSetsUpLikeTheDevice() {
    using namespace app::console;
    FakeHidpp dialpad{Device::Dialpad, {}};
    const std::optional<Setup> d = setUp(Device::Dialpad, std::ref(dialpad));
    QVERIFY(d);
    QCOMPARE(int(d->reprog), 0x0a);
    QCOMPARE(int(d->multiRoller), 0x0d);
    QCOMPARE(d->rollers, 2);
    QCOMPARE(d->cids, (std::vector<std::uint16_t>{0x53, 0x56, 0x59, 0x5a}));
    const auto has = [](const std::vector<std::string>& calls, const std::string& line) {
        return std::find(calls.begin(), calls.end(), line) != calls.end();
    };
    QVERIFY(has(dialpad.calls, "10/3 0 83 3"));  // button 0x53 diverted
    QVERIFY(has(dialpad.calls, "13/3 0 1"));     // roller 0 diverted
    QVERIFY(has(dialpad.calls, "13/3 1 1"));     // large knob diverted
    dialpad.calls.clear();
    restore(*d, std::ref(dialpad));
    QVERIFY(has(dialpad.calls, "10/3 0 90 2"));
    QVERIFY(has(dialpad.calls, "13/3 1 0"));

    FakeHidpp keypad{Device::Keypad, {}};
    const std::optional<Setup> k = setUp(Device::Keypad, std::ref(keypad));
    QVERIFY(k);
    QCOMPARE(int(k->reprog), 0x0b);
    QCOMPARE(int(k->multiRoller), 0);
    QCOMPARE(k->cids, (std::vector<std::uint16_t>{0x01a1, 0x01a2}));
    QVERIFY(has(keypad.calls, "11/3 1 161 3"));

    // If the device does not answer, there is nothing to set.
    QVERIFY(!setUp(Device::Keypad, [](std::uint8_t, std::uint8_t, const std::vector<std::uint8_t>&) {
        return std::optional<Params>();
    }));

    // Call and answer in the device's format.
    QCOMPARE(request(0x0d, 3, {1, 1}), hex("11 ff 0d 3a 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00"));
    const std::optional<Reply> ok = replyOf(hex("11 ff 0d 3a 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00"));
    QVERIFY(ok && !ok->error && ok->feature == 0x0d && ok->function == 3 && ok->params[1] == 1);
    const std::optional<Reply> refused = replyOf(hex("11 ff ff 0d 3a 02 00 00 00 00 00 00 00 00 00 00 00 00 00 00"));
    QVERIFY(refused && refused->error && refused->feature == 0x0d && refused->function == 3);
    // Foreign answers (Logitech software with its own ID) are not ours.
    QVERIFY(!replyOf(hex("11 ff 0d 3b 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00")));
}

// Reports as they were recorded on the Pi.
void TstApp::consoleReadsRecordedReports() {
    using namespace app::console;
    Setup keypadSetup;
    keypadSetup.reprog = 0x0b;
    keypadSetup.cids = {0x01a1, 0x01a2};
    Parser keypad(Device::Keypad);
    keypad.setSetup(keypadSetup);
    std::vector<Event> e = keypad.feed(hex("13 ff 02 00 ca 01 02 00 00 00 00 00 00 00 00 00 00 00 00 00"));
    QCOMPARE(e.size(), std::size_t(1));
    QCOMPARE(e[0].element, kKey1 + 1);
    QVERIFY(e[0].pressed);
    // A second button added, then both released.
    e = keypad.feed(hex("13 ff 02 00 cb 01 02 05 00 00 00 00 00 00 00 00 00 00 00 00"));
    QCOMPARE(e.size(), std::size_t(1));
    QCOMPARE(e[0].element, kKey1 + 4);
    e = keypad.feed(hex("13 ff 02 00 cc 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00"));
    QCOMPARE(e.size(), std::size_t(2));
    QVERIFY(!e[0].pressed && !e[1].pressed);
    // Page button right (diverted), then released.
    e = keypad.feed(hex("11 ff 0b 00 01 a2 00 00 00 00 00 00 00 00 00 00 00 00 00 00"));
    QCOMPARE(e.size(), std::size_t(1));
    QCOMPARE(e[0].element, kPageRight);
    QVERIFY(e[0].pressed);
    e = keypad.feed(hex("11 ff 0b 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"));
    QCOMPARE(e.size(), std::size_t(1));
    QVERIFY(!e[0].pressed);
    // The acknowledgement of a button image and own answers are not events.
    QVERIFY(keypad.feed(hex("13 ff 02 2b c1 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00")).empty());
    QVERIFY(keypad.feed(hex("11 ff 0b 3a 01 a1 03 00 00 00 00 00 00 00 00 00 00 00 00 00")).empty());
    // Button held, device gone: release.
    keypad.feed(hex("13 ff 02 00 cd 01 09 00 00 00 00 00 00 00 00 00 00 00 00 00"));
    e = keypad.releaseAll();
    QCOMPARE(e.size(), std::size_t(1));
    QCOMPARE(e[0].element, kKey1 + 8);
    QVERIFY(!e[0].pressed);

    Setup dialSetup;
    dialSetup.reprog = 0x0a;
    dialSetup.multiRoller = 0x0d;
    dialSetup.rollers = 2;
    dialSetup.cids = {0x53, 0x56, 0x59, 0x5a};
    Parser dialpad(Device::Dialpad);
    dialpad.setSetup(dialSetup);
    e = dialpad.feed(hex("11 ff 0d 00 01 02 00 07 3c 0d 00 00 00 00 00 00 00 00 00 00"));
    QCOMPARE(e.size(), std::size_t(1));
    QCOMPARE(e[0].element, kKnob);
    QCOMPARE(e[0].delta, 2);
    QCOMPARE(e[0].deviceMs, std::uint32_t(0x073c0d));
    e = dialpad.feed(hex("11 ff 0d 00 00 ff 00 07 38 b3 00 00 00 00 00 00 00 00 00 00"));
    QCOMPARE(e.size(), std::size_t(1));
    QCOMPARE(e[0].element, kRoller);
    QCOMPARE(e[0].delta, -1);
    e = dialpad.feed(hex("11 ff 0a 00 00 59 00 00 00 00 00 00 00 00 00 00 00 00 00 00"));
    QCOMPARE(e.size(), std::size_t(1));
    QCOMPARE(e[0].element, kDialKey1 + 2);
    QVERIFY(e[0].pressed);
    // A mouse report (not diverted) is not an event.
    QVERIFY(dialpad.feed(hex("02 00 00 00 00 00 00 01")).empty());
    QVERIFY(isEncoder(kKnob) && !isEncoder(kDialKey1));
    QCOMPARE(QString::fromStdString(elementName(kKey1 + 2)), QStringLiteral("Bildtaste 3"));
}

// Events of the console go through the same engine as MIDI.
void TstApp::consoleDrivesTheEngine() {
    using namespace app::console;
    for (const app::midi::Binding& b : app::Console::defaultBindings()) {
        const app::midi::Function* f = app::midi::findFunction(b.function);
        QVERIFY2(f != nullptr && app::midi::fits(*f, b.mode), b.function.c_str());
    }
    ControlPort rig;
    rig.freqHz = 145'000'000;
    rig.values = {{"radio/step", 100}};
    app::Console console(rig);
    QVERIFY(!console.enabled()); // STYXMTR_NO_CONSOLE in the test
    // Large knob: VFO-DYN as in the plugin, slowly 1 Hz per notch (2 counts).
    console.deliver({kKnob, false, 2, 0});
    QCOMPARE(rig.freqHz, std::int64_t(145'000'001));
    // Image button 9 (by default volume +5 %).
    console.deliver({kKey1 + 8, true, 0, 0});
    console.deliver({kKey1 + 8, false, 0, 0});
    QVERIFY(std::find(rig.acted.begin(), rig.acted.end(), "af_up") != rig.acted.end());
    QVERIFY(console.lastEvent().contains(QStringLiteral("losgelassen")));
    // PTT on a button: transmits while held, device gone -> receive.
    console.engine().bind({"ptt_hold", {app::midi::Kind::Console, 1, kDialKey1}, app::midi::Mode::Button});
    console.deliver({kDialKey1, true, 0, 0});
    QVERIFY(rig.tx);
    console.lost(Device::Dialpad);
    QVERIFY(!rig.tx);
    // Learning: the next button is bound without triggering anything. The page buttons
    // belong to the console and are not learned.
    console.engine().learn("op:BAND_UP");
    console.deliver({kPageLeft, true, 0, 0});
    console.deliver({kPageLeft, false, 0, 0});
    QVERIFY(console.engine().learning());
    console.deliver({kDialKey1 + 1, true, 0, 0});
    QVERIFY(!console.engine().learning());
    const auto& bindings = console.engine().bindings();
    QVERIFY(std::any_of(bindings.begin(), bindings.end(), [](const app::midi::Binding& b) {
        return b.function == "op:BAND_UP" && b.element.number == kDialKey1 + 1 && b.element.channel == 1 &&
               b.mode == app::midi::Mode::Button;
    }));
    QVERIFY(std::find(rig.acted.begin(), rig.acted.end(), "band_up") == rig.acted.end());
}

// Pages, page buttons and what is shown on the image buttons.
void TstApp::consoleShowsPagesAndFaces() {
    using namespace app::console;
    using app::midi::Binding;
    using app::midi::Kind;
    using app::midi::Mode;
    QSettings().remove(QStringLiteral("console")); // factory bindings
    ControlPort rig;
    rig.freqHz = 145'000'000;
    rig.values = {{"radio/step", 100},
                  {"rx/nr_on", false},
                  {"vfo/vfo", QStringLiteral("VFOA")},
                  {"rx/af_gain", 80},
                  {"memory/active", 2},
                  {"radio/mode", QStringLiteral("USB")},
                  {"memory/slots", QStringLiteral("2:145500000:FM 3:432100000:USB")}};
    app::Console console(rig);
    QCOMPARE(console.page(), 1);
    QCOMPARE(console.pageCount(), 2); // two pages by default

    // Page 1: image button 4 is NR, off; orange after the press.
    std::array<Face, kKeyCount> f = console.faces();
    QCOMPARE(QString::fromStdString(f[3].label), QStringLiteral("NR"));
    QVERIFY(f[3].tone == Tone::Off);
    QCOMPARE(QString::fromStdString(f[3].page), QStringLiteral("1/2"));
    rig.values["rx/nr_on"] = true;
    QVERIFY(console.faces()[3].tone == Tone::On);
    // Memory 2 is occupied and applies: Memory / M2 / frequency, orange; memory 1 free:
    // Memory / M1 without frequency.
    QCOMPARE(QString::fromStdString(f[1].title), QStringLiteral("Memory"));
    QCOMPARE(QString::fromStdString(f[1].label), QStringLiteral("M2"));
    QVERIFY(QString::fromStdString(f[1].value).startsWith(QStringLiteral("145")));
    QVERIFY(f[1].tone == Tone::On);
    QCOMPARE(QString::fromStdString(f[0].title), QStringLiteral("Memory"));
    QCOMPARE(QString::fromStdString(f[0].label), QStringLiteral("M1"));
    QVERIFY(f[0].value.empty());
    QVERIFY(f[0].tone == Tone::Off);
    QCOMPARE(secondsText(4.24, ','), std::string("4,2 s"));
    QCOMPARE(secondsText(12.96, '.'), std::string("13.0 s"));
    // Voice keyer: Voice Keyer / M3 / length; an empty memory without length.
    {
        QVariantList slots;
        slots.append(QVariantMap{
            {QStringLiteral("slot"), 3}, {QStringLiteral("filled"), true}, {QStringLiteral("seconds"), 4.24}});
        slots.append(QVariantMap{
            {QStringLiteral("slot"), 4}, {QStringLiteral("filled"), false}, {QStringLiteral("seconds"), 0.0}});
        rig.values["keyer/slots"] = slots;
        app::midi::Engine& engine = console.engine();
        const Binding three{"voice:3", {Kind::Console, 1, kKey1}, Mode::Button};
        const Binding four{"voice:4", {Kind::Console, 1, kKey1}, Mode::Button};
        const Face vk = faceOf(engine, rig, &three);
        QCOMPARE(QString::fromStdString(vk.title), QStringLiteral("Voice Keyer"));
        QCOMPARE(QString::fromStdString(vk.label), QStringLiteral("M3"));
        QVERIFY(QString::fromStdString(vk.value).startsWith(QStringLiteral("4")));
        QVERIFY(QString::fromStdString(vk.value).endsWith(QStringLiteral(" s")));
        QVERIFY(faceOf(engine, rig, &four).value.empty());
        // Memory receiver: name, frequency, orange while it is on; the audio
        // button likewise while its audio is held.
        {
            const Binding mr{"mr:2", {Kind::Console, 1, kKey1}, Mode::Button};
            const Binding audio{"mr_audio:2", {Kind::Console, 1, kKey1}, Mode::Button};
            const Binding recall{"mr_recall:2", {Kind::Console, 1, kKey1}, Mode::Button};
            QVERIFY(faceOf(engine, rig, &mr).value.empty());
            QVERIFY(faceOf(engine, rig, &mr).tone == Tone::Off);
            QVariantMap receiver{{QStringLiteral("hz"), 145500000.0}, {QStringLiteral("on"), true}};
            rig.values["mr/2"] = receiver;
            const Face on = faceOf(engine, rig, &mr);
            QCOMPARE(QString::fromStdString(on.title), QStringLiteral("Memory RX"));
            QCOMPARE(QString::fromStdString(on.label), QStringLiteral("MR2"));
            QCOMPARE(QString::fromStdString(on.value), QStringLiteral("145.500"));
            QVERIFY(on.tone == Tone::On);
            QVERIFY(faceOf(engine, rig, &audio).tone == Tone::Off);
            QCOMPARE(QString::fromStdString(faceOf(engine, rig, &audio).value), QStringLiteral("OFF"));
            receiver.insert(QStringLiteral("held"), true);
            rig.values["mr/2"] = receiver;
            const Face held = faceOf(engine, rig, &audio);
            QCOMPARE(QString::fromStdString(held.title), QStringLiteral("Audio"));
            QCOMPARE(QString::fromStdString(held.label), QStringLiteral("MR2"));
            QCOMPARE(QString::fromStdString(held.value), QStringLiteral("ON"));
            QVERIFY(held.tone == Tone::On);
            QCOMPARE(QString::fromStdString(faceOf(engine, rig, &recall).value), QStringLiteral("145.500"));
            if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
                const Binding decode{"switch:QTOC_DECODE", {Kind::Console, 1, kKey1}, Mode::Button};
                for (const auto& [name, shot] :
                     {std::pair{"console_mr.jpg", on}, std::pair{"console_mr_held.jpg", held},
                      std::pair{"console_mr_recall.jpg", faceOf(engine, rig, &recall)},
                      std::pair{"console_qtoc_decode.jpg", faceOf(engine, rig, &decode)}}) {
                    const std::vector<std::uint8_t> jpg = app::Console::render(shot);
                    QFile out(shots + QStringLiteral("/") + QString::fromLatin1(name));
                    if (out.open(QIODevice::WriteOnly)) {
                        out.write(reinterpret_cast<const char*>(jpg.data()), qint64(jpg.size()));
                    }
                }
            }
        }
        // Date, UTC and local time: English, without device.
        {
            const Binding date{"op:CLOCK_DATE", {Kind::Console, 1, kKey1}, Mode::Button};
            const Binding utc{"op:CLOCK_UTC", {Kind::Console, 1, kKey1}, Mode::Button};
            const Binding local{"op:CLOCK_LOCAL", {Kind::Console, 1, kKey1}, Mode::Button};
            const QDateTime now = QDateTime::currentDateTimeUtc();
            const Face d = faceOf(engine, rig, &date);
            QCOMPARE(QString::fromStdString(d.title), QStringLiteral("Date"));
            QCOMPARE(QString::fromStdString(d.label), QLocale::c().toString(now.date(), QStringLiteral("d MMM")));
            QVERIFY(QString::fromStdString(d.value).endsWith(QString::number(now.date().year())));
            const Face u = faceOf(engine, rig, &utc);
            QCOMPARE(QString::fromStdString(u.title), QStringLiteral("UTC"));
            QVERIFY(QRegularExpression(QStringLiteral("^\\d\\d:\\d\\d$"))
                        .match(QString::fromStdString(u.label))
                        .hasMatch());
            QCOMPARE(QString::fromStdString(faceOf(engine, rig, &local).title), QStringLiteral("Local"));
            QVERIFY(u.tone == Tone::Off);
        }
        const std::vector<std::uint8_t> drawn = app::Console::render(vk);
        QVERIFY(drawn.size() > 100 && drawn.size() <= kImageReportLength - 20);
        if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
            for (const auto& [name, shot] :
                 {std::pair{"console_voice.jpg", vk}, std::pair{"console_memory.jpg", f[1]}}) {
                const std::vector<std::uint8_t> jpg = app::Console::render(shot);
                QFile out(shots + QStringLiteral("/") + QString::fromLatin1(name));
                if (out.open(QIODevice::WriteOnly)) {
                    out.write(reinterpret_cast<const char*>(jpg.data()), qint64(jpg.size()));
                }
            }
        }
    }
    QCOMPARE(QString::fromStdString(f[4].value), QStringLiteral("A")); // A / B
    QCOMPARE(QString::fromStdString(f[8].value), QStringLiteral("80 %"));
    QCOMPARE(memoryMHz(145'500'000, ','), std::string("145,500"));
    QCOMPARE(memoryHz("2:145500000:FM 3:432100000:USB", 3), 432'100'000LL);
    QCOMPARE(memoryHz("0", 1), 0LL);

    // Paging: right to page 2 and around again to 1, left from 1 to 2.
    console.deliver({kPageRight, true, 0, 0});
    console.deliver({kPageRight, false, 0, 0});
    QCOMPARE(console.page(), 2);
    f = console.faces();
    QCOMPARE(QString::fromStdString(f[0].label), QStringLiteral("Mode"));
    QCOMPARE(QString::fromStdString(f[0].value), QStringLiteral("USB"));
    QCOMPARE(QString::fromStdString(f[0].page), QStringLiteral("2/2"));
    QCOMPARE(QString::fromStdString(f[7].label), QStringLiteral("VFO 100 Hz"));
    QVERIFY(f[7].tone == Tone::On); // the VFO step is 100 Hz
    console.deliver({kPageRight, true, 0, 0});
    QCOMPARE(console.page(), 1);
    console.deliver({kPageLeft, true, 0, 0});
    QCOMPARE(console.page(), 2);
    QVERIFY(console.lastEvent().contains(QStringLiteral("Seite 2")));

    // A button on page 2 does what lies there: step 1 kHz.
    console.deliver({kKey1 + 8, true, 0, 0});
    console.deliver({kKey1 + 8, false, 0, 0});
    QCOMPARE(rig.values["radio/step"].toInt(), 1000);
    // Pressed on page 2, paged, released: counts for page 2.
    console.engine().bind({"ptt_hold", {Kind::Console, 2, kKey1 + 5}, Mode::Button});
    console.deliver({kKey1 + 5, true, 0, 0});
    QVERIFY(rig.tx);
    QVERIFY(console.faces()[5].tone == Tone::OnAir);
    QCOMPARE(QString::fromStdString(console.faces()[5].label), QStringLiteral("TX"));
    console.deliver({kPageRight, true, 0, 0});
    QCOMPARE(console.page(), 1);
    console.deliver({kKey1 + 5, false, 0, 0});
    QVERIFY(!rig.tx);
    // The Dialpad buttons apply on every page.
    console.deliver({kDialKey1 + 1, true, 0, 0}); // VFO STEP UP
    console.deliver({kDialKey1 + 1, false, 0, 0});
    QCOMPARE(rig.values["radio/step"].toInt(), 10000);

    // While learning there is one more empty page; what is learned there lies on it.
    console.engine().learn("switch:NR");
    QCOMPARE(console.pageCount(), 3);
    console.deliver({kPageLeft, true, 0, 0});
    QCOMPARE(console.page(), 3);
    QVERIFY(console.faces()[0].tone == Tone::Empty);
    console.deliver({kKey1, true, 0, 0});
    console.deliver({kKey1, false, 0, 0});
    QVERIFY(!console.engine().learning());
    QCOMPARE(console.pageCount(), 3);
    QCOMPARE(QString::fromStdString(console.faces()[0].label), QStringLiteral("NR"));
    {
        // Remembered with the page: a new StyXmtr has the third page again.
        app::Console again(rig);
        QCOMPARE(again.pageCount(), 3);
    }

    // No radio: grey, but labelled.
    rig.connected = false;
    QVERIFY(console.faces()[0].tone == Tone::Offline);

    // Drawn: a JPEG that fits into one packet; the packets as measured on the Pi.
    Face face{"VFO STEP DOWN", "100 Hz", Tone::On, "1/2", {}};
    const std::vector<std::uint8_t> jpeg = app::Console::render(face);
    QVERIFY(jpeg.size() > 100);
    QVERIFY(jpeg.size() <= kImageReportLength - 20);
    QCOMPARE(int(jpeg[0]), 0xff);
    QCOMPARE(int(jpeg[1]), 0xd8);
    const QImage back = QImage::fromData(jpeg.data(), int(jpeg.size()), "JPG");
    QCOMPARE(back.size(), QSize(kImageSize, kImageSize));
    if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
        // For comparing the JPEG encoding between the systems.
        QFile out(shots + QStringLiteral("/console_key.jpg"));
        if (out.open(QIODevice::WriteOnly)) {
            out.write(reinterpret_cast<const char*>(jpeg.data()), qint64(jpeg.size()));
        }
    }
    std::vector<Report> packets = imagePackets(4, jpeg);
    QCOMPARE(packets.size(), std::size_t(1));
    QCOMPARE(packets[0].size(), kImageReportLength);
    const Report& head = packets[0];
    QCOMPARE(int(head[0]), 0x14);
    QCOMPARE(int(head[3]), 0x2b);
    QCOMPARE(int(head[4]), 0xe1); // first and last packet, number 1
    QCOMPARE((head[9] << 8) | head[10], 23 + 158);  // centre: column 1
    QCOMPARE((head[11] << 8) | head[12], 6 + 158);  // row 1
    QCOMPARE((head[13] << 8) | head[14], kImageSize);
    QCOMPARE(std::size_t((head[18] << 8) | head[19]), jpeg.size());
    QCOMPARE(int(head[20]), 0xff);
    // A large image goes in several packets.
    packets = imagePackets(8, std::vector<std::uint8_t>(9000, 0x55));
    QCOMPARE(packets.size(), std::size_t(3));
    QCOMPARE(int(packets[0][4]), 0xa1);
    QCOMPARE(int(packets[1][4]), 0x22);
    QCOMPARE(int(packets[2][4]), 0x63);
    QSettings().remove(QStringLiteral("console"));
}

// Tab "Konsole" - bind by click, learning, templates.
void TstApp::consoleAssignsLearnsAndKeepsTemplates() {
    using namespace app::console;
    QSettings().remove(QStringLiteral("console"));
    ControlPort rig;
    rig.freqHz = 145'000'000;
    rig.values = {{"radio/step", 100}};
    app::Console console(rig);
    QSignalSpy keysChanged(&console, &app::Console::keysChanged);
    QCOMPARE(console.templates().first(), app::Console::factoryTemplate());

    // The image buttons carry the same images as on the device, as a data: URL.
    QVariantList keys = console.keys();
    QCOMPARE(keys.size(), kKeyCount);
    QVERIFY(keys[0]
                .toMap()
                .value(QStringLiteral("image"))
                .toString()
                .startsWith(QStringLiteral("data:image/jpeg;base64,")));
    QCOMPARE(keys[3].toMap().value(QStringLiteral("function")).toString(), QStringLiteral("switch:NR"));
    QCOMPARE(console.dial().size(), 6);
    QCOMPARE(console.dial()[0].toMap().value(QStringLiteral("function")).toString(), QStringLiteral("vfo_dyn"));
    // Only what the console can operate: no pure sliders.
    for (const QVariant& f : console.functions()) {
        const QVariantMap row = f.toMap();
        QVERIFY(row.value(QStringLiteral("button")).toBool() || row.value(QStringLiteral("relative")).toBool());
    }

    // By click: image button 1 gets Band up, the roller RIT; a button function does not fit
    // on the knob, a page button cannot be bound.
    QVERIFY(console.assign(kKey1, QStringLiteral("op:BAND_UP")));
    QCOMPARE(console.keys()[0].toMap().value(QStringLiteral("function")).toString(), QStringLiteral("op:BAND_UP"));
    QVERIFY(keysChanged.count() > 0);
    QVERIFY(console.assign(kRoller, QStringLiteral("offset:RIT")));
    QVERIFY(!console.assign(kKnob, QStringLiteral("switch:NR")));
    QVERIFY(!console.assign(kPageLeft, QStringLiteral("switch:NR")));
    console.deliver({kKey1, true, 0, 0});
    console.deliver({kKey1, false, 0, 0});
    QVERIFY(std::find(rig.acted.begin(), rig.acted.end(), "band_up") != rig.acted.end());
    // Long press: memory button 1 stores instead of recalling.
    rig.acted.clear();
    QSignalSpy touched(&console, &app::Console::touched);
    console.deliver({kKey1 + 2, true, 0, 0});
    // The image in the tab learns what was pressed on the device.
    QCOMPARE(touched.count(), 1);
    QCOMPARE(touched.first().first().toInt(), kKey1 + 2);
    QTest::qWait(700);
    console.deliver({kKey1 + 2, false, 0, 0});
    QCOMPARE(rig.acted, std::vector<std::string>{"memory_store 3"});
    // Memory receiver: short switches it, long stores the VFO in it.
    QVERIFY(!console.assign(kKey1 + 7, QStringLiteral("mr_store:2"))); // no function of its own any more
    QVERIFY(console.assign(kKey1 + 7, QStringLiteral("mr:2")));
    rig.acted.clear();
    const auto mrAt = app::midi::Clock::now();
    console.deliver({kKey1 + 7, true, 0, 0}, mrAt);
    console.deliver({kKey1 + 7, false, 0, 0}, mrAt + std::chrono::milliseconds(100));
    console.deliver({kKey1 + 7, true, 0, 0}, mrAt + std::chrono::milliseconds(1000));
    console.deliver({kKey1 + 7, false, 0, 0}, mrAt + std::chrono::milliseconds(1800));
    QCOMPARE(rig.acted, (std::vector<std::string>{"mr_toggle 2", "mr_store 2"}));
    // RIT: short toggles, long sets the offset to 0 and leaves the switch.
    QVERIFY(console.assign(kKey1 + 7, QStringLiteral("switch:RIT")));
    rig.values["vfo/rit"] = false;
    rig.values["vfo/rit_offset"] = 120;
    const auto ritAt = app::midi::Clock::now();
    console.deliver({kKey1 + 7, true, 0, 0}, ritAt);
    console.deliver({kKey1 + 7, false, 0, 0}, ritAt + std::chrono::milliseconds(100));
    QCOMPARE(rig.values["vfo/rit"].toBool(), true);
    QCOMPARE(rig.values["vfo/rit_offset"].toInt(), 120);
    console.deliver({kKey1 + 7, true, 0, 0}, ritAt + std::chrono::milliseconds(1000));
    console.deliver({kKey1 + 7, false, 0, 0}, ritAt + std::chrono::milliseconds(1800));
    QCOMPARE(rig.values["vfo/rit"].toBool(), true);
    QCOMPARE(rig.values["vfo/rit_offset"].toInt(), 0);
    rig.acted.clear();
    // Even if both are processed at the same time: the arrival time counts.
    rig.acted.clear();
    const auto pressedAt = app::midi::Clock::now();
    console.deliver({kKey1 + 2, true, 0, 0}, pressedAt);
    console.deliver({kKey1 + 2, false, 0, 0}, pressedAt + std::chrono::milliseconds(800));
    QCOMPARE(rig.acted, std::vector<std::string>{"memory_store 3"});
    // Clear.
    QVERIFY(console.assign(kKey1 + 8, QString()));
    QVERIFY(console.keys()[8].toMap().value(QStringLiteral("function")).toString().isEmpty());

    // A new page: the tab offers an empty one, binding something there yields page 3.
    QCOMPARE(console.pagesOffered(), 3);
    console.setPage(3);
    QCOMPARE(console.page(), 3);
    QVERIFY(console.keys()[0].toMap().value(QStringLiteral("function")).toString().isEmpty());
    QVERIFY(console.assign(kKey1 + 4, QStringLiteral("mode:CW")));
    QCOMPARE(console.pageCount(), 3);
    QCOMPARE(console.pagesOffered(), 4);
    console.setPage(9);
    QCOMPARE(console.page(), 4);

    // Learning: a knob does not become a button; the matching button does.
    console.setPage(1);
    console.learn(QStringLiteral("op:XCHG"));
    QCOMPARE(console.learning(), QStringLiteral("op:XCHG"));
    console.deliver({kKnob, false, 3, 0});
    QVERIFY(!console.learning().isEmpty());
    QVERIFY(console.lastEvent().contains(QStringLiteral("passt nicht")));
    console.deliver({kKey1 + 1, true, 0, 0});
    QVERIFY(console.learning().isEmpty());
    QCOMPARE(console.keys()[1].toMap().value(QStringLiteral("function")).toString(), QStringLiteral("op:XCHG"));
    console.learn(QStringLiteral("switch:NR"));
    console.cancelLearn();
    QVERIFY(console.learning().isEmpty());

    // Store an own template, back to factory, fetch the own one again.
    QVERIFY(console.saveTemplate(QString()).size() > 0);
    QVERIFY(console.saveTemplate(app::Console::factoryTemplate()).size() > 0);
    QCOMPARE(console.saveTemplate(QStringLiteral("Mein Pult")), QString());
    QVERIFY(console.templates().contains(QStringLiteral("Mein Pult")));
    QCOMPARE(console.templateName(), QStringLiteral("Mein Pult"));
    QVERIFY(console.applyTemplate(app::Console::factoryTemplate()));
    QCOMPARE(console.keys()[0].toMap().value(QStringLiteral("function")).toString(), QStringLiteral("memory:1"));
    QCOMPARE(console.pageCount(), 2);
    QVERIFY(console.applyTemplate(QStringLiteral("Mein Pult")));
    QCOMPARE(console.pageCount(), 3);
    QCOMPARE(console.keys()[1].toMap().value(QStringLiteral("function")).toString(), QStringLiteral("op:XCHG"));
    QVERIFY(!console.applyTemplate(QStringLiteral("gibt es nicht")));
    // Assigning leaves the selected template in place (it used to jump to "ab Werk").
    QVERIFY(console.assign(kKey1 + 2, QStringLiteral("op:XCHG")));
    QCOMPARE(console.templateName(), QStringLiteral("Mein Pult"));
    {
        // A new StyXmtr knows the template and the binding.
        app::Console again(rig);
        QVERIFY(again.templates().contains(QStringLiteral("Mein Pult")));
        QCOMPARE(again.templateName(), QStringLiteral("Mein Pult"));
        QCOMPARE(again.pageCount(), 3);
    }
    QFile::remove(QDir(app::Console::templateFolder()).filePath(QStringLiteral("Mein_Pult.json")));
    QSettings().remove(QStringLiteral("console"));
}

// VFO-DYN on the large knob as in the Logitech plugin 0.48.
void TstApp::consoleVfoDynLikePlugin() {
    using app::midi::DynSelector;
    using namespace std::chrono_literals;
    // The plugin's table.
    QCOMPARE(DynSelector::stepFor(0), 1);
    QCOMPARE(DynSelector::stepFor(25), 2);
    QCOMPARE(DynSelector::stepFor(49), 10);
    QCOMPARE(DynSelector::stepFor(100), 250);
    QCOMPARE(DynSelector::stepFor(300), 1000);

    // Two counts per notch, the remainder waits; a change of direction discards it.
    DynSelector d;
    QCOMPARE(d.detents(1), 0);
    QCOMPARE(d.detents(1), 1);
    QCOMPARE(d.detents(3), 1);
    QCOMPARE(d.detents(-1), 0);
    QCOMPARE(d.detents(-3), -2);

    // Slow (1 count per 100 ms = 10/s): 1 Hz.
    DynSelector slow;
    auto t = DynSelector::Clock::time_point{} + 10s;
    for (int i = 0; i < 10; ++i) {
        QCOMPARE(slow.next(1, t), 1);
        t += 100ms;
    }
    // Fast (6 counts per 20 ms = 300/s): up to 1 kHz.
    DynSelector fast;
    t = DynSelector::Clock::time_point{} + 10s;
    int step = 0;
    for (int i = 0; i < 40; ++i) {
        step = fast.next(6, t);
        t += 20ms;
    }
    QCOMPARE(step, 1000);
    // Turning back: immediately 1 Hz.
    QCOMPARE(fast.next(-1, t), 1);
    for (int i = 0; i < 40; ++i) {
        step = fast.next(-6, t);
        t += 20ms;
    }
    QCOMPARE(step, 1000);
    // Released: 200 ms nothing, then one step every 300 ms down to 1 Hz.
    QVERIFY(!fast.fall(t + 100ms));
    QVERIFY(fast.gesture().empty());
    int falls = 0;
    for (auto at = t + 200ms; at < t + 5s && fast.active(); at += 20ms) {
        if (fast.fall(at)) {
            ++falls;
        }
    }
    QCOMPARE(fast.stepHz(), 1);
    QVERIFY(falls >= 2);
    const std::string line = fast.gesture();
    QVERIFY2(line.find("VFO-DYN:") == 0 && line.find("Schritt bis 1000 Hz") != std::string::npos, line.c_str());

    // On the device: 300 counts/s tune with 1 kHz per notch.
    ControlPort rig;
    rig.freqHz = 145'000'000;
    rig.values = {{"radio/step", 100}};
    app::midi::Engine engine(rig);
    engine.setBindings({{"vfo_dyn", {app::midi::Kind::Console, 1, app::console::kKnob}, app::midi::Mode::Delta}});
    std::vector<std::string> lines;
    engine.onLog = [&](const std::string& l) { lines.push_back(l); };
    t = app::midi::Clock::now();
    for (int i = 0; i < 40; ++i) {
        app::midi::Message m;
        m.kind = app::midi::Kind::Console;
        m.channel = 1;
        m.number = app::console::kKnob;
        m.value = 6;
        engine.feed(m, t);
        t += 20ms;
    }
    QCOMPARE(engine.dynStepHz(), 1000);
    QVERIFY(rig.freqHz > 145'000'000 + 50'000);
    for (int i = 0; i < 200; ++i) {
        engine.tick(t);
        t += 20ms;
    }
    QCOMPARE(engine.dynStepHz(), 1);
    QCOMPARE(int(lines.size()), 1);
}

// While Logi Options+ is running, StyXmtr leaves the console alone and takes it over by
// itself as soon as Options+ has ended.
void TstApp::consoleYieldsToOptionsPlus() {
    using namespace std::chrono_literals;
    ControlPort rig;
    app::Console console(rig);
    bool running = false;
    int asked = 0;
    console.setOptionsPlusProbe([&] {
        ++asked;
        return running;
    });
    QSignalSpy changed(&console, &app::Console::changed);
    auto t = app::midi::Clock::now();
    QVERIFY(!console.checkOptionsPlus(t));
    QCOMPARE(asked, 1);
    QCOMPARE(changed.count(), 0);
    // Options+ starts: only noticed at the next check (at most every 2 s).
    running = true;
    QVERIFY(!console.checkOptionsPlus(t + 1s));
    QCOMPARE(asked, 1);
    QVERIFY(console.checkOptionsPlus(t + 2s));
    QVERIFY(console.optionsPlus());
    QCOMPARE(changed.count(), 1);
    QVERIFY(!console.keypad() && !console.dialpad());
    // Options+ ended: StyXmtr may take over again.
    running = false;
    QVERIFY(!console.checkOptionsPlus(t + 4s));
    QVERIFY(!console.optionsPlus());
    QCOMPARE(changed.count(), 2);
    // The real query runs without errors (the result depends on the computer).
    (void)app::optionsPlusRunning();
}

// StyXmtr shares its rig, guests join over the network wire protocol (like LogRunner
// with process = "net"). Everyone sees the waterfall and hears the audio, whoever keys
// last owns PTT, and a guest who leaves takes nothing away from anyone.
void TstApp::sharedRigTakesGuests() {
    // The key lies in the test folder, never with the user's files.
    QTemporaryDir home;
    QVERIFY(home.isValid());
    const QByteArray oldHome = qgetenv("STYXMTR_HOME");
    qputenv("STYXMTR_HOME", home.path().toLocal8Bit());
    quint16 port = 0;
    {
        QTcpServer probe;
        QVERIFY(probe.listen(QHostAddress::LocalHost, 0));
        port = probe.serverPort();
    }
    app::Radio::Options options{true, false, true};
    options.sharePort = port;
    app::Radio radio(synthConfig(), options);
    QSignalSpy sweeps(&radio, &app::Radio::sweep);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(radio.share().value(QStringLiteral("running")).toBool(), 5000);
    QCOMPARE(radio.share().value(QStringLiteral("port")).toInt(), int(port));
    const std::string token = radio.share().value(QStringLiteral("token")).toString().toStdString();
    QVERIFY(token.size() >= 16);
    QVERIFY(QFile::exists(home.filePath(QStringLiteral("StyXmtr/PlutoService/schluessel.txt"))));
    const std::string address = "127.0.0.1:" + std::to_string(port);

    // A wrong key does not get in.
    {
        app::RemoteRig wrong(address, "falsch", wire::Value::map(), [](wire::Value) {}, true);
        QVERIFY_THROWS_EXCEPTION(rig::RigException, wrong.open());
    }

    std::atomic<int> guestSweeps{0};
    std::string stage = "Gast 1";
    try {
        auto guest = std::make_unique<app::RemoteRig>(
            address, token, wire::Value::map(), [&](wire::Value) { ++guestSweeps; }, true);
        guest->open();
        std::atomic<int> secondSweeps{0};
        auto second = std::make_unique<app::RemoteRig>(
            address, token, wire::Value::map(), [&](wire::Value) { ++secondSweeps; }, false);
        stage = "Gast 2";
        second->open();
        stage = "zwei Gaeste";
        QTRY_COMPARE_WITH_TIMEOUT(radio.share().value(QStringLiteral("sessions")).toInt(), 2, 5000);
    // Everyone gets the waterfall - the application too.
        const int before = int(sweeps.count());
        QTRY_VERIFY2_WITH_TIMEOUT(guestSweeps > 5 && secondSweeps > 5,
                                  qPrintable(QStringLiteral("Gast %1, zweiter %2, Anwendung %3 seit %4")
                                                 .arg(guestSweeps.load())
                                                 .arg(secondSweeps.load())
                                                 .arg(sweeps.count())
                                                 .arg(before)),
                                  10000);
        QTRY_VERIFY_WITH_TIMEOUT(sweeps.count() > before + 5, 10000);
    // The audio goes to everyone: the guest hears it, and the speaker keeps playing.
        std::string heard;
        for (int i = 0; i < 20 && heard.size() < 9600; ++i) {
            heard += guest->readAudio(0.1);
        }
        QVERIFY2(heard.size() >= 9600, std::to_string(heard.size()).c_str());
        QVERIFY(radio.audio() != nullptr);
        const auto played = radio.audio()->stats().played;
        QTRY_VERIFY_WITH_TIMEOUT(radio.audio()->stats().played > played + 24'000, 5000);

    // The guest tunes - the application sees it.
        stage = "abstimmen";
        const double dial = qo100::beaconMiddle().downlinkHz + 30'000.0;
        guest->call("set_frequency", {wire::Value::integer(std::int64_t(dial))});
        radio.refresh();
        QCOMPARE(radio.frequencyHz(), dial);

    // The CW key over the network goes across without acknowledgement, together with the
    // send time and network buffer. The service keys later by the buffer: PTT only drops
    // after delay + buffer (0.5 s) + hold time (0.8 s). A refusal (USB) appears only in the
    // service's log.
        stage = "CW-Taste im Netz";
        {
            const auto kw = [] {
                wire::Value map = wire::Value::map();
                map.set("sent_us", wire::Value::integer(std::chrono::duration_cast<std::chrono::microseconds>(
                                                            std::chrono::steady_clock::now().time_since_epoch())
                                                            .count()));
                map.set("buffer_us", wire::Value::integer(500'000));
                return map;
            };
            guest->call("set_frequency", {wire::Value::integer(std::int64_t(145'500'000))});
            guest->call("set_rig_mode", {wire::Value::string("USB")});
            guest->post("cw_key", {wire::Value::boolean(true), wire::Value::number(0.0)}, kw());
            guest->post("cw_key", {wire::Value::boolean(false), wire::Value::number(0.0)}, kw());
            QVERIFY(!guest->call("read_state").get("tx").asBool()); // rejected in USB
            guest->call("set_rig_mode", {wire::Value::string("CW")});
            guest->post("cw_key", {wire::Value::boolean(true), wire::Value::number(0.0)}, kw());
            QTRY_VERIFY_WITH_TIMEOUT(guest->call("read_state").get("tx").asBool(), 3000);
            guest->post("cw_key", {wire::Value::boolean(false), wire::Value::number(0.0)}, kw());
            const auto up = std::chrono::steady_clock::now();
            QTRY_VERIFY_WITH_TIMEOUT(!guest->call("read_state").get("tx").asBool(), 4000);
            const double fell = std::chrono::duration<double>(std::chrono::steady_clock::now() - up).count();
            qInfo("CW im Netz: PTT fiel %.2f s nach dem Loslassen", fell);
            QVERIFY2(fell > 1.2 && fell < 2.5, std::to_string(fell).c_str());
            guest->call("set_rig_mode", {wire::Value::string("USB")});
            guest->call("set_frequency", {wire::Value::integer(std::int64_t(dial))});
        }

    // PTT: whoever keys last owns it.
        stage = "PTT";
        QVERIFY_THROWS_EXCEPTION(rig::RigException, second->call("set_ptt", {wire::Value::boolean(true)}));
        guest->call("set_ptt", {wire::Value::boolean(true)});
        QTRY_VERIFY_WITH_TIMEOUT(guest->call("read_state").get("tx").asBool(), 3000);
        QVERIFY(radio.share().value(QStringLiteral("ptt_owner")).toString() != QStringLiteral("StyXmtr"));
        // Keyed by someone else (like QTOC or a test signal): On Air without the own PTT.
        QTRY_VERIFY_WITH_TIMEOUT(radio.transmit()->onAir(), 3000);
        QVERIFY(!radio.transmit()->ptt());
        radio.transmit()->setPtt(true); // the application takes over
        QCOMPARE(radio.share().value(QStringLiteral("ptt_owner")).toString(), QStringLiteral("StyXmtr"));
        guest->call("set_ptt", {wire::Value::boolean(false)}); // no longer belongs to it: stays
        QVERIFY(guest->call("read_state").get("tx").asBool());
    // The guest leaves while the application transmits: it keeps transmitting.
        guest->close();
        guest.reset();
        QTRY_COMPARE_WITH_TIMEOUT(radio.share().value(QStringLiteral("sessions")).toInt(), 1, 5000);
        QVERIFY(second->call("read_state").get("tx").asBool());
        radio.transmit()->setPtt(false);
        QTRY_VERIFY_WITH_TIMEOUT(!second->call("read_state").get("tx").asBool(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(!radio.transmit()->onAir(), 3000);
        QVERIFY(radio.connected());

    // Sharing off: the remaining guest is disconnected, the application keeps running.
        radio.setShare(false);
        QVERIFY(!radio.share().value(QStringLiteral("running")).toBool());
        QTRY_VERIFY_WITH_TIMEOUT(!second->gone().empty(), 10000);
        QVERIFY(radio.connected());
        const int still = int(sweeps.count());
        QTRY_VERIFY_WITH_TIMEOUT(sweeps.count() > still + 3, 5000);
        second.reset();
    } catch (const std::exception& error) {
        QFAIL(qPrintable(QString::fromStdString(stage + ": " + error.what())));
    }
    radio.close();
    QSettings().remove(QStringLiteral("share"));
    if (oldHome.isEmpty()) {
        qunsetenv("STYXMTR_HOME");
    } else {
        qputenv("STYXMTR_HOME", oldHome);
    }
}

// Pluto on this PC: opened only when explicitly chosen, the address is remembered, and
// empty means the emulated transponder again.
void TstApp::localDeviceOnlyWhenChosen() {
    app::Radio radio(synthConfig(), {true, false, false});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QVERIFY(!radio.localDevice());
    radio.connectLocal(QStringLiteral("fake:"));
    QTRY_VERIFY2_WITH_TIMEOUT(radio.connected(), qPrintable(radio.errorText()), 10000);
    QVERIFY(radio.localDevice());
    QCOMPARE(radio.uri(), QStringLiteral("fake:"));
    QCOMPARE(radio.savedLocalUri(), QStringLiteral("fake:"));
    radio.connectLocal(QString());
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QVERIFY(!radio.localDevice());
    QCOMPARE(radio.uri(), QStringLiteral("synth:"));
    radio.close();
    QSettings().remove(QStringLiteral("local"));
}
