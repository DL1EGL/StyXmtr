#include "dsp/spoken_calls.h"

#include <algorithm>
#include <map>

namespace styxmtr::dsp::transcription {

namespace {

constexpr std::size_t kMaxCallLength = 8;
constexpr std::size_t kMaxSpanWords = 12;
constexpr int kMinAlphabetWords = 2;
constexpr std::size_t kMinSpanWords = 3;
constexpr std::size_t kMinSpokenSuffix = 2;
constexpr std::size_t kMaxLocatorLength = 6;

bool isUpper(char c) {
    return c >= 'A' && c <= 'Z';
}
bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

std::string lower(std::string s) {
    for (char& c : s) {
        if (isUpper(c)) {
            c = char(c - 'A' + 'a');
        }
    }
    return s;
}

const std::map<std::string, char>& alphabet() {
    static const std::map<std::string, char> words = {
        {"alfa", 'A'},    {"alpha", 'A'},   {"bravo", 'B'},   {"charlie", 'C'}, {"delta", 'D'},  {"echo", 'E'},
        {"foxtrot", 'F'}, {"fox", 'F'},     {"golf", 'G'},    {"gulf", 'G'},    {"hotel", 'H'},  {"india", 'I'},
        {"juliet", 'J'},  {"juliett", 'J'}, {"kilo", 'K'},    {"lima", 'L'},    {"mike", 'M'},   {"november", 'N'},
        {"oscar", 'O'},   {"papa", 'P'},    {"quebec", 'Q'},  {"romeo", 'R'},   {"sierra", 'S'}, {"tango", 'T'},
        {"uniform", 'U'}, {"victor", 'V'},  {"whiskey", 'W'}, {"whisky", 'W'},  {"x-ray", 'X'},  {"xray", 'X'},
        {"yankee", 'Y'},  {"zulu", 'Z'},
    };
    return words;
}

const std::map<std::string, char>& numbers() {
    static const std::map<std::string, char> words = {
        // English
        {"zero", '0'},
        {"one", '1'},
        {"two", '2'},
        {"three", '3'},
        {"four", '4'},
        {"five", '5'},
        {"six", '6'},
        {"seven", '7'},
        {"eight", '8'},
        {"nine", '9'},
        {"niner", '9'},
        // German
        {"null", '0'},
        {"eins", '1'},
        {"zwei", '2'},
        {"zwo", '2'},
        {"drei", '3'},
        {"vier", '4'},
        {"f\xC3\xBCnf", '5'},
        {"sechs", '6'},
        {"sieben", '7'},
        {"acht", '8'},
        {"neun", '9'},
        // French
        {"z\xC3\xA9ro", '0'},
        {"un", '1'},
        {"deux", '2'},
        {"trois", '3'},
        {"quatre", '4'},
        {"cinq", '5'},
        {"sept", '7'},
        {"huit", '8'},
        {"neuf", '9'},
    };
    return words;
}

struct Word {
    std::size_t begin = 0;
    std::size_t end = 0;
    std::string value; // letters and digits it stands for; empty = not part of a callsign
    bool alphabet = false;
    bool breakAfter = false; // the gap to the next word ends a run (. ! ? and the like)
    bool commaAfter = false;
};

bool separator(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ',' || c == '.' || c == '!' || c == '?' ||
           c == ';' || c == ':' || c == '"' || c == '(' || c == ')' || c == '-';
}

// Short capitals like "F5", "DL5" or a single digit, as the model sometimes
// writes part of a callsign directly; two digits for the square of a locator
// ("Juliet Oscar 31").
std::string rawValue(const std::string& core) {
    if (core.size() == 1 && isDigit(core[0])) {
        return core;
    }
    if (core.size() == 2 && isDigit(core[0]) && isDigit(core[1])) {
        return core;
    }
    if (core.size() < 2 || core.size() > 6) {
        return {};
    }
    bool letter = false;
    for (const char c : core) {
        if (!isUpper(c) && !isDigit(c)) {
            return {};
        }
        letter = letter || isUpper(c);
    }
    return letter ? core : std::string();
}

std::vector<Word> words(const std::string& text) {
    std::vector<Word> out;
    std::size_t i = 0;
    while (i < text.size()) {
        if (separator(text[i])) {
            ++i;
            continue;
        }
        Word w;
        w.begin = i;
        // "X-ray" is one word despite the hyphen.
        if (lower(text.substr(i, 5)) == "x-ray" && (i + 5 == text.size() || separator(text[i + 5]))) {
            i += 5;
        } else {
            while (i < text.size() && !separator(text[i])) {
                ++i;
            }
        }
        w.end = i;
        const std::string core = text.substr(w.begin, w.end - w.begin);
        const std::string key = lower(core);
        if (const auto a = alphabet().find(key); a != alphabet().end()) {
            w.value = std::string(1, a->second);
            w.alphabet = true;
        } else if (const auto n = numbers().find(key); n != numbers().end()) {
            w.value = std::string(1, n->second);
        } else {
            w.value = rawValue(core);
        }
        std::size_t gap = i;
        while (gap < text.size() && separator(text[gap])) {
            const char c = text[gap];
            w.commaAfter = w.commaAfter || c == ',';
            w.breakAfter = w.breakAfter || (c != ' ' && c != ',' && c != '-' && c != '\t');
            ++gap;
        }
        out.push_back(std::move(w));
    }
    return out;
}

struct Span {
    std::size_t first = 0;
    std::size_t last = 0; // exclusive
    std::string call;
    bool locator = false;
};

// Whether the words [first, j] of a run that ends before `to` form a callsign.
bool callsignSpan(const std::vector<Word>& w, std::size_t first, std::size_t j, std::size_t to, const std::string& call,
                  int alphabetWords) {
    const std::size_t span = j - first + 1;
    if (span < kMinSpanWords || alphabetWords < kMinAlphabetWords || !looksLikeCallsign(call)) {
        return false;
    }
    // Four letters after the digit only where the run, a comma or a number ends
    // it, otherwise "DL1EGL Delta ..." would become DL1EGLD; "DL1EGL 73" is fine.
    std::size_t suffix = 0;
    while (suffix < call.size() && isUpper(call[call.size() - 1 - suffix])) {
        ++suffix;
    }
    if (suffix >= 4 && j + 1 < to && !w[j].commaAfter && isUpper(w[j + 1].value.front())) {
        return false;
    }
    // One letter after the digit is mostly a garbled word ("Delta Fox 6
    // India" -> DF6I); such short special calls are left as spoken.
    return suffix >= kMinSpokenSuffix;
}

enum class Find { Callsigns, LongLocators, Locators };

bool locatorSpan(std::size_t span, const std::string& call, int alphabetWords, Find find) {
    return span >= kMinSpanWords && alphabetWords >= kMinAlphabetWords && looksLikeLocator(call) &&
           (find == Find::Locators || call.size() == kMaxLocatorLength);
}

// The callsigns (or the locators) in words [from, to), all of which have a
// value: the choice that covers the most words.
std::vector<Span> bestSplit(const std::vector<Word>& w, std::size_t from, std::size_t to, Find find) {
    const bool locators = find != Find::Callsigns;
    const std::size_t n = to - from;
    std::vector<std::size_t> covered(n + 1, 0);
    std::vector<std::size_t> next(n + 1, 0); // 0 = skip this word, else end of the span
    for (std::size_t k = n; k-- > 0;) {
        covered[k] = covered[k + 1];
        next[k] = 0;
        std::string call;
        int alphabetWords = 0;
        for (std::size_t j = k; j < n && j - k < kMaxSpanWords; ++j) {
            const Word& word = w[from + j];
            call += word.value;
            alphabetWords += word.alphabet ? 1 : 0;
            if (call.size() > (locators ? kMaxLocatorLength : kMaxCallLength)) {
                break;
            }
            const std::size_t span = j - k + 1;
            const bool fits = locators ? locatorSpan(span, call, alphabetWords, find)
                                       : callsignSpan(w, from + k, from + j, to, call, alphabetWords);
            if (!fits) {
                continue;
            }
            if (span + covered[j + 1] > covered[k]) {
                covered[k] = span + covered[j + 1];
                next[k] = j + 1;
            }
        }
    }
    std::vector<Span> out;
    for (std::size_t k = 0; k < n;) {
        if (next[k] == 0) {
            ++k;
            continue;
        }
        Span s;
        s.first = from + k;
        s.last = from + next[k];
        s.locator = locators;
        for (std::size_t j = s.first; j < s.last; ++j) {
            s.call += w[j].value;
        }
        out.push_back(std::move(s));
        k = next[k];
    }
    return out;
}

} // namespace

bool looksLikeLocator(const std::string& s) {
    if (s.size() != 4 && s.size() != 6) {
        return false;
    }
    const auto field = [](char c) { return c >= 'A' && c <= 'R'; };
    const auto subsquare = [](char c) { return c >= 'A' && c <= 'X'; };
    return field(s[0]) && field(s[1]) && isDigit(s[2]) && isDigit(s[3]) &&
           (s.size() == 4 || (subsquare(s[4]) && subsquare(s[5])));
}

bool looksLikeCallsign(const std::string& s) {
    if (s.size() < 3 || s.size() > kMaxCallLength) {
        return false;
    }
    for (std::size_t prefix = 1; prefix <= 2; ++prefix) {
        if (prefix == 2) {
            const bool ok = (isUpper(s[0]) && isUpper(s[1])) || (isUpper(s[0]) && isDigit(s[1])) ||
                            (isDigit(s[0]) && isUpper(s[1]));
            if (!ok) {
                continue;
            }
        } else if (!isUpper(s[0])) {
            continue;
        }
        if (prefix >= s.size() || !isDigit(s[prefix])) {
            continue;
        }
        const std::size_t letters = s.size() - prefix - 1;
        if (letters < 1 || letters > 4) {
            continue;
        }
        if (std::all_of(s.begin() + std::ptrdiff_t(prefix + 1), s.end(), isUpper)) {
            return true;
        }
    }
    return false;
}

CallsignResult spokenCallsigns(const std::string& text) {
    const std::vector<Word> w = words(text);
    std::vector<Span> spans;
    for (std::size_t i = 0; i < w.size();) {
        if (w[i].value.empty()) {
            ++i;
            continue;
        }
        std::size_t end = i;
        while (end < w.size() && !w[end].value.empty()) {
            ++end;
            if (w[end - 1].breakAfter) {
                break;
            }
        }
        // Full locators first ("Oscar 31 India Echo" also has the shape of a
        // callsign), then callsigns, then short locators, each in the gaps the
        // ones before left ("DL1EGL 73" is no GL73).
        std::vector<std::pair<std::size_t, std::size_t>> gaps{{i, end}};
        for (const Find find : {Find::LongLocators, Find::Callsigns, Find::Locators}) {
            std::vector<std::pair<std::size_t, std::size_t>> left;
            for (const auto& [from, to] : gaps) {
                std::size_t at = from;
                for (Span& s : bestSplit(w, from, to, find)) {
                    if (s.first > at) {
                        left.emplace_back(at, s.first);
                    }
                    at = s.last;
                    spans.push_back(std::move(s));
                }
                if (to > at) {
                    left.emplace_back(at, to);
                }
            }
            gaps = std::move(left);
        }
        i = end;
    }
    std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.first < b.first; });
    CallsignResult out;
    std::size_t pos = 0;
    for (const Span& s : spans) {
        out.text += text.substr(pos, w[s.first].begin - pos);
        out.text += s.call;
        pos = w[s.last - 1].end;
        std::vector<std::string>& list = s.locator ? out.locators : out.callsigns;
        if (std::find(list.begin(), list.end(), s.call) == list.end()) {
            list.push_back(s.call);
        }
    }
    out.text += text.substr(pos);
    // Callsigns and locators the model already wrote as such count as well.
    for (const Word& word : w) {
        const std::string core = text.substr(word.begin, word.end - word.begin);
        std::vector<std::string>* list = looksLikeCallsign(core)  ? &out.callsigns
                                         : looksLikeLocator(core) ? &out.locators
                                                                  : nullptr;
        if (list && std::find(list->begin(), list->end(), core) == list->end()) {
            list->push_back(core);
        }
    }
    return out;
}

} // namespace styxmtr::dsp::transcription
