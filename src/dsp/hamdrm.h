// HamDRM receiver (digital SSTV as QSSTV and EasyPal send it): audio in, files
// out. The demodulator is OnAir's (third_party/onair_hamdrm); this is the only
// place that knows it. Here are the conversion from the audio rate to the 8 kHz
// it works at, and file names that are safe to write to disk.
//
// Not thread safe: feed() and the queries belong to one thread.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp::hamdrm {

struct File {
    std::uint64_t id = 0; // grows with every file
    std::string name;     // as sent, after safeFileName(); never empty
    std::string callsign; // empty if it was not received
    std::string mime;     // "image/jpeg" ..., from the content
    int transmissions = 0;
    std::vector<std::uint8_t> data;
};

struct Status {
    enum class State { Searching, Receiving, Ended };
    State state = State::Searching;
    // Of the current or the last signal; '\0' and 0 as long as unknown.
    char mode = '\0'; // 'A', 'B', 'E'
    double bandwidthKhz = 0.0;
    int qam = 0;
    bool highProtection = false;
    double snrDb = 0.0; // in 3 kHz
    double offsetHz = 0.0;
    std::uint64_t framesOk = 0;
    std::uint64_t framesBad = 0;
    // The current or the last file.
    std::string name;
    std::string callsign;
    int segmentsTotal = 0; // 0 = not known yet
    int segmentsReceived = 0;
    std::vector<int> missing; // at most 64 numbers
    bool fileDone = false;
    int transportId = -1; // tells one file from the next
};

// The current file while it arrives.
struct Progress {
    // One entry per segment, 1 = received; up to the highest one heard as long as
    // the total is not known.
    std::vector<std::uint8_t> segments;
    // The file from its first byte up to the first gap. Empty with Reed-Solomon,
    // which spreads the bytes over the whole file, and once the file is complete.
    std::vector<std::uint8_t> start;
};

// What is missing of the current file, for asking the sender for it (dsp/hamdrm_bsr.h).
struct Gap {
    int transportId = 0;
    int segmentBytes = 0;
    int segmentsTotal = 0;
    std::string name;         // with ".rs1" ...; empty if it was not received
    std::vector<int> missing; // all, ascending; empty = nothing to ask for
    // Of the signal that brought it.
    char mode = 'A';
    double bandwidthKhz = 2.5;
    int qam = 4;
    bool highProtection = false;
};

// A name from the air is untrusted: no folders, no drive or stream (":"), no
// device name of Windows, no leading or trailing dots, printable ASCII only.
std::string safeFileName(const std::string& name);

class Receiver {
public:
    // Any rate from 8 kHz on whose ratio to 8 kHz is not too odd (48000, 44100,
    // 16000, 12000, 11025 ...); otherwise std::invalid_argument.
    explicit Receiver(double rateHz);
    ~Receiver();
    Receiver(const Receiver&) = delete;
    Receiver& operator=(const Receiver&) = delete;

    void feed(const float* samples, std::size_t count);
    // After tuning: forgets the signal, keeps files and received segments.
    void reset();
    Status status() const;
    Progress progress() const;
    Gap gap() const;
    // The same of all files among the last ones, the latest heard first; none of them empty.
    std::vector<Gap> gaps() const;
    // Called from feed() for every completed file.
    void onFile(std::function<void(const File&)> callback);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace styxmtr::dsp::hamdrm
