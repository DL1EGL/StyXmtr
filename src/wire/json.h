// JSON written exactly as Python's json.dumps(separators=(",", ":"), ensure_ascii=False)
// writes it, and a reader that keeps int and float apart like
// json.loads. Qt's QJsonDocument can do neither: it writes numbers differently
// and turns "60.0" and "60" into the same value.
#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

#include "wire/value.h"

namespace styxmtr::wire {

class JsonError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Only Null, Bool, Int, Float, String, List and Map; everything else must be
// encoded beforehand (codec.h). Otherwise throws JsonError.
std::string writeJson(const Value& value);

// How deeply arrays and objects may be nested. The reader works
// recursively, and text from the network must not be able to blow the stack; real
// messages and files stay far below this.
inline constexpr int kMaxJsonDepth = 128;

// Objects become Map (order as in the text), arrays become List. Throws
// JsonError on broken text and on more than kMaxJsonDepth levels.
Value parseJson(std::string_view text);

// A floating-point number as Python's repr(float) writes it: shortest
// representation, fixed-point from 1e-4 to below 1e16, otherwise with exponent.
std::string pythonFloatRepr(double value);

} // namespace styxmtr::wire
