// ONNX Runtime (Microsoft, MIT), loaded at run time and shared by everything that
// runs a network through it: Mic NR (dsp/mic_denoiser.h) and the translation of
// the transcription (dsp/translation.h). Loaded once per process, on first use;
// a failure is remembered.
//
// Search order: STYXMTR_ORT_LIB, next to the executable, in lib/ next to it, on the
// Mac in Contents/Frameworks, and finally in the development folder ../deps.
#pragma once

#include <string>

struct OrtApi;
struct OrtEnv;

namespace styxmtr::dsp::ort {

struct Runtime {
    const OrtApi* api = nullptr;
    OrtEnv* env = nullptr; // one per process, kept until the end
    std::string path;
    std::string error; // empty = works
};

const Runtime& runtime();

} // namespace styxmtr::dsp::ort
