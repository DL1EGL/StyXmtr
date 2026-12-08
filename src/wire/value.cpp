#include "wire/value.h"

#include <stdexcept>

#include "wire/json.h"

namespace styxmtr::wire {

Value Value::boolean(bool value) {
    Value v;
    v.kind_ = Kind::Bool;
    v.bool_ = value;
    return v;
}

Value Value::integer(std::int64_t value) {
    Value v;
    v.kind_ = Kind::Int;
    v.int_ = value;
    return v;
}

Value Value::number(double value) {
    Value v;
    v.kind_ = Kind::Float;
    v.float_ = value;
    return v;
}

Value Value::string(std::string text) {
    Value v;
    v.kind_ = Kind::String;
    v.text_ = std::move(text);
    return v;
}

Value Value::bytes(std::string data) {
    Value v;
    v.kind_ = Kind::Bytes;
    v.text_ = std::move(data);
    return v;
}

Value Value::list(std::vector<Value> items) {
    Value v;
    v.kind_ = Kind::List;
    v.items_ = std::move(items);
    return v;
}

Value Value::tuple(std::vector<Value> items) {
    Value v;
    v.kind_ = Kind::Tuple;
    v.items_ = std::move(items);
    return v;
}

Value Value::map() {
    Value v;
    v.kind_ = Kind::Map;
    return v;
}

Value Value::record() {
    Value v;
    v.kind_ = Kind::Record;
    return v;
}

Value Value::pairs() {
    Value v;
    v.kind_ = Kind::Pairs;
    return v;
}

Value Value::ndarray(std::string dtype, std::vector<std::int64_t> shape, std::string data) {
    Value v;
    v.kind_ = Kind::NdArray;
    v.dtype_ = std::move(dtype);
    v.shape_ = std::move(shape);
    v.text_ = std::move(data);
    return v;
}

bool Value::asBool() const {
    switch (kind_) {
    case Kind::Bool:
        return bool_;
    case Kind::Int:
        return int_ != 0;
    case Kind::Float:
        return float_ != 0.0;
    case Kind::Null:
        return false;
    default:
        throw std::invalid_argument(std::string("kein Wahrheitswert: ") + kindName(kind_));
    }
}

std::int64_t Value::asInt() const {
    switch (kind_) {
    case Kind::Int:
        return int_;
    case Kind::Bool:
        return bool_ ? 1 : 0;
    case Kind::Float:
        // Outside the range (including NaN and infinity) the conversion would be
        // undefined behaviour; the values also come from the network.
        if (!(float_ >= -9223372036854775808.0 && float_ < 9223372036854775808.0)) {
            throw std::invalid_argument("Zahl passt nicht in int64");
        }
        return static_cast<std::int64_t>(float_);
    default:
        throw std::invalid_argument(std::string("keine Zahl: ") + kindName(kind_));
    }
}

double Value::asDouble() const {
    switch (kind_) {
    case Kind::Float:
        return float_;
    case Kind::Int:
        return static_cast<double>(int_);
    case Kind::Bool:
        return bool_ ? 1.0 : 0.0;
    default:
        throw std::invalid_argument(std::string("keine Zahl: ") + kindName(kind_));
    }
}

const std::string& Value::asString() const {
    if (kind_ != Kind::String && kind_ != Kind::Bytes && kind_ != Kind::NdArray) {
        throw std::invalid_argument(std::string("kein Text: ") + kindName(kind_));
    }
    return text_;
}

std::size_t Value::size() const {
    return kind_ == Kind::Pairs ? items_.size() / 2 : items_.size();
}

void Value::append(Value item) {
    items_.push_back(std::move(item));
}

void Value::set(std::string_view key, Value value) {
    if (!isKeyed()) {
        throw std::invalid_argument("set() nur fuer Map und Record");
    }
    for (std::size_t i = 0; i < keys_.size(); ++i) {
        if (keys_[i] == key) {
            items_[i] = std::move(value);
            return;
        }
    }
    keys_.emplace_back(key);
    items_.push_back(std::move(value));
}

void Value::addPair(Value key, Value value) {
    if (kind_ != Kind::Pairs) {
        throw std::invalid_argument("addPair() nur fuer Pairs");
    }
    items_.push_back(std::move(key));
    items_.push_back(std::move(value));
}

const Value* Value::find(std::string_view key) const {
    if (!isKeyed()) {
        return nullptr;
    }
    for (std::size_t i = 0; i < keys_.size(); ++i) {
        if (keys_[i] == key) {
            return &items_[i];
        }
    }
    return nullptr;
}

Value* Value::find(std::string_view key) {
    return const_cast<Value*>(static_cast<const Value*>(this)->find(key));
}

const Value& Value::get(std::string_view key) const {
    static const Value none;
    const Value* found = find(key);
    return found != nullptr ? *found : none;
}

bool Value::operator==(const Value& other) const {
    if (kind_ != other.kind_) {
        return false;
    }
    switch (kind_) {
    case Kind::Null:
        return true;
    case Kind::Bool:
        return bool_ == other.bool_;
    case Kind::Int:
        return int_ == other.int_;
    case Kind::Float:
        return float_ == other.float_ || (float_ != float_ && other.float_ != other.float_);
    case Kind::String:
    case Kind::Bytes:
        return text_ == other.text_;
    case Kind::NdArray:
        return dtype_ == other.dtype_ && shape_ == other.shape_ && text_ == other.text_;
    default:
        return keys_ == other.keys_ && items_ == other.items_;
    }
}

std::string Value::debugString() const {
    switch (kind_) {
    case Kind::Bytes:
        return "b<" + std::to_string(text_.size()) + ">";
    case Kind::NdArray:
        return "ndarray<" + dtype_ + "," + std::to_string(text_.size()) + "B>";
    case Kind::Tuple: {
        std::string out = "(";
        for (std::size_t i = 0; i < items_.size(); ++i) {
            out += (i ? ", " : "") + items_[i].debugString();
        }
        return out + ")";
    }
    case Kind::Record:
    case Kind::Map: {
        std::string out = kind_ == Kind::Record ? "Record{" : "{";
        for (std::size_t i = 0; i < keys_.size(); ++i) {
            out += (i ? ", " : "") + keys_[i] + ": " + items_[i].debugString();
        }
        return out + "}";
    }
    case Kind::Pairs: {
        std::string out = "Pairs{";
        for (std::size_t i = 0; i + 1 < items_.size(); i += 2) {
            out += (i ? ", " : "") + items_[i].debugString() + ": " + items_[i + 1].debugString();
        }
        return out + "}";
    }
    case Kind::List: {
        std::string out = "[";
        for (std::size_t i = 0; i < items_.size(); ++i) {
            out += (i ? ", " : "") + items_[i].debugString();
        }
        return out + "]";
    }
    default:
        return writeJson(*this);
    }
}

const char* kindName(Value::Kind kind) {
    switch (kind) {
    case Value::Kind::Null:
        return "None";
    case Value::Kind::Bool:
        return "bool";
    case Value::Kind::Int:
        return "int";
    case Value::Kind::Float:
        return "float";
    case Value::Kind::String:
        return "str";
    case Value::Kind::Bytes:
        return "bytes";
    case Value::Kind::List:
        return "list";
    case Value::Kind::Tuple:
        return "tuple";
    case Value::Kind::Map:
        return "dict";
    case Value::Kind::Pairs:
        return "dict";
    case Value::Kind::Record:
        return "Record";
    case Value::Kind::NdArray:
        return "ndarray";
    }
    return "?";
}

} // namespace styxmtr::wire
