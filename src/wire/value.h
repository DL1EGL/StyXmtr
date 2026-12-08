// A value as it travels over the wire protocol: the C++ counterpart of the
// Python values that pluto_wire encodes (contract/WIRE_PROTOCOL.md, "Values").
//
// Deliberately a single type with a kind instead of std::variant: it is recursive
// (lists, dictionaries, records), and the order of fields matters,
// because Python preserves it when writing and the contract's examples
// are compared byte for byte.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace styxmtr::wire {

class Value {
public:
    enum class Kind {
        Null,
        Bool,
        Int,
        Float,
        String,
        Bytes,
        List,
        Tuple,
        Map,     // text keys, order as inserted
        Pairs,   // dictionary with other keys ($d)
        Record,  // dataclass or NamedTuple ($o)
        NdArray, // numpy array ($nd)
    };

    Value() = default;

    static Value null() { return {}; }
    static Value boolean(bool value);
    static Value integer(std::int64_t value);
    static Value number(double value);
    static Value string(std::string text);
    static Value bytes(std::string data);
    static Value list(std::vector<Value> items = {});
    static Value tuple(std::vector<Value> items = {});
    static Value map();
    static Value record();
    static Value pairs();
    static Value ndarray(std::string dtype, std::vector<std::int64_t> shape, std::string data);

    Kind kind() const { return kind_; }
    bool isNull() const { return kind_ == Kind::Null; }
    bool isNumber() const { return kind_ == Kind::Int || kind_ == Kind::Float; }
    bool isKeyed() const { return kind_ == Kind::Map || kind_ == Kind::Record; }

    bool asBool() const;
    std::int64_t asInt() const;
    double asDouble() const;
    const std::string& asString() const; // String and Bytes
    const std::string& dtype() const { return dtype_; }
    const std::vector<std::int64_t>& shape() const { return shape_; }

    // List, Tuple: the elements. Map, Record: the values (keys in keys()).
    // Pairs: alternating key and value.
    const std::vector<Value>& items() const { return items_; }
    std::vector<Value>& items() { return items_; }
    const std::vector<std::string>& keys() const { return keys_; }
    std::size_t size() const;

    void append(Value item);
    // Map/Record: set or replace (order is kept). Pairs: append.
    void set(std::string_view key, Value value);
    void addPair(Value key, Value value);
    const Value* find(std::string_view key) const;
    Value* find(std::string_view key);
    // Like find, but with a default instead of nullptr.
    const Value& get(std::string_view key) const;

    bool operator==(const Value& other) const;
    bool operator!=(const Value& other) const { return !(*this == other); }

    // For messages and tests, not for the wire protocol.
    std::string debugString() const;

private:
    Kind kind_ = Kind::Null;
    bool bool_ = false;
    std::int64_t int_ = 0;
    double float_ = 0.0;
    std::string text_;
    std::string dtype_;
    std::vector<std::int64_t> shape_;
    std::vector<std::string> keys_;
    std::vector<Value> items_;
};

const char* kindName(Value::Kind kind);

} // namespace styxmtr::wire
