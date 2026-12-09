#include "txcal/session.h"

#include <cmath>
#include <deque>
#include <exception>

#include "core/numtext.h"

namespace styxmtr::txcal {

namespace {

// Holds the transmitter and the capture: whatever happens, on leaving the
// transmitter is released and the capture closed.
class Transmission {
public:
    Transmission(Port& port, Outcome& outcome) : port_(port), outcome_(outcome) {}
    Transmission(const Transmission&) = delete;
    Transmission& operator=(const Transmission&) = delete;
    ~Transmission() {
        key(false);
        if (capturing_) {
            try {
                (void)port_.stopCapture();
            } catch (...) {
            }
        }
    }

    void startCapture() {
        port_.startCapture();
        capturing_ = true;
    }

    Capture stopCapture() {
        capturing_ = false;
        return port_.stopCapture();
    }

    void key(bool on) {
        if (on == on_) {
            return;
        }
        if (on) {
            port_.transmit(true);
            on_ = true;
            onSince_ = port_.nowS();
            outcome_.transmitted = true;
            return;
        }
        try {
            port_.transmit(false);
        } catch (...) {
        }
        on_ = false;
        const double now = port_.nowS();
        outcome_.txSeconds += now - onSince_;
        outcome_.txEndS = now;
    }

private:
    Port& port_;
    Outcome& outcome_;
    bool on_ = false;
    bool capturing_ = false;
    double onSince_ = 0.0;
};

// Peak above the floor in dB, plus the floor itself in dB.
std::string describePeak(const std::optional<PeakDetail>& d, double windowLowHz, double binHz, bool withHz) {
    if (!d || d->floor <= 0.0 || d->peak <= 0.0) {
        return "kein Bild";
    }
    std::string text = "Spitze " + numtext::fixed(10.0 * std::log10(d->peak / d->floor), 1) + " dB über Boden";
    if (withHz) {
        text += " bei " + numtext::fixed((windowLowHz + (double(d->index) + 0.5) * binHz) / 1e6, 6) + " MHz";
    }
    return text + ", Boden " + numtext::fixed(10.0 * std::log10(d->floor), 1) + " dB";
}

Outcome refuse(Outcome out, std::string reason) {
    out.ok = false;
    out.reason = std::move(reason);
    return out;
}

} // namespace

Outcome runCalibration(Port& port, const Request& request) {
    Outcome out;
    const Settings s = effective(request.settings, &out.notes);
    const auto [windowLow, windowHigh] = signalWindow(request.centreDownlinkHz, s.uncertaintyHz);
    const double windowHz = windowHigh - windowLow;
    const double windowLowHz = windowLow; // for lambdas, without a structured binding
    const double frameS = dsp::pskcal::frameS();
    const double keyedS = frameS + kTxTailS;

    // 1. Up front.
    if (dsp::pskcal::normalizeCallsign(request.callsign).empty()) {
        return refuse(out, "Ohne Rufzeichen kein Abgleich: Das Messsignal trägt das eigene Rufzeichen");
    }
    for (const auto& reason :
         {checkFrequency(request.centreDownlinkHz, s.uncertaintyHz), checkDuration(keyedS, s.maxTxS)}) {
        if (reason) {
            return refuse(out, *reason);
        }
    }

    // 2. Pause.
    if (request.waitForPause && request.lastTxEndS) {
        port.phase("pause");
        while (checkPause(request.lastTxEndS, port.nowS(), s.minPauseS)) {
            if (port.abortRequested()) {
                return refuse(out, "abgebrochen");
            }
            port.waitS(kTickS);
        }
    }
    if (const auto reason = checkPause(request.lastTxEndS, port.nowS(), s.minPauseS)) {
        return refuse(out, *reason);
    }

    // 3. Beacon.
    port.phase("beacon");
    const double waitUntil = port.nowS() + s.beaconWaitS;
    while (!port.beaconLocked()) {
        if (port.abortRequested()) {
            return refuse(out, "abgebrochen");
        }
        if (port.nowS() >= waitUntil) {
            return refuse(out, "Die Bake ist nicht eingerastet, ohne Bake kein Abgleich");
        }
        port.waitS(kTickS);
    }

    // 4. Listen on the channel.
    port.phase("listen");
    std::vector<Snapshot> heard;
    const double listenUntil = port.nowS() + s.listenS;
    const double channelLowHz = request.centreDownlinkHz - kChannelWidthHz / 2.0;
    while (port.nowS() < listenUntil) {
        if (port.abortRequested()) {
            return refuse(out, "abgebrochen");
        }
        if (auto frame = port.snapshot(request.centreDownlinkHz, kChannelWidthHz, kChannelWidthHz + 20'000.0)) {
            port.trace("TX-Abgleich hört: " + describePeak(peakDetail({*frame}), channelLowHz, port.binHz(), true));
            heard.push_back(std::move(*frame));
        }
        port.waitS(0.25);
    }
    out.listenDb = subbandExcessDb(heard, port.binHz());
    if (const auto busy = listenVerdict({out.listenDb}, s.listenThresholdDb)) {
        return refuse(out, *busy);
    }

    // 5. to 7. Transmit and capture.
    Capture capture;
    double txStartS = 0.0;
    try {
        Transmission tx(port, out);
        double tickElapsed = 0.0;
        std::deque<Snapshot> own;
        std::deque<Snapshot> beacon;
        const auto ownLevel = [&]() -> std::optional<double> {
            if (auto frame = port.snapshot(request.centreDownlinkHz, windowHz, windowHz + 20'000.0)) {
                own.push_back(std::move(*frame));
            }
            if (auto frame = port.snapshot(port.beaconDownlinkHz(), kBeaconWidthHz, kBeaconWidthHz + 20'000.0)) {
                beacon.push_back(std::move(*frame));
            }
            while (own.size() > kLevelFrames) {
                own.pop_front();
            }
            while (beacon.size() > kLevelFrames) {
                beacon.pop_front();
            }
            const std::vector<Snapshot> ownFrames(own.begin(), own.end());
            const std::vector<Snapshot> beaconFrames(beacon.begin(), beacon.end());
            const auto level = densityVsBeaconDb(ownFrames, beaconFrames, port.binHz());
            port.trace("TX-Abgleich t=" + numtext::fixed(tickElapsed, 2) + " s, " + std::to_string(ownFrames.size()) +
                       " Bilder: eigen " + describePeak(peakDetail(ownFrames), windowLowHz, port.binHz(), true) +
                       "; Bake " + describePeak(peakDetail(beaconFrames), 0.0, port.binHz(), false) +
                       "; Echo zur Bake " + (level ? numtext::fixed(*level, 1) + " dB/Hz" : std::string("–")));
            return level;
        };
        port.phase("transmit");
        tx.startCapture();
        const double captureStart = port.nowS();
        tx.key(true);
        const double started = port.nowS();
        txStartS = started - captureStart;
        TxWatch watch(s, ownLevel, [&] { return port.beaconLocked(); }, [&] { return port.abortRequested(); }, started);
        for (double elapsed = 0.0; elapsed < keyedS; elapsed = port.nowS() - started) {
            tickElapsed = elapsed;
            if (const auto stop = watch.check(port.nowS())) {
                tx.key(false);
                out.ownMaxDb = watch.ownMaxDb();
                return refuse(out, *stop);
            }
            port.waitS(kTickS);
        }
        tx.key(false);
        out.ownMaxDb = watch.ownMaxDb();
        port.phase("echo");
        const double echoUntil = port.nowS() + s.echoWaitS;
        while (port.nowS() < echoUntil) {
            if (port.abortRequested()) {
                return refuse(out, "abgebrochen");
            }
            port.waitS(kTickS);
        }
        capture = tx.stopCapture();
    } catch (const std::exception& error) {
        return refuse(out, std::string("Abgleich abgebrochen: ") + error.what());
    }

    // 8. Evaluate.
    port.phase("evaluate");
    dsp::PskEchoOptions options;
    options.expectedHz = capture.expectedHz;
    options.searchHz = s.uncertaintyHz;
    options.callsign = request.callsign;
    options.run = request.run;
    options.txStartS = txStartS;
    options.delayMaxS = kTxTailS + s.echoWaitS;
    out.echo = dsp::findPskEcho(capture.iq, capture.rateHz, options);
    if (!out.echo.found) {
        return refuse(out, out.echo.reason);
    }
    out.suggestedOffsetHz = request.currentOffsetHz - out.echo.offsetHz;
    if (std::abs(out.suggestedOffsetHz) > kOffsetLimitHz) {
        return refuse(out, "Der neue TX-Offset wäre " + numtext::fixed(out.suggestedOffsetHz, 0) +
                               " Hz und liegt außerhalb von ±" + numtext::fixed(kOffsetLimitHz, 0) + " Hz");
    }
    out.ok = true;
    return out;
}

} // namespace styxmtr::txcal
