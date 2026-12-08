#include "iq/wav_iq.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <regex>
#include <stdexcept>

#include "core/numtext.h"
#include "base/log.h"
#include "base/le_bytes.h"
#include "wire/json.h"

namespace styxmtr::iq {

namespace fs = std::filesystem;

namespace {

constexpr std::uint32_t kJunkBytes = 28; // as large as the ds64 chunk without table
constexpr std::uint16_t kPcm = 1;
constexpr std::uint16_t kFloat = 3;
constexpr std::uint16_t kExtensible = 0xFFFE;

fs::path toPath(const std::string& utf8) {
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

std::string fromPath(const fs::path& path) {
    const std::u8string text = path.u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

using base::put16;
using base::put32;

void put64(std::string& out, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        out.push_back(char((v >> (8 * i)) & 0xFF));
    }
}

std::uint16_t get16(const char* p) {
    return std::uint16_t(std::uint8_t(p[0]) | (std::uint8_t(p[1]) << 8));
}

std::uint32_t get32(const char* p) {
    return std::uint32_t(std::uint8_t(p[0])) | (std::uint32_t(std::uint8_t(p[1])) << 8) |
           (std::uint32_t(std::uint8_t(p[2])) << 16) | (std::uint32_t(std::uint8_t(p[3])) << 24);
}

std::uint64_t get64(const char* p) {
    return std::uint64_t(get32(p)) | (std::uint64_t(get32(p + 4)) << 32);
}

std::string mib(std::uint64_t bytes) {
    return std::to_string(bytes / (1024 * 1024)) + " MB";
}

} // namespace

// -- WavIqFile -----------------------------------------------------------------

WavIqFile::WavIqFile(const fs::path& path, int bits, const IqMeta& meta) : bits_(bits) {
    if (bits != 16 && bits != 32) {
        throw std::runtime_error("I/Q: 16 oder 32 Bit, nicht " + std::to_string(bits));
    }
    out_.open(path, std::ios::binary | std::ios::trunc);
    if (!out_) {
        throw std::runtime_error("lässt sich nicht anlegen: " + fromPath(path));
    }
    const auto rate = static_cast<std::uint32_t>(std::lround(meta.sampleRateHz));
    const std::uint16_t align = std::uint16_t(2 * bits / 8);
    std::string json = wire::writeJson(meta.toValue());
    if (json.size() % 2 != 0) {
        json.push_back(' ');
    }
    std::string head;
    head += "RIFF";
    put32(head, 0);
    head += "WAVE";
    head += "JUNK";
    put32(head, kJunkBytes);
    head.append(kJunkBytes, '\0');
    head += "fmt ";
    put32(head, 16);
    put16(head, bits == 32 ? kFloat : kPcm);
    put16(head, 2);
    put32(head, rate);
    put32(head, rate * align);
    put16(head, align);
    put16(head, std::uint16_t(bits));
    head += "styx";
    put32(head, std::uint32_t(json.size()));
    head += json;
    head += "data";
    put32(head, 0);
    out_.write(head.data(), std::streamsize(head.size()));
    dataStart_ = head.size();
    if (!out_) {
        throw std::runtime_error("lässt sich nicht schreiben: " + fromPath(path));
    }
}

WavIqFile::~WavIqFile() {
    try {
        close();
    } catch (...) {
    }
}

void WavIqFile::write(const dsp::CVec& samples) {
    if (closed_) {
        return;
    }
    const std::size_t bytes = samples.size() * std::size_t(2 * bits_ / 8);
    buffer_.resize(bytes);
    if (bits_ == 16) {
        auto* p = reinterpret_cast<std::int16_t*>(buffer_.data());
        const auto conv = [](float x) {
            return std::int16_t(std::clamp<long>(std::lround(double(x) * 32768.0), -32768L, 32767L));
        };
        for (const auto& s : samples) {
            *p++ = conv(s.real());
            *p++ = conv(s.imag());
        }
    } else {
        auto* p = reinterpret_cast<float*>(buffer_.data());
        for (const auto& s : samples) {
            *p++ = s.real();
            *p++ = s.imag();
        }
    }
    out_.write(buffer_.data(), std::streamsize(bytes));
    if (!out_) {
        throw std::runtime_error("Schreiben fehlgeschlagen (Platte voll?)");
    }
    dataBytes_ += bytes;
}

void WavIqFile::close() {
    if (closed_) {
        return;
    }
    closed_ = true;
    out_.flush();
    const std::uint64_t riff = dataStart_ + dataBytes_ - 8;
    const std::uint64_t frames = dataBytes_ / std::uint64_t(2 * bits_ / 8);
    std::string word;
    if (riff > 0xFFFFFFFFull || dataBytes_ > 0xFFFFFFFFull) {
        // RF64: identifier, ds64 instead of JUNK, the 32-bit fields set to -1.
        out_.seekp(0);
        word = "RF64";
        put32(word, 0xFFFFFFFFu);
        out_.write(word.data(), std::streamsize(word.size()));
        out_.seekp(12);
        word = "ds64";
        put32(word, kJunkBytes);
        put64(word, riff);
        put64(word, dataBytes_);
        put64(word, frames);
        put32(word, 0);
        out_.write(word.data(), std::streamsize(word.size()));
        out_.seekp(std::streamoff(dataStart_ - 4));
        word.clear();
        put32(word, 0xFFFFFFFFu);
        out_.write(word.data(), 4);
    } else {
        out_.seekp(4);
        word.clear();
        put32(word, std::uint32_t(riff));
        out_.write(word.data(), 4);
        out_.seekp(std::streamoff(dataStart_ - 4));
        word.clear();
        put32(word, std::uint32_t(dataBytes_));
        out_.write(word.data(), 4);
    }
    out_.close();
}

// -- WavIqRecorder -------------------------------------------------------------

WavIqRecorder::WavIqRecorder(const std::string& base, int bits, std::uint64_t splitBytes, IqMeta meta)
    : base_(base), bits_(bits), splitBytes_(splitBytes), meta_(std::move(meta)) {
    if (meta_.startedAt.empty()) {
        meta_.startedAt = isoNow();
    }
    meta_.dtype = bits == 32 ? "float32" : "int16";
    meta_.fullScale = bits == 32 ? 1.0 : 32768.0;
    meta_.layout = "wav_iq";
    // Open the first part right here: if it cannot be created, the caller finds out.
    openPart();
    firstPath_ = status_.currentPath;
    status_.firstPath = firstPath_;
    thread_ = std::thread([this] { run(); });
}

WavIqRecorder::~WavIqRecorder() {
    stop();
}

fs::path WavIqRecorder::partPath(int index) const {
    if (splitBytes_ == 0) {
        return toPath(base_ + ".wav");
    }
    char number[16];  // room for any int (GCC checks this on the Pi)
    std::snprintf(number, sizeof number, "_%03d", index);
    return toPath(base_ + number + ".wav");
}

void WavIqRecorder::openPart() {
    const fs::path path = partPath(status_.files + 1);
    file_ = std::make_unique<WavIqFile>(path, bits_, meta_);
    std::lock_guard lock(mutex_);
    status_.files += 1;
    status_.currentPath = fromPath(path);
}

void WavIqRecorder::push(const dsp::CVec& block) {
    {
        std::lock_guard lock(mutex_);
        if (stopping_ || !status_.error.empty()) {
            return;
        }
        if (queue_.size() >= kMaxQueued) {
            ++status_.dropped;
            return;
        }
        queue_.push_back(block);
    }
    ready_.notify_one();
}

void WavIqRecorder::run() {
    for (;;) {
        dsp::CVec block;
        {
            std::unique_lock lock(mutex_);
            ready_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
            if (queue_.empty()) {
                break; // stopping_ and everything written
            }
            block = std::move(queue_.front());
            queue_.pop_front();
        }
        try {
            if (splitBytes_ > 0 && file_->dataBytes() >= splitBytes_) {
                file_->close();
                openPart();
            }
            file_->write(block);
            std::lock_guard lock(mutex_);
            status_.bytes += block.size() * std::uint64_t(2 * bits_ / 8);
            status_.samples += std::int64_t(block.size());
            status_.seconds = meta_.sampleRateHz > 0 ? double(status_.samples) / meta_.sampleRateHz : 0.0;
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("I/Q-Aufnahme: ") + error.what());
            std::lock_guard lock(mutex_);
            status_.error = error.what();
            queue_.clear();
        }
    }
    try {
        if (file_) {
            file_->close();
        }
    } catch (const std::exception& error) {
        log::error(log::kRig, std::string("I/Q-Aufnahme schliessen: ") + error.what());
    }
}

void WavIqRecorder::stop() {
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    ready_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
        const Status st = status();
        log::info(log::kRig, "I/Q-Aufnahme beendet: " + st.firstPath + " (" + std::to_string(st.files) + " Teil(e), " +
                                 mib(st.bytes) + ", " + std::to_string(st.dropped) + " Bloecke verloren)");
    }
}

WavIqRecorder::Status WavIqRecorder::status() const {
    std::lock_guard lock(mutex_);
    return status_;
}

// -- WavIqReader ---------------------------------------------------------------

double WavIqReader::centerFromName(const std::string& fileName) {
    static const std::regex number(R"((\d+(?:[.,]\d+)?)\s*(GHz|MHz|kHz|Hz))", std::regex::icase);
    double found = 0.0;
    for (auto it = std::sregex_iterator(fileName.begin(), fileName.end(), number); it != std::sregex_iterator(); ++it) {
        std::string digits = (*it)[1].str();
        std::replace(digits.begin(), digits.end(), ',', '.');
        // Not std::stod: it parses according to the locale (German on the Pi: "10489.550" -> 10489).
        const double value = numtext::parseDouble(digits);
        std::string unit = (*it)[2].str();
        std::transform(unit.begin(), unit.end(), unit.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        const double scale = unit == "ghz" ? 1e9 : unit == "mhz" ? 1e6 : unit == "khz" ? 1e3 : 1.0;
        found = value * scale; // the last match wins
    }
    return found;
}

std::string WavIqReader::readHeader(const fs::path& path, Part& part, bool first) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return "lässt sich nicht öffnen: " + fromPath(path);
    }
    std::error_code ec;
    const std::uint64_t fileSize = fs::file_size(path, ec);
    char head[12];
    if (!in.read(head, 12)) {
        return "keine WAV-Datei: " + fromPath(path);
    }
    const bool rf64 = std::memcmp(head, "RF64", 4) == 0;
    if ((!rf64 && std::memcmp(head, "RIFF", 4) != 0) || std::memcmp(head + 8, "WAVE", 4) != 0) {
        return "keine WAV-Datei: " + fromPath(path);
    }
    std::uint64_t dataSize64 = 0;
    bool haveFmt = false;
    int channels = 0;
    int format = 0;
    int bits = 0;
    double rate = 0.0;
    for (;;) {
        char chunk[8];
        if (!in.read(chunk, 8)) {
            return "kein data-Chunk: " + fromPath(path);
        }
        const std::uint32_t size = get32(chunk + 4);
        const std::uint64_t start = std::uint64_t(in.tellg());
        if (std::memcmp(chunk, "ds64", 4) == 0 && size >= 24) {
            std::string body(size, '\0');
            in.read(body.data(), size);
            dataSize64 = get64(body.data() + 8);
        } else if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16) {
            std::string body(size, '\0');
            in.read(body.data(), size);
            format = get16(body.data());
            channels = get16(body.data() + 2);
            rate = double(get32(body.data() + 4));
            bits = get16(body.data() + 14);
            if (format == kExtensible && size >= 26) {
                format = get16(body.data() + 24); // the first two bytes of the subformat GUID
            }
            haveFmt = true;
        } else if (std::memcmp(chunk, "styx", 4) == 0 && first) {
            std::string body(size, '\0');
            in.read(body.data(), size);
            try {
                meta_ = IqMeta::fromValue(wire::parseJson(body));
            } catch (const std::exception&) {
                meta_.reset(); // then treat it like a foreign file
            }
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            part.dataStart = start;
            std::uint64_t bytes = (rf64 && size == 0xFFFFFFFFu) ? dataSize64 : size;
            // Aborted recording: size 0 or too large, so read up to the end of the file.
            if (fileSize > start && (bytes == 0 || bytes > fileSize - start)) {
                bytes = fileSize - start;
            }
            part.dataBytes = bytes;
            break;
        }
        in.seekg(std::streamoff(start + size + (size & 1)));
        if (!in) {
            return "kein data-Chunk: " + fromPath(path);
        }
    }
    if (!haveFmt) {
        return "kein fmt-Chunk: " + fromPath(path);
    }
    if (channels != 2) {
        return "Das ist keine I/Q-Aufnahme: " + std::to_string(channels) + " Kanal/Kanäle statt zwei (I und Q).";
    }
    const bool isFloat = format == kFloat && bits == 32;
    const bool isPcm = format == kPcm && (bits == 16 || bits == 24 || bits == 32);
    if (!isFloat && !isPcm) {
        return "Dieses WAV-Format liest StyXmtr nicht (Format " + std::to_string(format) + ", " + std::to_string(bits) +
               " Bit). Möglich: 16, 24 oder 32 Bit Ganzzahl, 32 Bit Gleitkomma.";
    }
    if (first) {
        rate_ = rate;
        bits_ = bits;
        format_ = format;
        float_ = isFloat;
    } else if (rate != rate_ || bits != bits_ || format != format_) {
        return "anders aufgenommen";
    }
    part.path = path;
    return {};
}

std::string WavIqReader::open(const std::string& pathText) {
    parts_.clear();
    in_.close();
    meta_.reset();
    total_ = 0;
    position_ = 0;
    firstPath_ = pathText;
    const fs::path path = toPath(pathText);
    Part first;
    if (std::string error = readHeader(path, first, true); !error.empty()) {
        return error;
    }
    parts_.push_back(first);
    // Following parts: name_001.wav -> name_002.wav ...
    static const std::regex numbered(R"(^(.*_)(\d{3})$)");
    std::smatch match;
    const std::string stem = fromPath(path.stem());
    if (std::regex_match(stem, match, numbered)) {
        int index = std::stoi(match[2].str());
        for (;;) {
            char number[16];  // room for any int (GCC checks this on the Pi)
            std::snprintf(number, sizeof number, "%03d", ++index);
            const fs::path next = path.parent_path() / toPath(match[1].str() + number + fromPath(path.extension()));
            std::error_code ec;
            if (!fs::exists(next, ec)) {
                break;
            }
            Part part;
            if (!readHeader(next, part, false).empty()) {
                break;
            }
            parts_.push_back(part);
        }
    }
    const std::uint64_t frameBytes = std::uint64_t(2 * bits_ / 8);
    for (const Part& part : parts_) {
        total_ += std::int64_t(part.dataBytes / frameBytes);
    }
    centerHz_ = meta_ ? meta_->downlinkCenterHz() : centerFromName(fromPath(path.filename()));
    if (meta_ && meta_->sampleRateHz <= 0.0) {
        meta_->sampleRateHz = rate_;
    }
    if (!openPartAt(0)) {
        return "lässt sich nicht öffnen: " + pathText;
    }
    return {};
}

bool WavIqReader::openPartAt(std::size_t index) {
    in_.close();
    in_.clear();
    if (index >= parts_.size()) {
        return false;
    }
    in_.open(parts_[index].path, std::ios::binary);
    if (!in_) {
        return false;
    }
    in_.seekg(std::streamoff(parts_[index].dataStart));
    leftInPart_ = parts_[index].dataBytes;
    current_ = index;
    return bool(in_);
}

std::size_t WavIqReader::read(dsp::CVec& out) {
    const std::size_t frameBytes = std::size_t(2 * bits_ / 8);
    std::size_t done = 0;
    while (done < out.size()) {
        if (leftInPart_ < frameBytes) {
            if (!openPartAt(current_ + 1)) {
                break;
            }
            continue;
        }
        const std::size_t frames = std::min<std::uint64_t>(out.size() - done, leftInPart_ / frameBytes);
        buffer_.resize(frames * frameBytes);
        in_.read(buffer_.data(), std::streamsize(buffer_.size()));
        const std::size_t got = std::size_t(in_.gcount()) / frameBytes;
        const char* p = buffer_.data();
        for (std::size_t i = 0; i < got; ++i) {
            float iv = 0.0f;
            float qv = 0.0f;
            if (float_) {
                std::memcpy(&iv, p, 4);
                std::memcpy(&qv, p + 4, 4);
            } else if (bits_ == 16) {
                iv = float(std::int16_t(get16(p))) / 32768.0f;
                qv = float(std::int16_t(get16(p + 2))) / 32768.0f;
            } else if (bits_ == 24) {
                const auto s24 = [](const char* b) {
                    std::int32_t v = std::int32_t(std::uint8_t(b[0])) | (std::int32_t(std::uint8_t(b[1])) << 8) |
                                     (std::int32_t(std::int8_t(b[2])) << 16);
                    return float(v) / 8388608.0f;
                };
                iv = s24(p);
                qv = s24(p + 3);
            } else {
                iv = float(double(std::int32_t(get32(p))) / 2147483648.0);
                qv = float(double(std::int32_t(get32(p + 4))) / 2147483648.0);
            }
            out[done + i] = {iv, qv};
            p += frameBytes;
        }
        leftInPart_ -= got * frameBytes;
        done += got;
        position_ += std::int64_t(got);
        if (got < frames) {
            leftInPart_ = 0; // shorter than declared: continue with the next part
        }
    }
    for (std::size_t i = done; i < out.size(); ++i) {
        out[i] = {0.0f, 0.0f};
    }
    return done;
}

} // namespace styxmtr::iq
