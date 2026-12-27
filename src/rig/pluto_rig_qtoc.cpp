// QTOC-Decode: reads the QTOC measuring frames of other stations on the
// receive frequency and reports their callsigns.
//
// While it is on, the receive path hands a narrow copy around the dial
// frequency plus the subcarrier (1500 Hz above in USB, below in LSB) to a ring
// of the last few seconds. A thread runs the detector over that ring every few
// seconds, in its reading mode (any callsign, by CRC only), and keeps what it
// read for a while. The application polls it and shows the callsigns above the
// band scope.

#include "rig/pluto_rig.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "base/log.h"
#include "base/threads.h"
#include "core/numtext.h"
#include "dsp/pskcal.h"
#include "rig/pluto_rig_util.h"

namespace styxmtr::rig {

using wire::Value;

namespace {

constexpr double kRateHz = 48'000.0;
constexpr double kCutoffHz = 20'000.0;
// The ring holds one frame (4.4 s) with room to spare, and the detector runs
// often enough that every frame lies whole in one of its windows.
constexpr double kWindowS = 8.0;
constexpr double kStepS = 3.0;
// A frame of another station may sit this far from the dial frequency plus
// subcarrier (its own transmit error and dial).
constexpr double kSearchHz = 3'000.0;
// What was read is kept this long; the application shows it for 5 s.
constexpr double kKeepS = 30.0;

double nowS() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace

Value PlutoRig::qtocDecodeSet(bool on) {
    if (!on) {
        qtocDecodeJoin();
        return qtocDecodeStatus();
    }
    if (qtocDecode_) {
        return qtocDecodeStatus();
    }
    qtocDecodeJoin(); // a finished thread, only collect it
    {
        std::lock_guard q(qtocMutex_);
        qtocCentreHz_ = 0.0;
        qtocNco_.reset();
        qtocDecim_.reset();
        qtocIq_.clear();
    }
    qtocDecode_ = true;
    qtocThread_ = std::thread([this] { qtocLoop(); });
    log::info(log::kRig, "QTOC-Decode ein");
    return qtocDecodeStatus();
}

void PlutoRig::qtocDecodeJoin() {
    const bool was = qtocDecode_.exchange(false);
    if (qtocThread_.joinable()) {
        qtocThread_.join();
    }
    std::lock_guard q(qtocMutex_);
    qtocCentreHz_ = 0.0;
    qtocNco_.reset();
    qtocDecim_.reset();
    qtocIq_.clear();
    if (was) {
        log::info(log::kRig, "QTOC-Decode aus");
    }
}

Value PlutoRig::qtocDecodeStatus() {
    std::lock_guard q(qtocMutex_);
    Value out = Value::map();
    out.set("on", Value::boolean(qtocDecode_.load()));
    out.set("centre_hz", Value::number(qtocCentreHz_));
    Value heard = Value::list();
    const double now = nowS();
    for (const QtocHeard& h : qtocHeard_) {
        Value one = Value::map();
        one.set("callsign", Value::string(h.callsign));
        one.set("hz", Value::number(h.hz));
        one.set("cn0_db_hz", Value::number(h.cn0DbHz));
        one.set("run", Value::integer(h.run));
        one.set("age_s", Value::number(now - h.atS));
        heard.append(std::move(one));
    }
    out.set("heard", std::move(heard));
    return out;
}

void PlutoRig::qtocCapture(const device::Samples& block, double shiftHz) {
    std::lock_guard q(qtocMutex_);
    if (!qtocDecode_ || qtocCentreHz_ == 0.0) {
        return;
    }
    try {
        if (!qtocNco_) {
            qtocNco_ = std::make_unique<dsp::Nco>(qtocInRateHz_);
            qtocDecim_ = std::make_unique<dsp::Decimator>(qtocInRateHz_, kRateHz, kCutoffHz);
        }
        qtocNco_->setShift(shiftHz);
        const dsp::CVec narrow = (*qtocDecim_)((*qtocNco_)(block));
        qtocIq_.insert(qtocIq_.end(), narrow.begin(), narrow.end());
        qtocRefused_.clear();
        const auto keep = std::size_t(kWindowS * qtocDecim_->rateOut());
        if (qtocIq_.size() > keep + keep / 4) {
            qtocIq_.erase(qtocIq_.begin(), qtocIq_.end() - std::ptrdiff_t(keep));
        }
    } catch (const std::exception& error) {
        qtocIq_.clear();
        // Once, not per block (17 Dec 2026: 600 lines in a minute).
        if (error.what() != qtocRefused_) {
            qtocRefused_ = error.what();
            log::error(log::kRig, std::string("QTOC-Decode: Mitschnitt gestört: ") + error.what());
        }
    }
}

void PlutoRig::qtocLoop() {
    threads::nameCurrentThread("styxmtr-qtoc");
    double next = nowS() + kStepS;
    while (qtocDecode_ && !stopping_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        // Where to listen: dial plus subcarrier, only on QO-100.
        double centre = 0.0;
        double rate = 0.0;
        {
            std::lock_guard lock(mutex_);
            if (open_ && !direct_ && freqHz_ != 0) {
                const bool lower = mode_.rfind("LSB", 0) == 0;
                centre = double(freqHz_) + (lower ? -1.0 : 1.0) * dsp::pskcal::kSubcarrierHz;
            }
            rate = rateHz_;
        }
        dsp::CVec window;
        double windowRate = 0.0;
        {
            std::lock_guard q(qtocMutex_);
            if (centre != qtocCentreHz_ || rate != qtocInRateHz_) {
                // Tuned elsewhere: start the ring afresh.
                qtocCentreHz_ = centre;
                qtocInRateHz_ = rate;
                qtocNco_.reset();
                qtocDecim_.reset();
                qtocIq_.clear();
                next = nowS() + kStepS;
                continue;
            }
            const double now = nowS();
            qtocHeard_.erase(std::remove_if(qtocHeard_.begin(), qtocHeard_.end(),
                                            [now](const QtocHeard& h) { return now - h.atS > kKeepS; }),
                             qtocHeard_.end());
            if (now < next || !qtocDecim_) {
                continue;
            }
            next = now + kStepS;
            windowRate = qtocDecim_->rateOut();
            if (double(qtocIq_.size()) / windowRate < dsp::pskcal::frameS() + 0.5) {
                continue;
            }
            window = qtocIq_;
        }
        dsp::PskEchoOptions options;
        options.decode = true;
        options.expectedHz = 0.0; // mixed to the centre
        options.searchHz = kSearchHz;
        dsp::PskEchoResult r;
        try {
            const threads::BackgroundScope background; // a search may wait, the receive chain may not
            r = dsp::findPskEcho(window, windowRate, options);
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("QTOC-Decode: ") + error.what());
            continue;
        }
        if (!r.found || r.callsign.empty()) {
            continue;
        }
        const double hz = centre + r.frequencyHz;
        std::lock_guard q(qtocMutex_);
        // The same frame lies in two windows: once is enough.
        const bool known = std::any_of(qtocHeard_.begin(), qtocHeard_.end(), [&](const QtocHeard& h) {
            return h.callsign == r.callsign && h.run == r.run && std::abs(h.hz - hz) < 50.0 && nowS() - h.atS < 15.0;
        });
        if (known) {
            continue;
        }
        qtocHeard_.push_back({r.callsign, hz, r.cn0DbHz, r.run, nowS()});
        log::info(log::kRig, "QTOC-Decode: " + r.callsign + " bei " + numtext::fixed(hz / 1e6, 6) + " MHz, C/N0 " +
                                 numtext::fixed(r.cn0DbHz, 0) + " dBHz");
    }
}

} // namespace styxmtr::rig
