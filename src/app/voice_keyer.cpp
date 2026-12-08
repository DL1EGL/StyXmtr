#include "app/voice_keyer.h"

#include <QByteArray>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

#include "base/log.h"
#include "base/le_bytes.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "plutotrx.voicekeyer";

using base::put16;
using base::put32;

std::uint32_t get32(const std::string& s, std::size_t at) {
    std::uint32_t v = 0;
    for (int i = 3; i >= 0; --i) {
        v = (v << 8) | static_cast<unsigned char>(s[at + std::size_t(i)]);
    }
    return v;
}

std::uint16_t get16(const std::string& s, std::size_t at) {
    return std::uint16_t(static_cast<unsigned char>(s[at]) | (static_cast<unsigned char>(s[at + 1]) << 8));
}

QString qpath(const std::filesystem::path& p) {
    return QString::fromStdWString(p.wstring());
}

} // namespace

VoiceKeyer::VoiceKeyer(std::filesystem::path folder) : folder_(std::move(folder)) {
    loadOptions();
}

std::filesystem::path VoiceKeyer::slotPath(int slot) const {
    return folder_ / ("m" + std::to_string(slot) + ".wav");
}

bool VoiceKeyer::writeWav(const std::filesystem::path& path, const std::vector<std::int16_t>& samples) {
    std::string out = "RIFF";
    const auto data = std::uint32_t(samples.size() * 2);
    put32(out, 36 + data);
    out += "WAVEfmt ";
    put32(out, 16);
    put16(out, 1); // PCM
    put16(out, 1); // mono
    put32(out, kRateHz);
    put32(out, kRateHz * 2);
    put16(out, 2);
    put16(out, 16);
    out += "data";
    put32(out, data);
    for (std::int16_t v : samples) {
        put16(out, std::uint16_t(v));
    }
    std::error_code ignored;
    std::filesystem::create_directories(path.parent_path(), ignored);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(out.data(), std::streamsize(out.size()));
    return bool(file);
}

// Only what the voice keyer writes itself (and LogRunner's wave module):
// PCM, mono, 16 bit, 16 kHz.
std::optional<std::vector<std::int16_t>> VoiceKeyer::readWav(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::nullopt;
    }
    const std::string s((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (s.size() < 12 || s.compare(0, 4, "RIFF") != 0 || s.compare(8, 4, "WAVE") != 0) {
        return std::nullopt;
    }
    std::size_t at = 12;
    bool formatOk = false;
    while (at + 8 <= s.size()) {
        const std::string id = s.substr(at, 4);
        const std::uint32_t size = get32(s, at + 4);
        const std::size_t body = at + 8;
        if (body + size > s.size()) {
            return std::nullopt;
        }
        if (id == "fmt " && size >= 16) {
            formatOk = get16(s, body) == 1 && get16(s, body + 2) == 1 && get32(s, body + 4) == kRateHz &&
                       get16(s, body + 14) == 16;
        } else if (id == "data") {
            if (!formatOk) {
                return std::nullopt;
            }
            std::vector<std::int16_t> out(size / 2);
            std::memcpy(out.data(), s.data() + body, out.size() * 2);
            return out;
        }
        at = body + size + (size & 1);
    }
    return std::nullopt;
}

void VoiceKeyer::loadOptions() {
    QFile file(qpath(folder_ / "settings.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonObject o = QJsonDocument::fromJson(file.readAll()).object();
    repeat_ = o.value(QStringLiteral("repeat")).toBool(false);
    const double pause = o.value(QStringLiteral("pause_s")).toDouble(kPauseDefaultS);
    pauseS_ = std::clamp(std::isfinite(pause) ? pause : kPauseDefaultS, kPauseMinS, kPauseMaxS);
}

void VoiceKeyer::saveOptions() {
    std::error_code ignored;
    std::filesystem::create_directories(folder_, ignored);
    QJsonObject o;
    o.insert(QStringLiteral("repeat"), repeat_);
    o.insert(QStringLiteral("pause_s"), pauseS_);
    QFile file(qpath(folder_ / "settings.json"));
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    }
}

VoiceKeyer::State VoiceKeyer::state() const {
    std::lock_guard lock(mutex_);
    State s;
    for (int slot = 1; slot <= kSlots; ++slot) {
        SlotInfo info;
        info.slot = slot;
        std::error_code ec;
        const auto size = std::filesystem::file_size(slotPath(slot), ec);
        info.filled = !ec && size > 44;
        info.seconds = info.filled ? double(size - 44) / 2.0 / kRateHz : 0.0;
        s.slots.push_back(info);
    }
    s.recording = recording_;
    s.playing = playing_;
    s.phase = phase_;
    s.pauseLeftS = double(pauseLeft_) / kRateHz;
    s.repeat = repeat_;
    s.pauseS = pauseS_;
    s.note = note_;
    return s;
}

void VoiceKeyer::finishRecording() {
    const int slot = recording_;
    recording_ = 0;
    if (double(taken_.size()) / kRateHz < kMinRecordS) {
        note_ = "M" + std::to_string(slot) + ": zu kurz, nicht gemerkt";
    } else if (writeWav(slotPath(slot), taken_)) {
        note_ = "M" + std::to_string(slot) + " aufgenommen";
        log::info(kLog, "Voice-Keyer: M" + std::to_string(slot) + " aufgenommen (" +
                            std::to_string(taken_.size() / kRateHz) + " s)");
    } else {
        note_ = "M" + std::to_string(slot) + ": nicht zu speichern";
    }
    taken_.clear();
}

std::string VoiceKeyer::record(int slot) {
    std::lock_guard lock(mutex_);
    if (slot < 1 || slot > kSlots) {
        return "Speicher " + std::to_string(slot) + " gibt es nicht (1 bis 8)";
    }
    if (recording_ == slot) {
        finishRecording();
        return {};
    }
    if (recording_ != 0 || playing_ != 0) {
        note_ = "Erst das Laufende beenden";
        return note_;
    }
    recording_ = slot;
    taken_.clear();
    note_.clear();
    return {};
}

std::string VoiceKeyer::play(int slot) {
    std::lock_guard lock(mutex_);
    if (slot < 1 || slot > kSlots) {
        return "Speicher " + std::to_string(slot) + " gibt es nicht (1 bis 8)";
    }
    if (playing_ == slot) {
        startPending_ = false;
        playing_ = 0;
        phase_.clear();
        note_ = "M" + std::to_string(slot) + " abgebrochen";
        return {};
    }
    if (playing_ != 0 || recording_ != 0) {
        note_ = "M" + std::to_string(slot) + " abgelehnt: Es läuft schon etwas";
        return note_;
    }
    auto samples = readWav(slotPath(slot));
    if (!samples || samples->empty()) {
        note_ = "M" + std::to_string(slot) + " ist leer";
        return note_;
    }
    samples_ = std::move(*samples);
    playing_ = slot;
    phase_ = "tx";
    pos_ = 0;
    tailLeft_ = std::size_t(kTailS * kRateHz);
    pauseLeft_ = 0;
    startPending_ = true;
    note_.clear();
    return {};
}

void VoiceKeyer::setOptions(bool repeat, double pauseS) {
    std::lock_guard lock(mutex_);
    repeat_ = repeat;
    pauseS_ = std::clamp(std::isfinite(pauseS) ? pauseS : kPauseDefaultS, kPauseMinS, kPauseMaxS);
    saveOptions();
}

void VoiceKeyer::stop() {
    std::lock_guard lock(mutex_);
    playing_ = 0;
    phase_.clear();
    startPending_ = false;
}

bool VoiceKeyer::active() const {
    std::lock_guard lock(mutex_);
    return playing_ != 0;
}

std::optional<std::vector<std::int16_t>> VoiceKeyer::step(const std::vector<std::int16_t>& mic, Ptt& ptt) {
    std::lock_guard lock(mutex_);
    ptt = Ptt::Keep;
    if (recording_ != 0) {
        taken_.insert(taken_.end(), mic.begin(), mic.end());
        if (double(taken_.size()) / kRateHz >= kMaxRecordS) {
            taken_.resize(std::size_t(kMaxRecordS * kRateHz));
            finishRecording();
        }
    }
    if (playing_ == 0) {
        return std::nullopt;
    }
    if (phase_ == "pause") {
        pauseLeft_ = pauseLeft_ > mic.size() ? pauseLeft_ - mic.size() : 0;
        if (pauseLeft_ == 0) {
            phase_ = "tx";
            pos_ = 0;
            tailLeft_ = std::size_t(kTailS * kRateHz);
            ptt = Ptt::On;
        }
        return std::nullopt;
    }
    if (startPending_) {
        startPending_ = false;
        ptt = Ptt::On;
    }
    std::vector<std::int16_t> out(mic.size(), 0);
    const std::size_t take = std::min(mic.size(), samples_.size() - pos_);
    std::copy(samples_.begin() + std::ptrdiff_t(pos_), samples_.begin() + std::ptrdiff_t(pos_ + take), out.begin());
    pos_ += take;
    if (pos_ >= samples_.size()) {
        const std::size_t silent = mic.size() - take;
        tailLeft_ = tailLeft_ > silent ? tailLeft_ - silent : 0;
        if (tailLeft_ == 0) {
            ptt = Ptt::Off;
            if (repeat_) {
                phase_ = "pause";
                pauseLeft_ = std::size_t(pauseS_ * kRateHz);
            } else {
                playing_ = 0;
                phase_.clear();
            }
        }
    }
    return out;
}

} // namespace styxmtr::app
