// What the own data mode (dsp/datalink.h) puts on the air; shared by its transmitter
// and its receiver and not needed elsewhere.
//
// Signal: 2100 symbols/s, root raised cosine with roll-off 0.2, centre 1550 Hz (USB).
// A transmission is a row of blocks without gaps. One block, in symbols:
//
//     96  preamble, QPSK, known
//     64  mode, BPSK: Walsh function number stage * 2 + (1 if short), scrambled
//     then until the code word is through: 90 data, 10 pilots (QPSK, known)
//
// Random numbers: xorshift32 (13, 17, 5) from a seed; QPSK symbols take the two upper
// bits of each, the scramblers the uppermost.
//
// Code word: 16200 bits or 3240 (dsp/datalink_ldpc.h). Its bits are shuffled
// (Fisher-Yates from the end, partner = number modulo remaining) and go into the
// symbols in order, first bit = highest. Before the coding the data bits are
// scrambled. Bytes go highest bit first; bits that do not fill a byte are zero.
//
// Data of a block, numbers with the high byte first:
//
//     1  format, 0x10
//     4  id of the transfer: CRC-32 over all of it
//     3  bytes of the whole transfer
//     3  position of this piece in it
//     2  bytes of this piece
//     9  callsign, 12 characters of 6 bits: 0 = none, 1-26 A-Z, 27-36 0-9, 37 "/"
//     n  the piece, filled up with zeros
//     4  CRC-32 over everything before it
//
// The transfer: one byte with the length of the name, the name in ASCII, the file.
//
// A spare block (format 0x11) stands in for any one block that got lost. Instead of the
// position it has its number r = 0, 1 ..., and S bytes made from the whole transfer:
// cut into K symbols of S bytes, the last one filled up with zeros, it is the sum of all
// symbols i, each times 1 / ((255 - r) xor i) in GF(256), polynomial 0x11D. Any K of the
// symbols and spare blocks give the rest (Cauchy). K and the number of spare blocks are
// at most 256 together.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "dsp/datalink.h"
#include "dsp/datalink_ldpc.h"
#include "dsp/types.h"

namespace styxmtr::dsp::datalink {

inline constexpr int kSymbolRate = 2'100;
inline constexpr double kCentreHz = 1'550.0;
inline constexpr double kRollOff = 0.2;
inline constexpr int kPreamble = 96;
inline constexpr int kModeSymbols = 64;
inline constexpr int kHead = kPreamble + kModeSymbols;
inline constexpr int kDataRun = 90;
inline constexpr int kPilotRun = 10;
inline constexpr std::uint8_t kFormat = 0x10;
inline constexpr std::uint8_t kSpareFormat = 0x11;
inline constexpr int kSpareSum = 256; // symbols and spare blocks of a transfer, at most
inline constexpr int kBlockHeader = 22;
inline constexpr int kBlockCrc = 4;
inline constexpr std::size_t kCallMax = 12;

struct BlockFormat {
    Stage stage = Stage::Bpsk1_2;
    bool shortBlock = false;
    bool operator==(const BlockFormat&) const = default;

    int bitsPerSymbol() const;
    const Code& code() const;
    int dataSymbols() const { return code().n() / bitsPerSymbol(); }
    int symbols() const { return kHead + dataSymbols() / kDataRun * (kDataRun + kPilotRun); }
    int payloadBytes() const { return code().k() / 8; }
    int pieceBytes() const { return payloadBytes() - kBlockHeader - kBlockCrc; }
    int modeNumber() const { return int(stage) * 2 + (shortBlock ? 1 : 0); }
};
inline constexpr int kModeNumbers = kStages * 2;
BlockFormat blockFormat(int modeNumber);

// The points of a stage; the index is the bits of the symbol.
const CVec& constellation(int bitsPerSymbol);
const std::array<cf, kPreamble>& preamble();
// The mode symbols of a number.
std::array<cf, kModeSymbols> modeSymbols(int modeNumber);
// All pilots of the longest block, in order.
const CVec& pilots();
// Place in the code word -> place in the row of transmitted bits, for 16200 or 3240 bits.
const std::vector<std::uint16_t>& shuffle(int bits);

// The symbols of a block from its payload, and back from decoded data bits.
CVec blockSymbols(const BlockFormat& format, const std::vector<std::uint8_t>& payload);
CVec codedSymbols(const BlockFormat& format, const Code::Bits& scrambledData);
std::vector<std::uint8_t> payloadOf(const BlockFormat& format, const Code::Bits& scrambledData);

// Root raised cosine at t in symbols, energy 1 per symbol.
double pulse(double t);
inline constexpr int kPulseHalf = 12; // symbols to either side

struct Piece {
    std::uint32_t id = 0;
    int total = 0;
    int from = 0; // of a spare block: its number
    std::string callsign;
    std::vector<std::uint8_t> bytes;
    bool spare = false;
};
std::vector<std::uint8_t> writePiece(const BlockFormat& format, const Piece& piece);
// False if the check sum or a number is wrong.
bool readPiece(const std::vector<std::uint8_t>& payload, Piece& piece);

// How many symbols of `bytes` a transfer has.
constexpr int symbolCount(int total, int bytes) {
    return (total + bytes - 1) / bytes;
}
// The bytes of spare block `number`.
std::vector<std::uint8_t> spareBytes(const std::vector<std::uint8_t>& transfer, int bytes, int number);
struct Spare {
    int number = 0;
    std::vector<std::uint8_t> bytes;
};
// Puts the symbols `lost` (ascending) into the transfer, from as many spare blocks of the
// same length; all other symbols must be there.
void fillFromSpares(std::vector<std::uint8_t>& transfer, const std::vector<int>& lost,
                    const std::vector<const Spare*>& spares);

} // namespace styxmtr::dsp::datalink
