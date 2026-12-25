// whisper.cpp behind the interfaces of dsp/transcription.h: the speech model
// (Whisper, OpenAI, MIT) and the voice detector (Silero VAD, MIT), both run by
// whisper.cpp (ggml-org, MIT).
//
// Like ONNX Runtime and RADE, the library is optional and only loaded when the
// transcription is switched on. Search order: STYXMTR_WHISPER_LIB, next to the
// executable, in lib/ next to it, on the Mac in Contents/Frameworks, and finally
// in the development folder ../deps/whisper.cpp-<version>/<platform>.
//
// Decoding runs at temperature 0 without fallback: when the model is unsure in
// noise, the fallback samples again at a higher temperature, and the text
// becomes a matter of chance (the same recording gave three different texts).
#pragma once

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "dsp/transcription.h"

namespace styxmtr::dsp::whisper {

class Unavailable : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Whether whisper.cpp can be loaded here, and if not, why (empty = works).
bool available();
std::string unavailableReason();
std::string libraryPath();
std::string version();

// Folders with models during development (empty if none was compiled in).
std::vector<std::string> developmentModelDirs();

// Threads when none are given: the real cores less one, 1 to 8.
int defaultThreads();

struct EngineOptions {
    std::string modelPath;
    int threads = 0;   // 0 = chosen from the number of cores
    int beamSize = 5;  // 1 = greedy
    // Encode only as much of the 30 s window as the section is long (audio_ctx).
    bool fitEncoder = false;
};

class WhisperEngine : public transcription::SpeechEngine {
public:
    // Throws Unavailable if the library is missing or the model cannot be loaded.
    explicit WhisperEngine(const EngineOptions& options);
    ~WhisperEngine() override;
    WhisperEngine(const WhisperEngine&) = delete;
    WhisperEngine& operator=(const WhisperEngine&) = delete;

    transcription::EngineResult transcribe(const FVec& audio, const std::string& language) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

class SileroDetector : public transcription::VoiceDetector {
public:
    // Throws Unavailable like WhisperEngine.
    explicit SileroDetector(const std::string& modelPath);
    ~SileroDetector() override;
    SileroDetector(const SileroDetector&) = delete;
    SileroDetector& operator=(const SileroDetector&) = delete;

    float speech(const float* frame) override;
    void reset() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace styxmtr::dsp::whisper
