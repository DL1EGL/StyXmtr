// Transcription of the received speech: the logic around the speech model.
//
// The pipeline takes the receive audio at 16 kHz and cuts it at speech pauses.
// A voice detector rates every frame of 32 ms; a section starts with speech and
// ends after a pause, at the latest after kMaxSectionS. The speech model always
// computes 30 s at once, and shorter pieces cost just as much, so sections should
// be long: at the start a section needs a pause of kPauseS to end, and the pause
// needed shrinks as the section grows, down to kMinPauseS near the limit. That
// way a long section ends at a breath instead of in the middle of a word.
// Each finished section goes to the speech engine as a whole.
//
// Fixed-length windows were tried first and dropped: in noise they cut words in
// half, the language detection jumped and the model ran into repetition loops.
//
// The model and the voice detector sit behind small interfaces, so that this
// logic is tested without a model (tst_dsp). The real ones are in
// dsp/whisper_runtime.h.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp::transcription {

inline constexpr int kRateHz = 16'000;
inline constexpr std::size_t kFrame = 512; // one decision of the voice detector, 32 ms
inline constexpr double kPauseS = 1.5;     // silence that ends a fresh section
inline constexpr double kMinPauseS = 0.25; // ... and one near kMaxSectionS
inline constexpr double kMaxSectionS = 28.0;
inline constexpr double kMinSpeechS = 0.3;  // shorter sections are clicks, not speech
inline constexpr double kPreRollS = 0.3;    // kept before the start of speech
inline constexpr double kSpeechThreshold = 0.5;
// The language is fixed after this many sections in a row in the same language
// and released after this much silence or a change of frequency.
inline constexpr int kLockAfter = 3;
inline constexpr double kUnlockSilenceS = 60.0;
inline constexpr double kUnlockShiftHz = 1000.0;
// A clause repeated more often than this in a row is cut back to this count.
inline constexpr int kMaxRepeats = 3;

// Rates a frame of kFrame samples: probability of speech 0..1. Keeps its state
// from frame to frame; reset() between sections.
class VoiceDetector {
public:
    virtual ~VoiceDetector() = default;
    virtual float speech(const float* frame) = 0;
    virtual void reset() = 0;
};

struct EngineResult {
    std::string text;
    std::string language; // ISO code as the model reports it ("de", "fr" ...)
};

// Turns one section (16 kHz, -1..1) into text. language: a code or "auto".
class SpeechEngine {
public:
    virtual ~SpeechEngine() = default;
    virtual EngineResult transcribe(const FVec& audio, const std::string& language) = 0;
};

struct Section {
    double startS = 0.0; // on the clock of the pipeline (seconds of audio pushed)
    double lengthS = 0.0;
    double frequencyHz = 0.0;
    std::string language;
    std::string text;
    std::vector<std::string> callsigns; // found by spokenCallsigns, for the display
    std::vector<std::string> locators;  // likewise
    bool repeatsCut = false; // collapseRepeats shortened the text
    double computeS = 0.0;   // time the engine needed
};

// Cuts the clause repeated more than kMaxRepeats times in a row back to
// kMaxRepeats and marks it with " …". Clauses end at , . ! ?
std::string collapseRepeats(const std::string& text, bool* cut = nullptr);

// Holds on to the language once it is clear (only in "auto").
class LanguageLock {
public:
    // "auto" or a fixed code.
    void setWanted(const std::string& language);
    // What to ask the engine for.
    std::string request() const;
    // After each section.
    void observe(const std::string& detected);
    // A new frequency or a long silence: detect again.
    void release();
    bool locked() const { return !locked_.empty(); }

private:
    std::string wanted_ = "auto";
    std::string locked_;
    std::deque<std::string> recent_;
};

struct PipelineOptions {
    double pauseS = kPauseS;
    double maxSectionS = kMaxSectionS;
};

class Pipeline {
public:
    using Sink = std::function<void(const Section&)>;
    Pipeline(VoiceDetector& detector, SpeechEngine& engine, Sink sink, PipelineOptions options = {});

    void setLanguage(const std::string& language);
    // Releases the language lock on a larger change.
    void setFrequency(double hz);
    // Receive audio at 16 kHz. Calls the engine and the sink when a section ends,
    // in the calling thread.
    void push(const float* samples, std::size_t count);
    // Pause in the audio that is not silence on the air (own transmission): ends
    // a running section without the part that follows.
    void interrupt();
    // Ends a running section now (end of a file).
    void flush();

    double clockS() const { return double(clock_) / kRateHz; }
    bool inSection() const { return inSection_; }

private:
    void frame(const float* f);
    void finish();

    VoiceDetector& detector_;
    SpeechEngine& engine_;
    Sink sink_;
    PipelineOptions options_;
    LanguageLock lock_;
    double frequencyHz_ = 0.0;
    double lockedAtHz_ = 0.0;

    FVec pending_;         // less than one frame
    std::deque<float> pre_; // the last kPreRollS before speech
    FVec section_;
    bool inSection_ = false;
    std::uint64_t sectionStart_ = 0;
    std::size_t silentFrames_ = 0;
    std::size_t speechFrames_ = 0;
    std::uint64_t clock_ = 0;     // samples pushed
    std::uint64_t lastSpeech_ = 0;
};

} // namespace styxmtr::dsp::transcription
