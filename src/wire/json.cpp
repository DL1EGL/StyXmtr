#include "wire/json.h"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <system_error>

#include "wire/float_chars.h"

namespace styxmtr::wire {

namespace {

void writeString(std::string& out, const std::string& text) {
    out += '"';
    for (unsigned char c : text) {
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        default:
            if (c < 0x20) {
                char buffer[8];
                std::snprintf(buffer, sizeof buffer, "\\u%04x", c);
                out += buffer;
            } else {
                out += static_cast<char>(c);
            }
        }
    }
    out += '"';
}

void write(std::string& out, const Value& value) {
    switch (value.kind()) {
    case Value::Kind::Null:
        out += "null";
        return;
    case Value::Kind::Bool:
        out += value.asBool() ? "true" : "false";
        return;
    case Value::Kind::Int:
        out += std::to_string(value.asInt());
        return;
    case Value::Kind::Float:
        out += pythonFloatRepr(value.asDouble());
        return;
    case Value::Kind::String:
        writeString(out, value.asString());
        return;
    case Value::Kind::List: {
        out += '[';
        bool first = true;
        for (const Value& item : value.items()) {
            if (!first) {
                out += ',';
            }
            first = false;
            write(out, item);
        }
        out += ']';
        return;
    }
    case Value::Kind::Map: {
        out += '{';
        for (std::size_t i = 0; i < value.keys().size(); ++i) {
            if (i) {
                out += ',';
            }
            writeString(out, value.keys()[i]);
            out += ':';
            write(out, value.items()[i]);
        }
        out += '}';
        return;
    }
    default:
        throw JsonError(std::string("nicht als JSON schreibbar: ") + kindName(value.kind()));
    }
}

class Parser {
public:
    explicit Parser(std::string_view text) : text_(text) {}

    Value parseDocument() {
        Value value = parseValue();
        skipSpace();
        if (pos_ != text_.size()) {
            fail("Text nach dem Ende");
        }
        return value;
    }

private:
    [[noreturn]] void fail(const char* what) const {
        throw JsonError(std::string(what) + " an Stelle " + std::to_string(pos_));
    }

    void skipSpace() {
        while (pos_ < text_.size() &&
               (text_[pos_] == ' ' || text_[pos_] == '\t' || text_[pos_] == '\n' || text_[pos_] == '\r')) {
            ++pos_;
        }
    }

    bool take(std::string_view word) {
        if (text_.substr(pos_, word.size()) == word) {
            pos_ += word.size();
            return true;
        }
        return false;
    }

    Value parseValue() {
        skipSpace();
        if (pos_ >= text_.size()) {
            fail("Ende mitten im Wert");
        }
        const char c = text_[pos_];
        if (c == '{') {
            return parseObject();
        }
        if (c == '[') {
            return parseArray();
        }
        if (c == '"') {
            return Value::string(parseString());
        }
        if (take("null")) {
            return Value::null();
        }
        if (take("true")) {
            return Value::boolean(true);
        }
        if (take("false")) {
            return Value::boolean(false);
        }
        if (take("NaN")) {
            return Value::number(std::nan(""));
        }
        if (take("Infinity")) {
            return Value::number(HUGE_VAL);
        }
        if (take("-Infinity")) {
            return Value::number(-HUGE_VAL);
        }
        return parseNumber();
    }

    Value parseNumber() {
        const std::size_t start = pos_;
        bool isFloat = false;
        if (pos_ < text_.size() && text_[pos_] == '-') {
            ++pos_;
        }
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (c >= '0' && c <= '9') {
                ++pos_;
            } else if (c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-') {
                isFloat = true;
                ++pos_;
            } else {
                break;
            }
        }
        const std::string_view digits = text_.substr(start, pos_ - start);
        if (digits.empty() || digits == "-") {
            fail("keine Zahl");
        }
        if (!isFloat) {
            std::int64_t number = 0;
            auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), number);
            if (error == std::errc() && end == digits.data() + digits.size()) {
                return Value::integer(number);
            }
        }
        double number = 0.0;
        auto [end, error] = parseFloat(digits.data(), digits.data() + digits.size(), number);
        if (error != std::errc() || end != digits.data() + digits.size()) {
            fail("kaputte Zahl");
        }
        return Value::number(number);
    }

    static void appendUtf8(std::string& out, std::uint32_t code) {
        if (code < 0x80) {
            out += static_cast<char>(code);
        } else if (code < 0x800) {
            out += static_cast<char>(0xC0 | (code >> 6));
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            out += static_cast<char>(0xE0 | (code >> 12));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (code >> 18));
            out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
    }

    std::uint32_t parseHex4() {
        if (pos_ + 4 > text_.size()) {
            fail("kurzes \\u");
        }
        std::uint32_t code = 0;
        auto [end, error] = std::from_chars(text_.data() + pos_, text_.data() + pos_ + 4, code, 16);
        if (error != std::errc() || end != text_.data() + pos_ + 4) {
            fail("kaputtes \\u");
        }
        pos_ += 4;
        return code;
    }

    std::string parseString() {
        ++pos_; // "
        std::string out;
        while (true) {
            if (pos_ >= text_.size()) {
                fail("Text ohne Ende");
            }
            const char c = text_[pos_++];
            if (c == '"') {
                return out;
            }
            if (c != '\\') {
                out += c;
                continue;
            }
            if (pos_ >= text_.size()) {
                fail("Text ohne Ende");
            }
            const char escaped = text_[pos_++];
            switch (escaped) {
            case '"':
            case '\\':
            case '/':
                out += escaped;
                break;
            case 'n':
                out += '\n';
                break;
            case 'r':
                out += '\r';
                break;
            case 't':
                out += '\t';
                break;
            case 'b':
                out += '\b';
                break;
            case 'f':
                out += '\f';
                break;
            case 'u': {
                std::uint32_t code = parseHex4();
                if (code >= 0xD800 && code < 0xDC00 && take("\\u")) {
                    const std::uint32_t low = parseHex4();
                    code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                }
                appendUtf8(out, code);
                break;
            }
            default:
                fail("unbekanntes Escape");
            }
        }
    }

    // Counts the open arrays and objects while one of them is being read.
    class Nesting {
    public:
        explicit Nesting(Parser& parser) : parser_(parser) {
            if (++parser_.depth_ > kMaxJsonDepth) {
                parser_.fail("zu tief verschachtelt");
            }
        }
        ~Nesting() { --parser_.depth_; }
        Nesting(const Nesting&) = delete;
        Nesting& operator=(const Nesting&) = delete;

    private:
        Parser& parser_;
    };

    Value parseArray() {
        const Nesting nesting(*this);
        ++pos_; // [
        Value list = Value::list();
        skipSpace();
        if (take("]")) {
            return list;
        }
        while (true) {
            list.append(parseValue());
            skipSpace();
            if (take("]")) {
                return list;
            }
            if (!take(",")) {
                fail("',' oder ']' erwartet");
            }
        }
    }

    Value parseObject() {
        const Nesting nesting(*this);
        ++pos_; // {
        Value map = Value::map();
        skipSpace();
        if (take("}")) {
            return map;
        }
        while (true) {
            skipSpace();
            if (pos_ >= text_.size() || text_[pos_] != '"') {
                fail("Schluessel erwartet");
            }
            std::string key = parseString();
            skipSpace();
            if (!take(":")) {
                fail("':' erwartet");
            }
            // Python: for a duplicate key the last value wins.
            map.set(key, parseValue());
            skipSpace();
            if (take("}")) {
                return map;
            }
            if (!take(",")) {
                fail("',' oder '}' erwartet");
            }
        }
    }

    std::string_view text_;
    std::size_t pos_ = 0;
    int depth_ = 0;
};

} // namespace

std::string pythonFloatRepr(double value) {
    if (std::isnan(value)) {
        return "NaN";
    }
    if (std::isinf(value)) {
        return value > 0 ? "Infinity" : "-Infinity";
    }
    // Shortest digit sequence that converts back to exactly this value, like
    // Python's repr. From it digits and exponent, then Python's form.
    char buffer[64];
    auto [end, error] = std::to_chars(buffer, buffer + sizeof buffer, value, std::chars_format::scientific);
    if (error != std::errc()) {
        throw JsonError("Zahl laesst sich nicht schreiben");
    }
    std::string_view text(buffer, static_cast<std::size_t>(end - buffer));
    std::string sign;
    if (!text.empty() && text.front() == '-') {
        sign = "-";
        text.remove_prefix(1);
    }
    const std::size_t e = text.find('e');
    std::string digits;
    for (char c : text.substr(0, e)) {
        if (c != '.') {
            digits += c;
        }
    }
    int exponent = 0;
    std::string_view expText = text.substr(e + 1);
    if (!expText.empty() && expText.front() == '+') {
        expText.remove_prefix(1);
    }
    std::from_chars(expText.data(), expText.data() + expText.size(), exponent);
    while (digits.size() > 1 && digits.back() == '0') {
        digits.pop_back();
    }
    const int decpt = exponent + 1; // position of the decimal point, counted from the left
    std::string out = sign;
    if (decpt > -4 && decpt <= 16) {
        if (decpt <= 0) {
            out += "0." + std::string(static_cast<std::size_t>(-decpt), '0') + digits;
        } else if (static_cast<std::size_t>(decpt) >= digits.size()) {
            out += digits + std::string(static_cast<std::size_t>(decpt) - digits.size(), '0') + ".0";
        } else {
            out += digits.substr(0, static_cast<std::size_t>(decpt)) + "." +
                   digits.substr(static_cast<std::size_t>(decpt));
        }
        return out;
    }
    out += digits.substr(0, 1);
    if (digits.size() > 1) {
        out += "." + digits.substr(1);
    }
    char expBuffer[16];
    std::snprintf(expBuffer, sizeof expBuffer, "e%c%02d", exponent < 0 ? '-' : '+',
                  exponent < 0 ? -exponent : exponent);
    return out + expBuffer;
}

std::string writeJson(const Value& value) {
    std::string out;
    write(out, value);
    return out;
}

Value parseJson(std::string_view text) {
    return Parser(text).parseDocument();
}

} // namespace styxmtr::wire
