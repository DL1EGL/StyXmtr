// Translation of the transcription, on this computer.
//
// The models are Opus-MT (Helsinki-NLP, CC-BY 4.0), Marian transformers with one
// model per language pair, exported by tools/export_opus_mt.py into two ONNX
// graphs (encoder, decoder) with int8 weights; they run through ONNX Runtime
// (dsp/onnx_runtime.h). The tokenizer, SentencePiece in its unigram form, is read
// here from the model's source.spm and target.spm; only what these models need.
//
// Each section is translated sentence by sentence, in its own language. Without a
// model for the pair the way goes through English (fr > en > de). Callsigns, CQ,
// Q groups and locators are replaced by placeholders before and put back after:
// otherwise the model translates them ("CQ satellite" became "geheimer Satellit"
// in the test).
//
// Search: per pair a folder <src>-<dst> with encoder.onnx, decoder.onnx,
// source.spm, target.spm, vocab.json and model.json.
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace styxmtr::dsp::translation {

class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// A JSON object of plain values (strings, numbers, true/false), as in vocab.json
// and model.json; values as text. Throws Error.
std::map<std::string, std::string> readFlatJson(const std::string& text);

// SentencePiece, unigram: the text into pieces, spaces as "▁".
class PieceModel {
public:
    // The contents of a .spm file. Throws Error.
    explicit PieceModel(const std::string& bytes);
    std::vector<std::string> encode(const std::string& text) const;
    std::size_t size() const { return scores_.size(); }

private:
    std::unordered_map<std::string, float> scores_;
    std::size_t maxBytes_ = 1;
    float unkScore_ = -10.0f;
    bool dummyPrefix_ = true;
    bool removeExtraSpaces_ = true;
};

// Pieces back to text.
std::string decodePieces(const std::vector<std::string>& pieces);

// Sentences, each with its end mark; empty pieces dropped.
std::vector<std::string> splitSentences(const std::string& text);

// Callsigns, CQ, Q groups and locators as placeholders "Z1", "Z2" ...
struct Protected {
    std::string text;
    std::vector<std::string> originals; // originals[i] stands for "Z<i+1>"
};
Protected protect(const std::string& text);
// Puts the originals back; a placeholder the model lost stays lost.
std::string restore(const std::string& translated, const Protected& p);

// The pairs to go through, e.g. {"fr-en", "en-de"}; empty if none. has() says
// whether a model for a pair is there.
template <typename Has>
std::vector<std::string> route(const std::string& from, const std::string& to, Has has) {
    if (from.empty() || from == to) {
        return {};
    }
    if (has(from + "-" + to)) {
        return {from + "-" + to};
    }
    if (from != "en" && to != "en" && has(from + "-en") && has("en-" + to)) {
        return {from + "-en", "en-" + to};
    }
    return {};
}

// One Opus-MT model.
class MarianModel {
public:
    static constexpr int kBeam = 4;
    static constexpr int kNoRepeat = 3; // no word group of three twice (else "gut, gut, gut ...")
    static constexpr int kMaxTokens = 256;

    // Throws Error if ONNX Runtime or a file is missing.
    MarianModel(const std::string& folder, int threads);
    ~MarianModel();
    MarianModel(const MarianModel&) = delete;
    MarianModel& operator=(const MarianModel&) = delete;

    // One sentence.
    std::string translate(const std::string& sentence) const;
    // Token ids of the source, with the end mark (for tests).
    std::vector<std::int64_t> sourceIds(const std::string& sentence) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// The models of a folder list, loaded when first needed and kept.
class Translator {
public:
    Translator(std::vector<std::string> folders, int threads);
    ~Translator();

    // from, to: ISO codes ("fr", "de"). Empty result and empty why: nothing to
    // do (same language). Empty result with why: not possible.
    std::string translate(const std::string& text, const std::string& from, const std::string& to,
                          std::string* why = nullptr);
    bool has(const std::string& pair) const;
    std::string folderOf(const std::string& pair) const;

private:
    MarianModel& model(const std::string& pair);

    std::vector<std::string> folders_;
    int threads_ = 1;
    std::map<std::string, std::unique_ptr<MarianModel>> models_;
    std::map<std::string, std::string> failed_;
};

// Folders compiled in for development (../deps/opus-mt), may be empty.
std::vector<std::string> developmentModelDirs();

} // namespace styxmtr::dsp::translation
