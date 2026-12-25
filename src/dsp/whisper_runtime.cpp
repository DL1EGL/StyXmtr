#include "dsp/whisper_runtime.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>

#include "base/dynlib.h"
#include "base/log.h"
#include "base/threads.h"
#include "core/exe_dir.h"

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include "whisper.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace styxmtr::dsp::whisper {

namespace {

namespace fs = std::filesystem;

const std::string kLog = "styxmtr.transcription";

#ifdef _WIN32
const char* const kLibNames[] = {"whisper.dll"};
const char* const kPlatformDir = "win-x64";
#elif defined(__APPLE__)
const char* const kLibNames[] = {"libwhisper.dylib", "libwhisper.1.dylib"};
const char* const kPlatformDir = "osx-arm64";
#else
const char* const kLibNames[] = {"libwhisper.so", "libwhisper.so.1"};
#if defined(__x86_64__)
const char* const kPlatformDir = "linux-x64";
#else
const char* const kPlatformDir = "linux-arm64";
#endif
#endif

std::vector<fs::path> candidates() {
    std::vector<fs::path> out;
    if (const char* custom = std::getenv("STYXMTR_WHISPER_LIB")) {
        out.emplace_back(custom);
    }
    std::vector<fs::path> dirs;
    const fs::path here = core::exeDir();
    if (!here.empty()) {
        dirs.push_back(here);
        dirs.push_back(here / "lib");
#ifdef __APPLE__
        dirs.push_back(here.parent_path() / "Frameworks");
#endif
    }
#ifdef STYXMTR_WHISPER_DEV_DIR
    // An installed whisper.cpp keeps the DLLs in bin/ on Windows, in lib/ elsewhere.
    dirs.push_back(fs::path(STYXMTR_WHISPER_DEV_DIR) / kPlatformDir / "bin");
    dirs.push_back(fs::path(STYXMTR_WHISPER_DEV_DIR) / kPlatformDir / "lib");
#else
    (void)kPlatformDir;
#endif
    for (const fs::path& dir : dirs) {
        for (const char* name : kLibNames) {
            out.push_back(dir / name);
        }
    }
    return out;
}

// The functions used, looked up by name.
struct Api {
    decltype(&whisper_context_default_params_by_ref) contextDefaults = nullptr;
    decltype(&whisper_free_context_params) freeContextParams = nullptr;
    decltype(&whisper_init_from_file_with_params) initFromFile = nullptr;
    decltype(&whisper_free) free = nullptr;
    decltype(&whisper_full_default_params_by_ref) fullDefaults = nullptr;
    decltype(&whisper_free_params) freeParams = nullptr;
    decltype(&whisper_full) full = nullptr;
    decltype(&whisper_full_n_segments) nSegments = nullptr;
    decltype(&whisper_full_get_segment_text) segmentText = nullptr;
    decltype(&whisper_full_lang_id) langId = nullptr;
    decltype(&whisper_lang_str) langStr = nullptr;
    decltype(&whisper_lang_id) langIdOf = nullptr;
    decltype(&whisper_log_set) logSet = nullptr;
    decltype(&whisper_version) version = nullptr;
    decltype(&whisper_vad_default_context_params) vadContextDefaults = nullptr;
    decltype(&whisper_vad_init_from_file_with_params) vadInit = nullptr;
    decltype(&whisper_vad_detect_speech_no_reset) vadDetect = nullptr;
    decltype(&whisper_vad_reset_state) vadReset = nullptr;
    decltype(&whisper_vad_n_probs) vadNProbs = nullptr;
    decltype(&whisper_vad_probs) vadProbs = nullptr;
    decltype(&whisper_vad_free) vadFree = nullptr;
};

struct Loaded {
    Api api;
    bool ok = false;
    std::string path;
    std::string error;
};

std::string append(std::string reasons, const fs::path& place, const std::string& why) {
    return reasons + (reasons.empty() ? "" : "; ") + place.string() + ": " + why;
}

template <typename F>
bool bind(void* lib, const char* name, F& target, std::string& missing) {
    target = reinterpret_cast<F>(dynlib::symbol(lib, name));
    if (target == nullptr) {
        missing += (missing.empty() ? "" : ", ") + std::string(name);
        return false;
    }
    return true;
}

// whisper.cpp writes a lot to stderr while loading; only warnings and errors go
// into the log.
void logToOurs(enum ggml_log_level level, const char* text, void*) {
    if (text == nullptr) {
        return;
    }
    std::string line(text);
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
        line.pop_back();
    }
    if (line.empty()) {
        return;
    }
    if (level == GGML_LOG_LEVEL_ERROR) {
        log::error(kLog, line);
    } else if (level == GGML_LOG_LEVEL_WARN) {
        log::warning(kLog, line);
    }
}

// Once per process; a failure is remembered.
const Loaded& loaded() {
    static const Loaded result = [] {
        Loaded out;
        std::string reasons;
        for (const fs::path& place : candidates()) {
            std::error_code ec;
            if (!fs::is_regular_file(place, ec)) {
                continue;
            }
            void* lib = dynlib::open(place);
            if (lib == nullptr) {
                reasons = append(reasons, place, "nicht ladbar");
                continue;
            }
            Api api;
            std::string missing;
            bind(lib, "whisper_context_default_params_by_ref", api.contextDefaults, missing);
            bind(lib, "whisper_free_context_params", api.freeContextParams, missing);
            bind(lib, "whisper_init_from_file_with_params", api.initFromFile, missing);
            bind(lib, "whisper_free", api.free, missing);
            bind(lib, "whisper_full_default_params_by_ref", api.fullDefaults, missing);
            bind(lib, "whisper_free_params", api.freeParams, missing);
            bind(lib, "whisper_full", api.full, missing);
            bind(lib, "whisper_full_n_segments", api.nSegments, missing);
            bind(lib, "whisper_full_get_segment_text", api.segmentText, missing);
            bind(lib, "whisper_full_lang_id", api.langId, missing);
            bind(lib, "whisper_lang_str", api.langStr, missing);
            bind(lib, "whisper_lang_id", api.langIdOf, missing);
            bind(lib, "whisper_log_set", api.logSet, missing);
            bind(lib, "whisper_version", api.version, missing);
            bind(lib, "whisper_vad_default_context_params", api.vadContextDefaults, missing);
            bind(lib, "whisper_vad_init_from_file_with_params", api.vadInit, missing);
            bind(lib, "whisper_vad_detect_speech_no_reset", api.vadDetect, missing);
            bind(lib, "whisper_vad_reset_state", api.vadReset, missing);
            bind(lib, "whisper_vad_n_probs", api.vadNProbs, missing);
            bind(lib, "whisper_vad_probs", api.vadProbs, missing);
            bind(lib, "whisper_vad_free", api.vadFree, missing);
            if (!missing.empty()) {
                reasons = append(reasons, place, "fehlende Funktionen (" + missing + ")");
                continue;
            }
            api.logSet(logToOurs, nullptr);
            out.api = api;
            out.ok = true;
            out.path = place.string();
            log::info(kLog, "whisper.cpp " + std::string(api.version()) + " aus " + out.path);
            return out; // the library stays loaded as long as the process runs
        }
        out.error = "whisper.cpp nicht gefunden" + (reasons.empty() ? std::string() : ": " + reasons);
        return out;
    }();
    return result;
}

const Api& api() {
    const Loaded& l = loaded();
    if (!l.ok) {
        throw Unavailable(l.error);
    }
    return l.api;
}

// Paths arrive as UTF-8. whisper.cpp itself opens them with a narrow string,
// so a model folder with characters outside the ANSI code page would not load
// on Windows; the default folder ~/StyXmtr/Modelle is not affected by that.
fs::path fromUtf8(const std::string& s) {
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}

} // namespace

int defaultThreads() {
    // Leave one real core to the receive chain and the user interface. The second
    // thread of a core does not count: it shares the arithmetic units with the first.
    return std::clamp(threads::physicalCores() - 1, 1, 8);
}

bool available() {
    return loaded().ok;
}
std::string unavailableReason() {
    return loaded().error;
}
std::string libraryPath() {
    return loaded().path;
}
std::string version() {
    return loaded().ok ? std::string(loaded().api.version()) : std::string();
}

std::vector<std::string> developmentModelDirs() {
#ifdef STYXMTR_WHISPER_DEV_DIR
    return {(fs::path(STYXMTR_WHISPER_DEV_DIR) / "models").string()};
#else
    return {};
#endif
}

struct WhisperEngine::Impl {
    const Api* api = nullptr;
    whisper_context* ctx = nullptr;
    int threads = 1;
    int beam = 5;
    bool fit = false;
};

WhisperEngine::WhisperEngine(const EngineOptions& options) : impl_(std::make_unique<Impl>()) {
    const Api& a = api();
    impl_->api = &a;
    impl_->threads = options.threads > 0 ? options.threads : defaultThreads();
    impl_->beam = std::max(1, options.beamSize);
    impl_->fit = options.fitEncoder;
    std::error_code ec;
    if (!fs::is_regular_file(fromUtf8(options.modelPath), ec)) {
        throw Unavailable("Sprachmodell nicht gefunden: " + options.modelPath);
    }
    whisper_context_params* cparams = a.contextDefaults();
    // The graphics unit only on the Mac, where whisper.cpp is built with Metal
    // (tools/build_whisper.sh): five to six times faster there, same text in
    // substance. Elsewhere the libraries have no GPU backend.
#ifdef __APPLE__
    cparams->use_gpu = true;
#else
    cparams->use_gpu = false;
#endif
    impl_->ctx = a.initFromFile(options.modelPath.c_str(), *cparams);
    a.freeContextParams(cparams);
    if (impl_->ctx == nullptr) {
        throw Unavailable("Sprachmodell nicht ladbar: " + options.modelPath);
    }
}

WhisperEngine::~WhisperEngine() {
    if (impl_ && impl_->ctx != nullptr) {
        impl_->api->free(impl_->ctx);
    }
}

transcription::EngineResult WhisperEngine::transcribe(const FVec& audio, const std::string& language) {
    const Api& a = *impl_->api;
    transcription::EngineResult out;
    if (audio.empty()) {
        return out;
    }
    const bool beam = impl_->beam > 1;
    whisper_full_params* params = a.fullDefaults(beam ? WHISPER_SAMPLING_BEAM_SEARCH : WHISPER_SAMPLING_GREEDY);
    params->n_threads = impl_->threads;
    params->beam_search.beam_size = impl_->beam;
    params->print_progress = false;
    params->print_realtime = false;
    params->print_special = false;
    params->print_timestamps = false;
    params->no_context = true; // every section on its own, no carried-over text
    params->suppress_nst = true;
    params->temperature = 0.0f;
    params->temperature_inc = 0.0f; // no fallback (see the header)
    // An unknown code would make whisper.cpp fall back to English silently.
    const bool knownLanguage = language != "auto" && a.langIdOf(language.c_str()) >= 0;
    params->language = knownLanguage ? language.c_str() : "auto";
    params->detect_language = false; // true would only detect and not transcribe
    if (impl_->fit) {
        // 1500 encoder positions stand for 30 s; a little room at the end.
        const double seconds = double(audio.size()) / transcription::kRateHz;
        params->audio_ctx = std::min(1500, int(std::ceil(seconds / 30.0 * 1500.0)) + 64);
    }
    // Only when computing alone: the helper threads of whisper.cpp do not inherit the
    // priority on Windows, and they would spin while waiting for the lowered one.
    const threads::BackgroundScope background(impl_->threads == 1);
    const int rc = a.full(impl_->ctx, *params, audio.data(), int(audio.size()));
    a.freeParams(params);
    if (rc != 0) {
        log::warning(kLog, "whisper_full meldet " + std::to_string(rc));
        return out;
    }
    const int n = a.nSegments(impl_->ctx);
    for (int i = 0; i < n; ++i) {
        if (const char* t = a.segmentText(impl_->ctx, i)) {
            out.text += t;
        }
    }
    const auto first = out.text.find_first_not_of(' ');
    out.text = first == std::string::npos ? std::string() : out.text.substr(first);
    const int lang = a.langId(impl_->ctx);
    if (const char* code = lang >= 0 ? a.langStr(lang) : nullptr) {
        out.language = code;
    }
    return out;
}

struct SileroDetector::Impl {
    const Api* api = nullptr;
    whisper_vad_context* ctx = nullptr;
};

SileroDetector::SileroDetector(const std::string& modelPath) : impl_(std::make_unique<Impl>()) {
    const Api& a = api();
    impl_->api = &a;
    std::error_code ec;
    if (!fs::is_regular_file(fromUtf8(modelPath), ec)) {
        throw Unavailable("Modell der Spracherkennung (VAD) nicht gefunden: " + modelPath);
    }
    whisper_vad_context_params params = a.vadContextDefaults();
    params.n_threads = 1;
    params.use_gpu = false;
    impl_->ctx = a.vadInit(modelPath.c_str(), params);
    if (impl_->ctx == nullptr) {
        throw Unavailable("Modell der Spracherkennung (VAD) nicht ladbar: " + modelPath);
    }
}

SileroDetector::~SileroDetector() {
    if (impl_ && impl_->ctx != nullptr) {
        impl_->api->vadFree(impl_->ctx);
    }
}

float SileroDetector::speech(const float* frame) {
    const Api& a = *impl_->api;
    if (!a.vadDetect(impl_->ctx, frame, int(transcription::kFrame))) {
        return 0.0f;
    }
    const int n = a.vadNProbs(impl_->ctx);
    const float* p = a.vadProbs(impl_->ctx);
    return n > 0 && p != nullptr ? p[n - 1] : 0.0f;
}

void SileroDetector::reset() {
    impl_->api->vadReset(impl_->ctx);
}

} // namespace styxmtr::dsp::whisper
