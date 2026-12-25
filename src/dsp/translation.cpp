#include "dsp/translation.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <sstream>

#include "dsp/onnx_runtime.h"
#include "dsp/spoken_calls.h"

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include "onnxruntime_c_api.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace styxmtr::dsp::translation {

namespace {

namespace fs = std::filesystem;

const std::string kSpace = "\xE2\x96\x81"; // U+2581, the space of SentencePiece

fs::path fromUtf8(const std::string& s) {
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}

std::string readFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw Error("Datei fehlt: " + path.filename().string());
    }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void appendUtf8(std::string& out, std::uint32_t c) {
    if (c < 0x80) {
        out += char(c);
    } else if (c < 0x800) {
        out += char(0xC0 | (c >> 6));
        out += char(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += char(0xE0 | (c >> 12));
        out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
    } else {
        out += char(0xF0 | (c >> 18));
        out += char(0x80 | ((c >> 12) & 0x3F));
        out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
    }
}

bool isContinuation(unsigned char c) {
    return (c & 0xC0) == 0x80;
}

// -- Protocol buffers, only reading ------------------------------------------------

struct Reader {
    const unsigned char* p;
    const unsigned char* end;

    bool done() const { return p >= end; }
    std::uint64_t varint() {
        std::uint64_t v = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            if (p >= end) {
                throw Error("SentencePiece-Modell beschaedigt");
            }
            const unsigned char b = *p++;
            v |= std::uint64_t(b & 0x7F) << shift;
            if ((b & 0x80) == 0) {
                return v;
            }
        }
        throw Error("SentencePiece-Modell beschaedigt");
    }
    Reader bytes() {
        const std::uint64_t n = varint();
        if (n > std::uint64_t(end - p)) {
            throw Error("SentencePiece-Modell beschaedigt");
        }
        Reader r{p, p + n};
        p += n;
        return r;
    }
    float fixed32() {
        if (end - p < 4) {
            throw Error("SentencePiece-Modell beschaedigt");
        }
        float f = 0.0f;
        std::memcpy(&f, p, 4);
        p += 4;
        return f;
    }
    void skip(int wire) {
        switch (wire) {
        case 0:
            varint();
            break;
        case 1:
            if (end - p < 8) {
                throw Error("SentencePiece-Modell beschaedigt");
            }
            p += 8;
            break;
        case 2:
            bytes();
            break;
        case 5:
            fixed32();
            break;
        default:
            throw Error("SentencePiece-Modell beschaedigt");
        }
    }
};

// -- Placeholders -------------------------------------------------------------------

bool isUpperLetter(char c) {
    return c >= 'A' && c <= 'Z';
}
bool isDigit(char c) {
    return c >= '0' && c <= '9';
}
bool isWordChar(char c) {
    return isUpperLetter(c) || isDigit(c) || (c >= 'a' && c <= 'z') || c == '/';
}

bool isQGroup(const std::string& w) {
    return w.size() == 3 && w[0] == 'Q' && isUpperLetter(w[1]) && isUpperLetter(w[2]);
}

bool isLocator(const std::string& w) {
    auto field = [](char c) { return c >= 'A' && c <= 'R'; };
    auto sub = [](char c) { return (c >= 'a' && c <= 'x') || (c >= 'A' && c <= 'X'); };
    if (w.size() != 4 && w.size() != 6) {
        return false;
    }
    if (!field(w[0]) || !field(w[1]) || !isDigit(w[2]) || !isDigit(w[3])) {
        return false;
    }
    return w.size() == 4 || (sub(w[4]) && sub(w[5]));
}

bool keepAsIs(const std::string& w) {
    return w == "CQ" || isQGroup(w) || isLocator(w) || transcription::looksLikeCallsign(w);
}

} // namespace

// -- JSON ---------------------------------------------------------------------------

std::map<std::string, std::string> readFlatJson(const std::string& text) {
    std::map<std::string, std::string> out;
    std::size_t i = 0;
    auto fail = [] { throw Error("JSON-Datei beschaedigt"); };
    auto space = [&] {
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) {
            ++i;
        }
    };
    auto hex4 = [&]() -> std::uint32_t {
        if (i + 4 > text.size()) {
            fail();
        }
        std::uint32_t v = 0;
        for (int k = 0; k < 4; ++k) {
            const char c = text[i++];
            v <<= 4;
            if (c >= '0' && c <= '9') {
                v |= std::uint32_t(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                v |= std::uint32_t(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                v |= std::uint32_t(c - 'A' + 10);
            } else {
                fail();
            }
        }
        return v;
    };
    auto string = [&]() {
        if (i >= text.size() || text[i] != '"') {
            fail();
        }
        ++i;
        std::string s;
        while (i < text.size() && text[i] != '"') {
            char c = text[i++];
            if (c != '\\') {
                s += c;
                continue;
            }
            if (i >= text.size()) {
                fail();
            }
            c = text[i++];
            switch (c) {
            case 'n':
                s += '\n';
                break;
            case 't':
                s += '\t';
                break;
            case 'r':
                s += '\r';
                break;
            case 'b':
                s += '\b';
                break;
            case 'f':
                s += '\f';
                break;
            case 'u': {
                std::uint32_t cp = hex4();
                if (cp >= 0xD800 && cp < 0xDC00 && i + 1 < text.size() && text[i] == '\\' && text[i + 1] == 'u') {
                    i += 2;
                    const std::uint32_t low = hex4();
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                }
                appendUtf8(s, cp);
                break;
            }
            default:
                s += c; // \" \\ \/
            }
        }
        if (i >= text.size()) {
            fail();
        }
        ++i;
        return s;
    };
    space();
    if (i >= text.size() || text[i] != '{') {
        fail();
    }
    ++i;
    space();
    if (i < text.size() && text[i] == '}') {
        return out;
    }
    for (;;) {
        space();
        std::string key = string();
        space();
        if (i >= text.size() || text[i] != ':') {
            fail();
        }
        ++i;
        space();
        std::string value;
        if (i < text.size() && text[i] == '"') {
            value = string();
        } else {
            const std::size_t start = i;
            while (i < text.size() && text[i] != ',' && text[i] != '}' &&
                   !std::isspace(static_cast<unsigned char>(text[i]))) {
                ++i;
            }
            value = text.substr(start, i - start);
            if (value.empty()) {
                fail();
            }
        }
        out[std::move(key)] = std::move(value);
        space();
        if (i < text.size() && text[i] == ',') {
            ++i;
            continue;
        }
        if (i < text.size() && text[i] == '}') {
            return out;
        }
        fail();
    }
}

// -- SentencePiece ------------------------------------------------------------------

PieceModel::PieceModel(const std::string& bytes) {
    Reader model{reinterpret_cast<const unsigned char*>(bytes.data()),
                 reinterpret_cast<const unsigned char*>(bytes.data()) + bytes.size()};
    float minScore = std::numeric_limits<float>::max();
    int modelType = 1;
    while (!model.done()) {
        const std::uint64_t key = model.varint();
        const int field = int(key >> 3);
        const int wire = int(key & 7);
        if (field == 1 && wire == 2) { // SentencePiece
            Reader piece = model.bytes();
            std::string text;
            float score = 0.0f;
            int type = 1;
            while (!piece.done()) {
                const std::uint64_t k = piece.varint();
                const int f = int(k >> 3);
                const int w = int(k & 7);
                if (f == 1 && w == 2) {
                    const Reader r = piece.bytes();
                    text.assign(reinterpret_cast<const char*>(r.p), std::size_t(r.end - r.p));
                } else if (f == 2 && w == 5) {
                    score = piece.fixed32();
                } else if (f == 3 && w == 0) {
                    type = int(piece.varint());
                } else {
                    piece.skip(w);
                }
            }
            if (type == 2) { // unknown
                continue;
            }
            if (type == 1 || type == 4) { // normal, user defined
                minScore = std::min(minScore, score);
                scores_[text] = score;
                maxBytes_ = std::max(maxBytes_, text.size());
            }
        } else if (field == 2 && wire == 2) { // TrainerSpec
            Reader trainer = model.bytes();
            while (!trainer.done()) {
                const std::uint64_t k = trainer.varint();
                if ((k >> 3) == 3 && (k & 7) == 0) {
                    modelType = int(trainer.varint());
                } else {
                    trainer.skip(int(k & 7));
                }
            }
        } else if (field == 3 && wire == 2) { // NormalizerSpec
            Reader normalizer = model.bytes();
            while (!normalizer.done()) {
                const std::uint64_t k = normalizer.varint();
                const int f = int(k >> 3);
                if (f == 3 && (k & 7) == 0) {
                    dummyPrefix_ = normalizer.varint() != 0;
                } else if (f == 4 && (k & 7) == 0) {
                    removeExtraSpaces_ = normalizer.varint() != 0;
                } else {
                    normalizer.skip(int(k & 7));
                }
            }
        } else {
            model.skip(wire);
        }
    }
    if (modelType != 1) {
        throw Error("SentencePiece-Modell ist kein Unigram-Modell");
    }
    if (scores_.empty()) {
        throw Error("SentencePiece-Modell ohne Teile");
    }
    unkScore_ = minScore - 10.0f; // as SentencePiece: kUnkPenalty
}

std::vector<std::string> PieceModel::encode(const std::string& text) const {
    std::string s;
    if (removeExtraSpaces_) {
        bool space = true; // drops spaces at the start
        for (char c : text) {
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                if (!space) {
                    s += ' ';
                }
                space = true;
            } else {
                s += c;
                space = false;
            }
        }
        while (!s.empty() && s.back() == ' ') {
            s.pop_back();
        }
    } else {
        s = text;
    }
    if (s.empty()) {
        return {};
    }
    std::string n = dummyPrefix_ ? kSpace : std::string();
    for (char c : s) {
        if (c == ' ') {
            n += kSpace;
        } else {
            n += c;
        }
    }
    // Viterbi over the character boundaries: best[i] = best score of n[0, i).
    const std::size_t size = n.size();
    std::vector<float> best(size + 1, -std::numeric_limits<float>::infinity());
    std::vector<std::size_t> from(size + 1, 0);
    std::vector<bool> unknown(size + 1, false);
    best[0] = 0.0f;
    for (std::size_t i = 0; i < size; ++i) {
        if (isContinuation(static_cast<unsigned char>(n[i])) || best[i] == -std::numeric_limits<float>::infinity()) {
            continue;
        }
        bool covered = false;
        std::size_t charEnd = i + 1;
        while (charEnd < size && isContinuation(static_cast<unsigned char>(n[charEnd]))) {
            ++charEnd;
        }
        for (std::size_t len = charEnd - i; i + len <= size && len <= maxBytes_; ++len) {
            if (i + len < size && isContinuation(static_cast<unsigned char>(n[i + len]))) {
                continue;
            }
            const auto it = scores_.find(n.substr(i, len));
            if (it == scores_.end()) {
                continue;
            }
            if (len == charEnd - i) {
                covered = true;
            }
            const float score = best[i] + it->second;
            if (score > best[i + len]) {
                best[i + len] = score;
                from[i + len] = i;
                unknown[i + len] = false;
            }
        }
        if (!covered) {
            const float score = best[i] + unkScore_;
            if (score > best[charEnd]) {
                best[charEnd] = score;
                from[charEnd] = i;
                unknown[charEnd] = true;
            }
        }
    }
    std::vector<std::string> pieces;
    std::vector<bool> unk;
    for (std::size_t end = size; end > 0; end = from[end]) {
        pieces.push_back(n.substr(from[end], end - from[end]));
        unk.push_back(unknown[end]);
    }
    std::reverse(pieces.begin(), pieces.end());
    std::reverse(unk.begin(), unk.end());
    // Unknown characters in a row become one piece, as in SentencePiece.
    std::vector<std::string> out;
    bool lastUnknown = false;
    for (std::size_t k = 0; k < pieces.size(); ++k) {
        if (unk[k] && lastUnknown) {
            out.back() += pieces[k];
        } else {
            out.push_back(pieces[k]);
        }
        lastUnknown = unk[k];
    }
    return out;
}

std::string decodePieces(const std::vector<std::string>& pieces) {
    std::string joined;
    for (const std::string& p : pieces) {
        joined += p;
    }
    std::string out;
    for (std::size_t i = 0; i < joined.size();) {
        if (joined.compare(i, kSpace.size(), kSpace) == 0) {
            out += ' ';
            i += kSpace.size();
        } else {
            out += joined[i++];
        }
    }
    const std::size_t a = out.find_first_not_of(' ');
    const std::size_t b = out.find_last_not_of(' ');
    return a == std::string::npos ? std::string() : out.substr(a, b - a + 1);
}

// -- Sentences and placeholders -----------------------------------------------------

std::vector<std::string> splitSentences(const std::string& text) {
    std::vector<std::string> out;
    std::string current;
    auto flush = [&] {
        const std::size_t a = current.find_first_not_of(' ');
        if (a != std::string::npos) {
            out.push_back(current.substr(a, current.find_last_not_of(' ') - a + 1));
        }
        current.clear();
    };
    for (std::size_t i = 0; i < text.size(); ++i) {
        current += text[i];
        const bool mark = text[i] == '.' || text[i] == '!' || text[i] == '?';
        const bool ellipsis = text.compare(i, 3, "\xE2\x80\xA6") == 0; // …
        if (ellipsis) {
            current += text.substr(i + 1, 2);
            i += 2;
        }
        if ((mark || ellipsis) && (i + 1 >= text.size() || text[i + 1] == ' ')) {
            // "1.5" or a decimal comma stays inside; only an end mark before a space.
            flush();
        }
    }
    flush();
    return out;
}

Protected protect(const std::string& text) {
    Protected p;
    std::size_t i = 0;
    while (i < text.size()) {
        if (!isWordChar(text[i])) {
            p.text += text[i++];
            continue;
        }
        std::size_t j = i;
        while (j < text.size() && isWordChar(text[j])) {
            ++j;
        }
        const std::string word = text.substr(i, j - i);
        if (keepAsIs(word)) {
            p.originals.push_back(word);
            p.text += "Z" + std::to_string(p.originals.size());
        } else {
            p.text += word;
        }
        i = j;
    }
    return p;
}

std::string restore(const std::string& translated, const Protected& p) {
    std::string out;
    std::size_t i = 0;
    while (i < translated.size()) {
        const bool start = i == 0 || !isWordChar(translated[i - 1]);
        if (start && translated[i] == 'Z' && i + 1 < translated.size() && isDigit(translated[i + 1])) {
            std::size_t j = i + 1;
            while (j < translated.size() && isDigit(translated[j])) {
                ++j;
            }
            const bool end = j >= translated.size() || !isWordChar(translated[j]);
            const std::size_t index = std::size_t(std::stoul(translated.substr(i + 1, j - i - 1)));
            if (end && index >= 1 && index <= p.originals.size()) {
                out += p.originals[index - 1];
                i = j;
                continue;
            }
        }
        out += translated[i++];
    }
    return out;
}

// -- Marian through ONNX Runtime ----------------------------------------------------

namespace {

void check(const OrtApi* api, OrtStatus* status, const char* what) {
    if (status == nullptr) {
        return;
    }
    std::string message = std::string(what) + ": " + api->GetErrorMessage(status);
    api->ReleaseStatus(status);
    throw Error(message);
}

// Releases what ONNX Runtime returned.
struct Values {
    const OrtApi* api;
    std::vector<OrtValue*> v;
    explicit Values(const OrtApi* a, std::size_t n = 0) : api(a), v(n, nullptr) {}
    ~Values() {
        for (OrtValue* x : v) {
            if (x != nullptr) {
                api->ReleaseValue(x);
            }
        }
    }
    Values(const Values&) = delete;
    Values& operator=(const Values&) = delete;
};

} // namespace

struct MarianModel::Impl {
    const OrtApi* api = nullptr;
    OrtSession* encoder = nullptr;
    OrtSession* decoder = nullptr;
    OrtMemoryInfo* memory = nullptr;
    std::unique_ptr<PieceModel> source;
    std::unordered_map<std::string, std::int64_t> ids;
    std::vector<std::string> pieces; // by id
    std::int64_t pad = 0, eos = 0, unk = 1, start = 0, vocab = 0;

    ~Impl() {
        if (memory != nullptr) {
            api->ReleaseMemoryInfo(memory);
        }
        if (encoder != nullptr) {
            api->ReleaseSession(encoder);
        }
        if (decoder != nullptr) {
            api->ReleaseSession(decoder);
        }
    }

    OrtSession* load(const OrtEnv* env, const fs::path& file, int threads) {
        const std::string bytes = readFile(file);
        OrtSessionOptions* options = nullptr;
        check(api, api->CreateSessionOptions(&options), "CreateSessionOptions");
        OrtSession* session = nullptr;
        try {
            check(api, api->SetIntraOpNumThreads(options, threads), "SetIntraOpNumThreads");
            check(api, api->SetInterOpNumThreads(options, 1), "SetInterOpNumThreads");
            // Waiting threads sleep instead of spinning: on few cores the spinning
            // takes the time from the receive chain.
            check(api, api->AddSessionConfigEntry(options, "session.intra_op.allow_spinning", "0"),
                  "AddSessionConfigEntry");
            check(api, api->SetSessionGraphOptimizationLevel(options, ORT_ENABLE_ALL),
                  "SetSessionGraphOptimizationLevel");
            check(api, api->CreateSessionFromArray(env, bytes.data(), bytes.size(), options, &session), "Modell laden");
        } catch (...) {
            api->ReleaseSessionOptions(options);
            throw;
        }
        api->ReleaseSessionOptions(options);
        return session;
    }

    OrtValue* tensor(void* data, std::size_t bytes, const std::vector<std::int64_t>& shape,
                     ONNXTensorElementDataType type) const {
        OrtValue* value = nullptr;
        check(api, api->CreateTensorWithDataAsOrtValue(memory, data, bytes, shape.data(), shape.size(), type, &value),
              "CreateTensorWithDataAsOrtValue");
        return value;
    }

    std::vector<std::int64_t> encodeIds(const std::string& sentence) const {
        std::vector<std::int64_t> out;
        for (const std::string& piece : source->encode(sentence)) {
            const auto it = ids.find(piece);
            out.push_back(it != ids.end() ? it->second : unk);
        }
        out.push_back(eos);
        return out;
    }
};

MarianModel::MarianModel(const std::string& folder, int threads) : impl_(std::make_unique<Impl>()) {
    const ort::Runtime& rt = ort::runtime();
    if (!rt.error.empty()) {
        throw Error(rt.error);
    }
    Impl& m = *impl_;
    m.api = rt.api;
    const fs::path dir = fromUtf8(folder);
    const auto meta = readFlatJson(readFile(dir / "model.json"));
    auto number = [&](const char* key) -> std::int64_t {
        const auto it = meta.find(key);
        if (it == meta.end()) {
            throw Error(std::string("model.json ohne ") + key);
        }
        return std::stoll(it->second);
    };
    m.pad = number("pad");
    m.eos = number("eos");
    m.unk = number("unk");
    m.start = number("start");
    m.vocab = number("vocab");
    m.source = std::make_unique<PieceModel>(readFile(dir / "source.spm"));
    m.pieces.assign(std::size_t(m.vocab), std::string());
    for (const auto& [piece, id] : readFlatJson(readFile(dir / "vocab.json"))) {
        const std::int64_t n = std::stoll(id);
        m.ids[piece] = n;
        if (n >= 0 && n < m.vocab) {
            m.pieces[std::size_t(n)] = piece;
        }
    }
    check(m.api, m.api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &m.memory), "CreateCpuMemoryInfo");
    m.encoder = m.load(rt.env, dir / "encoder.onnx", std::max(1, threads));
    m.decoder = m.load(rt.env, dir / "decoder.onnx", std::max(1, threads));
}

MarianModel::~MarianModel() = default;

std::vector<std::int64_t> MarianModel::sourceIds(const std::string& sentence) const {
    return impl_->encodeIds(sentence);
}

// Beam search as in Hugging Face transformers (generate with num_beams 4,
// no_repeat_ngram_size 3, renormalised scores, length penalty 1): the same text
// as there in the tests with fp32 weights.
std::string MarianModel::translate(const std::string& sentence) const {
    const Impl& m = *impl_;
    const OrtApi* api = m.api;
    std::vector<std::int64_t> source = m.encodeIds(sentence);
    if (source.size() <= 1) {
        return {};
    }
    const std::int64_t s = std::int64_t(source.size());
    std::vector<std::int64_t> mask(source.size(), 1);

    // Encoder
    std::vector<float> hidden;
    std::int64_t width = 0;
    {
        Values in(api);
        in.v.push_back(
            m.tensor(source.data(), source.size() * sizeof(std::int64_t), {1, s}, ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64));
        in.v.push_back(
            m.tensor(mask.data(), mask.size() * sizeof(std::int64_t), {1, s}, ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64));
        const char* names[] = {"input_ids", "attention_mask"};
        const char* outNames[] = {"hidden"};
        Values out(api, 1);
        check(api, api->Run(m.encoder, nullptr, names, in.v.data(), 2, outNames, 1, out.v.data()), "Encoder");
        OrtTensorTypeAndShapeInfo* info = nullptr;
        check(api, api->GetTensorTypeAndShape(out.v[0], &info), "GetTensorTypeAndShape");
        std::int64_t dims[3] = {0, 0, 0};
        OrtStatus* status = api->GetDimensions(info, dims, 3);
        api->ReleaseTensorTypeAndShapeInfo(info);
        check(api, status, "GetDimensions");
        width = dims[2];
        float* data = nullptr;
        check(api, api->GetTensorMutableData(out.v[0], reinterpret_cast<void**>(&data)), "GetTensorMutableData");
        hidden.assign(data, data + std::size_t(s * width));
    }

    struct Beam {
        std::vector<std::int64_t> seq;
        double score = 0.0;
    };
    std::vector<Beam> beams{{{m.start}, 0.0}};
    std::vector<Beam> done; // score already divided by the length
    const int maxLen = std::min<int>(kMaxTokens, int(2 * s + 10));
    const double inf = std::numeric_limits<double>::infinity();

    for (int step = 0; step < maxLen; ++step) {
        const std::int64_t b = std::int64_t(beams.size());
        const std::int64_t t = std::int64_t(beams[0].seq.size());
        std::vector<std::int64_t> prefix;
        for (const Beam& beam : beams) {
            prefix.insert(prefix.end(), beam.seq.begin(), beam.seq.end());
        }
        std::vector<float> hiddenB;
        std::vector<std::int64_t> maskB;
        for (std::int64_t k = 0; k < b; ++k) {
            hiddenB.insert(hiddenB.end(), hidden.begin(), hidden.end());
            maskB.insert(maskB.end(), mask.begin(), mask.end());
        }
        Values in(api);
        in.v.push_back(
            m.tensor(prefix.data(), prefix.size() * sizeof(std::int64_t), {b, t}, ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64));
        in.v.push_back(m.tensor(hiddenB.data(), hiddenB.size() * sizeof(float), {b, s, width},
                                ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT));
        in.v.push_back(
            m.tensor(maskB.data(), maskB.size() * sizeof(std::int64_t), {b, s}, ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64));
        const char* names[] = {"input_ids", "hidden", "attention_mask"};
        const char* outNames[] = {"logprobs"};
        Values out(api, 1);
        check(api, api->Run(m.decoder, nullptr, names, in.v.data(), 3, outNames, 1, out.v.data()), "Decoder");
        float* lp = nullptr;
        check(api, api->GetTensorMutableData(out.v[0], reinterpret_cast<void**>(&lp)), "GetTensorMutableData");

        struct Candidate {
            std::size_t beam;
            std::int64_t token;
            double score;
        };
        std::vector<Candidate> cand;
        std::vector<double> row(std::size_t(m.vocab));
        for (std::size_t k = 0; k < beams.size(); ++k) {
            const float* r = lp + k * std::size_t(m.vocab);
            for (std::size_t v = 0; v < row.size(); ++v) {
                row[v] = r[v];
            }
            row[std::size_t(m.pad)] = -inf;
            const std::vector<std::int64_t>& seq = beams[k].seq;
            if (int(seq.size()) >= kNoRepeat - 1) {
                const std::size_t n = std::size_t(kNoRepeat);
                for (std::size_t j = 0; j + n <= seq.size() + 1; ++j) {
                    if (std::equal(seq.begin() + std::ptrdiff_t(j), seq.begin() + std::ptrdiff_t(j + n - 1),
                                   seq.end() - std::ptrdiff_t(n - 1))) {
                        if (j + n - 1 < seq.size()) {
                            row[std::size_t(seq[j + n - 1])] = -inf;
                        }
                    }
                }
            }
            // Renormalise after the bans, as transformers does for these models.
            double top = -inf;
            for (double v : row) {
                top = std::max(top, v);
            }
            double sum = 0.0;
            for (double v : row) {
                sum += std::exp(v - top);
            }
            const double norm = top + std::log(sum);
            // The 2 * beam best of this beam are enough for the best 2 * beam overall.
            std::vector<std::size_t> order(row.size());
            for (std::size_t v = 0; v < order.size(); ++v) {
                order[v] = v;
            }
            const std::size_t keep = std::size_t(2 * kBeam);
            std::partial_sort(order.begin(), order.begin() + std::ptrdiff_t(keep), order.end(),
                              [&](std::size_t x, std::size_t y) { return row[x] > row[y]; });
            for (std::size_t q = 0; q < keep; ++q) {
                cand.push_back({k, std::int64_t(order[q]), beams[k].score + row[order[q]] - norm});
            }
        }
        std::stable_sort(cand.begin(), cand.end(),
                         [](const Candidate& x, const Candidate& y) { return x.score > y.score; });
        std::vector<Beam> next;
        for (std::size_t rank = 0; rank < cand.size() && next.size() < std::size_t(kBeam); ++rank) {
            const Candidate& c = cand[rank];
            const std::vector<std::int64_t>& seq = beams[c.beam].seq;
            if (c.token == m.eos) {
                if (rank < std::size_t(kBeam)) {
                    done.push_back({seq, c.score / double(seq.size())});
                    std::stable_sort(done.begin(), done.end(),
                                     [](const Beam& x, const Beam& y) { return x.score > y.score; });
                    if (done.size() > std::size_t(kBeam)) {
                        done.resize(std::size_t(kBeam));
                    }
                }
                continue;
            }
            Beam n{seq, c.score};
            n.seq.push_back(c.token);
            next.push_back(std::move(n));
        }
        beams = std::move(next);
        if (beams.empty()) {
            break;
        }
        if (done.size() == std::size_t(kBeam) &&
            done.back().score >= beams[0].score / double(beams[0].seq.size() - 1)) {
            break;
        }
    }
    if (done.empty()) {
        for (const Beam& beam : beams) {
            done.push_back({beam.seq, beam.score / double(beam.seq.size() - 1)});
        }
        std::stable_sort(done.begin(), done.end(), [](const Beam& x, const Beam& y) { return x.score > y.score; });
    }
    std::vector<std::string> pieces;
    for (std::int64_t id : done.front().seq) {
        if (id == m.pad || id == m.eos || id == m.unk || id < 0 || id >= m.vocab) {
            continue;
        }
        pieces.push_back(m.pieces[std::size_t(id)]);
    }
    return decodePieces(pieces);
}

// -- Translator -------------------------------------------------------------------

Translator::Translator(std::vector<std::string> folders, int threads)
    : folders_(std::move(folders)), threads_(std::max(1, threads)) {}

Translator::~Translator() = default;

std::string Translator::folderOf(const std::string& pair) const {
    for (const std::string& folder : folders_) {
        const fs::path dir = fromUtf8(folder) / pair;
        std::error_code ec;
        if (fs::is_regular_file(dir / "encoder.onnx", ec) && fs::is_regular_file(dir / "decoder.onnx", ec)) {
            const std::u8string u = dir.u8string();
            return std::string(reinterpret_cast<const char*>(u.data()), u.size());
        }
    }
    return {};
}

bool Translator::has(const std::string& pair) const {
    return !folderOf(pair).empty();
}

MarianModel& Translator::model(const std::string& pair) {
    if (const auto it = models_.find(pair); it != models_.end()) {
        return *it->second;
    }
    if (const auto it = failed_.find(pair); it != failed_.end()) {
        throw Error(it->second);
    }
    try {
        auto m = std::make_unique<MarianModel>(folderOf(pair), threads_);
        return *models_.emplace(pair, std::move(m)).first->second;
    } catch (const std::exception& e) {
        failed_[pair] = e.what();
        throw;
    }
}

std::string Translator::translate(const std::string& text, const std::string& from, const std::string& to,
                                  std::string* why) {
    if (why != nullptr) {
        why->clear();
    }
    if (from.empty() || from == to || text.empty()) {
        return {};
    }
    const std::vector<std::string> way = route(from, to, [this](const std::string& p) { return has(p); });
    if (way.empty()) {
        if (why != nullptr) {
            *why = "kein Modell fuer " + from + " > " + to;
        }
        return {};
    }
    try {
        std::string current = text;
        for (const std::string& pair : way) {
            MarianModel& m = model(pair);
            std::string next;
            for (const std::string& sentence : splitSentences(current)) {
                const Protected p = protect(sentence);
                const std::string out = restore(m.translate(p.text), p);
                if (!out.empty()) {
                    next += (next.empty() ? "" : " ") + out;
                }
            }
            current = next;
        }
        return current;
    } catch (const std::exception& e) {
        if (why != nullptr) {
            *why = e.what();
        }
        return {};
    }
}

std::vector<std::string> developmentModelDirs() {
#ifdef STYXMTR_OPUSMT_DEV_DIR
    return {STYXMTR_OPUSMT_DEV_DIR};
#else
    return {};
#endif
}

} // namespace styxmtr::dsp::translation
