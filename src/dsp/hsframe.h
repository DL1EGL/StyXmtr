// Frames in the HSModem format (DJ0ABR), i.e. the multimedia beacon. Port of
// plutotrx/dsp/hsframe.py (the Python predecessor in the AdalmPluto project); the
// origin of the constants is documented there.
//
// A frame is 258 bytes (688 symbols 8APSK, 287 ms): 3-byte header 53 E1 A6,
// then 255 scrambled bytes: RS(255,223) over 221 bytes of data part + CRC-16.
// Data part: counter (low bits), status (type, position, counter high bits), 219 bytes payload.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp::hsframe {

inline constexpr int kFrameSymbols = 688;
inline constexpr int kFrameBytes = 258;
inline constexpr int kRsN = 255;
inline constexpr int kRsK = 223;
inline constexpr int kRsRoots = kRsN - kRsK;
inline constexpr int kRsFirstRoot = 120;
inline constexpr int kPayloadLen = 219;
inline constexpr int kCrcSpan = 221;

inline constexpr int kTypeBer = 1;
inline constexpr int kTypeImage = 2;
inline constexpr int kTypeText = 3;
inline constexpr int kTypeHtml = 4;
inline constexpr int kTypeBinary = 5;
inline constexpr int kTypeAudio = 6;
inline constexpr int kTypeStation = 7;
inline constexpr int kTypeExternal = 8;
bool isFileType(int type);

inline constexpr int kPosFirst = 0;
inline constexpr int kPosMiddle = 1;
inline constexpr int kPosLast = 2;
inline constexpr int kPosSingle = 3;

inline constexpr double kRingRadius = 1.06904495;
inline constexpr double kRingThreshold = 0.53452247;

using Bytes = std::vector<std::uint8_t>;

// The eight points (0 centre, 1..7 ring) as complex64, like POINTS.
const std::array<cf, 8>& points();
const std::vector<std::uint8_t>& headerPoints();

std::uint16_t crc16(const Bytes& data);
// Correct a 255-byte word; erasures are byte positions (0..254).
std::pair<std::optional<Bytes>, int> rsDecode(const Bytes& word, const std::vector<int>& erasures = {});
Bytes pointsToBytes(const std::vector<std::uint8_t>& pts);
// Rotate the ring by steps sevenths; the centre stays.
std::vector<std::uint8_t> rotate(const std::vector<std::uint8_t>& pts, int steps);

struct Frame {
    int symbol = 0; // position of the header in the block's symbol stream
    int frameType = 0;
    int position = 0;
    int counter = 0;
    Bytes payload;
    int corrected = 0;
    int erasures = 0;
};

// 688 point numbers (already rotated back) to a frame; with margins, further
// attempts with the least certain bytes as erasures.
std::optional<Frame> decodeFrame(const std::vector<std::uint8_t>& pts, const std::vector<double>* margins = nullptr);

} // namespace styxmtr::dsp::hsframe
