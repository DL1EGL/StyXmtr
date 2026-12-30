// The RTL-SDR stick as a receiver, without a stick: a table of functions plays librtlsdr.
#include <QScopeGuard>
#include <QtTest>

#include <atomic>
#include <chrono>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

#include "core/config.h"
#include "core/pluto_uri.h"
#include "device/rtl_backend.h"
#include "device/startup.h"
#include "rig/pluto_rig.h"
#include "rig/rig.h"
#include "wire/value.h"

using namespace styxmtr;
using device::DeviceError;
using device::RtlApi;
using device::RtlBackend;
using wire::Value;

namespace {

// The stick. One at a time, as the functions of the C interface know no object.
struct Stick {
    std::atomic<std::uint32_t> count{1};
    std::atomic<int> openCode{0};
    std::atomic<std::uint32_t> openedIndex{99};
    std::atomic<std::uint32_t> freq{0};
    std::atomic<std::uint32_t> rate{0};
    std::atomic<int> ppm{0};
    std::atomic<int> gain{-1};
    std::atomic<int> gainMode{-1};
    std::atomic<int> closed{0};
    std::atomic<int> opened{0};
    std::atomic<bool> cancel{false};
    std::atomic<bool> reading{false};
    std::atomic<int> cancels{0}; // taken, as librtlsdr does: only while reading
    std::atomic<bool> gone{false};   // pulled out
    std::atomic<bool> silent{false}; // stream runs, no data
    std::atomic<double> toneHz{0.0};
    std::atomic<double> amplitude{0.5};
};
Stick* stick = nullptr;
const std::vector<int> kGains = {0,   9,   14,  27,  37,  77,  87,  125, 144, 157, 166, 197, 207, 229, 254,
                                 280, 297, 328, 338, 364, 372, 386, 402, 421, 434, 439, 445, 480, 496};

RtlApi fakeApi() {
    RtlApi api;
    api.get_device_count = [] { return stick->count.load(); };
    api.get_device_name = [](std::uint32_t) -> const char* { return "Generic RTL2832U OEM"; };
    api.get_index_by_serial = [](const char* serial) { return std::string(serial) == "00000001" ? 0 : -3; };
    api.open = [](void** device, std::uint32_t index) {
        stick->openedIndex = index;
        ++stick->opened;
        *device = stick->openCode < 0 ? nullptr : static_cast<void*>(stick);
        return stick->openCode.load();
    };
    api.close = [](void*) { return ++stick->closed, 0; };
    api.set_center_freq = [](void*, std::uint32_t hz) { return stick->freq = hz, 0; };
    api.set_freq_correction = [](void*, int ppm) {
        if (stick->ppm == ppm) {
            return -2;
        }
        stick->ppm = ppm;
        return 0;
    };
    api.get_tuner_type = [](void*) { return 5; };
    api.get_tuner_gains = [](void*, int* out) {
        if (out != nullptr) {
            std::copy(kGains.begin(), kGains.end(), out);
        }
        return int(kGains.size());
    };
    api.set_tuner_gain = [](void*, int gain) { return stick->gain = gain, 0; };
    api.set_tuner_gain_mode = [](void*, int mode) { return stick->gainMode = mode, 0; };
    api.set_agc_mode = [](void*, int) { return 0; };
    api.set_sample_rate = [](void*, std::uint32_t hz) {
        if (hz <= 225'000 || hz > 3'200'000 || (hz > 300'000 && hz <= 900'000)) {
            return -22; // like librtlsdr
        }
        stick->rate = hz;
        return 0;
    };
    api.get_sample_rate = [](void*) { return stick->rate.load(); };
    api.reset_buffer = [](void*) { return 0; };
    api.read_async = [](void*, RtlApi::Callback callback, void* context, std::uint32_t, std::uint32_t bytes) {
        stick->cancel = false;
        stick->reading = true;
        const auto done = qScopeGuard([] { stick->reading = false; });
        std::vector<unsigned char> buffer(bytes);
        std::int64_t n = 0;
        while (!stick->cancel) {
            if (stick->gone) {
                return -5;
            }
            const double step = 2.0 * std::numbers::pi * stick->toneHz / double(stick->rate);
            for (std::size_t i = 0; i < buffer.size() / 2; ++i, ++n) {
                const double a = 127.5 * stick->amplitude;
                buffer[2 * i] = static_cast<unsigned char>(std::lround(127.5 + a * std::cos(step * double(n))));
                buffer[2 * i + 1] = static_cast<unsigned char>(std::lround(127.5 + a * std::sin(step * double(n))));
            }
            if (!stick->silent) {
                callback(buffer.data(), bytes, context);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return 0;
    };
    api.cancel_async = [](void*) {
        if (!stick->reading) {
            return -2;
        }
        ++stick->cancels;
        stick->cancel = true;
        return 0;
    };
    return api;
}

device::StreamPlan planFor(double rate) {
    device::StreamPlan plan;
    plan.sampleRateHz = rate;
    plan.loHz = 739'500'000.0;
    plan.bandwidthHz = rate * 0.9;
    plan.bufferSamples = 16'384;
    plan.gainDb = 40.0;
    return plan;
}

std::string errorOf(const std::function<void()>& action) {
    try {
        action();
    } catch (const std::exception& error) {
        return error.what();
    }
    return {};
}

} // namespace

class TestRtl : public QObject {
    Q_OBJECT
private:
    std::unique_ptr<Stick> stick_;

private Q_SLOTS:
    void initTestCase() { Q_INIT_RESOURCE(core_resources); }

    void init() {
        stick_ = std::make_unique<Stick>();
        stick = stick_.get();
    }

    void addressStaysAsItIs() {
        QCOMPARE(core::normalizePlutoUri(" RTL:0 "), std::string("rtl:0"));
        QVERIFY(device::isRtlUri("rtl:00000001"));
        QVERIFY(!device::isRtlUri("ip:192.168.2.1"));
    }

    void opensByPositionOrSerialNumber() {
        stick->count = 2;
        RtlBackend::open("rtl:1", fakeApi());
        QCOMPARE(stick->openedIndex.load(), 1U);
        RtlBackend::open("rtl:", fakeApi());
        QCOMPARE(stick->openedIndex.load(), 0U);
        stick->openedIndex = 99;
        RtlBackend::open("rtl:00000001", fakeApi());
        QCOMPARE(stick->openedIndex.load(), 0U);
        QCOMPARE(stick->closed.load(), 3);
        QVERIFY(errorOf([] { RtlBackend::open("rtl:2", fakeApi()); }).find("gefunden: 2") != std::string::npos);
        QVERIFY(errorOf([] { RtlBackend::open("rtl:abc", fakeApi()); }).find("Seriennummer") != std::string::npos);
        stick->openCode = -3;
        QVERIFY(errorOf([] { RtlBackend::open("rtl:0", fakeApi()); }).find("anderes Programm") != std::string::npos);
        stick->count = 0;
        QVERIFY(errorOf([] { RtlBackend::open("rtl:0", fakeApi()); }).find("Kein RTL-SDR") != std::string::npos);
    }

    // Every rate StyXmtr offers works, also the one in the gap of the RTL2832.
    void ratesOfTheMenu() {
        QCOMPARE(RtlBackend::decimationFor(768'000.0), 2);
        QCOMPARE(RtlBackend::decimationFor(320'000.0), 3);
        QCOMPARE(RtlBackend::decimationFor(250'000.0), 1);
        QCOMPARE(RtlBackend::decimationFor(5'000'000.0), 0);
        auto backend = RtlBackend::open("rtl:0", fakeApi());
        for (const auto& [rate, atStick] : std::map<double, std::uint32_t>{{768'000.0, 1'536'000},
                                                                           {1'344'000.0, 1'344'000},
                                                                           {2'304'000.0, 2'304'000},
                                                                           {3'072'000.0, 3'072'000}}) {
            QCOMPARE(backend->negotiateRate(rate), rate);
            QCOMPARE(stick->rate.load(), atStick);
        }
        QVERIFY_THROWS_EXCEPTION(DeviceError, backend->setSampleRateHz(5'000'000.0));
    }

    // Frequency, level and block length, straight and decimated.
    void toneArrivesInTheRightPlace() {
        auto backend = RtlBackend::open("rtl:0", fakeApi());
        for (const double rate : {1'344'000.0, 768'000.0}) {
            stick->toneHz = 48'000.0;
            backend->startRx(planFor(rate));
            backend->readRx(); // the decimator settles
            const device::Samples block = backend->readRx();
            QCOMPARE(block.size(), std::size_t(16'384));
            std::complex<double> lag{};
            double power = 0.0;
            for (std::size_t i = 1; i < block.size(); ++i) {
                lag += std::complex<double>(block[i]) * std::conj(std::complex<double>(block[i - 1]));
                power += std::norm(std::complex<double>(block[i]));
            }
            const double hz = std::arg(lag) / (2.0 * std::numbers::pi) * rate;
            QVERIFY2(std::abs(hz - 48'000.0) < 100.0, qPrintable(QString::number(hz)));
            QVERIFY(std::abs(std::sqrt(power / double(block.size())) - 0.5) < 0.01);
            backend->stopRx();
            QCOMPARE(backend->rxStats().buffers, std::int64_t(2));
        }
    }

    void gainSnapsToTheTableAndReadsBack() {
        auto backend = RtlBackend::open("rtl:0", fakeApi());
        QCOMPARE(stick->gainMode.load(), 1);
        backend->setRxHardwaregainDb(40.0);
        QCOMPARE(stick->gain.load(), 402);
        QCOMPARE(backend->rxHardwaregainDb(), 40.2);
        backend->setRxHardwaregainDb(70.0);
        QCOMPARE(backend->rxHardwaregainDb(), 49.6);
    }

    void agcStepsWithoutHunting() {
        QCOMPARE(RtlBackend::nextGainStep(kGains, 5, 1.0, 0.0, false), std::size_t(4));
        QCOMPARE(RtlBackend::nextGainStep(kGains, 0, 1.0, 0.0, false), std::size_t(0));
        QCOMPARE(RtlBackend::nextGainStep(kGains, 5, 0.1, 0.5, false), std::size_t(5)); // slow waits
        QCOMPARE(RtlBackend::nextGainStep(kGains, 5, 0.1, 0.5, true), std::size_t(6));
        QCOMPARE(RtlBackend::nextGainStep(kGains, kGains.size() - 1, 0.0, 9.0, true), kGains.size() - 1);
        // From any step up, the new level is far from full: no way back down.
        for (std::size_t step = 0; step + 1 < kGains.size(); ++step) {
            for (double peak = 0.01; peak < 0.95; peak += 0.01) {
                const std::size_t next = RtlBackend::nextGainStep(kGains, step, peak, 9.0, true);
                const double after = peak * std::pow(10.0, double(kGains[next] - kGains[step]) / 200.0);
                QVERIFY(next == step || after < 0.95);
            }
        }
    }

    void agcTurnsDownAnOverloadedStick() {
        auto backend = RtlBackend::open("rtl:0", fakeApi());
        stick->amplitude = 1.0;
        device::StreamPlan plan = planFor(1'344'000.0);
        plan.gainMode = "fast_attack";
        backend->startRx(plan);
        backend->readRx();
        backend->readRx();
        QVERIFY(backend->rxHardwaregainDb() < 40.0);
        backend->stopRx();
    }

    // Whole ppm in the stick, the rest in the LO; the reading stays what was asked for.
    void clockCorrectionReachesTheLo() {
        auto backend = RtlBackend::open("rtl:0", fakeApi());
        backend->setLoHz(1'000'000'000.0);
        backend->writeAttr(device::kPhy, "xo_correction", "40000090"); // +2.25 ppm
        QCOMPARE(stick->ppm.load(), 2);
        QCOMPARE(stick->freq.load(), 999'999'750U);
        QCOMPARE(backend->loHz(), 1'000'000'000.0);
    }

    void refusesWhatTheTunerCannotReach() {
        auto backend = RtlBackend::open("rtl:0", fakeApi());
        backend->setLoHz(1'296'000'000.0);
        QVERIFY(errorOf([&] { backend->setLoHz(2'320'000'000.0); }).find("1766") != std::string::npos);
        QCOMPARE(backend->loHz(), 1'296'000'000.0);
    }

    void pulledStickEndsReception() {
        auto backend = RtlBackend::open("rtl:0", fakeApi());
        backend->startRx(planFor(1'344'000.0));
        backend->readRx();
        stick->gone = true;
        const std::string text = errorOf([&] {
            for (int i = 0; i < 100; ++i) {
                backend->readRx();
            }
        });
        QVERIFY2(text.find("abgezogen") != std::string::npos, text.c_str());
        backend->close(); // must not hang
        QCOMPARE(stick->closed.load(), 1);
    }

    void stopWakesAWaitingReader() {
        auto backend = RtlBackend::open("rtl:0", fakeApi());
        stick->silent = true;
        backend->startRx(planFor(1'344'000.0));
        std::thread reader([&] { errorOf([&] { backend->readRx(); }); });
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        const auto start = std::chrono::steady_clock::now();
        backend->stopRx();
        reader.join();
        QVERIFY(std::chrono::steady_clock::now() - start < std::chrono::seconds(1));
    }

    // Stopping only mutes. A second cancel crashed libusb on the real stick (30 Dec 2026).
    void stopLeavesTheStreamRunning() {
        {
            auto backend = RtlBackend::open("rtl:0", fakeApi());
            for (int run = 1; run <= 10; ++run) {
                backend->startRx(planFor(run % 2 == 0 ? 768'000.0 : 1'344'000.0));
                if (run % 2 == 0) {
                    QCOMPARE(backend->readRx().size(), std::size_t(16'384));
                }
                backend->stopRx();
                QCOMPARE(stick->cancels.load(), 0);
                QVERIFY(!errorOf([&] { backend->readRx(); }).empty());
            }
        }
        QCOMPARE(stick->cancels.load(), 1);
        QCOMPARE(stick->closed.load(), 1);
    }

    // As on Windows: closed, the stick stays open for the next connection, which begins afresh.
    void keptStickIsTakenOver() {
        for (int run = 0; run < 3; ++run) {
            auto backend = RtlBackend::open("rtl:0", fakeApi(), true);
            QCOMPARE(stick->ppm.load(), 0);
            backend->writeAttr(device::kPhy, "xo_correction", "40000120"); // +3 ppm
            QCOMPARE(stick->ppm.load(), 3);
            backend->startRx(planFor(1'344'000.0));
            QCOMPARE(backend->readRx().size(), std::size_t(16'384));
            QCOMPARE(stick->rate.load(), 1'344'000U);
            backend->close();
            QCOMPARE(stick->closed.load(), 0);
            QCOMPARE(stick->cancels.load(), 0);
        }
        QCOMPARE(stick->opened.load(), 1);
        // Pulled out while nobody listens: the next connection opens anew.
        stick->gone = true;
        QTRY_VERIFY(!stick->reading);
        QTest::qWait(20);
        stick->gone = false;
        RtlBackend::open("rtl:0", fakeApi(), true)->close();
        QCOMPARE(stick->opened.load(), 2);
        QCOMPARE(stick->closed.load(), 1); // never started: nothing in the way of closing
        RtlBackend::stopKept();
    }

    void cannotTransmit() {
        auto backend = RtlBackend::open("rtl:0", fakeApi());
        QVERIFY_THROWS_EXCEPTION(DeviceError, backend->startTx({}));
        QVERIFY(device::bringUp(*backend, core::Config()).results.empty());
    }

    // The whole receive chain on the stick: QO-100, a direct band, a band out of reach, and no key.
    void rigReceives() {
        Value values = Value::map();
        values.set("uri", Value::string("rtl:0"));
        values.set("rx_sample_rate_hz", Value::number(768'000.0));
        std::atomic<int> sweeps{0};
        rig::PlutoRig rig(
            core::Config::fromDict(values), false, [&](const Value&) { ++sweeps; },
            [](const core::Config&) -> std::unique_ptr<device::Backend> {
                return RtlBackend::open("rtl:0", fakeApi());
            },
            [](const core::Config&) -> std::unique_ptr<device::PttSwitch> { return nullptr; });
        const auto call = [&](const char* name, std::vector<Value> args = {}) {
            Value list = Value::list();
            for (Value& arg : args) {
                list.append(std::move(arg));
            }
            const Value kw = Value::map();
            return rig.call(name, rig::Args(list, kw));
        };
        call("open");
        QTRY_VERIFY_WITH_TIMEOUT(sweeps > 3, 5000);
        QVERIFY(rig.get("describe").asString().find("RTL-SDR rtl:0") != std::string::npos);
        QVERIFY(!rig.get("allow_tx").asBool());
        const std::uint32_t qo100 = stick->freq;
        QVERIFY(qo100 > 738'000'000 && qo100 < 741'000'000);
        call("set_frequency", {Value::integer(144'300'000)});
        QVERIFY(std::abs(double(stick->freq) - 144.3e6) < 768'000.0);
        const std::string refused = errorOf([&] { call("set_frequency", {Value::integer(2'320'200'000)}); });
        QVERIFY2(refused.find("1766") != std::string::npos, refused.c_str());
        QVERIFY2(refused.find("AD9363") == std::string::npos, refused.c_str()); // no hints for a Pluto
        QVERIFY(std::abs(double(stick->freq) - 144.3e6) < 768'000.0);
        // Below what a Pluto reaches, and below what the stick does.
        call("set_frequency", {Value::integer(27'205'000)});
        QVERIFY(std::abs(double(stick->freq) - 27.205e6) < 768'000.0);
        QVERIFY(!errorOf([&] { call("set_frequency", {Value::integer(14'200'000)}); }).empty());
        QVERIFY(std::abs(double(stick->freq) - 27.205e6) < 768'000.0);
        QVERIFY(!errorOf([&] { call("set_ptt", {Value::boolean(true)}); }).empty());
        QVERIFY(!rig.transmitting());
        call("close");
        QCOMPARE(stick->closed.load(), 1);
    }

    // A real stick, on request only: STYXMTR_RTL_LIVE=rtl:0 (and STYXMTR_RTLSDR_DIR for the
    // library). Every rate of the menu has to arrive completely through the whole rig.
    void liveStick() {
        const std::string uri = qEnvironmentVariable("STYXMTR_RTL_LIVE").toStdString();
        if (uri.empty()) {
            QSKIP("Set STYXMTR_RTL_LIVE=rtl:0 to test a real stick.");
        }
        {
            const auto backend = RtlBackend::open(uri);
            qInfo("%s", backend->describe().c_str());
            for (const double rate : {768'000.0, 1'344'000.0, 2'304'000.0}) {
                device::StreamPlan plan = planFor(backend->negotiateRate(rate));
                plan.loHz = 100'000'000.0;
                backend->startRx(plan);
                backend->readRx();
                std::size_t samples = 0;
                const auto start = std::chrono::steady_clock::now();
                std::chrono::duration<double> seconds{};
                while (seconds.count() < 5.0) {
                    samples += backend->readRx().size();
                    seconds = std::chrono::steady_clock::now() - start;
                }
                backend->stopRx();
                const double measured = double(samples) / seconds.count();
                qInfo("%.3f MS/s asked, %.3f arrive", rate / 1e6, measured / 1e6);
                QVERIFY(std::abs(measured / rate - 1.0) < 0.02);
            }
            // Stopping and starting again, as the calibration does.
            for (int run = 0; run < 30; ++run) {
                backend->startRx(planFor(run % 2 == 0 ? 768'000.0 : 1'344'000.0));
                backend->readRx();
                backend->stopRx();
            }
        }
        // Disconnecting and connecting again.
        for (int run = 0; run < 60; ++run) {
            const auto backend = RtlBackend::open(uri);
            backend->startRx(planFor(run % 2 == 0 ? 768'000.0 : 2'304'000.0));
            backend->readRx();
        }
        Value values = Value::map();
        values.set("uri", Value::string(uri));
        values.set("rx_sample_rate_hz", Value::number(1'344'000.0));
        std::atomic<int> sweeps{0};
        const auto rig = rig::makeRig(values, true, [&](const Value&) { ++sweeps; }, false); // asked to transmit
        const auto call = [&](const char* name, std::vector<Value> args = {}) {
            Value list = Value::list();
            for (Value& arg : args) {
                list.append(std::move(arg));
            }
            const Value kw = Value::map();
            return rig->call(name, rig::Args(list, kw));
        };
        call("open");
        qInfo("%s", rig->get("describe").asString().c_str());
        QVERIFY(!rig->get("allow_tx").asBool());
        for (const std::int64_t hz : {145'500'000LL, 27'205'000LL, 1'296'200'000LL, 433'500'000LL}) {
            call("set_frequency", {Value::integer(hz)});
            const int before = sweeps;
            QTRY_VERIFY_WITH_TIMEOUT(sweeps > before + 3, 5000);
        }
        call("close");
    }
};

QTEST_GUILESS_MAIN(TestRtl)
#include "tst_rtl.moc"
