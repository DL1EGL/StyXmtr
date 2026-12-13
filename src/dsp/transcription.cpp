#include "dsp/transcription.h"

#include "dsp/spoken_calls.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace styxmtr::dsp::transcription {

namespace {

constexpr std::size_t kMaxPattern = 6; // longest repeated group of clauses looked for

std::string trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

// Compare clauses without case and without the trailing punctuation.
std::string key(const std::string& clause) {
    std::string out;
    for (const char c : clause) {
        if (c == ',' || c == '.' || c == '!' || c == '?' || c == ' ' || c == '-') {
            continue;
        }
        out.push_back((c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c);
    }
    return out;
}

// Whisper marks non-speech as "[Music]", "(Rauschen)" and the like.
bool onlyMarker(const std::string& text) {
    const std::string t = trim(text);
    if (t.size() < 2) {
        return t.empty();
    }
    const char open = t.front();
    const char close = t.back();
    return (open == '[' && close == ']') || (open == '(' && close == ')') || (open == '*' && close == '*');
}

} // namespace

std::string collapseRepeats(const std::string& text, bool* cut) {
    if (cut != nullptr) {
        *cut = false;
    }
    // Split into clauses, each with its punctuation.
    std::vector<std::string> clauses;
    std::string current;
    for (const char c : text) {
        current.push_back(c);
        if (c == ',' || c == '.' || c == '!' || c == '?') {
            clauses.push_back(current);
            current.clear();
        }
    }
    if (!trim(current).empty()) {
        clauses.push_back(current);
    }
    std::vector<std::string> keys;
    keys.reserve(clauses.size());
    for (const std::string& c : clauses) {
        keys.push_back(key(c));
    }

    std::string out;
    bool shortened = false;
    std::size_t i = 0;
    while (i < clauses.size()) {
        std::size_t skipTo = i;
        for (std::size_t len = 1; len <= kMaxPattern && i + len <= clauses.size(); ++len) {
            std::size_t times = 1;
            while (i + (times + 1) * len <= clauses.size()) {
                bool same = true;
                for (std::size_t k = 0; k < len && same; ++k) {
                    same = !keys[i + k].empty() && keys[i + k] == keys[i + times * len + k];
                }
                if (!same) {
                    break;
                }
                ++times;
            }
            if (times > std::size_t(kMaxRepeats)) {
                for (std::size_t k = 0; k < std::size_t(kMaxRepeats) * len; ++k) {
                    out += clauses[i + k];
                }
                skipTo = i + times * len;
                break;
            }
        }
        if (skipTo > i) {
            shortened = true;
            // A loop usually runs to the end of the section; what follows it is
            // seldom more than a cut-off fragment.
            i = skipTo;
            continue;
        }
        out += clauses[i];
        ++i;
    }
    out = trim(out);
    if (shortened) {
        while (!out.empty() && (out.back() == ',' || out.back() == ' ')) {
            out.pop_back(); // "gut, gut, gut …" rather than "gut, gut, gut, …"
        }
        out += " …";
        if (cut != nullptr) {
            *cut = true;
        }
    }
    return out;
}

void LanguageLock::setWanted(const std::string& language) {
    wanted_ = language.empty() ? std::string("auto") : language;
    release();
}

std::string LanguageLock::request() const {
    if (wanted_ != "auto") {
        return wanted_;
    }
    return locked_.empty() ? std::string("auto") : locked_;
}

void LanguageLock::observe(const std::string& detected) {
    if (wanted_ != "auto" || !locked_.empty() || detected.empty()) {
        return;
    }
    recent_.push_back(detected);
    while (recent_.size() > std::size_t(kLockAfter)) {
        recent_.pop_front();
    }
    if (recent_.size() == std::size_t(kLockAfter) &&
        std::all_of(recent_.begin(), recent_.end(), [&](const std::string& l) { return l == detected; })) {
        locked_ = detected;
    }
}

void LanguageLock::release() {
    locked_.clear();
    recent_.clear();
}

Pipeline::Pipeline(VoiceDetector& detector, SpeechEngine& engine, Sink sink, PipelineOptions options)
    : detector_(detector), engine_(engine), sink_(std::move(sink)), options_(options) {}

void Pipeline::setLanguage(const std::string& language) {
    lock_.setWanted(language);
}

void Pipeline::setFrequency(double hz) {
    if (std::abs(hz - lockedAtHz_) > kUnlockShiftHz) {
        lock_.release();
        lockedAtHz_ = hz;
    }
    frequencyHz_ = hz;
}

void Pipeline::push(const float* samples, std::size_t count) {
    std::size_t used = 0;
    if (!pending_.empty()) {
        const std::size_t take = std::min(count, kFrame - pending_.size());
        // resize and copy instead of insert: GCC 14 (Pi) sees a false overflow in
        // the inlined insert at -O3 (-Wstringop-overflow).
        const std::size_t had = pending_.size();
        pending_.resize(had + take);
        std::copy_n(samples, take, pending_.data() + had);
        used = take;
        if (pending_.size() < kFrame) {
            return;
        }
        frame(pending_.data());
        pending_.clear();
    }
    while (count - used >= kFrame) {
        frame(samples + used);
        used += kFrame;
    }
    pending_.assign(samples + used, samples + count);
}

void Pipeline::frame(const float* f) {
    const bool speech = detector_.speech(f) >= float(kSpeechThreshold);
    clock_ += kFrame;
    if (speech) {
        lastSpeech_ = clock_;
    }
    if (!inSection_) {
        if (!speech) {
            pre_.insert(pre_.end(), f, f + kFrame);
            const auto keep = std::size_t(kPreRollS * kRateHz);
            while (pre_.size() > keep) {
                pre_.pop_front();
            }
            if (lock_.locked() && clock_ - lastSpeech_ > std::uint64_t(kUnlockSilenceS * kRateHz)) {
                lock_.release();
            }
            return;
        }
        inSection_ = true;
        section_.assign(pre_.begin(), pre_.end());
        sectionStart_ = clock_ - kFrame - pre_.size();
        pre_.clear();
        speechFrames_ = 0;
        silentFrames_ = 0;
    }
    section_.insert(section_.end(), f, f + kFrame);
    if (speech) {
        ++speechFrames_;
        silentFrames_ = 0;
    } else {
        ++silentFrames_;
    }
    const double lengthS = double(section_.size()) / kRateHz;
    const double pauseNeededS = std::max(kMinPauseS, options_.pauseS * (1.0 - lengthS / options_.maxSectionS));
    if (double(silentFrames_ * kFrame) >= pauseNeededS * kRateHz || lengthS >= options_.maxSectionS) {
        finish();
    }
}

void Pipeline::finish() {
    if (!inSection_) {
        return;
    }
    inSection_ = false;
    FVec audio;
    audio.swap(section_);
    const std::size_t speech = speechFrames_;
    speechFrames_ = 0;
    silentFrames_ = 0;
    detector_.reset();
    if (double(speech * kFrame) < kMinSpeechS * kRateHz) {
        return;
    }
    Section out;
    out.startS = double(sectionStart_) / kRateHz;
    out.lengthS = double(audio.size()) / kRateHz;
    out.frequencyHz = frequencyHz_;
    const auto t0 = std::chrono::steady_clock::now();
    EngineResult result = engine_.transcribe(audio, lock_.request());
    out.computeS = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    if (onlyMarker(result.text)) {
        return;
    }
    lock_.observe(result.language);
    out.language = result.language;
    CallsignResult calls = spokenCallsigns(result.text);
    out.callsigns = std::move(calls.callsigns);
    out.locators = std::move(calls.locators);
    out.text = collapseRepeats(calls.text, &out.repeatsCut);
    if (!out.text.empty() && sink_) {
        sink_(out);
    }
}

void Pipeline::interrupt() {
    finish();
    pending_.clear();
    pre_.clear();
    detector_.reset();
}

void Pipeline::flush() {
    if (!pending_.empty()) {
        FVec last(kFrame, 0.0f);
        std::copy(pending_.begin(), pending_.end(), last.begin());
        pending_.clear();
        frame(last.data());
    }
    finish();
}

} // namespace styxmtr::dsp::transcription
