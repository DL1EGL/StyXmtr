#include "app/rigctld.h"

#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <string_view>
#include <system_error>
#include <cmath>
#include <sstream>

#include "base/log.h"
#include "wire/float_chars.h"

namespace styxmtr::app::rigctld {

namespace {

const std::string kLog = "logrunner.cat";

std::string report(int code) {
    return "RPRT " + std::to_string(code) + "\n";
}

std::string upper(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::toupper(c)); });
    return text;
}

// Like Python's int(text): a sign is allowed, otherwise digits only. Without
// locale - under a German locale stod would otherwise misread "14074000.5".
std::optional<std::int64_t> parseInt(const std::string& text) {
    std::string_view view = text;
    if (!view.empty() && view.front() == '+') {
        view.remove_prefix(1);
    }
    std::int64_t value = 0;
    const auto [end, error] = std::from_chars(view.data(), view.data() + view.size(), value);
    if (error != std::errc() || end != view.data() + view.size() || view.empty()) {
        return std::nullopt;
    }
    return value;
}

// Like int(float(text)): truncated towards zero; nan, inf and hex numbers do not count.
std::optional<std::int64_t> parseFloatInt(const std::string& text) {
    std::string_view view = text;
    if (!view.empty() && view.front() == '+') {
        view.remove_prefix(1);
    }
    double value = 0.0;
    const auto [end, error] = wire::parseFloat(view.data(), view.data() + view.size(), value);
    if (error != std::errc() || end != view.data() + view.size() || view.empty() || !std::isfinite(value) ||
        std::abs(value) > 9.0e18) {
        return std::nullopt;
    }
    return static_cast<std::int64_t>(value);
}

const std::map<std::string, std::string> kLong = {
    {"\\get_freq", "f"},      {"\\set_freq", "F"},      {"\\get_mode", "m"},       {"\\set_mode", "M"},
    {"\\get_ptt", "t"},       {"\\set_ptt", "T"},       {"\\get_vfo", "v"},        {"\\set_vfo", "V"},
    {"\\get_split_vfo", "s"}, {"\\set_split_vfo", "S"}, {"\\get_split_freq", "i"}, {"\\quit", "q"},
    {"\\get_level", "l"},     {"\\set_level", "L"},     {"\\get_func", "u"},       {"\\set_func", "U"},
    {"\\get_rit", "j"},       {"\\set_rit", "J"},       {"\\get_xit", "z"},        {"\\set_xit", "Z"},
    {"\\get_ts", "n"},        {"\\set_ts", "N"},        {"\\get_mem", "e"},        {"\\set_mem", "E"},
    {"\\vfo_op", "G"},
};

// Write numbers without locale: fixed with `decimals` places.
std::string fixed(double value, int decimals) {
    double scale = 1.0;
    for (int i = 0; i < decimals; ++i) {
        scale *= 10.0;
    }
    const long long scaled = std::llround(std::abs(value) * scale);
    const long long whole = scaled / static_cast<long long>(scale);
    std::string out = (value < 0.0 && scaled != 0 ? "-" : "") + std::to_string(whole);
    if (decimals > 0) {
        std::string fraction = std::to_string(scaled % static_cast<long long>(scale));
        out += "." + std::string(std::size_t(decimals) - fraction.size(), '0') + fraction;
    }
    return out;
}

// Like the user interface: whole numbers without a decimal point, otherwise up to three places.
std::string compact(double value) {
    std::string out = fixed(value, 3);
    while (out.back() == '0') {
        out.pop_back();
    }
    if (out.back() == '.') {
        out.pop_back();
    }
    return out == "-0" ? "0" : out;
}

bool truthy(const QVariant& value) {
    if (value.typeId() == QMetaType::QString) {
        const QString text = value.toString();
        return !text.isEmpty() && text != QLatin1String("0") && text != QLatin1String("off") &&
               text != QLatin1String("false");
    }
    return value.toBool();
}

std::optional<double> parseNumber(const std::string& text) {
    std::string_view view = text;
    if (!view.empty() && view.front() == '+') {
        view.remove_prefix(1);
    }
    double value = 0.0;
    const auto [end, error] = wire::parseFloat(view.data(), view.data() + view.size(), value);
    if (error != std::errc() || end != view.data() + view.size() || view.empty() || !std::isfinite(value)) {
        return std::nullopt;
    }
    return value;
}

// Onto the grid of the control; whole steps go to the rig as an integer.
QVariant snapped(const Control& c, double value) {
    if (c.step > 0.0) {
        value = c.low + std::round((value - c.low) / c.step) * c.step;
    }
    value = std::clamp(value, c.low, c.high);
    if (c.step >= 1.0 && std::floor(c.step) == c.step && std::floor(c.low) == c.low) {
        return QVariant(static_cast<int>(std::llround(value)));
    }
    return QVariant(value);
}

// Hamlib's AGC numbers (rig.h): OFF 0, FAST 2, SLOW 3.
const std::vector<std::pair<int, std::string>> kAgc = {{0, "off"}, {2, "fast"}, {3, "slow"}};

// The value of a control as the protocol writes it.
std::optional<std::string> toProtocol(const Control& c, const QVariant& value) {
    if (c.type == Control::Type::Bool) {
        return std::string(truthy(value) ? "1" : "0");
    }
    if (c.type == Control::Type::Choice) {
        if (c.scale == Control::Scale::AgcEnum) {
            const std::string key = value.toString().toStdString();
            for (const auto& [number, name] : kAgc) {
                if (name == key) {
                    return std::to_string(number);
                }
            }
            return std::nullopt;
        }
        if (c.numericChoice) {
            bool ok = false;
            const double number = value.toDouble(&ok);
            return ok ? std::optional<std::string>(compact(number)) : std::nullopt;
        }
        const std::string text = value.toString().toStdString();
        return text.empty() ? std::nullopt : std::optional<std::string>(text);
    }
    bool ok = false;
    const double number = value.toDouble(&ok);
    if (!ok || !std::isfinite(number)) {
        return std::nullopt;
    }
    switch (c.scale) {
    case Control::Scale::Unit:
        return fixed(std::clamp((number - c.low) / (c.high - c.low), 0.0, 1.0), 6);
    case Control::Scale::Tenths:
        return std::to_string(std::llround(number * 10.0));
    case Control::Scale::S9Db:
        return std::to_string(std::llround(number));
    default:
        return compact(number);
    }
}

// A value from the protocol in the units of the user interface; nothing = invalid.
std::optional<QVariant> fromProtocol(const Control& c, const std::string& text) {
    if (c.type == Control::Type::Bool) {
        const std::optional<std::int64_t> number = parseInt(text);
        if (!number || (*number != 0 && *number != 1)) {
            return std::nullopt;
        }
        return QVariant(*number == 1);
    }
    if (c.type == Control::Type::Choice) {
        if (c.scale == Control::Scale::AgcEnum) {
            const std::optional<std::int64_t> number = parseInt(text);
            for (const auto& [value, name] : kAgc) {
                if (number && *number == value) {
                    return QVariant(QString::fromStdString(name));
                }
            }
            return std::nullopt;
        }
        std::string key = text;
        if (!c.choices.empty()) {
            // Upper or lower case - the keys themselves are lower case.
            std::string lower = key;
            std::transform(lower.begin(), lower.end(), lower.begin(),
                           [](unsigned char ch) { return char(std::tolower(ch)); });
            const auto found = std::find(c.choices.begin(), c.choices.end(), lower);
            if (found == c.choices.end()) {
                return std::nullopt;
            }
            key = *found;
        }
        if (c.numericChoice) {
            const std::optional<std::int64_t> number = parseInt(key);
            return number ? std::optional<QVariant>(QVariant(qlonglong(*number))) : std::nullopt;
        }
        return QVariant(QString::fromStdString(key));
    }
    if (c.scale == Control::Scale::Tenths) {
        const std::optional<std::int64_t> tenths = parseInt(text);
        if (!tenths || double(*tenths) / 10.0 < c.low - 1e-9 || double(*tenths) / 10.0 > c.high + 1e-9) {
            return std::nullopt;
        }
        return snapped(c, double(*tenths) / 10.0);
    }
    const std::optional<double> number = parseNumber(text);
    if (!number) {
        return std::nullopt;
    }
    if (c.scale == Control::Scale::Unit) {
        if (*number < 0.0 || *number > 1.0) {
            return std::nullopt;
        }
        return snapped(c, c.low + *number * (c.high - c.low));
    }
    if (*number < c.low - 1e-9 || *number > c.high + 1e-9) {
        return std::nullopt;
    }
    return snapped(c, *number);
}

int code(Outcome outcome) {
    switch (outcome) {
    case Outcome::Ok:
        return kRigOk;
    case Outcome::Rejected:
        return kRigErjcted;
    default:
        return kRigEnavail;
    }
}

// Hamlib's VFO operations (rig.h) plus our own.
const std::map<std::string, std::string> kVfoOps = {
    {"CPY", "vfo_equalize"},     // A = B: B takes over A, as on the Icom
    {"XCHG", "vfo_swap"},        // A <-> B
    {"TOGGLE", "vfo_toggle"},    // A or B
    {"UP", "tune_up"},           // one step up
    {"DOWN", "tune_down"},       // one step down
    {"BAND_UP", "band_up"},
    {"BAND_DOWN", "band_down"},
    {"TO_VFO", "memory_recall"}, // the memory key chosen with E
    {"MEM_UP", "memory_up"},     // own: next occupied memory key
    {"MEM_DOWN", "memory_down"}, // own: previous occupied memory key
    {"B_TO_A", "vfo_b_to_a"},    // own: B = A
    {"BEACON_AUTO", "beacon_auto"},
    {"EQ_FLAT", "eq_flat"},
    // TX offset calibration: start or abort; apply the result (starts the control run).
    {"TX_CAL", "tx_calibrate"},
    {"TX_CAL_APPLY", "tx_calibrate_apply"},
    // For the Logitech keypad: volume in steps, Tune with a fixed signal
    // (on/off), store a memory key.
    {"AF_UP", "af_up"},          // volume 5 % louder
    {"AF_DOWN", "af_down"},      // volume 5 % quieter
    // Switch the speaker/microphone set (MIDI and console).
    {"AF_SET1", "af_set1"},
    {"AF_SET2", "af_set2"},
    {"TUNE_SINE", "tx_tune_sine1000"},  // Tune with a 1000 Hz tone; if it is already running like that: off
    {"TUNE_TWOTONE", "tx_tune_twotone"}, // Tune with two tones
    {"TUNE_PULSE", "tx_tune_pulse"},     // Tune with a pulsed tone
    {"TUNE_NOISE", "tx_tune_noise"},     // Tune with noise 0-3000 Hz
    {"TUNE_SPEECH", "tx_tune_speech"},   // Tune with speech-shaped noise
    {"MEM_STORE", "memory_store"}, // frequency and mode onto the key chosen with E
    // MIDI and console: Recording like the buttons in its section, plus
    // expanding and collapsing the four displays.
    {"REC", "rec_record"},           // record receive on/off
    {"REC_PLAY", "rec_play"},        // transmit the recording (with PTT) or abort
    {"IQ_REC", "iq_record"},         // record I/Q on/off
    {"IQ_PLAY", "iq_play"},          // play I/Q or abort
    {"SHOW_BEACON", "panel_beacon"}, // Beacon sync
    {"SHOW_DETAIL", "panel_detail"},
    {"SHOW_MM", "panel_mmbeacon"},   // MM beacon
    {"SHOW_SPLOT", "panel_sMeter"},  // S-Plot
    // The control sections Audio to Waterfall individually, plus one key per group
    // that cycles through them and hides the previous one.
    {"SHOW_AUDIO", "panel_audioPanel"},
    {"SHOW_RX", "panel_rxPanel"},
    {"SHOW_FREEDV", "panel_freedvPanel"},
    {"SHOW_MEMORY", "panel_memories"},
    {"SHOW_RECORDING", "panel_recordingPanel"},
    {"SHOW_TX", "panel_txPanel"},
    {"SHOW_TUNE", "panel_tune"},
    {"SHOW_KEYER", "panel_voiceKeyer"},
    {"SHOW_SCOPE", "panel_scopePanel"},
    {"NEXT_DISPLAY", "panel_next1"}, // Beacon sync, Detail, MM beacon, S-Plot, then none
    {"NEXT_SECTION", "panel_next2"}, // Audio to Waterfall, then none
    // Display-only items for the display keys: date, UTC, local time.
    {"CLOCK_DATE", "clock_date"},
    {"CLOCK_UTC", "clock_utc"},
    {"CLOCK_LOCAL", "clock_local"},
};

const std::map<std::string, int> kPassband = {{"CW", 500},  {"CWR", 500},  {"RTTY", 2400}, {"RTTYR", 2400},
                                              {"AM", 6000}, {"FM", 15000}, {"WFM", 230000}};

const std::map<std::string, std::string> kRigToHamlib = {
    {"CW-R", "CWR"},     {"RTTY-R", "RTTYR"}, {"PSK", "PKTUSB"}, {"PSK-R", "PKTLSB"},
    {"USB-D", "PKTUSB"}, {"LSB-D", "PKTLSB"}, {"FM-D", "PKTFM"}, {"RADE", "PKTUSB"},
    {"RADE2", "PKTUSB"}, {"CW-D", "CW"},      {"CW-R-D", "CWR"},
};

const std::map<std::string, std::string> kDataModeName = {{"USB", "USB-D"}, {"LSB", "LSB-D"}, {"FM", "FM-D"}};

} // namespace

const std::map<std::string, std::pair<std::string, bool>>& hamlibToRig() {
    static const std::map<std::string, std::pair<std::string, bool>> table = {
        {"USB", {"USB", false}},   {"LSB", {"LSB", false}},      {"CW", {"CW", false}},     {"CWR", {"CW-R", false}},
        {"RTTY", {"RTTY", false}}, {"RTTYR", {"RTTY-R", false}}, {"AM", {"AM", false}},     {"FM", {"FM", false}},
        {"WFM", {"WFM", false}},   {"PKTUSB", {"USB", true}},    {"PKTLSB", {"LSB", true}}, {"PKTFM", {"FM", true}},
    };
    return table;
}

std::string hamlibName(const std::string& rigMode) {
    // canonical_rig_mode: upper case, "_" to "-", CWR is called CW-R.
    std::string value = upper(rigMode);
    std::replace(value.begin(), value.end(), '_', '-');
    if (value == "CWR") {
        value = "CW-R";
    } else if (value == "RTTYR") {
        value = "RTTY-R";
    } else if (value == "PSKR") {
        value = "PSK-R";
    }
    const auto it = kRigToHamlib.find(value);
    return it != kRigToHamlib.end() ? it->second : value;
}

std::optional<std::string> rigModeFor(const std::string& hamlibMode) {
    const auto it = hamlibToRig().find(upper(hamlibMode));
    if (it == hamlibToRig().end()) {
        return std::nullopt;
    }
    const auto& [mode, data] = it->second;
    if (!data) {
        return mode;
    }
    const auto named = kDataModeName.find(mode);
    return named != kDataModeName.end() ? named->second : mode;
}

const std::vector<Control>& controls() {
    using K = Control::Kind;
    using T = Control::Type;
    using S = Control::Scale;
    static const std::vector<Control> table = [] {
        std::vector<Control> out;
        const auto number = [&out](const std::string& name, const std::string& key, double low, double high,
                                   double step, Control::Scale scale = Control::Scale::Native, bool hamlib = false) {
            Control c;
            c.name = name;
            c.key = key;
            c.low = low;
            c.high = high;
            c.step = step;
            c.scale = scale;
            c.hamlib = hamlib;
            out.push_back(std::move(c));
        };
        const auto choice = [&out](const std::string& name, const std::string& key, std::vector<std::string> choices,
                                   bool numeric = false) {
            Control c;
            c.name = name;
            c.key = key;
            c.type = T::Choice;
            c.choices = std::move(choices);
            c.numericChoice = numeric;
            out.push_back(std::move(c));
        };
        const auto func = [&out](const std::string& name, const std::string& key, bool hamlib = false) {
            Control c;
            c.name = name;
            c.kind = K::Func;
            c.key = key;
            c.type = T::Bool;
            c.hamlib = hamlib;
            out.push_back(std::move(c));
        };

        // -- Hamlib levels, in Hamlib's units ---------------------------------
        number("AF", "rx/af_gain", 0, 200, 1, S::Unit, true);          // volume 0-200 %
        number("RF", "rx/rf_gain", 0, 70, 1, S::Unit, true);           // RF gain 0-70 dB
        number("SQL", "rx/squelch", 0, 100, 1, S::Unit, true);         // squelch 0-100 %
        number("NR", "rx/nr_level", 0, 100, 1, S::Unit, true);         // NR level 0-100 %
        {
            Control agc;
            agc.name = "AGC";
            agc.key = "rx/agc";
            agc.type = T::Choice;
            agc.scale = S::AgcEnum;
            agc.choices = {"off", "fast", "slow"};
            agc.hamlib = true;
            out.push_back(std::move(agc));
        }
        number("RFPOWER", "tx/rf_power", 0, 100, 1, S::Unit, true);    // power 0-100 %
        number("MICGAIN", "mic/gain_db", -20, 30, 1, S::Unit, true);   // microphone -20..+30 dB
        number("COMP", "tx/comp_level", 1, 10, 1, S::Unit, true);      // compression 1-10
        number("VOXDELAY", "vox/delay_s", 0, 2, 0.1, S::Tenths, true); // VOX delay 0-2 s
        number("ANTIVOX", "vox/antivox", 0, 100, 1, S::Unit, true);    // anti-VOX 0-100 %
        {
            Control strength;
            strength.name = "STRENGTH";
            strength.key = "meter/strength";
            strength.scale = S::S9Db;
            strength.low = -54;
            strength.high = 60;
            strength.readOnly = true;
            strength.hamlib = true;
            out.push_back(std::move(strength));
        }

        // -- own levels, in the units of the user interface --------------------
        choice("MODE", "radio/mode", {}); // the names of StyXmtr, including RADE and RADE2
        choice("BAND", "radio/band", {}); // the band keys, plus qo100
        choice("FILTER", "rx/filter", {"fil0", "fil1", "fil2", "fil3"});
        number("FILTER_WIDTH", "rx/filter_width", 100, 20000, 50);
        choice("NR_MODE", "rx/nr_mode", {"off", "omlsa"});
        choice("SQUELCH_MODE", "rx/squelch_mode", {"level", "voice"}); // level or voice
        choice("FM_DEVIATION", "rx/fm_deviation", {"2500", "5000"}, true);
        number("POWER_MAX", "radio/power_max_dbm", -35, 0, 0.5);
        number("CLIP", "tx/tx_clip", 0, 10, 1);
        choice("TBW", "tx/tbw", {"wide", "mid", "narrow"});
        number("PRESENCE", "tx/tx_presence", -6, 10, 0.5);
        choice("HIGHPASS", "tx/tx_highpass", {"0", "100", "150", "200", "250", "300"});
        number("RX_MUTE_DEPTH", "tx/tx_rx_mute_depth", 0, 100, 1);
        choice("ROGER_PEEP", "tx/roger_peep", {"off", "quindar", "cw_id"});
        number("ROGER_LEVEL", "tx/roger_level", -60, 0, 1);
        number("CW_ID_LEVEL", "tx/cw_id_level", -60, 0, 1);
        choice("TUNE_SIGNAL", "tx/tx_tune_signal", {"sine1000", "twotone", "pulse", "noise", "speech"});
        number("TUNE_POWER", "tx/tx_tune_power", 0, 100, 1);
        number("VOX_THRESHOLD", "vox/threshold_dbfs", -70, 0, 1);
        number("EQ_LOWCUT", "eq/low_cut", 50, 300, 10);
        for (int band = 1; band <= 11; ++band) {
            number("EQ_" + std::to_string(band), "eq/" + std::to_string(band), -12, 12, 0.5);
        }
        number("KEYER_PAUSE", "keyer/pause_s", 1, 120, 1);
        // Which memory is currently playing or recording (0 = none), read-only -
        // a control surface uses it to light the key.
        number("KEYER_PLAYING", "keyer/playing", 0, 8, 1);
        out.back().readOnly = true;
        number("KEYER_RECORDING", "keyer/recording", 0, 8, 1);
        out.back().readOnly = true;
        // The memory key whose frequency and mode currently apply (0 = none),
        // read-only (active memory key highlighted in colour on the keypad).
        number("MEMORY_ACTIVE", "memory/active", 0, 50, 1);
        out.back().readOnly = true;
        // The active AF set (1 or 2), read-only: its key lights up.
        number("AF_SET", "audio/af_set", 1, 2, 1);
        out.back().readOnly = true;
        choice("SCOPE_MODE", "scope/scope_mode", {"center", "fixed"});
        choice("SCOPE_SPAN", "scope/scope_span",
               {"s2_5", "s5", "s10", "s25", "s50", "s100", "s250", "s500", "s750", "s1000"});
        choice("SCOPE_EDGE", "scope/scope_edge", {"edge1", "edge2", "edge3", "edge4", "edge5", "edge6", "edge7"});
        // Zoom in the large band scope, only in FIX: level and position 0..1.
        choice("SCOPE_ZOOM", "scope/scope_zoom", {"1x", "2x", "4x", "8x", "16x"});
        number("SCOPE_ZOOM_POS", "scope/scope_zoom_pos", 0, 1, 0.001);
        number("SCOPE_REF", "scope/scope_ref", -20, 40, 0.5);
        number("SCOPE_RANGE", "scope/scope_range", 20, 90, 5);
        choice("SCOPE_RESOLUTION", "scope/scope_resolution", {"coarse", "mid", "fine", "vfine"});
        choice("SCOPE_SPEED", "scope/scope_speed", {"fast", "mid", "slow"});
        choice("SCOPE_WINDOW", "scope/scope_window", {"hann", "blackman_harris", "youssef_touil", "kaiser_bessel"});
        choice("SCOPE_PEAKS", "scope/scope_peaks", {"off", "3", "5", "7"});

        // -- Hamlib switches ---------------------------------------------------
        func("NR", "rx/nr_on", true);        // NR off or OM-LSA
        func("ANF", "rx/auto_notch", true);  // Auto-Notch
        func("SQL", "rx/squelch_on");  // squelch on/off, the threshold is L SQL
        func("MUTE", "rx/af_mute", true);    // AF Mute
        func("COMP", "tx/compressor", true); // compressor
        func("VOX", "vox/on", true);
        func("RIT", "vfo/rit", true);
        func("XIT", "vfo/xit", true);
        // -- own switches ------------------------------------------------------
        func("AUTO_RIT", "auto/rit");
        func("AUTO_VFO", "auto/vfo"); // 1 = listen, 0 = abort
        func("TX_TUNE", "tx/tx_tune");
        func("CLIP_ENV", "tx/tx_clip_envelope");
        func("RX_MUTE", "tx/tx_rx_mute");
        func("MIC_BOOST", "mic/boost");
        func("MIC_MUTE", "mic/muted");
        func("EQ", "eq/on");
        func("KEYER_REPEAT", "keyer/repeat");
        // The buttons Roger beep and CW ID (Audio): only one of them at a time.
        func("ROGER", "peep/quindar");
        func("CW_ID", "peep/cw_id");
        func("QTOC_DECODE", "tune/qtoc_decode"); // the check box beside QTOC
        // The beacon fixed by hand (1) or searched automatically (0), read-only;
        // G BEACON_AUTO switches back to automatic.
        func("BEACON_PINNED", "beacon/pinned");
        out.back().readOnly = true;
        // The TX calibration is running (1), read only; G TX_CAL starts and aborts.
        func("TX_CAL_RUNNING", "txcal/running");
        out.back().readOnly = true;
        return out;
    }();
    return table;
}

const Control* findControl(Control::Kind kind, const std::string& name) {
    const std::string wanted = upper(name);
    for (const Control& c : controls()) {
        if (c.kind == kind && c.name == wanted) {
            return &c;
        }
    }
    return nullptr;
}

const std::map<std::string, std::string>& vfoOps() {
    return kVfoOps;
}

int passbandHz(const std::string& hamlibMode) {
    const auto it = kPassband.find(hamlibMode);
    return it != kPassband.end() ? it->second : 3000;
}

bool transmitControl(const std::string& key) {
    const std::string area = key.substr(0, key.find('/'));
    for (const char* sending : {"tx", "mic", "vox", "eq", "keyer", "peep", "txcal"}) {
        if (area == sending) {
            return true;
        }
    }
    return key == "vfo/split" || key == "vfo/xit" || key == "vfo/xit_offset" || key == "radio/power_max_dbm";
}

bool transmitAction(const std::string& action) {
    for (const char* prefix : {"keyer_", "eq_", "tx_"}) {
        if (action.rfind(prefix, 0) == 0) {
            return true;
        }
    }
    return action == "rec_play" || action == "panel_txPanel" || action == "panel_audioPanel" ||
           action == "panel_voiceKeyer";
}

const std::string& dumpState(bool receiveOnly) {
    static const auto build = [](bool receiver) {
        const std::string modes = "0xdff"; // AM CW USB LSB RTTY FM WFM CWR RTTYR PKTLSB PKTUSB
        constexpr std::size_t kTxRange = 5; // its line below
        const std::vector<std::string> lines = {
            "1",
            "2",
            "0",
            "30000.000000 470000000.000000 " + modes + " -1 -1 0x3 0x0",
            "0 0 0 0 0 0 0",
            receiver ? "" : "1800000.000000 54000000.000000 " + modes + " 1000 100000 0x3 0x0",
            "0 0 0 0 0 0 0",
            modes + " 1",
            "0 0",
            "0xc0c 3000",
            "0x82 500",
            "0x110 2400",
            "0x1 6000",
            "0x20 15000",
            "0x40 230000",
            // max_rit and max_xit 2500 Hz like the sliders; then the switches
            // (COMP VOX ANF NR MUTE RIT XIT) and levels (VOXDELAY AF RF SQL NR
            // RFPOWER MICGAIN COMP AGC ANTIVOX, plus STRENGTH read-only), bits from Hamlib's rig.h.
            "0 0",
            "2500",
            "2500",
            "0",
            "0",
            "",
            "",
            "0x8102030c",
            "0x8102030c",
            "0x4043313c",
            "0x0043313c",
            "0x0",
            "0x0",
            // CPY XCHG TO_VFO UP DOWN BAND_UP BAND_DOWN TOGGLE
            "vfo_ops=0x11eb",
            receiver ? "ptt_type=0x0" : "ptt_type=0x1",
            "targetable_vfo=0x0",
            "has_set_vfo=1",
            "has_get_vfo=1",
            "has_set_freq=1",
            "has_get_freq=1",
            "has_set_conf=0",
            "has_get_conf=0",
            "has_power2mW=0",
            "has_mW2power=0",
            "timeout=0",
            "rig_model=2",
            "rigctld_version=LogRunner",
            "done",
        };
        std::string out;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            if (i == kTxRange && receiver) {
                continue; // the line of zeros after it ends the empty list
            }
            out += (i == 0 ? "" : "\n") + lines[i];
        }
        return out;
    };
    static const std::string transceiver = build(false);
    static const std::string receiver = build(true);
    return receiveOnly ? receiver : transceiver;
}

std::optional<std::string> Session::answer(const std::string& line) {
    std::istringstream in(line);
    std::vector<std::string> parts;
    for (std::string word; in >> word;) {
        parts.push_back(word);
    }
    if (parts.empty()) {
        return std::string();
    }
    const auto longName = kLong.find(parts[0]);
    const std::string command = longName != kLong.end() ? longName->second : parts[0];
    const std::vector<std::string> args(parts.begin() + 1, parts.end());
    if (command == "q" || command == "Q") {
        return std::nullopt;
    }
    if (command == "f") {
        const Reading r = rig_.reading();
        if (!r.connected || !r.freqHz) {
            return report(kRigEio);
        }
        return std::to_string(*r.freqHz) + "\n";
    }
    if (command == "F") {
        const std::optional<std::int64_t> hz = args.empty() ? std::nullopt : parseFloatInt(args.back());
        if (!hz || *hz <= 0) {
            return report(kRigEinval);
        }
        return report(rig_.setFrequency(*hz).empty() ? kRigOk : kRigErjcted);
    }
    if (command == "m") {
        const Reading r = rig_.reading();
        if (!r.connected || !r.mode || r.mode->empty()) {
            return report(kRigEio);
        }
        return *r.mode + "\n" + std::to_string(passbandHz(*r.mode)) + "\n";
    }
    if (command == "M") {
        if (args.empty()) {
            return report(kRigEinval);
        }
        const std::string mode = upper(args[0]);
        if (hamlibToRig().find(mode) == hamlibToRig().end()) {
            return report(kRigEinval);
        }
        return report(rig_.setMode(mode).empty() ? kRigOk : kRigErjcted);
    }
    if (command == "t") {
        const Reading r = rig_.reading();
        if (!r.connected) {
            return report(kRigEio);
        }
        return std::string(r.tx.value_or(false) ? "1" : "0") + "\n";
    }
    if (command == "T") {
        // 1 = PTT, 2 = microphone, 3 = data - the same for the Pluto.
        const std::optional<std::int64_t> value = args.empty() ? std::nullopt : parseInt(args.back());
        if (!value) {
            return report(kRigEinval);
        }
        const bool on = *value > 0;
        if (!rig_.setPtt(on).empty()) {
            return report(kRigErjcted);
        }
        keyed_ = on;
        deadline_ = Clock::now() + std::chrono::milliseconds(leaseMs_);
        return report(kRigOk);
    }
    if (command == "\\set_ptt_lease") {
        const std::optional<std::int64_t> ms = args.empty() ? std::nullopt : parseInt(args.back());
        if (!ms || (*ms != 0 && (*ms < Session::kLeaseMinMs || *ms > Session::kLeaseMaxMs))) {
            return report(kRigEinval);
        }
        leaseMs_ = int(*ms);
        deadline_ = Clock::now() + std::chrono::milliseconds(leaseMs_);
        return report(kRigOk);
    }
    if (command == "\\cw_key") {
        // CW key: \cw_key <0|1> [age of the edge in us].
        const std::optional<std::int64_t> value = args.empty() ? std::nullopt : parseInt(args[0]);
        const std::optional<std::int64_t> age = args.size() > 1 ? parseInt(args[1]) : std::optional<std::int64_t>(0);
        if (!value || !age || *age < 0) {
            return report(kRigEinval);
        }
        const bool down = *value > 0;
        if (!rig_.cwKey(down, *age).empty()) {
            return report(kRigErjcted);
        }
        keyed_ = down;
        deadline_ = Clock::now() + std::chrono::milliseconds(leaseMs_);
        return report(kRigOk);
    }
    if (command == "\\tuned_step") {
        // A control surface tells which step its last F came from (a turn of its
        // VFO knob); at 100 Hz and below StyXmtr shows the fine tuning view.
        const std::optional<std::int64_t> hz = args.empty() ? std::nullopt : parseInt(args.back());
        if (!hz || *hz <= 0 || *hz > 1'000'000'000) {
            return report(kRigEinval);
        }
        rig_.tunedByStep(int(*hz));
        return report(kRigOk);
    }
    if (command == "\\turn_vfo") {
        // F and \tuned_step in one, and a turn: it passes over a gap in the receive range.
        // Answers where the VFO is now.
        const std::optional<std::int64_t> hz = args.size() == 2 ? parseInt(args[0]) : std::nullopt;
        const std::optional<std::int64_t> step = args.size() == 2 ? parseInt(args[1]) : std::nullopt;
        if (!hz || *hz <= 0 || !step || *step <= 0 || *step > 1'000'000'000) {
            return report(kRigEinval);
        }
        if (!rig_.turnTo(*hz).empty()) {
            return report(kRigErjcted);
        }
        rig_.tunedByStep(int(*step));
        return std::to_string(rig_.reading().freqHz.value_or(*hz)) + "\n";
    }
    if (command == "\\get_ptt_lease") {
        return std::to_string(leaseMs_) + "\n";
    }
    if (command == "\\ptt_alive") {
        // Extends the lease without touching the rig; nothing to do without keying.
        if (keyed_) {
            deadline_ = Clock::now() + std::chrono::milliseconds(leaseMs_);
        }
        return report(kRigOk);
    }
    if (command == "v") {
        return std::string(rig_.control("vfo/vfo").toString() == QLatin1String("b") ? "VFOB\n" : "VFOA\n");
    }
    if (command == "V") {
        if (args.empty()) {
            return report(kRigEinval);
        }
        const std::string& vfo = args[0];
        const QVariant current = rig_.control("vfo/vfo");
        if (vfo == "VFOA" || vfo == "currVFO" || vfo == "Main" || vfo == "VFO") {
            // currVFO means: the one currently in effect - nothing to switch there.
            if (vfo == "currVFO" || !current.isValid() || current.toString() == QLatin1String("a")) {
                return report(kRigOk);
            }
            return report(code(rig_.act("vfo_a", {})));
        }
        if (vfo == "VFOB" || vfo == "Sub") {
            return report(code(rig_.act("vfo_b", {})));
        }
        return report(kRigEnavail);
    }
    if (command == "i") {
        // The transmit frequency with split and XIT, in the same scale as f.
        const Reading r = rig_.reading();
        if (!r.connected) {
            return report(kRigEio);
        }
        if (rig_.receiveOnly() || !r.txFreqHz) {
            return report(kRigEnavail);
        }
        return std::to_string(*r.txFreqHz) + "\n";
    }
    if (command == "s") {
        // With split, the other VFO transmits.
        const QVariant split = rig_.control("vfo/split");
        if (split.isValid() && split.toBool()) {
            return std::string(rig_.control("vfo/vfo").toString() == QLatin1String("b") ? "1\nVFOA\n" : "1\nVFOB\n");
        }
        return std::string("0\nNone\n");
    }
    if (command == "S") {
        // WSJT-X works with "None" or "Fake It"; S 1 switches the split of the user interface.
        const std::optional<std::int64_t> value = args.empty() ? std::nullopt : parseInt(args[0]);
        if (!value) {
            return report(kRigEinval);
        }
        const Outcome outcome = rig_.setControl("vfo/split", QVariant(*value != 0));
        if (*value == 0 && outcome == Outcome::Unavailable) {
            return report(kRigOk);
        }
        return report(code(outcome));
    }
    if (command == "l" || command == "u") {
        return getLevel(command == "l" ? Control::Kind::Level : Control::Kind::Func, args);
    }
    if (command == "L" || command == "U") {
        return setLevel(command == "L" ? Control::Kind::Level : Control::Kind::Func, args);
    }
    if (command == "j" || command == "z") {
        const QVariant offset = rig_.control(command == "j" ? "vfo/rit_offset" : "vfo/xit_offset");
        if (!offset.isValid()) {
            return report(rig_.reading().connected ? kRigEnavail : kRigEio);
        }
        return std::to_string(std::llround(offset.toDouble())) + "\n";
    }
    if (command == "J" || command == "Z") {
        const std::optional<std::int64_t> hz = args.empty() ? std::nullopt : parseFloatInt(args.back());
        if (!hz || std::abs(*hz) > 2500) {
            return report(kRigEinval);
        }
        return report(code(rig_.setControl(command == "J" ? "vfo/rit_offset" : "vfo/xit_offset", QVariant(int(*hz)))));
    }
    if (command == "n") {
        const QVariant step = rig_.control("radio/step");
        if (!step.isValid()) {
            return report(kRigEnavail);
        }
        return std::to_string(step.toLongLong()) + "\n";
    }
    if (command == "N") {
        const std::optional<std::int64_t> hz = args.empty() ? std::nullopt : parseFloatInt(args.back());
        // Up to 100 MHz: control surfaces set each decade digit of the display
        // (keys VFO 1Hz to VFO 100MHz).
        if (!hz || *hz < 1 || *hz > 100'000'000) {
            return report(kRigEinval);
        }
        return report(code(rig_.setControl("radio/step", QVariant(int(*hz)))));
    }
    if (command == "e") {
        return std::to_string(memoryChannel_) + "\n";
    }
    if (command == "E") {
        const std::optional<std::int64_t> channel = args.empty() ? std::nullopt : parseInt(args.back());
        if (!channel || *channel < 1 || *channel > 50) {
            return report(kRigEinval);
        }
        memoryChannel_ = int(*channel);
        return report(kRigOk);
    }
    if (command == "G") {
        return vfoOp(args);
    }
    if (command == "\\send_voice_mem" || command == "\\rec_voice_mem") {
        const std::optional<std::int64_t> slot = args.empty() ? std::nullopt : parseInt(args.back());
        if (!slot || *slot < 1) {
            return report(kRigEinval);
        }
        return report(
            code(rig_.act(command == "\\send_voice_mem" ? "keyer_play" : "keyer_record", std::to_string(*slot))));
    }
    if (command == "\\get_memories") {
        // The occupied memory keys: "1:145500000:USB 3:432100000:FM", "0" = none.
        const QVariant slots = rig_.control("memory/slots");
        if (!slots.isValid()) {
            return report(kRigEnavail);
        }
        return slots.toString().toStdString() + "\n";
    }
    if (command == "\\stop_voice_mem") {
        return report(code(rig_.act("keyer_stop", {})));
    }
    if (command == "\\load_eq_preset") {
        // The name may contain spaces: everything after the command.
        const std::size_t start = line.find_first_not_of(" \t", line.find(parts[0]) + parts[0].size());
        std::string name = start == std::string::npos ? std::string() : line.substr(start);
        while (!name.empty() && (name.back() == '\n' || name.back() == '\r' || name.back() == ' ')) {
            name.pop_back();
        }
        if (name.empty()) {
            return report(kRigEinval);
        }
        return report(code(rig_.act("eq_preset", name)));
    }
    if (command == "\\dump_controls") {
        // One line per control: kind name type range/choices access - for control surfaces.
        std::string out;
        for (const Control& c : controls()) {
            out += c.kind == Control::Kind::Level ? "level " : "func ";
            out += c.name + " ";
            if (c.type == Control::Type::Bool) {
                out += "bool";
            } else if (c.type == Control::Type::Choice) {
                std::vector<std::string> choices = c.choices;
                if (choices.empty()) {
                    const QVariant offered = rig_.control(c.key + "#choices");
                    for (const QString& entry : offered.toStringList()) {
                        choices.push_back(entry.toStdString());
                    }
                }
                out += c.scale == Control::Scale::AgcEnum ? "agc " : "choice ";
                for (std::size_t i = 0; i < choices.size(); ++i) {
                    out += (i == 0 ? "" : ",") + choices[i];
                }
            } else if (c.scale == Control::Scale::Unit) {
                out += "unit " + compact(c.low) + ".." + compact(c.high);
            } else if (c.scale == Control::Scale::Tenths) {
                out += "tenths " + compact(c.low) + ".." + compact(c.high);
            } else {
                out += "number " + compact(c.low) + ".." + compact(c.high) + " step " + compact(c.step);
            }
            out += c.readOnly ? " ro" : " rw";
            out += c.hamlib ? " hamlib\n" : " styxmtr\n";
        }
        out += "op ";
        bool first = true;
        for (const auto& [name, action] : kVfoOps) {
            out += (first ? "" : ",") + name;
            first = false;
        }
        return out + "\nRPRT 0\n";
    }
    if (command == "\\chk_vfo") {
        return std::string("0\n");
    }
    if (command == "\\dump_state") {
        return dumpState(rig_.receiveOnly()) + "\n";
    }
    if (command == "\\get_powerstat") {
        return std::string(rig_.reading().connected ? "1\n" : "0\n");
    }
    if (command == "\\get_lock_mode") {
        return std::string("0\nRPRT 0\n");
    }
    if (command == "\\get_vfo_info") {
        const Reading r = rig_.reading();
        if (!r.connected || !r.freqHz) {
            return report(kRigEio);
        }
        const std::string mode = r.mode && !r.mode->empty() ? *r.mode : "USB";
        return std::to_string(*r.freqHz) + "\n" + mode + "\n" + std::to_string(passbandHz(mode)) + "\n0\n0\n";
    }
    return report(kRigEnavail);
}

std::string Session::listNames(Control::Kind kind, bool settable) const {
    std::string out;
    for (const Control& c : controls()) {
        if (c.kind == kind && !(settable && c.readOnly)) {
            out += (out.empty() ? "" : " ") + c.name;
        }
    }
    return out + "\n";
}

std::string Session::getLevel(Control::Kind kind, const std::vector<std::string>& args) {
    if (args.empty()) {
        return report(kRigEinval);
    }
    if (args[0] == "?") {
        return listNames(kind, false);
    }
    const Control* c = findControl(kind, args[0]);
    if (c == nullptr) {
        return report(kRigEinval);
    }
    const QVariant value = rig_.control(c->key);
    if (!value.isValid()) {
        return report(rig_.reading().connected ? kRigEnavail : kRigEio);
    }
    const std::optional<std::string> text = toProtocol(*c, value);
    return text ? *text + "\n" : report(kRigEio);
}

std::string Session::setLevel(Control::Kind kind, const std::vector<std::string>& args) {
    if (args.size() == 1 && args[0] == "?") {
        return listNames(kind, true);
    }
    if (args.size() < 2) {
        return report(kRigEinval);
    }
    const Control* c = findControl(kind, args[0]);
    if (c == nullptr || c->readOnly) {
        return report(kRigEinval);
    }
    const std::optional<QVariant> value = fromProtocol(*c, args[1]);
    if (!value) {
        return report(kRigEinval);
    }
    return report(code(rig_.setControl(c->key, *value)));
}

std::string Session::vfoOp(const std::vector<std::string>& args) {
    if (args.empty()) {
        return report(kRigEinval);
    }
    if (args[0] == "?") {
        std::string out;
        for (const auto& [name, action] : kVfoOps) {
            out += (out.empty() ? "" : " ") + name;
        }
        return out + "\n";
    }
    const auto op = kVfoOps.find(upper(args[0]));
    if (op == kVfoOps.end()) {
        return report(kRigEinval);
    }
    const std::string argument = op->second == "memory_recall" || op->second == "memory_store"
                                     ? std::to_string(memoryChannel_)
                                     : std::string();
    return report(code(rig_.act(op->second, argument)));
}

// -- the server -------------------------------------------------------------------------

Server::Server(RigPort& rig, QObject* parent) : QObject(parent), rig_(rig) {
    leaseTimer_ = new QTimer(this);
    leaseTimer_->setInterval(100);
    connect(leaseTimer_, &QTimer::timeout, this, &Server::checkLeases);
    leaseTimer_->start();
}

// Dead-man timer: whoever keyed with a lease and no longer reports is
// released - even if the connection is still up (a hung control surface).
void Server::checkLeases() {
    const Session::Clock::time_point now = Session::Clock::now();
    for (auto& [socket, connection] : sessions_) {
        if (connection.session->leaseExpired(now)) {
            log::warning(kLog, "rigctld-Ausgang: PTT-Frist abgelaufen - Empfangen");
            connection.session->released();
            rig_.setPtt(false);
        }
    }
}

Server::~Server() {
    stop();
}

bool Server::start(std::uint16_t port) {
    stop();
    server_ = new QTcpServer(this);
    if (!server_->listen(QHostAddress::LocalHost, port)) {
        error_ = QStringLiteral("Port %1 ist auf diesem PC belegt. Läuft dort schon ein rigctld? (%2)")
                     .arg(port)
                     .arg(server_->errorString());
        log::warning(kLog, "rigctld-Ausgang: " + error_.toStdString());
        delete server_;
        server_ = nullptr;
        Q_EMIT changed();
        return false;
    }
    port_ = server_->serverPort();
    error_.clear();
    connect(server_, &QTcpServer::newConnection, this, &Server::accept);
    log::info(kLog, "rigctld-Ausgang auf 127.0.0.1:" + std::to_string(port_));
    Q_EMIT changed();
    return true;
}

void Server::stop() {
    // The connections first: whoever has keyed releases.
    std::vector<QTcpSocket*> sockets;
    for (const auto& [socket, connection] : sessions_) {
        sockets.push_back(socket);
    }
    for (QTcpSocket* socket : sockets) {
        socket->disconnect(this);
        gone(socket);
        socket->abort();
        socket->deleteLater();
    }
    if (server_ != nullptr) {
        server_->close();
        delete server_;
        server_ = nullptr;
        Q_EMIT changed();
    }
}

bool Server::running() const {
    return server_ != nullptr && server_->isListening();
}

QVariantMap Server::status() const {
    return {{QStringLiteral("running"), running()},
            {QStringLiteral("host"), QStringLiteral("127.0.0.1")},
            {QStringLiteral("port"), int(port_)},
            {QStringLiteral("clients"), clients()},
            {QStringLiteral("error"), error_}};
}

void Server::accept() {
    while (server_ != nullptr && server_->hasPendingConnections()) {
        QTcpSocket* socket = server_->nextPendingConnection();
        sessions_[socket] = Connection{std::make_unique<Session>(rig_), {}};
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
        connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
            gone(socket);
            socket->deleteLater();
        });
        Q_EMIT changed();
    }
}

void Server::read(QTcpSocket* socket) {
    auto it = sessions_.find(socket);
    if (it == sessions_.end()) {
        return;
    }
    it->second.buffer += socket->readAll().toStdString();
    for (std::size_t end = it->second.buffer.find('\n'); end != std::string::npos; end = it->second.buffer.find('\n')) {
        const std::string line = it->second.buffer.substr(0, end + 1);
        it->second.buffer.erase(0, end + 1);
        const std::optional<std::string> reply = it->second.session->answer(line);
        if (!reply) {
            socket->disconnectFromHost();
            return;
        }
        if (!reply->empty()) {
            socket->write(reply->data(), qint64(reply->size()));
        }
        it = sessions_.find(socket);
        if (it == sessions_.end()) {
            return;
        }
    }
}

// Transmit protection: whoever has keyed and disappears releases.
void Server::gone(QTcpSocket* socket) {
    const auto it = sessions_.find(socket);
    if (it == sessions_.end()) {
        return;
    }
    const bool keyed = it->second.session->keyed();
    sessions_.erase(it);
    if (keyed) {
        log::warning(kLog, "rigctld-Ausgang: Verbindung weg waehrend PTT - Empfangen");
        rig_.setPtt(false);
    }
    Q_EMIT changed();
}

} // namespace styxmtr::app::rigctld
