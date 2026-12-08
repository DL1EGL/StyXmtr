#include "app/audio_file.h"

#include <miniaudio.h>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include "core/exe_dir.h"
#include "base/log.h"

namespace styxmtr::app::audiofile {

namespace {

const std::string kLog = "plutotrx.audio";
constexpr std::size_t kHeaderBytes = 44;
constexpr int kFullScale = 32767;

void putLe(std::string& out, std::uint64_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        out.push_back(char((value >> (8 * i)) & 0xFF));
    }
}

std::string wavHeader(int rateHz, std::uint64_t dataBytes) {
    const auto data = std::uint32_t(std::min<std::uint64_t>(dataBytes, 0xFFFFFFFFULL - 36));
    std::string h;
    h += "RIFF";
    putLe(h, 36 + data, 4);
    h += "WAVEfmt ";
    putLe(h, 16, 4);
    putLe(h, 1, 2); // PCM
    putLe(h, 1, 2); // mono
    putLe(h, std::uint64_t(rateHz), 4);
    putLe(h, std::uint64_t(rateHz) * 2, 4);
    putLe(h, 2, 2);
    putLe(h, 16, 2);
    h += "data";
    putLe(h, data, 4);
    return h;
}

// -- LAME, at runtime ---------------------------------------------------------
// Only the calls StyXmtr needs (lame.h, LAME 3.100).
struct LameApi {
    void* (*init)() = nullptr;
    int (*set_in_samplerate)(void*, int) = nullptr;
    int (*set_out_samplerate)(void*, int) = nullptr;
    int (*set_num_channels)(void*, int) = nullptr;
    int (*set_mode)(void*, int) = nullptr;
    int (*set_brate)(void*, int) = nullptr;
    int (*set_quality)(void*, int) = nullptr;
    int (*set_bWriteVbrTag)(void*, int) = nullptr;
    int (*init_params)(void*) = nullptr;
    int (*encode_buffer)(void*, const short*, const short*, int, unsigned char*, int) = nullptr;
    int (*encode_flush)(void*, unsigned char*, int) = nullptr;
    int (*close)(void*) = nullptr;
};
constexpr int kLameMono = 3;    // MPEG_mode MONO
constexpr int kMp3Kbps = 64;    // mono, speech and received audio: more than enough

#ifdef _WIN32
using Handle = HMODULE;
Handle openLame() {
    // First next to StyXmtr (shipped with it), then the search path.
    const std::filesystem::path here = core::exeDir() / "libmp3lame.dll";
    if (Handle h = LoadLibraryW(here.wstring().c_str())) {
        return h;
    }
    return LoadLibraryA("libmp3lame.dll");
}
void* symbol(Handle h, const char* name) {
    return reinterpret_cast<void*>(GetProcAddress(h, name));
}
#else
using Handle = void*;
Handle openLame() {
    std::vector<std::string> names;
#ifdef __APPLE__
    const std::filesystem::path here = core::exeDir();
    if (!here.empty()) {
        names.push_back((here.parent_path() / "Frameworks" / "libmp3lame.0.dylib").string());
    }
    names.insert(names.end(),
                 {"libmp3lame.0.dylib", "/opt/homebrew/lib/libmp3lame.0.dylib", "/usr/local/lib/libmp3lame.0.dylib"});
#else
    names = {"libmp3lame.so.0", "libmp3lame.so"};
#endif
    for (const std::string& name : names) {
        if (Handle h = dlopen(name.c_str(), RTLD_NOW)) {
            return h;
        }
    }
    return nullptr;
}
void* symbol(Handle h, const char* name) {
    return dlsym(h, name);
}
#endif

template <typename T>
void bind(Handle h, T& target, const char* name, std::string& missing) {
    void* found = symbol(h, name);
    if (found == nullptr) {
        missing += (missing.empty() ? "" : ", ") + std::string(name);
    }
    target = reinterpret_cast<T>(found);
}

const LameApi* lame(std::string* why) {
    static std::mutex mutex;
    static std::unique_ptr<LameApi> loaded;
    static std::string failure;
    static bool tried = false;
    std::lock_guard lock(mutex);
    if (!tried) {
        tried = true;
        Handle h = openLame();
        if (h == nullptr) {
            failure = "LAME (libmp3lame) ist nicht zu laden";
        } else {
            auto api = std::make_unique<LameApi>();
            std::string missing;
            bind(h, api->init, "lame_init", missing);
            bind(h, api->set_in_samplerate, "lame_set_in_samplerate", missing);
            bind(h, api->set_out_samplerate, "lame_set_out_samplerate", missing);
            bind(h, api->set_num_channels, "lame_set_num_channels", missing);
            bind(h, api->set_mode, "lame_set_mode", missing);
            bind(h, api->set_brate, "lame_set_brate", missing);
            bind(h, api->set_quality, "lame_set_quality", missing);
            bind(h, api->set_bWriteVbrTag, "lame_set_bWriteVbrTag", missing);
            bind(h, api->init_params, "lame_init_params", missing);
            bind(h, api->encode_buffer, "lame_encode_buffer", missing);
            bind(h, api->encode_flush, "lame_encode_flush", missing);
            bind(h, api->close, "lame_close", missing);
            if (missing.empty()) {
                loaded = std::move(api);
            } else {
                failure = "LAME ohne " + missing;
            }
        }
        if (!failure.empty()) {
            log::info(kLog, failure + " - Aufnahmen nur als WAV");
        }
    }
    if (!loaded && why != nullptr) {
        *why = failure;
    }
    return loaded.get();
}

} // namespace

double gainForPeak(int peak) {
    if (peak <= 0 || 20.0 * std::log10(double(peak) / kFullScale) < kSilenceDbfs) {
        return 0.0;
    }
    const double target = kFullScale * std::pow(10.0, kTargetDbfs / 20.0);
    const double gain = std::min(kMaxGainDb, 20.0 * std::log10(target / double(peak)));
    return gain < 0.1 ? 0.0 : gain;
}

// -- Writing WAV --------------------------------------------------------------

WavWriter::~WavWriter() {
    close();
}

bool WavWriter::open(const std::filesystem::path& path, int rateHz) {
    close();
    rateHz_ = rateHz;
    bytes_ = 0;
    file_.open(path, std::ios::binary | std::ios::trunc);
    if (!file_) {
        return false;
    }
    const std::string header = wavHeader(rateHz_, 0);
    file_.write(header.data(), std::streamsize(header.size()));
    return bool(file_);
}

bool WavWriter::write(const std::int16_t* values, std::size_t count) {
    if (!file_.is_open()) {
        return false;
    }
    std::string bytes;
    bytes.reserve(count * 2);
    for (std::size_t i = 0; i < count; ++i) {
        putLe(bytes, std::uint16_t(values[i]), 2);
    }
    file_.write(bytes.data(), std::streamsize(bytes.size()));
    bytes_ += bytes.size();
    return bool(file_);
}

bool WavWriter::close() {
    if (!file_.is_open()) {
        return true;
    }
    const std::string header = wavHeader(rateHz_, bytes_);
    file_.seekp(0);
    file_.write(header.data(), std::streamsize(header.size()));
    const bool good = bool(file_);
    file_.close();
    return good;
}

// -- Reading (miniaudio) ------------------------------------------------------

struct Reader::Impl {
    ma_decoder decoder{};
    bool ready = false;
};

Reader::Reader() : impl_(std::make_unique<Impl>()) {}
Reader::~Reader() {
    close();
}

std::string Reader::open(const std::filesystem::path& path, int rateHz) {
    close();
    ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 1, ma_uint32(rateHz));
#ifdef _WIN32
    const ma_result result = ma_decoder_init_file_w(path.wstring().c_str(), &config, &impl_->decoder);
#else
    const ma_result result = ma_decoder_init_file(path.string().c_str(), &config, &impl_->decoder);
#endif
    if (result != MA_SUCCESS) {
        return std::string("nicht zu lesen (") + ma_result_description(result) + ")";
    }
    impl_->ready = true;
    ma_uint64 frames = 0;
    length_ = ma_decoder_get_length_in_pcm_frames(&impl_->decoder, &frames) == MA_SUCCESS ? frames : 0;
    return {};
}

std::size_t Reader::read(std::int16_t* out, std::size_t count) {
    if (!impl_->ready) {
        return 0;
    }
    ma_uint64 done = 0;
    ma_decoder_read_pcm_frames(&impl_->decoder, out, count, &done);
    return std::size_t(done);
}

void Reader::close() {
    if (impl_ && impl_->ready) {
        ma_decoder_uninit(&impl_->decoder);
        impl_->ready = false;
    }
    length_ = 0;
}

// -- Writing MP3 --------------------------------------------------------------

bool Mp3Encoder::available(std::string* why) {
    return lame(why) != nullptr;
}

Mp3Encoder::Mp3Encoder(int rateHz) {
    const LameApi* api = lame(nullptr);
    if (api == nullptr) {
        return;
    }
    void* h = api->init();
    if (h == nullptr) {
        return;
    }
    api->set_in_samplerate(h, rateHz);
    api->set_out_samplerate(h, rateHz);
    api->set_num_channels(h, 1);
    api->set_mode(h, kLameMono);
    api->set_brate(h, kMp3Kbps);
    api->set_quality(h, 2);
    api->set_bWriteVbrTag(h, 0); // constant bitrate: no Xing frame, the length is correct this way
    if (api->init_params(h) < 0) {
        api->close(h);
        return;
    }
    handle_ = h;
}

Mp3Encoder::~Mp3Encoder() {
    if (handle_ != nullptr) {
        lame(nullptr)->close(handle_);
    }
}

std::string Mp3Encoder::encode(const std::int16_t* values, std::size_t count) {
    if (handle_ == nullptr || count == 0) {
        return {};
    }
    std::string out(count * 5 / 4 + 7200, '\0'); // size as specified in lame.h
    const int n = lame(nullptr)->encode_buffer(handle_, values, values, int(count),
                                               reinterpret_cast<unsigned char*>(out.data()), int(out.size()));
    out.resize(std::size_t(std::max(n, 0)));
    return out;
}

std::string Mp3Encoder::flush() {
    if (handle_ == nullptr) {
        return {};
    }
    std::string out(7200, '\0');
    const int n = lame(nullptr)->encode_flush(handle_, reinterpret_cast<unsigned char*>(out.data()), int(out.size()));
    out.resize(std::size_t(std::max(n, 0)));
    return out;
}

// -- Finishing ----------------------------------------------------------------

std::string finish(const std::filesystem::path& raw, const std::filesystem::path& target, bool mp3, double gainDb) {
    std::ifstream in(raw, std::ios::binary);
    if (!in) {
        return "Rohaufnahme nicht zu lesen";
    }
    std::string header(kHeaderBytes, '\0');
    in.read(header.data(), std::streamsize(header.size()));
    if (!in || header.compare(0, 4, "RIFF") != 0) {
        return "Rohaufnahme ohne WAV-Kopf";
    }
    const int rateHz = int(std::uint8_t(header[24]) | (std::uint8_t(header[25]) << 8) |
                           (std::uint8_t(header[26]) << 16) | (std::uint32_t(std::uint8_t(header[27])) << 24));
    const auto factor = std::int64_t(std::llround(std::pow(10.0, gainDb / 20.0) * 65536.0));
    std::unique_ptr<Mp3Encoder> encoder;
    WavWriter wav;
    std::ofstream out;
    if (mp3) {
        encoder = std::make_unique<Mp3Encoder>(rateHz);
        if (!encoder->ok()) {
            return "LAME nicht bereit";
        }
        out.open(target, std::ios::binary | std::ios::trunc);
        if (!out) {
            return "Datei nicht anzulegen";
        }
    } else if (!wav.open(target, rateHz)) {
        return "Datei nicht anzulegen";
    }
    std::string bytes(std::size_t(rateHz) * 2, '\0');
    std::vector<std::int16_t> values;
    while (in) {
        in.read(bytes.data(), std::streamsize(bytes.size()));
        const std::size_t got = std::size_t(in.gcount()) / 2;
        if (got == 0) {
            break;
        }
        values.resize(got);
        for (std::size_t i = 0; i < got; ++i) {
            const auto v = std::int16_t(std::uint8_t(bytes[2 * i]) | (std::uint8_t(bytes[2 * i + 1]) << 8));
            // Integer arithmetic like LogRunner; afterwards the peak stays below full scale.
            values[i] = std::int16_t(std::clamp<std::int64_t>((std::int64_t(v) * factor) >> 16, -32768, 32767));
        }
        if (mp3) {
            const std::string chunk = encoder->encode(values.data(), values.size());
            out.write(chunk.data(), std::streamsize(chunk.size()));
        } else {
            wav.write(values.data(), values.size());
        }
    }
    if (mp3) {
        const std::string tail = encoder->flush();
        out.write(tail.data(), std::streamsize(tail.size()));
        out.close();
        if (!out) {
            return "Datei nicht zu schreiben";
        }
    } else if (!wav.close()) {
        return "Datei nicht zu schreiben";
    }
    return {};
}

} // namespace styxmtr::app::audiofile
