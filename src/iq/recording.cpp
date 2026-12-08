#include "iq/recording.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <stdexcept>

#include "base/log.h"
#include "core/numtext.h"
#include "wire/json.h"

namespace styxmtr::iq {

namespace fs = std::filesystem;

namespace {

// UTF-8 in both directions (u8path is deprecated in C++20).
fs::path toPath(const std::string& utf8) {
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

std::string fromPath(const fs::path& path) {
    const std::u8string text = path.u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

bool endsWith(const std::string& text, const std::string& tail) {
    return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
}

std::string readFile(const std::string& path) {
    std::ifstream in(toPath(path), std::ios::binary);
    if (!in) {
        throw std::runtime_error("lässt sich nicht lesen: " + path);
    }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

} // namespace

wire::Value IqMeta::toValue() const {
    wire::Value v = wire::Value::map();
    v.set("sample_rate_hz", wire::Value::number(sampleRateHz));
    v.set("lo_hz", wire::Value::number(loHz));
    v.set("lnb_lo_hz", wire::Value::number(lnbLoHz));
    v.set("full_scale", wire::Value::number(fullScale));
    v.set("dtype", wire::Value::string(dtype));
    v.set("layout", wire::Value::string(layout));
    v.set("rx_gain_db", rxGainDb ? wire::Value::number(*rxGainDb) : wire::Value::null());
    v.set("rx_gain_mode", wire::Value::string(rxGainMode));
    v.set("started_at", wire::Value::string(startedAt));
    v.set("samples", wire::Value::integer(samples));
    v.set("stats", stats);
    v.set("device", device);
    v.set("note", wire::Value::string(note));
    return v;
}

IqMeta IqMeta::fromValue(const wire::Value& data) {
    IqMeta meta;
    const auto number = [&](const char* key, double fallback) {
        const wire::Value& v = data.get(key);
        return v.isNumber() ? v.asDouble() : fallback;
    };
    const auto text = [&](const char* key, const std::string& fallback) {
        const wire::Value& v = data.get(key);
        return v.kind() == wire::Value::Kind::String ? v.asString() : fallback;
    };
    meta.sampleRateHz = number("sample_rate_hz", 0.0);
    meta.loHz = number("lo_hz", 0.0);
    meta.lnbLoHz = number("lnb_lo_hz", meta.lnbLoHz);
    meta.fullScale = number("full_scale", kFullScale);
    meta.dtype = text("dtype", meta.dtype);
    meta.layout = text("layout", meta.layout);
    if (data.get("rx_gain_db").isNumber()) {
        meta.rxGainDb = data.get("rx_gain_db").asDouble();
    }
    meta.rxGainMode = text("rx_gain_mode", "");
    meta.startedAt = text("started_at", "");
    meta.samples = static_cast<std::int64_t>(number("samples", 0.0));
    if (data.get("stats").kind() == wire::Value::Kind::Map) {
        meta.stats = data.get("stats");
    }
    if (data.get("device").kind() == wire::Value::Kind::Map) {
        meta.device = data.get("device");
    }
    meta.note = text("note", "");
    return meta;
}

std::pair<std::string, std::string> pathsFor(const std::string& path) {
    const fs::path p = toPath(path);
    const std::string name = fromPath(p.filename());
    std::string stem = name;
    if (endsWith(name, kMetaSuffix)) {
        stem = name.substr(0, name.size() - kMetaSuffix.size());
    } else if (endsWith(name, kDataSuffix)) {
        stem = name.substr(0, name.size() - kDataSuffix.size());
    }
    const fs::path dir = p.parent_path();
    return {fromPath(dir / toPath(stem + kDataSuffix)), fromPath(dir / toPath(stem + kMetaSuffix))};
}

std::string isoNow() {
    const auto now = std::chrono::system_clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &t);
#else
    gmtime_r(&t, &utc);
#endif
    char buf[96]; // large enough even for the years GCC considers possible
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d.%03d+00:00", utc.tm_year + 1900, utc.tm_mon + 1,
                  utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec, int(ms));
    return buf;
}

IqWriter::IqWriter(const std::string& path, IqMeta meta, std::int64_t maxBytes)
    : meta_(std::move(meta)), maxBytes_(maxBytes) {
    std::tie(dataPath_, metaPath_) = pathsFor(path);
    const fs::path parent = toPath(dataPath_).parent_path();
    if (!parent.empty()) {
        fs::create_directories(parent);
    }
    if (meta_.startedAt.empty()) {
        meta_.startedAt = isoNow();
    }
    out_.open(toPath(dataPath_), std::ios::binary | std::ios::trunc);
    if (!out_) {
        throw std::runtime_error("Aufnahme lässt sich nicht anlegen: " + dataPath_);
    }
    writeMeta();
}

IqWriter::~IqWriter() {
    try {
        close();
    } catch (...) {
    }
}

std::int64_t IqWriter::write(const dsp::CVec& samples) {
    if (full() || closed_) {
        return 0;
    }
    // Clamp I and Q separately, asymmetric as in two's complement (-2048 .. +2047):
    // otherwise an overdriven value wraps around during conversion.
    const auto scale = static_cast<float>(meta_.fullScale);
    const float low = -scale;
    const float high = scale - 1.0f;
    std::string raw(samples.size() * 4, '\0');
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const dsp::cf scaled = samples[i] * scale;
        const auto re = static_cast<std::int16_t>(std::nearbyint(std::clamp(scaled.real(), low, high)));
        const auto im = static_cast<std::int16_t>(std::nearbyint(std::clamp(scaled.imag(), low, high)));
        raw[4 * i] = static_cast<char>(re & 0xFF);
        raw[4 * i + 1] = static_cast<char>((re >> 8) & 0xFF);
        raw[4 * i + 2] = static_cast<char>(im & 0xFF);
        raw[4 * i + 3] = static_cast<char>((im >> 8) & 0xFF);
    }
    if (maxBytes_ > 0 && bytes_ + std::int64_t(raw.size()) > maxBytes_) {
        raw.resize(std::size_t(maxBytes_ - bytes_));
    }
    out_.write(raw.data(), std::streamsize(raw.size()));
    bytes_ += std::int64_t(raw.size());
    meta_.samples += std::int64_t(raw.size() / 4);
    return std::int64_t(raw.size() / 4);
}

void IqWriter::writeMeta() {
    std::ofstream meta(toPath(metaPath_), std::ios::binary | std::ios::trunc);
    meta << wire::writeJson(meta_.toValue()) << "\n";
}

void IqWriter::close() {
    if (closed_) {
        return;
    }
    closed_ = true;
    out_.flush();
    out_.close();
    writeMeta();
    log::info(log::kRig, "Aufnahme: " + fromPath(toPath(dataPath_).filename()) + " (" +
                             numtext::fixed(meta_.seconds(), 1) + " s, " + numtext::fixed(double(bytes_) / 1e6, 1) +
                             " MB)");
}

IqReader::IqReader(const std::string& path) {
    std::tie(dataPath_, metaPath_) = pathsFor(path);
    if (!fs::is_regular_file(toPath(dataPath_))) {
        throw std::runtime_error("Aufnahme fehlt: " + dataPath_);
    }
    if (!fs::is_regular_file(toPath(metaPath_))) {
        throw std::runtime_error("Beschreibung fehlt: " + metaPath_ +
                                 " - ohne Rate und LO ist die Aufnahme nicht auswertbar");
    }
    meta_ = IqMeta::fromValue(wire::parseJson(readFile(metaPath_)));
    samplesInFile_ = std::int64_t(fs::file_size(toPath(dataPath_)) / 4);
}

dsp::CVec IqReader::readAll() const {
    return toComplex(readFile(dataPath_), meta_.fullScale);
}

dsp::CVec toComplex(const std::string& raw, double fullScale) {
    const std::size_t pairs = raw.size() / 4;
    dsp::CVec out(pairs);
    const auto value = [&](std::size_t at) {
        const auto lo = static_cast<unsigned char>(raw[at]);
        const auto hi = static_cast<unsigned char>(raw[at + 1]);
        return static_cast<std::int16_t>(static_cast<std::uint16_t>(lo | (hi << 8U)));
    };
    const auto scale = static_cast<float>(fullScale);
    for (std::size_t i = 0; i < pairs; ++i) {
        out[i] = dsp::cf(static_cast<float>(value(4 * i)) / scale, static_cast<float>(value(4 * i + 2)) / scale);
    }
    return out;
}

} // namespace styxmtr::iq
