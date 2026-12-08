// Measure the app's receive path without UI (RADE on the Mac):
// rig in its own process as in the app (LocalRig, 48 kHz), audio output via
// the same AudioOut on the sound card - muted. Never transmits: the rig
// is built without TX permission, set_ptt rejects it.
//
// Per mode for `seconds`, one line every 5 s: losses of the chain
// (stream_status), dropouts and discarded data at the sound card, longest
// delivery pause, and in RADE dropouts, block sizes and pauses at the input of the
// RADE receiver.
//
// Usage: styxmtr-rx-audio-live <uri> [seconds per mode] [sound card] [modes...]
//   Default modes: USB RADE RADE2. Check first that nobody else is using the
//   Pluto: the rig sets rate and LO like the app.
#include <QCoreApplication>

#include <chrono>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include "app/audio_out.h"
#include "app/rig_client.h"
#include "wire/value.h"

using namespace styxmtr;
using wire::Value;

namespace {

double num(const Value& map, const char* key) {
    const Value& v = map.get(key);
    switch (v.kind()) {
    case Value::Kind::Int:
        return double(v.asInt());
    case Value::Kind::Float:
        return v.asDouble();
    case Value::Kind::Bool:
        return v.asBool() ? 1.0 : 0.0;
    default:
        return -1.0;
    }
}

} // namespace

int main(int argc, char** argv) {
    QCoreApplication qt(argc, argv);
    std::setlocale(LC_NUMERIC, "C");
    Q_INIT_RESOURCE(fake_defaults);
    Q_INIT_RESOURCE(core_resources);
    if (argc < 2) {
        std::fprintf(stderr, "Aufruf: %s <uri> [sekunden je Art] [soundkarte] [arten...]\n", argv[0]);
        return 2;
    }
    const std::string uri = argv[1];
    const double seconds = argc > 2 ? std::atof(argv[2]) : 60.0;
    const std::string device = argc > 3 ? argv[3] : "";
    std::vector<std::string> modes;
    for (int i = 4; i < argc; ++i) {
        modes.emplace_back(argv[i]);
    }
    if (modes.empty()) {
        modes = {"USB", "RADE", "RADE2"};
    }
    try {
        Value config = Value::map();
        config.set("uri", Value::string(uri));
        app::LocalRig rig(config, nullptr, false); // without TX permission
        rig.open();
        app::AudioOut out([&rig](double timeoutS) { return rig.readAudio(timeoutS); }, false, 120, 500, device);
        out.setMuted(true);
        out.start();
        std::printf("Soundkarte: %s\n", out.stats().device.c_str());
        for (const std::string& mode : modes) {
            rig.call("set_rig_mode", {Value::string(mode)});
            rig.call("rade_status"); // timing starts here
            out.takeLongestFeedGapMs();
            const Value start = rig.call("stream_status");
            const app::AudioOut::Stats audioStart = out.stats();
            const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
            while (std::chrono::steady_clock::now() < end) {
                std::this_thread::sleep_for(std::chrono::seconds(5));
                const Value s = rig.call("stream_status");
                const app::AudioOut::Stats a = out.stats();
                std::printf(
                    "%-5s Kette: verworfen %.0f spaet %.0f Ueberlauf %.0f Ton verloren %.0f | Karte: Aussetzer %lld "
                    "verworfen %lld Vorrat %.0f ms Lieferpause %.0f ms",
                    mode.c_str(), num(s, "dsp_dropped") - num(start, "dsp_dropped"),
                    num(s, "late_buffers") - num(start, "late_buffers"), num(s, "overflows") - num(start, "overflows"),
                    num(s, "audio_lost") - num(start, "audio_lost"),
                    static_cast<long long>(a.underruns - audioStart.underruns),
                    static_cast<long long>(a.dropped - audioStart.dropped), a.bufferedMs, out.takeLongestFeedGapMs());
                const Value r = rig.call("rade_status");
                if (r.get("active").kind() == Value::Kind::Bool && r.get("active").asBool()) {
                    std::printf(" | RADE: Sync %.0f Abrisse %.0f Bloecke %.0f (%.0f..%.0f) Pause %.1f ms Fifo %.1f ms",
                                num(r, "sync"), num(r, "gaps"), num(r, "blocks"), num(r, "block_min"),
                                num(r, "block_max"), num(r, "longest_pause_ms"), num(r, "fifo_ms"));
                }
                std::printf("\n");
                std::fflush(stdout);
            }
        }
        out.stop();
        rig.close();
    } catch (const std::exception& error) {
        std::printf("Fehler: %s\n", error.what());
        return 1;
    }
    return 0;
}
