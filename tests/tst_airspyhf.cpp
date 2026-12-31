// The Airspy HF+ Discovery as a receiver, without one: a table of functions plays libairspyhf.
#include <QtTest>

#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

#include "core/config.h"
#include "core/pluto_uri.h"
#include "device/airspyhf_backend.h"
#include "device/calibrate.h"
#include "device/startup.h"
#include "rig/pluto_rig.h"
#include "rig/rig.h"
#include "wire/value.h"

using namespace styxmtr;
using device::AirspyHfApi;
using device::AirspyHfBackend;
using device::DeviceError;
using wire::Value;

namespace {

constexpr std::uint64_t kSerials[] = {0x3B52ABCD12345678ULL, 0x3B52ABCD87654321ULL};
constexpr std::int32_t kFactoryPpb = 150;

// The receiver. One at a time, as the functions of the C interface know no object.
struct Airspy {
    std::atomic<int> count{1};
    std::atomic<int> openCode{0};
    std::atomic<std::uint64_t> opened{0};
    std::atomic<int> closed{0};
    std::atomic<double> freq{0.0};
    std::atomic<std::uint32_t> rate{0};
    std::atomic<std::int32_t> ppb{kFactoryPpb};
    std::atomic<int> agc{-1};
    std::atomic<int> att{-1};
    std::atomic<int> lna{-1};
    std::atomic<bool> gone{false};
    std::atomic<bool> silent{false};
    std::atomic<bool> run{false};
    std::atomic<int> dropped{0};
    AirspyHfApi::Callback callback = nullptr;
    void* context = nullptr;
    std::thread thread;
};
Airspy* airspy = nullptr;

void stream() {
    std::vector<std::complex<float>> block(2'048);
    std::int64_t n = 0;
    while (airspy->run && !airspy->gone) {
        const double step = 2.0 * std::numbers::pi * 48'000.0 / 768'000.0;
        for (auto& sample : block) {
            sample = std::polar(0.25f, float(std::fmod(step * double(n++), 2.0 * std::numbers::pi)));
        }
        AirspyHfApi::Transfer transfer{airspy, airspy->context, block.data(), int(block.size()),
                                       std::uint64_t(airspy->dropped.exchange(0))};
        if (!airspy->silent && airspy->callback(&transfer) != 0) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

AirspyHfApi fakeApi() {
    AirspyHfApi api;
    api.list_devices = [](std::uint64_t* serials, int count) {
        for (int i = 0; serials != nullptr && i < std::min(count, airspy->count.load()); ++i) {
            serials[i] = kSerials[i];
        }
        return airspy->count.load();
    };
    api.open_sn = [](void** device, std::uint64_t serial) {
        airspy->opened = serial;
        *device = airspy->openCode != 0 ? nullptr : static_cast<void*>(airspy);
        return airspy->openCode.load();
    };
    api.close = [](void*) { return ++airspy->closed, 0; };
    api.start = [](void*, AirspyHfApi::Callback callback, void* context) {
        airspy->callback = callback;
        airspy->context = context;
        airspy->run = true;
        airspy->thread = std::thread(stream);
        return 0;
    };
    api.stop = [](void*) {
        airspy->run = false;
        if (airspy->thread.joinable()) {
            airspy->thread.join();
        }
        return 0;
    };
    api.is_streaming = [](void*) { return airspy->run && !airspy->gone ? 1 : 0; };
    api.set_freq = [](void*, std::uint32_t hz) { return airspy->freq = hz, 0; };
    api.set_freq_double = [](void*, double hz) { return airspy->freq = hz, 0; };
    api.get_samplerates = [](void*, std::uint32_t* out, std::uint32_t count) {
        const std::uint32_t rates[] = {912'000, 768'000, 456'000, 384'000, 256'000, 192'000};
        if (count == 0) {
            *out = 6;
        } else {
            std::copy(rates, rates + std::min<std::uint32_t>(count, 6), out);
        }
        return 0;
    };
    api.set_samplerate = [](void*, std::uint32_t hz) { return airspy->rate = hz, 0; };
    api.get_calibration = [](void*, std::int32_t* ppb) { return *ppb = airspy->ppb, 0; };
    api.set_calibration = [](void*, std::int32_t ppb) { return airspy->ppb = ppb, 0; };
    api.set_hf_agc = [](void*, std::uint8_t on) { return airspy->agc = on, 0; };
    api.set_hf_att = [](void*, std::uint8_t steps) { return airspy->att = steps, steps > 8 ? -1 : 0; };
    api.set_hf_lna = [](void*, std::uint8_t on) { return airspy->lna = on, 0; };
    return api;
}

device::StreamPlan planFor(double loHz) {
    device::StreamPlan plan;
    plan.sampleRateHz = 768'000.0;
    plan.loHz = loHz;
    plan.bandwidthHz = 691'200.0;
    plan.bufferSamples = 16'384;
    plan.gainDb = 48.0;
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

Value callOf(rig::Rig& rig, const char* name, std::vector<Value> args = {}) {
    Value list = Value::list();
    for (Value& arg : args) {
        list.append(std::move(arg));
    }
    const Value kw = Value::map();
    return rig.call(name, rig::Args(list, kw));
}

} // namespace

class TestAirspyHf : public QObject {
    Q_OBJECT
private:
    std::unique_ptr<Airspy> airspy_;

private Q_SLOTS:
    void initTestCase() { Q_INIT_RESOURCE(core_resources); }

    void init() {
        airspy_ = std::make_unique<Airspy>();
        airspy = airspy_.get();
    }

    void addressStaysAsItIs() {
        QCOMPARE(core::normalizePlutoUri(" AIRSPYHF:0 "), std::string("airspyhf:0"));
        QVERIFY(device::isAirspyHfUri("airspyhf:3B52ABCD12345678"));
        QVERIFY(!device::isAirspyHfUri("rtl:0"));
    }

    void opensByPositionOrSerialNumber() {
        airspy->count = 2;
        AirspyHfBackend::open("airspyhf:1", fakeApi());
        QCOMPARE(airspy->opened.load(), kSerials[1]);
        AirspyHfBackend::open("airspyhf:", fakeApi());
        QCOMPARE(airspy->opened.load(), kSerials[0]);
        AirspyHfBackend::open("airspyhf:3b52abcd87654321", fakeApi());
        QCOMPARE(airspy->opened.load(), kSerials[1]);
        QCOMPARE(airspy->closed.load(), 3);
        const auto why = [](const char* uri) { return errorOf([&] { AirspyHfBackend::open(uri, fakeApi()); }); };
        QVERIFY(why("airspyhf:2").find("gefunden: 2") != std::string::npos);
        QVERIFY(why("airspyhf:123").find("Seriennummer") != std::string::npos);
        QVERIFY(why("airspyhf:xyz").find("Seriennummer") != std::string::npos);
        airspy->openCode = -1;
        QVERIFY(why("airspyhf:0").find("anderes Programm") != std::string::npos);
        airspy->count = 0;
        QVERIFY(why("airspyhf:0").find("Kein Airspy") != std::string::npos);
    }

    void onlyTunesWhatItReceives() {
        const auto backend = AirspyHfBackend::open("airspyhf:0", fakeApi());
        for (const double hz : {200'000.0, 14'200'000.0, 31'000'000.0, 60'000'000.0, 260'000'000.0}) {
            backend->setLoHz(hz);
            QCOMPARE(airspy->freq.load(), hz);
            QCOMPARE(backend->loHz(), hz);
        }
        for (const double hz : {100'000.0, 45'000'000.0, 739'500'000.0}) {
            const std::string why = errorOf([&] { backend->setLoHz(hz); });
            QVERIFY2(why.find("von 60 MHz bis 260 MHz") != std::string::npos, why.c_str());
        }
        QCOMPARE(airspy->freq.load(), 260'000'000.0);
        // A rate it does not have becomes 768 kS/s.
        QCOMPARE(backend->negotiateRate(2'304'000.0), 768'000.0);
    }

    // The correction adds to the factory value; a fast clock needs a lower setting.
    void clockKeepsTheFactoryValue() {
        const auto backend = AirspyHfBackend::open("airspyhf:0", fakeApi());
        backend->writeAttr(device::kPhy, "xo_correction", "40000080"); // +2 ppm
        QCOMPARE(airspy->ppb.load(), kFactoryPpb - 2'000);
        backend->writeAttr(device::kPhy, "xo_correction", "40000000");
        QCOMPARE(airspy->ppb.load(), kFactoryPpb);
        QVERIFY(!errorOf([&] { backend->writeAttr(device::kPhy, "xo_correction", "41000000"); }).empty());
    }

    // 6 dB steps; the samples stay as they come, also with the preamplifier.
    void gainInSteps() {
        const auto backend = AirspyHfBackend::open("airspyhf:0", fakeApi());
        const auto levelAt = [&](double gainDb) {
            device::StreamPlan plan = planFor(7'100'000.0);
            plan.gainDb = gainDb;
            backend->startRx(plan);
            const float level = std::abs(backend->readRx()[100]);
            backend->stopRx();
            return level;
        };
        QVERIFY(std::abs(levelAt(48.0) - 0.25f) < 0.001f);
        QCOMPARE(airspy->att.load(), 0);
        QCOMPARE(airspy->lna.load(), 0);
        QCOMPARE(airspy->agc.load(), 0);
        QVERIFY(std::abs(levelAt(70.0) - 0.25f) < 0.001f);
        QCOMPARE(airspy->lna.load(), 1);
        QCOMPARE(backend->rxHardwaregainDb(), 54.0);
        backend->setRxHardwaregainDb(31.0);
        QCOMPARE(airspy->att.load(), 3);
        QCOMPARE(airspy->lna.load(), 0);
        QCOMPARE(backend->rxHardwaregainDb(), 30.0);
        backend->writeAttr(device::kPhy, "gain_control_mode", "slow_attack", device::kRfChannel);
        QCOMPARE(airspy->agc.load(), 1);
    }

    void streamsAndNoticesLoss() {
        const auto backend = AirspyHfBackend::open("airspyhf:0", fakeApi());
        backend->startRx(planFor(14'200'000.0));
        for (int i = 0; i < 5; ++i) {
            QCOMPARE(backend->readRx().size(), std::size_t(16'384));
        }
        QCOMPARE(backend->rxStats().overflows, decltype(backend->rxStats().overflows)(0));
        airspy->dropped = 3;
        while (airspy->dropped != 0) {
            backend->readRx();
        }
        QVERIFY(backend->rxStats().overflows >= 1);
        QVERIFY(errorOf([&] { backend->startRx(planFor(14'200'000.0)); }).find("schon") != std::string::npos);
        airspy->gone = true;
        const std::string why = errorOf([&] {
            for (int i = 0; i < 20; ++i) {
                backend->readRx();
            }
        });
        QVERIFY2(why.find("abgezogen") != std::string::npos, why.c_str());
        backend->close();
        QCOMPARE(airspy->closed.load(), 1);
    }

    void stoppingWakesTheReader() {
        const auto backend = AirspyHfBackend::open("airspyhf:0", fakeApi());
        airspy->silent = true;
        backend->startRx(planFor(14'200'000.0));
        std::thread reader([&] { errorOf([&] { backend->readRx(); }); });
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        backend->stopRx();
        reader.join();
        QVERIFY(!airspy->run);
    }

    // Calibrating needs QO-100, which the receiver does not reach: said so, and not that its
    // input is overdriven (reported 31 Dec 2026).
    void calibrationSaysWhatIsMissing() {
        Value values = Value::map();
        values.set("uri", Value::string("airspyhf:0"));
        values.set("rx_sample_rate_hz", Value::number(768'000.0));
        const core::Config config = core::Config::fromDict(values);
        const std::string before = errorOf([&] { device::calibrateDevice(config); });
        QVERIFY2(before.find("QO-100") != std::string::npos, before.c_str());
        QVERIFY2(before.find("31 MHz") != std::string::npos, before.c_str());
        const auto backend = AirspyHfBackend::open("airspyhf:0", fakeApi());
        const std::string during = errorOf([&] { device::calibrate(*backend, config); });
        QVERIFY2(during.find("Keine Messung möglich") != std::string::npos, during.c_str());
        QVERIFY2(during.find("überfahren") == std::string::npos, during.c_str());
    }

    // The whole receive chain: the start within the range, HF, the lowest end, the gap, and no key.
    void rigReceives() {
        Value values = Value::map();
        values.set("uri", Value::string("airspyhf:0"));
        values.set("rx_sample_rate_hz", Value::number(768'000.0));
        values.set("rx_range_low_hz", Value::number(500.0));
        values.set("rx_range_high_hz", Value::number(260e6));
        std::atomic<int> sweeps{0};
        rig::PlutoRig rig(
            core::Config::fromDict(values), false, [&](const Value&) { ++sweeps; },
            [](const core::Config&) -> std::unique_ptr<device::Backend> {
                return AirspyHfBackend::open("airspyhf:0", fakeApi());
            },
            [](const core::Config&) -> std::unique_ptr<device::PttSwitch> { return nullptr; });
        callOf(rig, "open");
        QTRY_VERIFY_WITH_TIMEOUT(sweeps > 3, 5000);
        QVERIFY(rig.get("describe").asString().find("Airspy HF+") != std::string::npos);
        // QO-100 behind the LNB is out of reach: it starts where the range begins.
        QCOMPARE(callOf(rig, "read_state").get("freq_hz").asInt(), std::int64_t(500));
        QCOMPARE(airspy->freq.load(), 200'000.0);
        const auto tune = [&](std::int64_t hz) { callOf(rig, "set_frequency", {Value::integer(hz)}); };
        const auto band = [&] { return callOf(rig, "band_info").get("band").asString(); };
        const auto near = [&](double hz) { return std::abs(airspy->freq - hz) < 400'000.0; };
        for (const auto& [hz, key] : std::vector<std::pair<std::int64_t, std::string>>{{136'500, "2200m"},
                                                                                       {474'200, "630m"},
                                                                                       {3'650'000, "80m"},
                                                                                       {3'850'000, "general"},
                                                                                       {14'200'000, "20m"},
                                                                                       {30'990'000, "general"},
                                                                                       {31'000'000, "general"},
                                                                                       {60'000'000, "general"},
                                                                                       {70'200'000, "4m"},
                                                                                       {144'300'000, "2m"},
                                                                                       {260'000'000, "general"}}) {
            const std::string why = errorOf([&] { tune(hz); });
            QVERIFY2(why.empty(), why.c_str());
            QCOMPARE(QString::fromStdString(band()), QString::fromStdString(key));
            QVERIFY2(near(double(hz)), qPrintable(QString::number(airspy->freq.load())));
        }
        tune(3'650'000);
        const Value info = callOf(rig, "band_info");
        QVERIFY(info.get("receive_only").asBool());
        QVERIFY(!info.get("qo100").asBool());
        std::vector<std::string> keys;
        for (const Value& one : info.get("bands").items()) {
            keys.push_back(one.get("key").asString());
        }
        QCOMPARE(keys, (std::vector<std::string>{"2200m", "630m", "160m", "80m", "60m", "40m", "30m", "20m", "17m",
                                                 "15m", "12m", "10m", "4m", "2m"}));
        for (const std::int64_t hz : {45'000'000LL, 433'500'000LL, 10'489'750'000LL}) {
            QVERIFY(!errorOf([&] { tune(hz); }).empty());
            QCOMPARE(callOf(rig, "read_state").get("freq_hz").asInt(), std::int64_t(3'650'000));
        }
        QVERIFY(!errorOf([&] { callOf(rig, "set_ptt", {Value::boolean(true)}); }).empty());
        QVERIFY(!rig.transmitting());
        callOf(rig, "close");
        QCOMPARE(airspy->closed.load(), 1);
    }

    // A real one, on request only: STYXMTR_AIRSPYHF_LIVE=airspyhf:0 (and STYXMTR_AIRSPYHF_DIR
    // for the library).
    void liveReceiver() {
        const std::string uri = qEnvironmentVariable("STYXMTR_AIRSPYHF_LIVE").toStdString();
        if (uri.empty()) {
            QSKIP("Set STYXMTR_AIRSPYHF_LIVE=airspyhf:0 to test a real receiver.");
        }
        {
            const auto backend = AirspyHfBackend::open(uri);
            for (const auto& [key, value] : backend->contextAttrs()) {
                qInfo("%s = %s", key.c_str(), value.c_str());
            }
            const auto powerDb = [&] {
                double sum = 0.0;
                std::size_t count = 0;
                for (int i = 0; i < 20; ++i) {
                    for (const auto& sample : backend->readRx()) {
                        sum += std::norm(sample);
                        ++count;
                    }
                }
                return 10.0 * std::log10(sum / double(count) + 1e-20);
            };
            for (const double lo :
                 {200'000.0, 7'100'000.0, 31'000'000.0, 60'000'000.0, 100'000'000.0, 144'300'000.0, 260'000'000.0}) {
                backend->startRx(planFor(lo));
                backend->readRx();
                std::size_t samples = 0;
                const auto start = std::chrono::steady_clock::now();
                std::chrono::duration<double> seconds{};
                while (seconds.count() < 3.0) {
                    samples += backend->readRx().size();
                    seconds = std::chrono::steady_clock::now() - start;
                }
                const double measured = double(samples) / seconds.count();
                qInfo("LO %.3f MHz: %.3f MS/s, %.1f dBFS", lo / 1e6, measured / 1e6, powerDb());
                QVERIFY(std::abs(measured / 768'000.0 - 1.0) < 0.02);
                backend->stopRx();
            }
            for (const double lo : {7'100'000.0, 100'000'000.0}) {
                backend->startRx(planFor(lo));
                for (const double gain : {54.0, 48.0, 36.0, 24.0, 0.0}) {
                    backend->setRxHardwaregainDb(gain);
                    std::this_thread::sleep_for(std::chrono::milliseconds(300));
                    powerDb();
                    qInfo("%.1f MHz, gain %.0f dB: %.1f dBFS", lo / 1e6, gain, powerDb());
                }
                backend->stopRx();
            }
        }
        for (int run = 0; run < 20; ++run) {
            const std::string error = errorOf([&] {
                const auto backend = AirspyHfBackend::open(uri);
                backend->startRx(planFor(14'200'000.0));
                backend->readRx();
            });
            QVERIFY2(error.empty(), qPrintable(QStringLiteral("run %1: %2").arg(run).arg(error.c_str())));
        }
        Value values = Value::map();
        values.set("uri", Value::string(uri));
        values.set("rx_sample_rate_hz", Value::number(768'000.0));
        std::atomic<int> sweeps{0};
        const auto rig = rig::makeRig(values, true, [&](const Value&) { ++sweeps; }, false); // asked to transmit
        callOf(*rig, "open");
        QVERIFY(!rig->get("allow_tx").asBool());
        for (const std::int64_t hz : {500LL, 136'500LL, 3'650'000LL, 14'200'000LL, 100'000'000LL, 144'300'000LL}) {
            callOf(*rig, "set_frequency", {Value::integer(hz)});
            const int before = sweeps;
            QTRY_VERIFY_WITH_TIMEOUT(sweeps > before + 3, 5000);
        }
        callOf(*rig, "close");
    }
};

QTEST_GUILESS_MAIN(TestAirspyHf)
#include "tst_airspyhf.moc"
