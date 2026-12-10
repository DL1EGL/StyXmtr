#include "dsp/mic_denoiser.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>

#include "base/dynlib.h"
#include "core/exe_dir.h"

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include "onnxruntime_c_api.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace styxmtr::dsp::mic_nr {

namespace {

namespace fs = std::filesystem;

// The API version we request: everything used exists since ONNX Runtime 1.17; a
// newer library returns the same table.
constexpr std::uint32_t kOrtApiVersion = 17;

#ifdef _WIN32
const char* const kLibNames[] = {"onnxruntime.dll"};
const char* const kPlatformDir = "win-x64";
#elif defined(__APPLE__)
const char* const kLibNames[] = {"libonnxruntime.dylib", "libonnxruntime.1.32.0.dylib"};
const char* const kPlatformDir = "osx-arm64";
#else
const char* const kLibNames[] = {"libonnxruntime.so", "libonnxruntime.so.1"};
#if defined(__x86_64__)
const char* const kPlatformDir = "linux-x64";
#else
const char* const kPlatformDir = "linux-arm64";
#endif
#endif

std::vector<fs::path> candidates() {
    std::vector<fs::path> out;
    if (const char* custom = std::getenv("STYXMTR_ORT_LIB")) {
        out.emplace_back(custom);
    }
    std::vector<fs::path> dirs;
    const fs::path here = core::exeDir();
    if (!here.empty()) {
        dirs.push_back(here);
        dirs.push_back(here / "lib");
#ifdef __APPLE__
        dirs.push_back(here.parent_path() / "Frameworks"); // inside the .app bundle
#endif
    }
#ifdef STYXMTR_ORT_DEV_DIR
    dirs.push_back(fs::path(STYXMTR_ORT_DEV_DIR) / kPlatformDir);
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

using dynlib::symbol;

struct Loaded {
    const OrtApi* api = nullptr;
    OrtEnv* env = nullptr; // one per process, kept until the end
    std::string path;
    std::string error;
};

std::string append(std::string reasons, const fs::path& place, const std::string& why) {
    return reasons + (reasons.empty() ? "" : "; ") + place.string() + ": " + why;
}

// Once per process; a failure is remembered.
const Loaded& loaded() {
    static const Loaded result = [] {
        Loaded out;
        std::string reasons;
        for (const fs::path& place : candidates()) {
            std::error_code ec;
            if (!fs::is_regular_file(place, ec)) {
                continue; // missing locations are not listed individually, there are many
            }
            void* lib = dynlib::open(place);
            if (lib == nullptr) {
                reasons = append(reasons, place, "nicht ladbar");
                continue;
            }
            using GetApiBase = const OrtApiBase*(ORT_API_CALL*)();
            auto getBase = reinterpret_cast<GetApiBase>(symbol(lib, "OrtGetApiBase"));
            const OrtApiBase* base = getBase != nullptr ? getBase() : nullptr;
            const OrtApi* api = base != nullptr ? base->GetApi(kOrtApiVersion) : nullptr;
            if (api == nullptr) {
                reasons = append(reasons, place, "keine passende ONNX Runtime (ab 1.17)");
                continue;
            }
            OrtEnv* env = nullptr;
            if (OrtStatus* status = api->CreateEnv(ORT_LOGGING_LEVEL_ERROR, "styxmtr-mic-nr", &env)) {
                reasons = append(reasons, place, api->GetErrorMessage(status));
                api->ReleaseStatus(status);
                continue;
            }
            out.api = api;
            out.env = env;
            out.path = place.string();
            return out; // the library stays loaded as long as the process runs
        }
        out.error = "ONNX Runtime nicht gefunden" + (reasons.empty() ? std::string() : ": " + reasons);
        return out;
    }();
    return result;
}

// Throws on an error from ONNX Runtime.
void check(const OrtApi* api, OrtStatus* status, const char* what) {
    if (status == nullptr) {
        return;
    }
    std::string message = std::string(what) + ": " + api->GetErrorMessage(status);
    api->ReleaseStatus(status);
    throw Unavailable(message);
}

std::vector<std::int64_t> inputShape(const OrtApi* api, const OrtSession* session, std::size_t index) {
    OrtTypeInfo* info = nullptr;
    check(api, api->SessionGetInputTypeInfo(session, index, &info), "SessionGetInputTypeInfo");
    std::vector<std::int64_t> dims;
    try {
        const OrtTensorTypeAndShapeInfo* tensor = nullptr;
        check(api, api->CastTypeInfoToTensorInfo(info, &tensor), "CastTypeInfoToTensorInfo");
        std::size_t count = 0;
        check(api, api->GetDimensionsCount(tensor, &count), "GetDimensionsCount");
        dims.resize(count);
        check(api, api->GetDimensions(tensor, dims.data(), count), "GetDimensions");
    } catch (...) {
        api->ReleaseTypeInfo(info);
        throw;
    }
    api->ReleaseTypeInfo(info);
    return dims;
}

std::size_t elements(const std::vector<std::int64_t>& shape) {
    std::size_t n = 1;
    for (std::int64_t d : shape) {
        if (d <= 0) {
            throw Unavailable(
                "Mic NR: Modell mit offener Groesse, erwartet ist das Streaming-Modell gtcrn_simple.onnx");
        }
        n *= std::size_t(d);
    }
    return n;
}

} // namespace

bool available() {
    return loaded().error.empty();
}

std::string unavailableReason() {
    return loaded().error;
}

std::string libraryPath() {
    return loaded().path;
}

// The session with its inputs and outputs. Input 0 is the spectrum (1, 257, 1, 2),
// the others are the network's buffers; output i belongs to input i.
struct MicDenoiser::Session {
    const OrtApi* api = nullptr;
    OrtSession* session = nullptr;
    OrtMemoryInfo* memory = nullptr;
    std::vector<std::string> inNames;
    std::vector<std::string> outNames;
    std::vector<std::vector<std::int64_t>> shapes;
    std::vector<FVec> buffers; // one per input
    std::vector<OrtValue*> inputs;

    ~Session() {
        for (OrtValue* v : inputs) {
            api->ReleaseValue(v);
        }
        if (memory != nullptr) {
            api->ReleaseMemoryInfo(memory);
        }
        if (session != nullptr) {
            api->ReleaseSession(session);
        }
    }

    std::vector<std::string> names(bool input) {
        OrtAllocator* allocator = nullptr;
        check(api, api->GetAllocatorWithDefaultOptions(&allocator), "GetAllocatorWithDefaultOptions");
        std::size_t count = 0;
        check(api, input ? api->SessionGetInputCount(session, &count) : api->SessionGetOutputCount(session, &count),
              "SessionGetCount");
        std::vector<std::string> out;
        for (std::size_t i = 0; i < count; ++i) {
            char* name = nullptr;
            check(api,
                  input ? api->SessionGetInputName(session, i, allocator, &name)
                        : api->SessionGetOutputName(session, i, allocator, &name),
                  "SessionGetName");
            out.emplace_back(name);
            check(api, api->AllocatorFree(allocator, name), "AllocatorFree");
        }
        return out;
    }

    void clearCaches() {
        for (std::size_t i = 1; i < buffers.size(); ++i) {
            std::fill(buffers[i].begin(), buffers[i].end(), 0.0f);
        }
    }

    // One step: buffers[0] is filled; afterwards the cleaned spectrum is in
    // spectrum and the network's buffers have been passed on.
    void run(FVec& spectrum) {
        std::vector<const char*> in;
        std::vector<const char*> out;
        for (const std::string& n : inNames) {
            in.push_back(n.c_str());
        }
        for (const std::string& n : outNames) {
            out.push_back(n.c_str());
        }
        std::vector<OrtValue*> results(outNames.size(), nullptr);
        check(
            api,
            api->Run(session, nullptr, in.data(), inputs.data(), inputs.size(), out.data(), out.size(), results.data()),
            "Run");
        try {
            for (std::size_t i = 0; i < results.size(); ++i) {
                void* data = nullptr;
                check(api, api->GetTensorMutableData(results[i], &data), "GetTensorMutableData");
                const float* f = static_cast<const float*>(data);
                FVec& target = i == 0 ? spectrum : buffers[i];
                std::copy(f, f + target.size(), target.begin());
            }
        } catch (...) {
            for (OrtValue* v : results) {
                api->ReleaseValue(v);
            }
            throw;
        }
        for (OrtValue* v : results) {
            api->ReleaseValue(v);
        }
    }
};

MicDenoiser::MicDenoiser(const std::vector<char>& model) {
    const Loaded& l = loaded();
    if (!l.error.empty()) {
        throw Unavailable(l.error);
    }
    const OrtApi* api = l.api;
    auto s = std::make_unique<Session>();
    s->api = api;

    OrtSessionOptions* options = nullptr;
    check(api, api->CreateSessionOptions(&options), "CreateSessionOptions");
    try {
        // One thread: the step is small (0.6 ms); more threads only cost context
        // switches and, on the Pi, cores that reception needs.
        check(api, api->SetIntraOpNumThreads(options, 1), "SetIntraOpNumThreads");
        check(api, api->SetInterOpNumThreads(options, 1), "SetInterOpNumThreads");
        check(api, api->SetSessionGraphOptimizationLevel(options, ORT_ENABLE_ALL), "SetSessionGraphOptimizationLevel");
        check(api, api->CreateSessionFromArray(l.env, model.data(), model.size(), options, &s->session),
              "Modell laden");
    } catch (...) {
        api->ReleaseSessionOptions(options);
        throw;
    }
    api->ReleaseSessionOptions(options);

    s->inNames = s->names(true);
    s->outNames = s->names(false);
    if (s->inNames.empty() || s->inNames.size() != s->outNames.size()) {
        throw Unavailable("Mic NR: Ein- und Ausgaenge des Modells passen nicht zueinander");
    }
    check(api, api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &s->memory), "CreateCpuMemoryInfo");
    for (std::size_t i = 0; i < s->inNames.size(); ++i) {
        s->shapes.push_back(inputShape(api, s->session, i));
        s->buffers.emplace_back(elements(s->shapes.back()), 0.0f);
    }
    if (s->buffers[0].size() != kBins * 2) {
        throw Unavailable("Mic NR: Das Modell erwartet kein Spektrum zu 257 Werten");
    }
    for (std::size_t i = 0; i < s->buffers.size(); ++i) {
        OrtValue* value = nullptr;
        check(api,
              api->CreateTensorWithDataAsOrtValue(s->memory, s->buffers[i].data(), s->buffers[i].size() * sizeof(float),
                                                  s->shapes[i].data(), s->shapes[i].size(),
                                                  ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &value),
              "CreateTensorWithDataAsOrtValue");
        s->inputs.push_back(value);
    }
    session_ = std::move(s);

    window_.resize(kFft);
    for (std::size_t i = 0; i < kFft; ++i) {
        window_[i] = std::sqrt(0.5 * (1.0 - std::cos(2.0 * kPi * double(i) / double(kFft))));
    }
    reset();
}

MicDenoiser::~MicDenoiser() = default;

void MicDenoiser::reset() {
    session_->clearCaches();
    frame_.assign(kFft, 0.0);
    overlap_.assign(kFft, 0.0);
    pending_.clear();
    ready_.assign(kHop, 0.0f); // one step of reserve, see kDelaySamples
}

void MicDenoiser::step() {
    // Shift the window on and append the new step.
    std::copy(frame_.begin() + kHop, frame_.end(), frame_.begin());
    for (std::size_t i = 0; i < kHop; ++i) {
        frame_[kFft - kHop + i] = double(pending_[i]);
    }
    pending_.erase(pending_.begin(), pending_.begin() + std::ptrdiff_t(kHop));

    DVec windowed(kFft);
    for (std::size_t i = 0; i < kFft; ++i) {
        windowed[i] = frame_[i] * window_[i];
    }
    const CDVec spec = rfft(windowed);
    FVec& mix = session_->buffers[0]; // (1, 257, 1, 2): real, imaginary per bin
    for (std::size_t k = 0; k < kBins; ++k) {
        mix[2 * k] = float(spec[k].real());
        mix[2 * k + 1] = float(spec[k].imag());
    }
    FVec enhanced(kBins * 2);
    session_->run(enhanced);

    CDVec clean(kBins);
    for (std::size_t k = 0; k < kBins; ++k) {
        clean[k] = cd(enhanced[2 * k], enhanced[2 * k + 1]);
    }
    const DVec frame = irfft(clean, kFft);
    std::copy(overlap_.begin() + kHop, overlap_.end(), overlap_.begin());
    std::fill(overlap_.end() - std::ptrdiff_t(kHop), overlap_.end(), 0.0);
    for (std::size_t i = 0; i < kFft; ++i) {
        overlap_[i] += frame[i] * window_[i];
    }
    for (std::size_t i = 0; i < kHop; ++i) {
        ready_.push_back(float(std::clamp(overlap_[i], -1.0, 1.0)));
    }
}

void MicDenoiser::process(FVec& audio) {
    pending_.insert(pending_.end(), audio.begin(), audio.end());
    while (pending_.size() >= kHop) {
        step();
    }
    // The reserve is always enough: after n samples at least n - 255 have been
    // computed, plus the 256 from the start.
    const std::size_t n = std::min(audio.size(), ready_.size());
    std::copy(ready_.begin(), ready_.begin() + std::ptrdiff_t(n), audio.begin());
    std::fill(audio.begin() + std::ptrdiff_t(n), audio.end(), 0.0f);
    ready_.erase(ready_.begin(), ready_.begin() + std::ptrdiff_t(n));
}

} // namespace styxmtr::dsp::mic_nr
