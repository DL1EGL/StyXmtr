// Small helpers for the rig's settings (common.py: finite_number,
// one_of), shared by pluto_rig.cpp and the files next to it.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "core/numtext.h"
#include "rig/rig.h"
#include "wire/value.h"

namespace styxmtr::rig {

using wire::Value;

inline bool contains(const std::vector<std::string>& list, const std::string& value) {
    return std::find(list.begin(), list.end(), value) != list.end();
}

template <typename Map>
std::vector<std::string> keysOf(const Map& map) {
    std::vector<std::string> out;
    for (const auto& entry : map) {
        out.push_back(entry.first);
    }
    return out;
}

inline std::string join(const std::vector<std::string>& items) {
    std::string out;
    for (const std::string& item : items) {
        out += (out.empty() ? "" : ", ") + item;
    }
    return out;
}

// Like str(value) in Python, for choices.
inline std::string textOf(const Value& value) {
    switch (value.kind()) {
    case Value::Kind::String:
        return value.asString();
    case Value::Kind::Bool:
        return value.asBool() ? "True" : "False";
    case Value::Kind::Int:
        return std::to_string(value.asInt());
    default:
        return value.debugString();
    }
}

inline std::string oneOf(const Value& value, const std::vector<std::string>& choices, const std::string& name) {
    const std::string text = textOf(value);
    if (!contains(choices, text)) {
        throw refused(name + " " + value.debugString() + " gibt es nicht (möglich: " + join(choices) + ")");
    }
    return text;
}

inline double finiteNumber(const Value& value, const std::string& name) {
    double number = 0.0;
    if (value.kind() == Value::Kind::Bool) {
        number = value.asBool() ? 1.0 : 0.0;
    } else if (value.isNumber()) {
        number = value.asDouble();
    } else if (value.kind() == Value::Kind::String) {
        bool ok = false;
        try {
            std::size_t used = 0;
            number = numtext::parseDouble(value.asString(), &used);
            ok = used == value.asString().size();
        } catch (const std::exception&) {
        }
        if (!ok) {
            throw refused(name + " " + value.debugString() + " ist keine Zahl");
        }
    } else {
        throw refused(name + " " + value.debugString() + " ist keine Zahl");
    }
    if (!std::isfinite(number)) {
        throw refused(name + " muss eine endliche Zahl sein");
    }
    return number;
}

inline bool truthy(const Value& value) {
    switch (value.kind()) {
    case Value::Kind::Null:
        return false;
    case Value::Kind::Bool:
        return value.asBool();
    case Value::Kind::Int:
        return value.asInt() != 0;
    case Value::Kind::Float:
        return value.asDouble() != 0.0;
    case Value::Kind::String:
    case Value::Kind::Bytes:
        return !value.asString().empty();
    default:
        return true;
    }
}

inline std::int64_t pyRoundInt(double x) {
    return static_cast<std::int64_t>(std::nearbyint(x));
}

// Like tx_buffer_split: one third waits in the hand-over, the rest sits
// in the Pluto as whole blocks, at least two.
inline int kernelBuffersFor(double bufferMs, double blockS) {
    const double total = std::max(0.0, bufferMs) / 1000.0;
    const double prefill = total / 3.0;
    const int buffers = std::max(2, 1 + static_cast<int>(pyRoundInt((total - prefill) / std::max(blockS, 1e-6))));
    return std::max(2, buffers - 1);
}

// How many silence blocks fill the kernel buffers of a freshly opened TX stream
// (0 = library default, 4 buffers).
inline int txPrimeBlocks(int kernelBuffers) {
    return kernelBuffers > 0 ? kernelBuffers : 4;
}

} // namespace styxmtr::rig
