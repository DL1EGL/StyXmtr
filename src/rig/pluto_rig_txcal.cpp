// TX offset calibration on the real rig: the run from txcal/session.h.
//
// A job in its own thread: tx_calibrate_start starts it, tx_calibrate_status
// says where it is and what came out, tx_calibrate_abort stops it. The job does
// not apply the TX offset; the user decides.
//
// The measuring signal is the spread PSK frame from dsp/pskcal.h, played once
// through the tune path (the speech chain is bypassed as with every tune
// signal). In USB its centre lies 1500 Hz above the transmit frequency, in LSB
// below it. The capture takes reception behind the beacon correction, mixes
// that centre to 0 Hz and decimates to 48 kHz.
#include "rig/pluto_rig.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>

#include "core/numtext.h"
#include "dsp/pskcal.h"
#include "rig/pluto_rig_util.h"
#include "base/log.h"
#include "base/threads.h"
#include "txcal/session.h"

namespace styxmtr::rig {

using wire::Value;

namespace {

// Factory default of the search: a Pluto with a TCXO (±2 ppm at 2400 MHz).
constexpr double kDefaultUncertaintyHz = 5'000.0;
// The capture reaches no further: 48 kHz, filter edge 20 kHz.
constexpr double kMaxUncertaintyHz = 18'000.0;
constexpr double kCaptureRateHz = 48'000.0;
constexpr double kCaptureCutoffHz = 20'000.0;

double steadyS() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

Value listOf(const std::vector<std::string>& texts) {
    Value out = Value::list();
    for (const std::string& t : texts) {
        out.append(Value::string(t));
    }
    return out;
}

Value numberOr(std::optional<double> v) {
    return v ? Value::number(*v) : Value::null();
}

std::optional<double> optionalNumber(const Value& options, const char* key) {
    const Value* v = options.kind() == Value::Kind::Map ? options.find(key) : nullptr;
    if (!v || v->isNull()) {
        return std::nullopt;
    }
    return finiteNumber(*v, key);
}

} // namespace

// The rig as the device of the run.
class TxCalPort : public txcal::Port {
public:
    TxCalPort(PlutoRig& rig, double centreHz, std::string callsign, int run)
        : rig_(rig), centreHz_(centreHz), callsign_(std::move(callsign)), run_(run) {}

    bool beaconLocked() override {
        std::lock_guard lock(rig_.mutex_);
        std::lock_guard chain(rig_.chainMutex_);
        // Without the beacon correction the capture carries the LNB drift:
        // counts as not locked, so the run refuses or stops sending.
        return rig_.open_ && !rig_.direct_ && rig_.beaconCorrection_ && rig_.tracker_ &&
               rig_.tracker_->state().locked();
    }
    double beaconDownlinkHz() override {
        std::lock_guard lock(rig_.mutex_);
        std::lock_guard chain(rig_.chainMutex_);
        return rig_.tracker_ ? rig_.tracker_->beacon().downlinkHz : 0.0;
    }
    double binHz() override {
        std::lock_guard lock(rig_.mutex_);
        std::lock_guard chain(rig_.chainMutex_);
        return rig_.spectrum_ ? rig_.spectrum_->binHz() : 1.0;
    }
    std::optional<txcal::Snapshot> snapshot(double downlinkHz, double widthHz, double aroundHz) override {
        auto raw = rig_.bandSnapshotRaw(downlinkHz, widthHz, aroundHz);
        if (!raw) {
            return std::nullopt;
        }
        return txcal::Snapshot{std::move(raw->first), raw->second};
    }
    void transmit(bool on) override {
        if (on) {
            const double rate = double(rig_.config_.integer("audio_rate_hz"));
            auto frame = std::make_shared<dsp::TuneTone>(rate, "pskcal", dsp::pskcal::audio(rate, callsign_, run_));
            rig_.tuneOn(std::move(frame));
            keyed_ = true;
            return;
        }
        release();
    }
    void startCapture() override {
        // First mutex_, then txCalMutex_, never the other way round: process() holds both in this order.
        double rate = 0.0;
        {
            std::lock_guard lock(rig_.mutex_);
            rate = rig_.rateHz_;
        }
        std::lock_guard cal(rig_.txCalMutex_);
        rig_.txCalCentreHz_ = centreHz_;
        rig_.txCalNco_ = std::make_unique<dsp::Nco>(rate);
        rig_.txCalDecim_ = std::make_unique<dsp::Decimator>(rate, kCaptureRateHz, kCaptureCutoffHz);
        rig_.txCalIq_.clear();
        rig_.txCalCapturing_ = true;
    }
    txcal::Capture stopCapture() override {
        std::lock_guard cal(rig_.txCalMutex_);
        rig_.txCalCapturing_ = false;
        txcal::Capture out;
        out.rateHz = rig_.txCalDecim_ ? rig_.txCalDecim_->rateOut() : kCaptureRateHz;
        out.expectedHz = 0.0; // mixed to 0 Hz
        out.iq = std::move(rig_.txCalIq_);
        rig_.txCalIq_.clear();
        rig_.txCalNco_.reset();
        rig_.txCalDecim_.reset();
        return out;
    }
    double nowS() override { return steadyS(); }
    void waitS(double seconds) override { std::this_thread::sleep_for(std::chrono::duration<double>(seconds)); }
    bool abortRequested() override { return rig_.txCalAbort_ || rig_.stopping_; }
    void phase(const std::string& key) override {
        std::lock_guard cal(rig_.txCalMutex_);
        rig_.txCalStatus_.set("phase", Value::string(key));
    }
    void trace(const std::string& line) override { log::info(log::kRig, line); }

    // Afterwards always: frame and PTT off.
    void release() {
        if (!keyed_) {
            return;
        }
        keyed_ = false;
        try {
            rig_.tuneOff();
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("TX-Abgleich: Senden aus: ") + error.what());
        }
    }

private:
    PlutoRig& rig_;
    double centreHz_;
    std::string callsign_;
    int run_;
    bool keyed_ = false;
};

// In the processing thread: mix the block to the signal centre and decimate.
void PlutoRig::txCalCapture(const device::Samples& block, double shiftHz) {
    std::lock_guard cal(txCalMutex_);
    if (!txCalCapturing_ || !txCalNco_ || !txCalDecim_) {
        return;
    }
    try {
        txCalNco_->setShift(shiftHz);
        const dsp::CVec narrow = (*txCalDecim_)((*txCalNco_)(block));
        txCalIq_.insert(txCalIq_.end(), narrow.begin(), narrow.end());
    } catch (const std::exception& error) {
        txCalCapturing_ = false;
        log::error(log::kRig, std::string("TX-Abgleich: Mitschnitt beendet: ") + error.what());
    }
}

void PlutoRig::txCalRefuseWhileRunning(const char* what) {
    if (txCalRunning_) {
        throw refused(std::string(what) + " geht nicht, solange der TX-Abgleich läuft.");
    }
}

namespace {

// A run without result leaves its capture behind for offline analysis:
// <dir>/qtoc_<time>_<run>.cf32 (complex float32, interleaved I/Q) and a .txt
// beside it. Only the last few are kept.
std::string writeFailedCapture(const std::string& dir, const txcal::Outcome& out, const std::string& callsign, int run,
                               double centreHz) {
    constexpr int kKeep = 10;
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path folder(std::u8string(dir.begin(), dir.end()));
    fs::create_directories(folder, ec);
    std::vector<fs::path> old;
    for (const auto& entry : fs::directory_iterator(folder, ec)) {
        if (entry.path().filename().string().rfind("qtoc_", 0) == 0 && entry.path().extension() == ".cf32") {
            old.push_back(entry.path());
        }
    }
    std::sort(old.begin(), old.end());
    while (int(old.size()) >= kKeep) {
        fs::remove(old.front(), ec);
        fs::path text = old.front();
        fs::remove(text.replace_extension(".txt"), ec);
        old.erase(old.begin());
    }
    const std::time_t now = std::time(nullptr);
    char stamp[32];
    std::strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", std::gmtime(&now));
    const fs::path base = folder / ("qtoc_" + std::string(stamp) + "_" + std::to_string(run));
    {
        std::ofstream iq(fs::path(base).replace_extension(".cf32"), std::ios::binary);
        for (const auto& v : out.capture.iq) {
            const float pair[2] = {float(v.real()), float(v.imag())};
            iq.write(reinterpret_cast<const char*>(pair), sizeof pair);
        }
        if (!iq) {
            return {};
        }
    }
    std::ofstream text(fs::path(base).replace_extension(".txt"));
    text << "rate_hz " << numtext::fixed(out.capture.rateHz, 1) << '\n'
         << "expected_hz " << numtext::fixed(out.capture.expectedHz, 1) << '\n'
         << "centre_downlink_hz " << numtext::fixed(centreHz, 1) << '\n'
         << "tx_start_s " << numtext::fixed(out.txStartS, 3) << '\n'
         << "tx_seconds " << numtext::fixed(out.txSeconds, 2) << '\n'
         << "callsign " << callsign << '\n'
         << "run " << run << '\n'
         << "reason " << out.reason << '\n';
    const std::u8string name = fs::path(base).replace_extension(".cf32").u8string();
    return std::string(name.begin(), name.end());
}

} // namespace

Value PlutoRig::txCalibrateStart(const Value& options) {
    const double uncertainty = optionalNumber(options, "uncertainty_hz").value_or(kDefaultUncertaintyHz);
    const Value* callArg = options.kind() == Value::Kind::Map ? options.find("callsign") : nullptr;
    const Value* controlArg = options.kind() == Value::Kind::Map ? options.find("control") : nullptr;
    const Value* dirArg = options.kind() == Value::Kind::Map ? options.find("capture_dir") : nullptr;
    const std::string captureDir = dirArg && !dirArg->isNull() ? dirArg->asString() : std::string();
    const bool control = controlArg && truthy(*controlArg);
    if (uncertainty <= 0.0 || uncertainty > kMaxUncertaintyHz) {
        throw refused("Suchbereich ±" + numtext::fixed(uncertainty, 0) + " Hz: erlaubt sind bis ±" +
                      numtext::fixed(kMaxUncertaintyHz, 0) + " Hz.");
    }
    if (txCalRunning_) {
        throw refused("Der TX-Abgleich läuft schon.");
    }
    txCalibrateJoin(); // the previous thread is finished, only collect it
    std::string callsign = callArg && !callArg->isNull() ? callArg->asString() : config_.text("callsign");
    callsign = dsp::pskcal::normalizeCallsign(callsign);
    if (callsign.empty()) {
        throw refused(
            "Der TX-Abgleich braucht das eigene Rufzeichen, das Messsignal trägt es. Es steht in den Einstellungen unter TRX-Steuerung, sonst nimmt StyXmtr das registrierte.");
    }
    double centre = 0.0;
    double currentOffset = 0.0;
    double xit = 0.0;
    {
        std::lock_guard lock(mutex_);
        if (!open_ || !txchain_) {
            throw refused("Der TX-Abgleich braucht einen verbundenen Pluto mit Sendezweig.");
        }
        if (direct_) {
            throw refused("Der TX-Abgleich geht nur auf QO-100, nicht auf einem direkten Band.");
        }
        if (deafWhileTransmitting()) {
            throw refused("Der TX-Abgleich hört das eigene Signal mit und braucht deshalb Duplex "
                          "(Einstellungen > TRX-Steuerung, Betriebsart).");
        }
        if (!beaconCorrection_) {
            throw refused("Der TX-Abgleich braucht die Bakenkorrektur, sonst misst er die Drift des LNB mit. "
                          "Sie lässt sich unter Einstellungen > TRX-Steuerung einschalten.");
        }
        const bool usb = mode_ == "USB" || mode_ == "USB-D";
        const bool lsb = mode_ == "LSB" || mode_ == "LSB-D";
        if (!usb && !lsb) {
            throw refused("Der TX-Abgleich braucht USB oder LSB, eingestellt ist " + mode_ + ".");
        }
        if (txOn_) {
            throw refused("Während gesendet wird, beginnt kein TX-Abgleich.");
        }
        const double subcarrier = dsp::pskcal::kSubcarrierHz;
        // The search stays on the VFO frequency; XIT moves only the frame (session.h).
        xit = vfo_.xit ? double(pyRoundInt(vfo_.xitOffset)) : 0.0;
        centre = double(txFrequencyHz()) - xit + (usb ? subcarrier : -subcarrier);
        currentOffset = txOffsetHz_.value_or(config_.number("tx_offset_hz"));
    }
    txcal::Request request;
    request.centreDownlinkHz = centre;
    request.currentOffsetHz = currentOffset;
    request.xitHz = xit;
    request.callsign = callsign;
    request.settings.uncertaintyHz = uncertainty;
    int run = 0;
    {
        std::lock_guard cal(txCalMutex_);
        txCalRun_ = (txCalRun_ + 1) & 0x0F;
        run = txCalRun_;
        request.run = run;
        txCalStatus_ = Value::map();
        txCalStatus_.set("running", Value::boolean(true));
        txCalStatus_.set("done", Value::boolean(false));
        txCalStatus_.set("control", Value::boolean(control));
        txCalStatus_.set("phase", Value::string("start"));
        txCalStatus_.set("centre_hz", Value::number(centre));
        txCalStatus_.set("current_offset_hz", Value::number(currentOffset));
        txCalStatus_.set("xit_hz", Value::number(xit));
        txCalStatus_.set("uncertainty_hz", Value::number(uncertainty));
        txCalStatus_.set("run", Value::integer(run));
    }
    txCalAbort_ = false;
    txCalRunning_ = true;
    log::info(log::kRig, std::string(control ? "TX-Abgleich (Kontrolle)" : "TX-Abgleich") + " beginnt: Mitte " +
                             numtext::fixed(centre / 1e6, 6) + " MHz, ±" + numtext::fixed(uncertainty, 0) + " Hz, " +
                             (xit != 0.0 ? "XIT " + numtext::fixed(xit, 0) + " Hz, " : std::string()) + callsign +
                             ", Lauf " + std::to_string(run));
    txCalThread_ = std::thread([this, request, centre, callsign, run, captureDir] {
        threads::nameCurrentThread("styxmtr-txcal");
        TxCalPort port(*this, centre, callsign, run);
        txcal::Outcome out;
        try {
            out = txcal::runCalibration(port, request);
        } catch (const std::exception& error) {
            out.ok = false;
            out.reason = std::string("TX-Abgleich abgebrochen: ") + error.what();
        }
        port.release();
        if (!out.ok && !captureDir.empty() && !out.capture.iq.empty()) {
            const std::string file = writeFailedCapture(captureDir, out, callsign, run, centre);
            if (!file.empty()) {
                log::info(log::kRig, "TX-Abgleich: Aufnahme gespeichert in " + file);
            }
        }
        {
            std::lock_guard cal(txCalMutex_);
            txCalCapturing_ = false;
            Value& s = txCalStatus_;
            s.set("running", Value::boolean(false));
            s.set("done", Value::boolean(true));
            s.set("ok", Value::boolean(out.ok));
            s.set("reason", Value::string(out.reason));
            s.set("transmitted", Value::boolean(out.transmitted));
            s.set("tx_seconds", Value::number(out.txSeconds));
            s.set("listen_db", numberOr(out.listenDb));
            const bool measured = out.echo.found || !out.echo.callsign.empty();
            s.set("offset_hz", measured ? Value::number(out.echo.offsetHz) : Value::null());
            s.set("prominence_db", Value::number(std::isfinite(out.echo.prominenceDb) ? out.echo.prominenceDb : -99.0));
            s.set("spread_hz", Value::number(out.echo.spreadHz));
            s.set("drift_limit_hz", Value::number(out.echo.driftLimitHz));
            s.set("delay_s", Value::number(out.echo.delayS));
            s.set("cn0_db_hz", Value::number(out.echo.cn0DbHz));
            s.set("callsign_heard", Value::string(out.echo.callsign));
            s.set("payload_matches", Value::integer(out.echo.payloadMatches));
            s.set("payload_by_crc", Value::boolean(out.echo.payloadByCrc));
            s.set("suggested_offset_hz", out.ok ? Value::number(out.suggestedOffsetHz) : Value::null());
            s.set("notes", listOf(out.notes));
        }
        log::info(log::kRig,
                  out.ok ? "TX-Abgleich: Ablage " + numtext::fixed(out.echo.offsetHz, 1) + " Hz, C/N0 " +
                               numtext::fixed(out.echo.cn0DbHz, 1) + " dBHz, Laufzeit " +
                               numtext::fixed(out.echo.delayS, 2) + " s, vorgeschlagener TX-Offset " +
                               numtext::fixed(out.suggestedOffsetHz, 0) + " Hz, Rufzeichen " +
                               (out.echo.payloadByCrc
                                    ? std::string("gelesen")
                                    : "verglichen (" + std::to_string(out.echo.payloadMatches) + " von 80 Bits)")
                         : "TX-Abgleich ohne Ergebnis: " + out.reason);
        txCalRunning_ = false;
    });
    return txCalibrateStatus();
}

Value PlutoRig::txCalibrateStatus() {
    std::lock_guard cal(txCalMutex_);
    if (txCalStatus_.isNull()) {
        Value idle = Value::map();
        idle.set("running", Value::boolean(false));
        idle.set("done", Value::boolean(false));
        return idle;
    }
    return txCalStatus_;
}

void PlutoRig::txCalibrateAbort() {
    txCalAbort_ = true;
}

void PlutoRig::txCalibrateJoin() {
    if (txCalRunning_) {
        txCalAbort_ = true;
    }
    if (txCalThread_.joinable() && txCalThread_.get_id() != std::this_thread::get_id()) {
        txCalThread_.join();
    }
}

} // namespace styxmtr::rig
