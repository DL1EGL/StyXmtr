// The Web-SDR as a radio against a KiwiSDR, an OpenWebRX and an UberSDR on this computer that answer
// like the real ones. No request leaves the machine.
#include <QElapsedTimer>
#include <QSettings>
#include <QTemporaryDir>
#include <QtEndian>
#include <QtTest>

#include <future>
#include <memory>
#include <mutex>

#include "app/radio_profiles.h"
#include "app/reporter.h"
#include "app/web_openwebrx.h"
#include "app/web_rig.h"
#include "fake_web_sdr.h"

using namespace styxmtr;
using app::WebRig;
using wire::Value;
using namespace fake_web;
namespace web = app::web;

namespace {

// The rig with the last sweep; open() blocks, so it runs beside the server.
struct Listener {
    explicit Listener(const QString& address, const QString& password = {})
        : rig(std::make_shared<WebRig>(
              address, password,
              [this](Value sweep) {
                  std::lock_guard lock(mutex);
                  last = std::move(sweep);
                  ++sweeps;
              },
              [this] { ++moved; }, [this](const QString&) { ++notices; })) {}
    ~Listener() { rig->close(); }

    std::string open() {
        auto done = std::async(std::launch::async, [this]() -> std::string {
            try {
                call("open");
                return {};
            } catch (const std::exception& error) {
                return error.what();
            }
        });
        while (done.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            QTest::qWait(5);
        }
        return done.get();
    }
    Value call(const std::string& name, std::vector<Value> args = {}) {
        const Value list = Value::list(std::move(args));
        return rig->call(name, rig::Args(list, Value::map()));
    }
    std::string refusal(const std::string& name, std::vector<Value> args) {
        try {
            call(name, std::move(args));
        } catch (const std::exception& error) {
            return error.what();
        }
        return {};
    }
    Value sweep() {
        std::lock_guard lock(mutex);
        return last;
    }

    std::mutex mutex;
    Value last;
    std::atomic<int> sweeps{0};
    std::atomic<int> moved{0};
    std::atomic<int> notices{0};
    std::shared_ptr<WebRig> rig;
};

// Where the strongest column lies.
double peakHz(const Value& sweep) {
    const std::string& points = sweep.get("points").asString();
    std::size_t best = 0;
    for (std::size_t i = 0; i < points.size(); ++i) {
        best = std::uint8_t(points[i]) > std::uint8_t(points[best]) ? i : best;
    }
    return sweep.get("low_hz").asDouble() + (double(best) + 0.5) * sweep.get("hz_per_point").asDouble();
}

std::vector<std::uint8_t> encode(const std::vector<std::int16_t>& pcm) {
    // Tries every code and keeps the nearest: no encoder of its own needed.
    std::vector<std::uint8_t> out;
    std::vector<std::uint8_t> codes;
    web::ImaAdpcm state;
    for (std::size_t i = 0; i + 1 < pcm.size(); i += 2) {
        int bestError = 1 << 30;
        std::uint8_t best = 0;
        for (int byte = 0; byte < 256; ++byte) {
            web::ImaAdpcm trial = state;
            std::vector<std::int16_t> two;
            const auto code = std::uint8_t(byte);
            trial.decode(&code, 1, two);
            const int error = std::abs(two[0] - pcm[i]) + std::abs(two[1] - pcm[i + 1]);
            if (error < bestError) {
                bestError = error;
                best = code;
            }
        }
        std::vector<std::int16_t> two;
        state.decode(&best, 1, two);
        out.push_back(best);
    }
    return out;
}

} // namespace

class TstWeb : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void addresses() {
        const auto urls = [](const char* typed) {
            QStringList out;
            for (const QUrl& url : web::parseAddress(QString::fromLatin1(typed)).candidates) {
                out << url.toString();
            }
            return out;
        };
        QCOMPARE(urls("kiwi.example.org:8073"), QStringList{"http://kiwi.example.org:8073"});
        QCOMPARE(urls(" https://sdr.example.org/rx/ "), QStringList{"https://sdr.example.org/rx"});
        QCOMPARE(urls("sdr.example.org"),
                 (QStringList{"https://sdr.example.org", "http://sdr.example.org", "http://sdr.example.org:8073"}));
        QCOMPARE(web::parseAddress(QStringLiteral("http://:ge%20heim@a.example:80")).password,
                 QStringLiteral("ge heim"));
        QCOMPARE(web::parseAddress(QStringLiteral("a.example:8073/?pw=x1")).password, QStringLiteral("x1"));
        QCOMPARE(web::withoutPassword(QStringLiteral("http://:x1@a.example:80")),
                 QStringLiteral("http://a.example:80"));
        QCOMPARE(web::withoutPassword(QStringLiteral("a.example/?pw=x1&f=7")), QStringLiteral("a.example/?f=7"));
        QCOMPARE(web::withoutPassword(QStringLiteral("a.example:8073/?pw=x1")), QStringLiteral("a.example:8073/"));
        for (const char* wrong : {"", "ftp://a.example", "http://"}) {
            QVERIFY_THROWS_EXCEPTION(std::invalid_argument, web::parseAddress(QString::fromLatin1(wrong)));
        }
    }

    void rangesFromNames() {
        const auto range = web::rangeFromName(QStringLiteral("RTL V3 HF 41m (7200-7600 kHz)"));
        QVERIFY(range);
        QCOMPARE(range->lowHz, 7.2e6);
        QCOMPARE(range->highHz, 7.6e6);
        QCOMPARE(web::rangeFromName(QStringLiteral("2m (145 MHz)"))->lowHz, 144e6);
        QVERIFY(!web::rangeFromName(QStringLiteral("40m")));
    }

    void adpcm() {
        std::vector<std::int16_t> pcm(4000);
        for (std::size_t i = 0; i < pcm.size(); ++i) {
            pcm[i] = std::int16_t(6000.0 * std::sin(double(i) * 0.1));
        }
        const std::vector<std::uint8_t> code = encode(pcm);
        // Cut anywhere: the state carries on.
        web::ImaAdpcm codec;
        std::vector<std::int16_t> out;
        codec.decode(code.data(), 777, out);
        codec.decode(code.data() + 777, code.size() - 777, out);
        QCOMPARE(out.size(), pcm.size());
        for (std::size_t i = 200; i < pcm.size(); ++i) {
            QVERIFY(std::abs(out[i] - pcm[i]) < 900);
        }
        // With the marks of OpenWebRX, entered in the middle and cut into odd pieces.
        std::vector<std::uint8_t> stream = {1, 2, 'S', 'Y', 'S', 'Y', 'N', 'C', 0, 0, 0, 0};
        stream.insert(stream.end(), code.begin(), code.begin() + 1001);
        web::SyncAdpcm synced;
        std::vector<std::int16_t> again;
        for (std::size_t i = 0; i < stream.size(); i += 13) {
            synced.decode(stream.data() + i, std::min<std::size_t>(13, stream.size() - i), again);
        }
        QCOMPARE(again.size(), std::size_t(2002));
        QVERIFY(std::equal(again.begin(), again.end(), out.begin()));
    }

    void kiwi() {
        FakeKiwi kiwi;
        Listener me(kiwi.address());
        QCOMPARE(me.open(), std::string());
        QCOMPARE(me.rig->get("describe").asString(), "Web-SDR " + kiwi.address().toStdString() + " (KiwiSDR v1.902)");
        QTRY_COMPARE(kiwi.last(QStringLiteral("SET ident_user")), QStringLiteral("SET ident_user=StyXmtr"));
        for (const QString& agent : std::as_const(kiwi.agents)) {
            QVERIFY2(agent.startsWith(QLatin1String("StyXmtr/")), qPrintable(agent));
        }
        QCOMPARE(me.call("read_state").get("freq_hz").asInt(), 7'100'000);

        // What is sent for tuning, mode and filter.
        me.call("set_frequency", {Value::integer(7'100'000)});
        me.call("set_rig_mode", {Value::string("LSB")});
        QTRY_VERIFY(kiwi.last(QStringLiteral("SET mod=")).startsWith(QLatin1String("SET mod=lsb low_cut=-")));
        QVERIFY(kiwi.last(QStringLiteral("SET mod=")).endsWith(QLatin1String("freq=7100.000")));
        me.call("set_rig_mode", {Value::string("CW")});
        me.call("set_rx", {Value::string("filter_width"), Value::integer(200)});
        QTRY_COMPARE(kiwi.last(QStringLiteral("SET mod=")),
                     QStringLiteral("SET mod=usb low_cut=500 high_cut=700 freq=7099.400"));
        QCOMPARE(me.call("rx_settings").get("filter_low").asInt(), -100);
        me.call("set_rig_mode", {Value::string("CW-R")});
        QTRY_COMPARE(kiwi.last(QStringLiteral("SET mod=")),
                     QStringLiteral("SET mod=lsb low_cut=-700 high_cut=-500 freq=7100.600"));
        me.call("set_rig_mode", {Value::string("USB")});
        me.call("set_rx", {Value::string("filter"), Value::string("fil2")}); // the width by hand is gone
        QVERIFY(me.refusal("set_rig_mode", {Value::string("WFM")}).find("WFM") != std::string::npos);
        QVERIFY(me.refusal("set_rig_mode", {Value::string("RADE")}).find("RADE") != std::string::npos);
        QVERIFY(me.refusal("set_frequency", {Value::integer(145'000'000)}).find("30.00 MHz") != std::string::npos);
        QVERIFY(!me.refusal("set_ptt", {Value::boolean(true)}).empty());
        QCOMPARE(me.call("read_state").get("freq_hz").asInt(), 7'100'000);

        // The waterfall with fixed edges: the amateur band, the signal where it is.
        QTRY_VERIFY(me.sweeps > 3 && std::abs(me.sweep().get("low_hz").asDouble() - 7e6) < 1.0);
        QCOMPARE(me.sweep().get("high_hz").asDouble(), 7.2e6);
        QTRY_VERIFY(std::abs(peakHz(me.sweep()) - kiwi.signalHz) < 300.0);
        me.call("set_scope", {Value::string("scope_mode"), Value::string("center")});
        me.call("set_scope", {Value::string("scope_span"), Value::string("s5")});
        QTRY_COMPARE(me.sweep().get("low_hz").asDouble(), 7'095'000.0);
        QTRY_VERIFY(std::abs(peakHz(me.sweep()) - kiwi.signalHz) < 30.0);
        me.call("set_scope", {Value::string("scope_resolution"), Value::string("fine")}); // must not be refused

        // S9 and the distance of the signal to the noise.
        QCOMPARE(me.call("s_meter").get("s").asDouble(), 9.0);
        QCOMPARE(me.call("s_meter").get("dbm").asDouble(), -73.0);
        me.call("set_rx", {Value::string("level_offset_db"), Value::number(10.0)});
        QCOMPARE(me.call("s_meter").get("plus_db").asInt(), 10);
        const auto snr = [&] {
            const Value value = me.call("snr_db");
            return value.isNumber() ? value.asDouble() : -1.0;
        };
        QTRY_VERIFY2(snr() > 15.0, qPrintable(QString::number(snr())));
        me.call("set_frequency", {Value::integer(7'150'000)});
        QTRY_VERIFY2(snr() >= 0.0 && snr() < 3.0, qPrintable(QString::number(snr())));
    }

    void kiwiAudio() {
        FakeKiwi kiwi;
        Listener me(kiwi.address());
        QCOMPARE(me.open(), std::string());
        const auto audio = me.rig->openAudio(48'000, true);
        std::string pcm;
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < 2'000) {
            pcm += audio->readRx(0.0);
            QTest::qWait(10);
        }
        // The exact rate of the distant receiver counts: 1 kHz stays 1 kHz.
        const std::size_t count = pcm.size() / 2;
        QVERIFY2(count > 48'000, qPrintable(QString::number(count)));
        int crossings = 0;
        double first = 0.0;
        double final = 0.0;
        double before = 0.0;
        for (std::size_t i = 4'800; i < count; ++i) {
            const double now = qFromLittleEndian<qint16>(pcm.data() + 2 * i);
            if (before < 0.0 && now >= 0.0) {
                final = double(i) - now / (now - before);
                first = crossings++ == 0 ? final : first;
            }
            before = now;
        }
        const double hz = 48'000.0 * (crossings - 1) / (final - first);
        QVERIFY2(std::abs(hz - 1'000.0) < 0.5, qPrintable(QString::number(hz)));

        // Squelch: the VFO on nothing but noise is silent.
        me.call("set_rx", {Value::string("squelch"), Value::integer(50)});
        me.call("set_rx", {Value::string("squelch_on"), Value::boolean(true)});
        me.call("set_frequency", {Value::integer(7'150'000)});
        QTest::qWait(1'200);
        audio->readRx(0.0);
        QTest::qWait(200);
        const std::string quiet = audio->readRx(0.5);
        QVERIFY(!quiet.empty());
        QVERIFY(std::all_of(quiet.begin(), quiet.end(), [](char c) { return c == 0; }));
    }

    void kiwiWithoutWaterfall() {
        FakeKiwi kiwi;
        kiwi.place = 2;
        Listener me(kiwi.address());
        QCOMPARE(me.open(), std::string());
        QTRY_COMPARE(me.notices, 1);
        const auto audio = me.rig->openAudio(48'000, true);
        std::string pcm;
        QTRY_VERIFY(!(pcm += audio->readRx(0.0)).empty());
        QVERIFY(me.call("snr_db").isNull());
    }

    void kiwiEnds() {
        FakeKiwi kiwi;
        Listener me(kiwi.address());
        QCOMPARE(me.open(), std::string());
        QCOMPARE(me.rig->gone(), std::string());
        QTRY_VERIFY(!kiwi.linesWith(QStringLiteral("SET mod=")).isEmpty());
        kiwi.drop();
        QTRY_VERIFY(me.rig->gone().find("beendet") != std::string::npos);
        me.rig->close();
        QCOMPARE(me.rig->gone(), std::string());
        QCOMPARE(me.open(), std::string()); // and once more
    }

    void kiwiRefuses() {
        FakeKiwi full;
        full.refusal = "too_busy=4";
        QVERIFY(Listener(full.address()).open().find("belegt") != std::string::npos);
        FakeKiwi closed;
        closed.password = QStringLiteral("ge%20heim"); // as it arrives
        QVERIFY(Listener(closed.address()).open().find("verlangt ein Kennwort") != std::string::npos);
        QVERIFY(Listener(closed.address(), QStringLiteral("falsch")).open().find("lehnt das Kennwort") !=
                std::string::npos);
        QCOMPARE(Listener(closed.address(), QStringLiteral("ge heim")).open(), std::string());
    }

    void closeWhileOpening() {
        Server silent; // takes the WebSocket and says nothing
        silent.pages[QStringLiteral("/VER")] = R"({"maj":1,"min":1})";
        Listener me(silent.address());
        auto done = std::async(std::launch::async, [&] { return me.refusal("open", {}); });
        QTRY_VERIFY(!silent.linesWith(QStringLiteral("SET auth")).isEmpty());
        QElapsedTimer clock;
        clock.start();
        me.rig->close();
        QVERIFY(!done.get().empty());
        QVERIFY(clock.elapsed() < 2'000);
    }

    void openWebRx() {
        FakeOpenWebRx server;
        Listener me(server.address());
        QCOMPARE(me.open(), std::string());
        QVERIFY(me.rig->get("describe").asString().find("OpenWebRX v1.2.2") != std::string::npos);
        QCOMPARE(me.call("read_state").get("freq_hz").asInt(), 7'125'000); // where its page starts

        me.call("set_frequency", {Value::integer(7'050'000)});
        QTRY_COMPARE(server.demodulator().value(QLatin1String("offset_freq")).toInt(), -50'000);
        QCOMPARE(server.demodulator().value(QLatin1String("mod")).toString(), QStringLiteral("usb"));
        QCOMPARE(server.profile, QStringLiteral("rtl|40m"));

        // Outside of the profile: the one that has it, and only then.
        me.call("set_rig_mode", {Value::string("FM")});
        me.call("set_frequency", {Value::integer(145'500'000)});
        QTRY_COMPARE(server.profile, QStringLiteral("rtl|2m"));
        QTRY_COMPARE(server.demodulator().value(QLatin1String("offset_freq")).toInt(), 500'000);
        QCOMPARE(server.demodulator().value(QLatin1String("mod")).toString(), QStringLiteral("nfm"));
        QCOMPARE(server.linesWith(QStringLiteral("selectprofile")).size(), 1);
        QTRY_COMPARE(me.sweep().get("low_hz").asDouble(), 143.8e6);
        QVERIFY(std::abs(peakHz(me.sweep()) - 145e6) < 3'000.0);
        QCOMPARE(me.call("band_info").get("band").asString(), std::string("2m"));
        QVERIFY(me.refusal("set_frequency", {Value::integer(50'000'000)}).find("MHz") != std::string::npos);
        me.call("set_rig_mode", {Value::string("WFM")});
        QTRY_COMPARE(server.demodulator().value(QLatin1String("mod")).toString(), QStringLiteral("wfm"));

        // Somebody else changes the profile: the display follows, nothing is switched back.
        const int moved = me.moved;
        server.choose(QStringLiteral("rtl|40m"));
        QTRY_VERIFY(me.moved > moved);
        QCOMPARE(me.call("read_state").get("freq_hz").asInt(), 7'125'000);
        QTest::qWait(150);
        QCOMPARE(server.profile, QStringLiteral("rtl|40m"));
        QCOMPARE(server.linesWith(QStringLiteral("selectprofile")).size(), 1);

        const auto audio = me.rig->openAudio(48'000, true);
        std::string pcm;
        QTRY_VERIFY(!(pcm += audio->readRx(0.0)).empty());
        QCOMPARE(me.call("s_meter").get("dbm").asDouble(), -80.0);
    }

    void openWebRxFull() {
        struct Full : FakeOpenWebRx {
            void onText(QWebSocket*, const QString&) override {
                send({{"type", "backoff"}, {"value", QJsonObject{{"reason", "Too many clients"}}}});
            }
        } server;
        QVERIFY(Listener(server.address()).open().find("belegt") != std::string::npos);
    }

    void uberSdr() {
        FakeUberSdr server;
        Listener me(server.address());
        QCOMPARE(me.open(), std::string());
        QCOMPARE(me.rig->get("describe").asString(), "Web-SDR " + server.address().toStdString() + " (UberSDR 0.1.71)");
        for (const QString& agent : std::as_const(server.agents)) {
            QVERIFY2(agent.startsWith(QLatin1String("StyXmtr/")), qPrintable(agent));
        }
        QCOMPARE(server.asking.queryItemValue(QStringLiteral("format")), QStringLiteral("pcm-zstd"));
        QCOMPARE(server.asking.queryItemValue(QStringLiteral("mode")), QStringLiteral("usb"));

        const auto tuned = [&](const char* mode, int hz, int low, int high) {
            const QJsonObject m = QJsonDocument::fromJson(server.last(QStringLiteral("\"tune\"")).toUtf8()).object();
            return m.value(QLatin1String("mode")).toString() == QLatin1String(mode) &&
                   m.value(QLatin1String("frequency")).toInt() == hz &&
                   m.value(QLatin1String("bandwidthLow")).toInt() == low &&
                   m.value(QLatin1String("bandwidthHigh")).toInt() == high;
        };
        me.call("set_rig_mode", {Value::string("CW")});
        me.call("set_rx", {Value::string("filter_width"), Value::integer(200)});
        QTRY_VERIFY(tuned("usb", 7'099'400, 500, 700));
        me.call("set_rig_mode", {Value::string("CW-R")});
        QTRY_VERIFY(tuned("lsb", 7'100'600, -700, -500));
        me.call("set_rig_mode", {Value::string("USB")});
        me.call("set_rx", {Value::string("filter"), Value::string("fil2")});
        QVERIFY(me.refusal("set_rig_mode", {Value::string("WFM")}).find("WFM") != std::string::npos);
        QVERIFY(me.refusal("set_frequency", {Value::integer(50'000'000)}).find("30.00 MHz") != std::string::npos);

        // The line comes in the order of the FFT, and the signal only as a change to it. The
        // step of the zoom is one the server does not round.
        QTRY_VERIFY(me.sweeps > 3 && std::abs(me.sweep().get("low_hz").asDouble() - 7e6) < 1.0);
        QCOMPARE(me.sweep().get("high_hz").asDouble(), 7.2e6);
        QTRY_VERIFY(std::abs(peakHz(me.sweep()) - server.signalHz) < 300.0);
        const int lines = server.fullLines;
        me.call("set_scope", {Value::string("scope_mode"), Value::string("center")});
        me.call("set_scope", {Value::string("scope_span"), Value::string("s5")});
        QTRY_COMPARE(me.sweep().get("low_hz").asDouble(), 7'095'000.0);
        QTRY_VERIFY(server.fullLines > lines);
        QTRY_VERIFY(std::abs(peakHz(me.sweep()) - server.signalHz) < 30.0);
        QCOMPARE(QJsonDocument::fromJson(server.last(QStringLiteral("\"zoom\"")).toUtf8())
                     .object()
                     .value(QLatin1String("binBandwidth"))
                     .toInt(),
                 10);

        QCOMPARE(me.call("s_meter").get("s").asDouble(), 9.0);
        server.level = -999.0; // it has no value while it tunes
        QTest::qWait(700);
        QCOMPARE(me.call("s_meter").get("dbm").asDouble(), -73.0);

        // FM comes with twice the rate; the tone stays where it is.
        me.call("set_rig_mode", {Value::string("FM")});
        QTRY_VERIFY(server.last(QStringLiteral("\"tune\"")).contains(QLatin1String("\"nfm\"")));
        QTest::qWait(300);
        const auto audio = me.rig->openAudio(48'000, true);
        std::string pcm;
        QTRY_VERIFY((pcm += audio->readRx(0.0)).size() > 96'000);
        int crossings = 0;
        for (std::size_t i = 48'000; i + 4 <= 96'000; i += 2) { // half a second
            crossings += qFromLittleEndian<qint16>(pcm.data() + i) < 0 &&
                         qFromLittleEndian<qint16>(pcm.data() + i + 2) >= 0;
        }
        QVERIFY2(std::abs(crossings - 500) <= 5, qPrintable(QString::number(crossings)));

        server.drop();
        QTRY_VERIFY(me.rig->gone().find("beendet") != std::string::npos);
    }

    void uberSdrPacked() { // by the encoder of the zstd project
        FakeUberSdr server;
        server.packed = QByteArray::fromHex(
            "28b52ffd60b5004d0100f04350030200c05d0000010000a0c20000c8c2006400c8012c019001f4025803007f31950730d5012d");
        Listener me(server.address());
        QCOMPARE(me.open(), std::string());
        QCOMPARE(me.call("s_meter").get("dbm").asDouble(), -80.0);
        // Nothing but rubbish: no crash, and it does not count as received.
        FakeUberSdr broken;
        broken.packed = server.packed.first(server.packed.size() - 9);
        Listener other(broken.address());
        auto done = std::async(std::launch::async, [&] { return other.refusal("open", {}); });
        QTest::qWait(500);
        QVERIFY(done.wait_for(std::chrono::seconds(0)) != std::future_status::ready);
        other.rig->close();
        QVERIFY(!done.get().empty());
    }

    void uberSdrRefuses() {
        const auto answer = [](const char* code, const char* reason) {
            FakeUberSdr server;
            server.refusal = {{"code", code}, {"reason", reason}};
            return Listener(server.address()).open();
        };
        QVERIFY(answer("human_check_required", "x").find("im Browser") != std::string::npos);
        QVERIFY(answer("program_not_approved", "x").find("freigegebene") != std::string::npos);
        QVERIFY(answer("", "Maximum unique users reached (20)").find("belegt") != std::string::npos);
        QVERIFY(answer("", "Daily time limit").find("lehnt ab: Daily time limit") != std::string::npos);
        FakeUberSdr closed;
        closed.password = QStringLiteral("ge heim+");
        QVERIFY(Listener(closed.address()).open().find("verlangt ein Kennwort") != std::string::npos);
        QVERIFY(Listener(closed.address(), QStringLiteral("falsch")).open().find("lehnt das Kennwort") !=
                std::string::npos);
        QCOMPARE(Listener(closed.address(), closed.password).open(), std::string());
        QCOMPARE(closed.asking.queryItemValue(QStringLiteral("password"), QUrl::FullyDecoded), closed.password);
    }

    void othersAreNamed() {
        Server classic;
        classic.pages[QStringLiteral("/tmp/bandinfo.js")] = "var bandinfo= [];";
        QVERIFY(Listener(classic.address()).open().find("PA3FWM") != std::string::npos);
        Server other;
        QVERIFY(Listener(other.address()).open().find("weder KiwiSDR noch OpenWebRX") != std::string::npos);
        // Qt on the Mac takes a refused connection for an open one (measured with 6.8.3 on
        // macOS 27.2.1, also with a plain QTcpSocket), so there only the time limit ends it.
#ifdef Q_OS_MACOS
        const char* expected = "antwortet nicht";
#else
        const char* expected = "nicht erreichbar";
#endif
        const std::string refused = Listener(QStringLiteral("127.0.0.1:1")).open();
        QVERIFY2(refused.find(expected) != std::string::npos, refused.c_str());
    }

    void profileInTheSettings() {
        using app::RadioProfile;
        using app::RadioProfiles;
        QTemporaryDir dir;
        QSettings settings(dir.filePath(QStringLiteral("t.ini")), QSettings::IniFormat);
        RadioProfiles radios;
        radios.load(settings);
        radios.add(settings);
        radios.setModel(settings, QStringLiteral("Web-SDR"));
        QCOMPARE(radios.active().link, RadioProfile::Link::Web);
        QVERIFY(radios.active().receiver);
        QCOMPARE(settings.value(QStringLiteral("local/uri")).toString(), QString());
        settings.setValue(QStringLiteral("local/uri"), QStringLiteral("web:http://a.example:8073"));
        QCOMPARE(radios.nameOf(radios.active(), settings), QStringLiteral("Web-SDR a.example:8073"));
        RadioProfiles again;
        again.load(settings);
        QCOMPARE(again.active().link, RadioProfile::Link::Web);
        again.setModel(settings, QStringLiteral("ADALM-Pluto"));
        QCOMPARE(again.active().link, RadioProfile::Link::Usb);
        QCOMPARE(settings.value(QStringLiteral("local/uri")).toString(), QStringLiteral("ip:192.168.2.1"));
        again.setModel(settings, QStringLiteral("Web-SDR"));
        QCOMPARE(settings.value(QStringLiteral("local/uri")).toString(), QStringLiteral("web:http://a.example:8073"));
    }

    void notReported() {
        app::report::Inputs in;
        in.connected = true;
        in.describe = QStringLiteral("Web-SDR a.example (OpenWebRX v1)");
        in.callsign = QStringLiteral("DL0TST");
        in.frequencyHz = 10'489'700'000.0;
        in.mode = QStringLiteral("USB");
        QCOMPARE(app::report::snapshotOf(in).hidden, QStringLiteral("websdr"));
    }
};

QTEST_GUILESS_MAIN(TstWeb)
#include "tst_web.moc"
