#include "pathcheck/generator.h"

#include <QByteArray>
#include <QFile>

#include <cstdint>
#include <cstring>
#include <stdexcept>

namespace styxmtr::pathcheck {

namespace {

std::size_t samples(double seconds, double rateHz) {
    return std::size_t(std::max(0L, dsp::pyRound(seconds * rateHz)));
}

// SplitMix64: small, fast, identical on all systems.
class Random {
public:
    explicit Random(std::uint64_t seed) : state_(seed) {}
    std::uint64_t next() {
        std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    // Uniformly distributed in (0, 1].
    double uniform() { return (double(next() >> 11) + 1.0) * (1.0 / 9007199254740992.0); }
    double normal() {
        if (spare_) {
            spare_ = false;
            return saved_;
        }
        const double r = std::sqrt(-2.0 * std::log(uniform()));
        const double phi = 2.0 * kPi * uniform();
        saved_ = r * std::sin(phi);
        spare_ = true;
        return r * std::cos(phi);
    }

private:
    std::uint64_t state_;
    double saved_ = 0.0;
    bool spare_ = false;
};

DVec fade(DVec x, std::size_t n) {
    if (n == 0 || x.size() < 2 * n) {
        return x;
    }
    const DVec t = linspace(0.0, kPi, n);
    for (std::size_t i = 0; i < n; ++i) {
        const double r = 0.5 - 0.5 * std::cos(t[i]);
        x[i] *= r;
        x[x.size() - 1 - i] *= r;
    }
    return x;
}

std::uint32_t le32(const char* p) {
    return std::uint32_t(std::uint8_t(p[0])) | (std::uint32_t(std::uint8_t(p[1])) << 8) |
           (std::uint32_t(std::uint8_t(p[2])) << 16) | (std::uint32_t(std::uint8_t(p[3])) << 24);
}

std::uint16_t le16(const char* p) {
    return std::uint16_t(std::uint16_t(std::uint8_t(p[0])) | (std::uint16_t(std::uint8_t(p[1])) << 8));
}

void put32(QByteArray& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        b.append(char((v >> (8 * i)) & 0xFF));
    }
}

void put16(QByteArray& b, std::uint16_t v) {
    b.append(char(v & 0xFF));
    b.append(char((v >> 8) & 0xFF));
}

} // namespace

const Segment& TestSignal::segment(const std::string& name) const {
    for (const Segment& s : segments) {
        if (s.name == name) {
            return s;
        }
    }
    throw std::out_of_range(name);
}

bool TestSignal::has(const std::string& name) const {
    for (const Segment& s : segments) {
        if (s.name == name) {
            return true;
        }
    }
    return false;
}

DVec chirp(const Sequence& seq) {
    const std::size_t n = samples(seq.chirpS, seq.rateHz);
    const double k = (seq.chirpF2Hz - seq.chirpF1Hz) / seq.chirpS;
    const double amp = dbToAmp(seq.chirpDbfs);
    DVec x(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = double(i) / seq.rateHz;
        x[i] = amp * std::sin(2 * kPi * (seq.chirpF1Hz * t + 0.5 * k * t * t));
    }
    return x;
}

DVec logSweep(const Sequence& seq) {
    const std::size_t n = samples(seq.sweepS, seq.rateHz);
    const double f1 = seq.sweepF1Hz;
    const double bigL = seq.sweepS / std::log(seq.sweepF2Hz / f1);
    const double amp = dbToAmp(seq.sweepDbfs);
    DVec x(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = double(i) / seq.rateHz;
        x[i] = amp * std::sin(2 * kPi * f1 * bigL * (std::exp(t / bigL) - 1.0));
    }
    return x;
}

DVec bandNoise(const Sequence& seq) {
    const std::size_t n = samples(seq.noiseS, seq.rateHz);
    Random rng(std::uint64_t(seq.noiseSeed));
    DVec white(n);
    for (double& v : white) {
        v = rng.normal();
    }
    CDVec spek = dsp::rfft(white);
    const DVec f = rfftfreq(n, 1.0 / seq.rateHz);
    for (std::size_t i = 0; i < spek.size(); ++i) {
        if (f[i] < seq.noiseF1Hz || f[i] > seq.noiseF2Hz) {
            spek[i] = 0.0;
        }
    }
    DVec x = dsp::irfft(spek, n);
    double power = 0.0;
    for (double v : x) {
        power += v * v;
    }
    const double rms = std::sqrt(power / double(std::max<std::size_t>(n, 1)));
    const double scale = dbToAmp(seq.noiseDbfsRms) / std::max(rms, 1e-30);
    for (double& v : x) {
        v *= scale;
    }
    return x;
}

DVec tone(double hz, double dbfs, double seconds, double rateHz) {
    const std::size_t n = samples(seconds, rateHz);
    const double amp = dbToAmp(dbfs);
    DVec x(n);
    for (std::size_t i = 0; i < n; ++i) {
        x[i] = amp * std::sin(2 * kPi * hz * (double(i) / rateHz));
    }
    return x;
}

DVec stairLevels(const Sequence& seq) {
    return linspace(seq.stairFromDbfs, seq.stairToDbfs, std::size_t(std::max(seq.stairSteps, 0)));
}

bool isSpeech(const std::string& segment) {
    return segment == "speech" || segment.rfind("speech_", 0) == 0;
}

std::vector<std::pair<std::string, std::string>> speechFiles(const std::string& name) {
    if (name.empty()) {
        return {};
    }
    if (name == "eingebaut") {
        // Only the German sample: it is CC0. The English one from plutotrx has no
        // clarified origin yet and is not shipped.
        return {{"speech_de", ":/pathcheck/sprache_de.wav"}};
    }
    return {{"speech", name}};
}

DVec readSpeech(const std::string& path, double rateHz) {
    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::ReadOnly)) {
        throw std::runtime_error(path + ": nicht lesbar");
    }
    const QByteArray raw = file.readAll();
    if (raw.size() < 12 || std::memcmp(raw.constData(), "RIFF", 4) != 0 ||
        std::memcmp(raw.constData() + 8, "WAVE", 4) != 0) {
        throw std::runtime_error(path + ": kein WAV");
    }
    int channels = 0;
    int bits = 0;
    std::uint32_t rate = 0;
    const char* data = nullptr;
    std::uint32_t dataSize = 0;
    qsizetype pos = 12;
    while (pos + 8 <= raw.size()) {
        const char* chunk = raw.constData() + pos;
        const std::uint32_t size = le32(chunk + 4);
        const qsizetype body = pos + 8;
        if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16 && body + 16 <= raw.size()) {
            channels = le16(raw.constData() + body + 2);
            rate = le32(raw.constData() + body + 4);
            bits = le16(raw.constData() + body + 14);
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            data = raw.constData() + body;
            dataSize = std::uint32_t(std::min<qsizetype>(qsizetype(size), raw.size() - body));
            break;
        }
        pos = body + qsizetype(size) + qsizetype(size & 1U);
    }
    if (bits != 16) {
        throw std::runtime_error(path + ": 16-Bit-WAV erwartet");
    }
    if (std::abs(double(rate) - rateHz) > 0.5) {
        throw std::runtime_error(path + ": " + std::to_string(rate) + " Hz, erwartet " +
                                 std::to_string(long(std::lround(rateHz))) + " Hz");
    }
    if (data == nullptr || channels < 1) {
        throw std::runtime_error(path + ": keine Daten");
    }
    const std::size_t frames = dataSize / (2U * std::uint32_t(channels));
    DVec x(frames);
    for (std::size_t i = 0; i < frames; ++i) {
        x[i] = double(std::int16_t(le16(data + 2 * i * std::size_t(channels)))) / 32768.0;
    }
    return x;
}

TestSignal build(const Sequence& seq, const std::map<std::string, DVec>& overrides,
                 const std::vector<std::pair<std::string, DVec>>& trailer) {
    const double rate = seq.rateHz;
    const std::size_t pause = samples(seq.gapS, rate);
    const std::size_t blende = samples(seq.fadeS, rate);
    auto make = [&](const std::string& name) -> DVec {
        if (const auto it = overrides.find(name); it != overrides.end()) {
            return it->second;
        }
        if (name == "pilot") {
            return tone(seq.pilotHz, seq.pilotDbfs, seq.pilotS, rate);
        }
        if (name == "sweep") {
            return logSweep(seq);
        }
        if (name == "noise") {
            return bandNoise(seq);
        }
        if (name == "twotone") {
            DVec a = tone(seq.twotoneHz[0], seq.twotoneDbfsEach, seq.twotoneS, rate);
            const DVec b = tone(seq.twotoneHz[1], seq.twotoneDbfsEach, seq.twotoneS, rate);
            for (std::size_t i = 0; i < a.size(); ++i) {
                a[i] += b[i];
            }
            return a;
        }
        if (name == "stair") {
            DVec out;
            for (double db : stairLevels(seq)) {
                const DVec t = tone(seq.stairHz, db, seq.stairStepS, rate);
                out.insert(out.end(), t.begin(), t.end());
            }
            return out;
        }
        if (name == "silence") {
            return DVec(samples(seq.silenceS, rate), 0.0);
        }
        throw std::invalid_argument("unbekanntes Segment " + name +
                                    ", bekannt: pilot, sweep, noise, twotone, stair, silence");
    };

    std::vector<std::pair<std::string, DVec>> pieces;
    pieces.emplace_back("chirp_start", chirp(seq));
    for (const std::string& name : seq.parts) {
        pieces.emplace_back(name, make(name));
    }
    TestSignal sig;
    sig.rateHz = rate;
    const auto proben = speechFiles(seq.speechWav);
    for (const auto& [name, path] : proben) {
        DVec roh = overrides.count(name) ? overrides.at(name) : readSpeech(path, rate);
        double spitze = 0.0;
        for (double v : roh) {
            spitze = std::max(spitze, std::abs(v));
        }
        if (spitze == 0.0) {
            spitze = 1.0;
        }
        const double faktor = std::pow(10.0, seq.speechPeakDbfs / 20.0);
        for (double& v : roh) {
            v = v / spitze * faktor;
        }
        pieces.emplace_back(name, std::move(roh));
    }
    if (proben.empty()) {
        sig.notes.emplace_back("Sprachreferenz fehlt (sequence.speech_wav) - Segment 8 entfaellt");
    }
    pieces.emplace_back("chirp_end", chirp(seq));
    for (const auto& t : trailer) {
        pieces.push_back(t);
    }

    DVec audio(samples(seq.leadS, rate), 0.0);
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        const std::string& name = pieces[i].first;
        // Fade the stair only at its outer edges: its steps are the measurement.
        const bool plain = name == "chirp_start" || name == "chirp_end" || name == "silence" || name == "callsign";
        const DVec x = plain ? pieces[i].second : fade(pieces[i].second, blende);
        sig.segments.push_back({name, audio.size(), audio.size() + x.size()});
        audio.insert(audio.end(), x.begin(), x.end());
        if (i + 1 < pieces.size()) {
            audio.insert(audio.end(), pause, 0.0);
        }
    }
    audio.insert(audio.end(), samples(seq.tailS, rate), 0.0);
    sig.audio.assign(audio.size(), 0.0f);
    for (std::size_t i = 0; i < audio.size(); ++i) {
        sig.audio[i] = static_cast<float>(audio[i]);
    }
    return sig;
}

void writeWav(const std::string& path, const FVec& audio, double rateHz) {
    const auto rate = std::uint32_t(std::lround(rateHz));
    const auto bytes = std::uint32_t(audio.size() * 4);
    QByteArray b;
    b.append("RIFF");
    put32(b, 4 + 26 + 8 + bytes);
    b.append("WAVE");
    b.append("fmt ");
    put32(b, 18);
    put16(b, 3); // IEEE float
    put16(b, 1);
    put32(b, rate);
    put32(b, rate * 4);
    put16(b, 4);
    put16(b, 32);
    put16(b, 0);
    b.append("data");
    put32(b, bytes);
    b.append(reinterpret_cast<const char*>(audio.data()), qsizetype(bytes));
    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::WriteOnly) || file.write(b) != b.size()) {
        throw std::runtime_error(path + ": nicht schreibbar");
    }
}

void writeWav(const std::string& path, const DVec& audio, double rateHz) {
    FVec f(audio.size());
    for (std::size_t i = 0; i < audio.size(); ++i) {
        f[i] = static_cast<float>(audio[i]);
    }
    writeWav(path, f, rateHz);
}

} // namespace styxmtr::pathcheck
