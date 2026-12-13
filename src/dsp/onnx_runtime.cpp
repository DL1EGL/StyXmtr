#include "dsp/onnx_runtime.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <vector>

#include "base/dynlib.h"
#include "core/exe_dir.h"

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include "onnxruntime_c_api.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace styxmtr::dsp::ort {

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

std::string append(std::string reasons, const fs::path& place, const std::string& why) {
    return reasons + (reasons.empty() ? "" : "; ") + place.string() + ": " + why;
}

} // namespace

const Runtime& runtime() {
    static const Runtime result = [] {
        Runtime out;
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
            if (OrtStatus* status = api->CreateEnv(ORT_LOGGING_LEVEL_ERROR, "styxmtr", &env)) {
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

} // namespace styxmtr::dsp::ort
