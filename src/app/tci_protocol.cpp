#include "app/tci_protocol.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>

#include "base/le_bytes.h"
#include "core/numtext.h"
#include "dsp/volume.h"

namespace styxmtr::app::tci {

namespace {

std::string trimmed(const std::string& text) {
    const char* blanks = " \t\r\n";
    const std::size_t begin = text.find_first_not_of(blanks);
    return begin == std::string::npos ? std::string() : text.substr(begin, text.find_last_not_of(blanks) - begin + 1);
}

std::uint32_t get32(const char* data) {
    std::uint32_t v = 0;
    for (int i = 0; i < 4; ++i) {
        v |= std::uint32_t(static_cast<unsigned char>(data[i])) << (8 * i);
    }
    return v;
}

void putSample(std::string& out, Format format, float value) {
    const double v = std::clamp(double(value), -1.0, 1.0);
    switch (format) {
    case Format::Int16:
        base::put16(out, static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(v * 32767.0))));
        break;
    case Format::Int24: {
        const auto n = static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(v * 8388607.0)));
        out.push_back(char(n & 0xFF));
        out.push_back(char((n >> 8) & 0xFF));
        out.push_back(char((n >> 16) & 0xFF));
        break;
    }
    case Format::Int32:
        base::put32(out, static_cast<std::uint32_t>(static_cast<std::int32_t>(std::llround(v * 2147483647.0))));
        break;
    case Format::Float32:
        base::put32(out, std::bit_cast<std::uint32_t>(float(v)));
        break;
    }
}

double getSample(const char* data, Format format) {
    switch (format) {
    case Format::Int16:
        return double(static_cast<std::int16_t>(static_cast<std::uint16_t>(
                   static_cast<unsigned char>(data[0]) | (static_cast<unsigned char>(data[1]) << 8)))) /
               32768.0;
    case Format::Int24: {
        const std::uint32_t n = std::uint32_t(static_cast<unsigned char>(data[0])) << 8 |
                                std::uint32_t(static_cast<unsigned char>(data[1])) << 16 |
                                std::uint32_t(static_cast<unsigned char>(data[2])) << 24;
        return double(static_cast<std::int32_t>(n)) / 2147483648.0;
    }
    case Format::Int32:
        return double(static_cast<std::int32_t>(get32(data))) / 2147483648.0;
    case Format::Float32: {
        const float v = std::bit_cast<float>(get32(data));
        return std::isfinite(v) ? double(v) : 0.0;
    }
    }
    return 0.0;
}

} // namespace

std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; });
    return text;
}

std::vector<Command> parseCommands(const std::string& text) {
    std::vector<Command> out;
    for (std::size_t begin = 0; begin < text.size();) {
        const std::size_t end = std::min(text.find(';', begin), text.size());
        const std::string part = text.substr(begin, end - begin);
        begin = end + 1;
        const std::size_t colon = part.find(':');
        Command c;
        c.name = lower(trimmed(part.substr(0, colon)));
        if (c.name.empty()) {
            continue;
        }
        if (colon != std::string::npos) {
            const std::string rest = part.substr(colon + 1);
            for (std::size_t at = 0; at <= rest.size();) {
                const std::size_t comma = std::min(rest.find(',', at), rest.size());
                if (std::string arg = trimmed(rest.substr(at, comma - at)); !arg.empty()) {
                    c.args.push_back(std::move(arg));
                }
                at = comma + 1;
            }
        }
        out.push_back(std::move(c));
    }
    return out;
}

std::string command(const std::string& name, const std::vector<std::string>& args) {
    std::string out = name;
    for (std::size_t i = 0; i < args.size(); ++i) {
        out += (i == 0 ? ':' : ',') + args[i];
    }
    return out + ';';
}

bool parseBool(const std::string& text) {
    return text == "1" || lower(text) == "true";
}

std::optional<std::int64_t> parseInteger(const std::string& text) {
    std::int64_t value = 0;
    const char* end = text.data() + text.size();
    const auto [stopped, error] = std::from_chars(text.data(), end, value);
    // A fraction is cut off: some programs send "7100000.0".
    if (error != std::errc() || (stopped != end && *stopped != '.')) {
        return std::nullopt;
    }
    return value;
}

std::string formatName(Format format) {
    static const std::array<std::string, 4> names = {"int16", "int24", "int32", "float32"};
    return names[std::size_t(format)];
}

std::optional<Format> formatFor(const std::string& name) {
    for (const Format format : {Format::Int16, Format::Int24, Format::Int32, Format::Float32}) {
        if (formatName(format) == lower(name)) {
            return format;
        }
    }
    return std::nullopt;
}

std::size_t bytesPerSample(Format format) {
    return format == Format::Int16 ? 2 : format == Format::Int24 ? 3 : 4;
}

std::string packHeader(const Header& header) {
    std::string out;
    out.reserve(kHeaderBytes);
    base::put32(out, header.receiver);
    base::put32(out, header.rateHz);
    base::put32(out, std::uint32_t(header.format));
    base::put32(out, 0); // codec
    base::put32(out, 0); // crc
    base::put32(out, header.length);
    base::put32(out, std::uint32_t(header.type));
    base::put32(out, header.channels);
    base::put32(out, header.count);
    out.resize(kHeaderBytes, '\0');
    return out;
}

std::optional<Header> unpackHeader(const char* data, std::size_t size) {
    if (size < kHeaderBytes) {
        return std::nullopt;
    }
    const std::uint32_t format = get32(data + 8);
    const std::uint32_t type = get32(data + 24);
    if (format > std::uint32_t(Format::Float32) || type > std::uint32_t(Stream::LineOut)) {
        return std::nullopt;
    }
    Header out;
    out.receiver = get32(data);
    out.rateHz = get32(data + 4);
    out.format = Format(format);
    out.length = get32(data + 20);
    out.type = Stream(type);
    out.channels = get32(data + 28);
    out.count = get32(data + 32);
    return out;
}

std::string packAudio(Header header, const std::vector<float>& mono) {
    header.length = std::uint32_t(mono.size() * header.channels);
    std::string out = packHeader(header);
    out.reserve(kHeaderBytes + header.length * bytesPerSample(header.format));
    for (const float value : mono) {
        for (std::uint32_t channel = 0; channel < header.channels; ++channel) {
            putSample(out, header.format, value);
        }
    }
    return out;
}

std::string packIq(Header header, const std::complex<float>* samples, std::size_t count) {
    header.type = Stream::Iq;
    header.format = Format::Float32;
    header.channels = 2;
    header.length = std::uint32_t(count * 2);
    std::string out = packHeader(header);
    out.reserve(kHeaderBytes + count * 8);
    for (std::size_t i = 0; i < count; ++i) {
        putSample(out, Format::Float32, samples[i].real());
        putSample(out, Format::Float32, samples[i].imag());
    }
    return out;
}

std::vector<std::int16_t> unpackAudio(const Header& header, const char* data, std::size_t size, double gain) {
    std::vector<std::int16_t> out;
    if (size <= kHeaderBytes) {
        return out;
    }
    const std::size_t channels = std::max<std::size_t>(1, header.channels);
    const std::size_t bytes = bytesPerSample(header.format);
    const std::size_t samples = std::min<std::size_t>(header.length, (size - kHeaderBytes) / bytes);
    out.reserve(samples / channels);
    for (std::size_t i = 0; i + channels <= samples; i += channels) {
        const double v = getSample(data + kHeaderBytes + i * bytes, header.format) * gain;
        out.push_back(std::int16_t(std::clamp(std::lround(v * 32768.0), -32768L, 32767L)));
    }
    return out;
}

const std::vector<std::pair<std::string, std::string>>& modes() {
    static const std::vector<std::pair<std::string, std::string>> table = {
        {"am", "AM"},  {"lsb", "LSB"}, {"usb", "USB"},     {"cw", "CW"},
        {"nfm", "FM"}, {"wfm", "WFM"}, {"digl", "PKTLSB"}, {"digu", "PKTUSB"},
    };
    return table;
}

std::string modeName(const std::string& hamlibMode) {
    const std::string wanted = hamlibMode == "CWR" ? "CW" : hamlibMode;
    for (const auto& [name, hamlib] : modes()) {
        if (hamlib == wanted) {
            return name;
        }
    }
    return {};
}

std::optional<std::string> hamlibMode(const std::string& modeName) {
    for (const auto& [name, hamlib] : modes()) {
        if (name == lower(modeName)) {
            return hamlib;
        }
    }
    return std::nullopt;
}

int volumeDb(double afPercent) {
    const double factor = dsp::volumeFactor(afPercent);
    return factor <= 0.0 ? -60 : int(std::clamp(std::lround(20.0 * std::log10(factor)), -60L, 0L));
}

int afPercent(std::int64_t volumeDb) {
    if (volumeDb <= -60) {
        return 0;
    }
    // The slider is quadratic up to 100 %.
    return int(std::lround(100.0 * std::pow(10.0, double(std::min<std::int64_t>(volumeDb, 0)) / 40.0)));
}

int squelchDb(double percent) {
    return int(std::lround(-140.0 + 1.4 * std::clamp(percent, 0.0, 100.0)));
}

int squelchPercent(std::int64_t levelDb) {
    return int(std::lround(double(std::clamp<std::int64_t>(levelDb, -140, 0) + 140) / 1.4));
}

std::string agcName(const std::string& rigMode) {
    return rigMode == "slow" ? "normal" : rigMode;
}

std::optional<std::string> rigAgc(const std::string& name) {
    const std::string wanted = lower(name);
    if (wanted == "normal") {
        return "slow";
    }
    return wanted == "fast" || wanted == "off" ? std::optional(wanted) : std::nullopt;
}

int rfGainDb(std::int64_t agcGainDb) {
    return int(std::clamp<std::int64_t>(agcGainDb, 0, 70));
}

std::optional<int> filterWidth(std::pair<int, int> now, std::int64_t lowHz, std::int64_t highHz) {
    if (highHz <= lowHz || highHz > 1'000'000 || lowHz < -1'000'000) {
        return std::nullopt;
    }
    const std::int64_t width = now.first >= 0    ? highHz - now.first
                               : now.second <= 0 ? now.second - lowHz
                                                 : highHz - lowHz;
    return width > 0 ? std::optional(int(width)) : std::nullopt;
}

std::string rxSensors(double dbm) {
    const std::string level = numtext::fixed(dbm, 1);
    return command("rx_sensors", {"0", level}) + command("rx_channel_sensors", {"0", "0", level});
}

std::string txSensors(const Meters& meters) {
    // The Pluto delivers fractions of a milliwatt.
    const std::string watts = numtext::fixed(meters.txWatts, 9);
    return command("tx_sensors", {"0", numtext::fixed(meters.micDb, 1), watts, watts, "0.0"});
}

std::map<std::string, std::string> stateMessages(const Station& s) {
    std::map<std::string, std::string> out;
    const auto put = [&out](const std::string& key, const std::string& value) { out[key] = key + "," + value + ";"; };
    // One receiver. Its panorama is the I/Q section; without one it is centred on the
    // frequency that is heard.
    if (s.hz > 0) {
        const std::int64_t centre = s.centreHz > 0 ? s.centreHz : s.hz;
        put("dds:0", std::to_string(centre));
        put("if:0,0", std::to_string(s.hz - centre));
        put("vfo:0,0", std::to_string(s.hz));
        // Channel 0 is always the VFO that is heard, whether A or B, channel 1 the other
        // one. It is not received, it only transmits in split.
        if (s.otherHz) {
            put("rx_channel_enable:0,0", "true");
            put("rx_channel_enable:0,1", "false");
            put("if:0,1", std::to_string(*s.otherHz - centre));
            put("vfo:0,1", std::to_string(*s.otherHz));
        }
    }
    if (!s.mode.empty()) {
        put("modulation:0", s.mode);
    }
    put("rx_enable:0", "true");
    put("tx_enable:0", boolText(s.txEnabled));
    put("split_enable:0", boolText(s.split));
    put("rit_enable:0", boolText(s.rit));
    put("rit_offset:0", std::to_string(s.ritHz));
    put("xit_enable:0", boolText(s.xit));
    put("xit_offset:0", std::to_string(s.xitHz));
    if (s.drive >= 0) {
        put("drive:0", std::to_string(s.drive));
    }
    put("trx:0", boolText(s.tx));
    if (s.txHz > 0) {
        out["tx_frequency"] = command("tx_frequency", {std::to_string(s.txHz)});
    }
    if (s.tuneDrive >= 0) {
        put("tune:0", boolText(s.tune));
        put("tune_drive:0", std::to_string(s.tuneDrive));
    }
    if (s.filterHz) {
        put("rx_filter_band:0", std::to_string(s.filterHz->first) + "," + std::to_string(s.filterHz->second));
    }
    // One receiver: the main volume is that of the receiver.
    if (s.volumeDb) {
        out["volume"] = command("volume", {std::to_string(*s.volumeDb)});
        put("rx_volume:0,0", std::to_string(*s.volumeDb));
    }
    if (s.mute) {
        out["mute"] = command("mute", {boolText(*s.mute)});
        put("rx_mute:0", boolText(*s.mute));
    }
    if (s.nr) {
        put("rx_nr_enable:0", boolText(*s.nr));
    }
    if (s.notch) {
        put("rx_anf_enable:0", boolText(*s.notch));
    }
    if (s.squelch) {
        put("sql_enable:0", boolText(*s.squelch));
    }
    if (s.squelchDb) {
        put("sql_level:0", std::to_string(*s.squelchDb));
    }
    if (!s.agc.empty()) {
        put("agc_mode:0", s.agc);
    }
    if (s.agcGainDb) {
        put("agc_gain:0", std::to_string(*s.agcGainDb));
    }
    out["start"] = s.connected ? "start;" : "stop;";
    return out;
}

std::string ifLimits(int iqRateHz) {
    return command("if_limits", {std::to_string(-iqRateHz / 2), std::to_string(iqRateHz / 2)});
}

std::vector<std::string> greeting(const std::string& program, bool receiveOnly) {
    std::vector<std::string> names;
    for (const auto& [name, hamlib] : modes()) {
        names.push_back(name);
    }
    return {command("vfo_limits", {"500", "11000000000"}),
            ifLimits(48'000),
            command("trx_count", {"1"}),
            command("channels_count", {receiveOnly ? "1" : "2"}),
            command("device", {program}),
            command("receive_only", {boolText(receiveOnly)}),
            command("modulations_list", names),
            command("iq_samplerate", {"48000"}),
            command("protocol", {program, "2.1"})};
}

} // namespace styxmtr::app::tci
