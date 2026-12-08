#include "wire/codec.h"

#include "wire/json.h"

namespace styxmtr::wire {

namespace {

Value blobRef(const char* tag, Blobs& blobs, std::string data) {
    blobs.push_back(std::move(data));
    Value out = Value::map();
    out.set(tag, Value::integer(static_cast<std::int64_t>(blobs.size() - 1)));
    return out;
}

Value encodeList(const std::vector<Value>& items, Blobs& blobs) {
    Value list = Value::list();
    for (const Value& item : items) {
        list.append(encode(item, blobs));
    }
    return list;
}

Value encodeKeyed(const Value& value, Blobs& blobs) {
    Value inner = Value::map();
    for (std::size_t i = 0; i < value.keys().size(); ++i) {
        inner.set(value.keys()[i], encode(value.items()[i], blobs));
    }
    return inner;
}

bool plainKeys(const Value& map) {
    for (const std::string& key : map.keys()) {
        if (!key.empty() && key.front() == '$') {
            return false;
        }
    }
    return true;
}

Value wrap(const char* tag, Value inner) {
    Value out = Value::map();
    out.set(tag, std::move(inner));
    return out;
}

const std::string& blobAt(const Value& index, const Blobs& blobs) {
    const std::int64_t i = index.asInt();
    if (i < 0 || static_cast<std::size_t>(i) >= blobs.size()) {
        throw WireError("Verweis auf ein Datenstueck, das es nicht gibt");
    }
    return blobs[static_cast<std::size_t>(i)];
}

std::uint32_t readBigEndian(const char* p) {
    const auto* u = reinterpret_cast<const unsigned char*>(p);
    return (std::uint32_t(u[0]) << 24) | (std::uint32_t(u[1]) << 16) | (std::uint32_t(u[2]) << 8) | std::uint32_t(u[3]);
}

void writeBigEndian(std::string& out, std::uint32_t value) {
    out += static_cast<char>((value >> 24) & 0xFF);
    out += static_cast<char>((value >> 16) & 0xFF);
    out += static_cast<char>((value >> 8) & 0xFF);
    out += static_cast<char>(value & 0xFF);
}

Message splitMessage(const std::string& head, const char* data, std::size_t size) {
    Value header;
    try {
        header = parseJson(head);
    } catch (const JsonError& error) {
        throw WireError(std::string("Kopf ist kein JSON: ") + error.what());
    }
    if (header.kind() != Value::Kind::Map) {
        throw WireError("Kopf ist kein Objekt");
    }
    Message message;
    std::size_t offset = 0;
    if (const Value* sizes = header.find("blobs"); sizes != nullptr && !sizes->isNull()) {
        // The header arrives before any login: every length must be an integer
        // that fits into the rest. The check written as `length > size - offset`
        // cannot overflow, `offset + length > size` can.
        if (sizes->kind() != Value::Kind::List) {
            throw WireError("\"blobs\" ist keine Liste");
        }
        for (const Value& entry : sizes->items()) {
            if (entry.kind() != Value::Kind::Int || entry.asInt() < 0) {
                throw WireError("Laenge eines Datenstuecks ist keine Zahl ab 0");
            }
            const auto length = static_cast<std::size_t>(entry.asInt());
            if (length > size - offset) {
                throw WireError("Datenstuecke passen nicht zur angekuendigten Laenge");
            }
            message.blobs.emplace_back(data + offset, length);
            offset += length;
        }
    }
    if (offset != size) {
        throw WireError("Datenstuecke passen nicht zur angekuendigten Laenge");
    }
    Value cleaned = Value::map();
    for (std::size_t i = 0; i < header.keys().size(); ++i) {
        if (header.keys()[i] != "blobs") {
            cleaned.set(header.keys()[i], header.items()[i]);
        }
    }
    message.header = std::move(cleaned);
    return message;
}

} // namespace

Value encode(const Value& value, Blobs& blobs) {
    switch (value.kind()) {
    case Value::Kind::Null:
    case Value::Kind::Bool:
    case Value::Kind::Int:
    case Value::Kind::Float:
    case Value::Kind::String:
        return value;
    case Value::Kind::Bytes:
        return blobRef("$b", blobs, value.asString());
    case Value::Kind::NdArray: {
        Value out = blobRef("$nd", blobs, value.asString());
        out.set("dt", Value::string(value.dtype()));
        Value shape = Value::list();
        for (std::int64_t dim : value.shape()) {
            shape.append(Value::integer(dim));
        }
        out.set("sh", std::move(shape));
        return out;
    }
    case Value::Kind::List:
        return encodeList(value.items(), blobs);
    case Value::Kind::Tuple:
        return wrap("$t", encodeList(value.items(), blobs));
    case Value::Kind::Record:
        return wrap("$o", encodeKeyed(value, blobs));
    case Value::Kind::Map: {
        if (plainKeys(value)) {
            return encodeKeyed(value, blobs);
        }
        Value pairs = Value::list();
        for (std::size_t i = 0; i < value.keys().size(); ++i) {
            pairs.append(Value::list({Value::string(value.keys()[i]), encode(value.items()[i], blobs)}));
        }
        return wrap("$d", std::move(pairs));
    }
    case Value::Kind::Pairs: {
        Value pairs = Value::list();
        for (std::size_t i = 0; i + 1 < value.items().size(); i += 2) {
            pairs.append(Value::list({encode(value.items()[i], blobs), encode(value.items()[i + 1], blobs)}));
        }
        return wrap("$d", std::move(pairs));
    }
    }
    throw WireError("unbekannte Art von Wert");
}

Value decode(const Value& json, const Blobs& blobs) {
    if (json.kind() == Value::Kind::List) {
        Value list = Value::list();
        for (const Value& item : json.items()) {
            list.append(decode(item, blobs));
        }
        return list;
    }
    if (json.kind() != Value::Kind::Map) {
        return json;
    }
    if (json.size() == 1) {
        const std::string& tag = json.keys().front();
        const Value& inner = json.items().front();
        if (tag == "$b") {
            return Value::bytes(blobAt(inner, blobs));
        }
        if (tag == "$t") {
            Value tuple = Value::tuple();
            for (const Value& item : inner.items()) {
                tuple.append(decode(item, blobs));
            }
            return tuple;
        }
        if (tag == "$d") {
            // Like Python: a dictionary. If all keys are text it becomes
            // a Map, otherwise Pairs.
            bool allText = true;
            for (const Value& pair : inner.items()) {
                allText = allText && pair.items().at(0).kind() == Value::Kind::String;
            }
            Value out = allText ? Value::map() : Value::pairs();
            for (const Value& pair : inner.items()) {
                Value key = decode(pair.items().at(0), blobs);
                Value item = decode(pair.items().at(1), blobs);
                if (allText) {
                    out.set(key.asString(), std::move(item));
                } else {
                    out.addPair(std::move(key), std::move(item));
                }
            }
            return out;
        }
        if (tag == "$o") {
            Value record = Value::record();
            for (std::size_t i = 0; i < inner.keys().size(); ++i) {
                record.set(inner.keys()[i], decode(inner.items()[i], blobs));
            }
            return record;
        }
    }
    if (const Value* index = json.find("$nd"); index != nullptr) {
        std::vector<std::int64_t> shape;
        for (const Value& dim : json.get("sh").items()) {
            shape.push_back(dim.asInt());
        }
        return Value::ndarray(json.get("dt").asString(), std::move(shape), blobAt(*index, blobs));
    }
    Value map = Value::map();
    for (std::size_t i = 0; i < json.keys().size(); ++i) {
        map.set(json.keys()[i], decode(json.items()[i], blobs));
    }
    return map;
}

std::string pack(const Value& header, const Blobs& blobs) {
    Value full = Value::map();
    for (std::size_t i = 0; i < header.keys().size(); ++i) {
        if (header.keys()[i] != "blobs") {
            full.set(header.keys()[i], header.items()[i]);
        }
    }
    Value sizes = Value::list();
    std::size_t dataSize = 0;
    for (const std::string& blob : blobs) {
        sizes.append(Value::integer(static_cast<std::int64_t>(blob.size())));
        dataSize += blob.size();
    }
    full.set("blobs", std::move(sizes));
    const std::string head = writeJson(full);
    if (head.size() + dataSize > kMaxMessageBytes) {
        throw WireError("Nachricht mit " + std::to_string(head.size() + dataSize) + " Byte ist zu gross");
    }
    std::string out;
    out.reserve(8 + head.size() + dataSize);
    writeBigEndian(out, static_cast<std::uint32_t>(head.size()));
    writeBigEndian(out, static_cast<std::uint32_t>(dataSize));
    out += head;
    for (const std::string& blob : blobs) {
        out += blob;
    }
    return out;
}

void FrameReader::feed(const char* data, std::size_t size) {
    if (offset_ > 0 && offset_ == buffer_.size()) {
        buffer_.clear();
        offset_ = 0;
    }
    buffer_.append(data, size);
}

std::optional<Message> FrameReader::next() {
    if (buffer_.size() - offset_ < 8) {
        return std::nullopt;
    }
    const char* start = buffer_.data() + offset_;
    const std::uint32_t headSize = readBigEndian(start);
    const std::uint32_t dataSize = readBigEndian(start + 4);
    if (std::size_t(headSize) + dataSize > kMaxMessageBytes) {
        throw WireError("angekuendigt " + std::to_string(std::size_t(headSize) + dataSize) + " Byte - zu gross");
    }
    if (buffer_.size() - offset_ < 8 + std::size_t(headSize) + dataSize) {
        return std::nullopt;
    }
    Message message = splitMessage(std::string(start + 8, headSize), start + 8 + headSize, dataSize);
    offset_ += 8 + std::size_t(headSize) + dataSize;
    if (offset_ > (1u << 20) && offset_ * 2 > buffer_.size()) {
        buffer_.erase(0, offset_);
        offset_ = 0;
    }
    return message;
}

std::string FrameReader::takeRemaining() {
    std::string rest = buffer_.substr(offset_);
    buffer_.clear();
    offset_ = 0;
    return rest;
}

Message unpack(const std::string& raw) {
    FrameReader reader;
    reader.feed(raw.data(), raw.size());
    std::optional<Message> message = reader.next();
    if (!message || reader.buffered() != 0) {
        throw WireError("keine vollstaendige Nachricht");
    }
    return std::move(*message);
}

} // namespace styxmtr::wire
