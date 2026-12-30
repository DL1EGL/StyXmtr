// CW to text: finds the tone in the received audio and reads it with DeepCW.
//
// The network (github.com/e04/deepcw-engine, MIT, model_narrow.onnx) sees only three
// spectral lines, 787.5, 800 and 812.5 Hz. That keeps neighbours out and makes it cheap,
// but the tone has to be right to about 10 Hz. So ToneFinder looks for the keyed tone and
// follows it, and the three lines are computed around that tone instead of around 800 Hz;
// the audio itself is never shifted.
//
// Windows, normalisation and the joining of overlapping windows follow the author's
// example (examples/python/decode_morse.py); tools/gen_cw_reference.py writes what that
// program computes, and tst_cw compares against it.
#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "dsp/resample.h"
#include "dsp/types.h"

namespace styxmtr::dsp::cw {

inline constexpr int kRateHz = 3200; // the rate the network was trained at
inline constexpr std::size_t kClasses = 42;
inline constexpr std::size_t kLines = 3;

// (frequency in Hz from sample `from` on), ascending; the first entry also counts before it.
using ToneTrack = std::vector<std::pair<std::int64_t, double>>;

// The three lines around the tone for every 15 ms, normalised to the noise: frames x kLines.
// audio[0] is sample `first` on the time line of the track.
FVec spectrogram(const float* audio, std::size_t size, std::int64_t first, const ToneTrack& track);

// The network. Throws std::runtime_error if ONNX Runtime is missing or the model does not load.
class Model {
public:
    explicit Model(const std::vector<char>& bytes);
    ~Model();
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;
    // Log probabilities, kClasses per 30 ms.
    FVec run(FVec lines) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Joins the overlapping windows and turns them into text (PosteriorStitcher of the example).
class Stitcher {
public:
    static constexpr int kHop = 96; // samples per output frame

    std::int64_t windowStart(std::int64_t endSample) const;
    std::int64_t contextStart() const;
    void add(std::int64_t startFrame, const FVec& logits, bool final);
    // Drops what the windows said from this frame on, as far as it is not text yet: they were
    // computed for the wrong tone.
    void forget(std::int64_t frame);
    // The text that no longer changes, with a leading space where a word begins.
    std::string take(bool final);
    // The text after it that may still change.
    const std::string& pending() const { return pending_; }

private:
    enum class Last { None, Char, Space };

    FVec sums_;
    FVec weights_;
    std::int64_t rowBase_ = 0;
    std::int64_t coveredEnd_ = 0;
    std::int64_t frozenEnd_ = 0;
    std::int64_t committedEnd_ = 0;
    Last last_ = Last::None;
    std::int64_t blankFrames_ = 0;
    bool hasText_ = false;
    std::string pending_;
};

// Looks for keyed tones in audio at kRateHz. Steady carriers and plain noise do not count.
class ToneFinder {
public:
    static constexpr int kHop = 160; // 50 ms
    static constexpr double kHistoryS = 20.0;

    explicit ToneFinder(double pitchHz);

    struct Tone {
        double hz = 0.0;
        double scoreDb = 0.0; // level, less with the distance from the pitch
    };

    void feed(const FVec& audio);
    // The best tone of the last seconds, at least `apartHz` away from `fromHz` if given.
    std::optional<Tone> best(std::optional<double> fromHz = {}, double apartHz = 0.0) const;
    // The tone near `hz` as it is now, empty if it has been silent for more than a second.
    std::optional<Tone> current(double hz) const;
    // If the tone near `hz` has just jumped to another place close by: from which sample on, and to
    // which frequency.
    std::optional<std::pair<std::int64_t, double>> jump(double hz) const;
    // Last sample at which something was keyed near `hz`; -1 if nothing in the history.
    std::int64_t lastActive(double hz) const;
    // Where the transmission that is keyed near `hz` began.
    std::int64_t onset(double hz) const;
    std::int64_t samples() const { return samples_; }
    void setPitch(double hz) { pitchHz_ = hz; }
    void reset();

private:
    DVec mean(std::size_t frames) const;
    static double floorAt(const DVec& spectrum, int bin);
    std::vector<bool> activity(double hz) const;
    std::int64_t sampleOf(std::size_t frame) const;
    double score(double level, double hz) const;

    double pitchHz_;
    DVec window_;
    FVec rest_;
    std::deque<FVec> frames_; // power per bin, one entry per kHop
    std::int64_t samples_ = 0;
    std::int64_t framesSeen_ = 0;
};

struct Event {
    enum class Kind {
        Begin, // a new transmission or another station; toneHz is its tone
        Text,  // more text of it, with the spaces between words
        End,
    };
    Kind kind = Kind::Text;
    std::string text;
    double toneHz = 0.0;
};

// The whole way from 48 kHz audio to text. Not thread-safe; feed() runs the network about
// once per second of audio while a tone is there, and not at all otherwise.
class Decoder {
public:
    Decoder(const std::vector<char>& model, double pitchHz);

    std::vector<Event> feed(const FVec& audio48k);
    // Ends the current transmission, for a change of frequency or the own transmission.
    // The time before it is forgotten.
    std::vector<Event> flush();
    void setPitch(double hz) { finder_.setPitch(hz); }

    std::string pending() const { return session_ ? session_->stitcher.pending() : std::string(); }
    std::optional<double> toneHz() const;
    int windowsRun() const { return windowsRun_; }

private:
    struct Session {
        std::int64_t start = 0;
        std::int64_t nextEnd = 0;
        ToneTrack track;
        Stitcher stitcher;
        int rival = 0;
    };

    void step(std::vector<Event>& out);
    void begin(double hz, std::vector<Event>& out);
    void read(std::vector<Event>& out);
    void end(std::vector<Event>& out);
    void runWindow(std::int64_t startFrame, std::int64_t end, bool final, std::vector<Event>& out);

    Model model_;
    Decimator decimator_;
    ToneFinder finder_;
    FVec audio_; // the last seconds at kRateHz
    std::int64_t audioBase_ = 0;
    std::int64_t nextStep_ = kRateHz;
    std::optional<Session> session_;
    std::optional<ToneFinder::Tone> candidate_;
    double lastHz_ = 0.0; // the previous transmission, so that it is not read twice
    std::int64_t lastEnd_ = 0;
    int windowsRun_ = 0;
};

} // namespace styxmtr::dsp::cw
