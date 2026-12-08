// The wire protocol format: framing, packing, unpacking (contract/WIRE_PROTOCOL.md).
// Counterpart of LogRunner's pluto_wire.py.
#pragma once

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "wire/value.h"

namespace styxmtr::wire {

// Header and data together; anything larger is an error, not normal operation.
inline constexpr std::size_t kMaxMessageBytes = 64u * 1024u * 1024u;

class WireError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

using Blobs = std::vector<std::string>;

// A value in JSON form; bytes and array contents move to `blobs`.
Value encode(const Value& value, Blobs& blobs);
// The reverse. Throws WireError on a reference to a missing blob.
Value decode(const Value& json, const Blobs& blobs);

struct Message {
    Value header; // map, without "blobs"
    Blobs blobs;
};

// Header (map, already encoded) and blobs into one message. Appends
// "blobs" as the last field, like Python.
std::string pack(const Value& header, const Blobs& blobs);

// Reads messages from a byte stream that arrives in arbitrary pieces.
class FrameReader {
public:
    void feed(const char* data, std::size_t size);
    // The next complete message, otherwise nothing. Throws WireError.
    std::optional<Message> next();
    std::size_t buffered() const { return buffer_.size() - offset_; }
    // Returns what is still unread in the buffer, and empties the buffer.
    std::string takeRemaining();

private:
    std::string buffer_;
    std::size_t offset_ = 0;
};

// One complete message from exactly these bytes. Throws WireError.
Message unpack(const std::string& raw);

} // namespace styxmtr::wire
