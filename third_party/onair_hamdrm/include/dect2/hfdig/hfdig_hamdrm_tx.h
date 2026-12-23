// HamDRM transmitter. StyXmtr: made from OnAir's test transmitter, see hfdig_hamdrm_tx.cpp.
#pragma once
#include <complex>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dect2 {

struct HamdrmTxFormat { int mode = 0, occ = 1, qam = 0, prot = 1; };   // mode 0 A, 1 B, 2 E; occ 1 2.5 kHz; qam 0 4, 1 16, 2 64; prot 0 high

int hamdrmTxSegmentBytes(const HamdrmTxFormat& format);
int hamdrmTxSegments(const HamdrmTxFormat& format, size_t bytes);
// frames of 400 ms; `only`: these body segments, empty = all
int hamdrmTxFrames(const HamdrmTxFormat& format, size_t bytes, size_t nameBytes, const std::vector<int>& only);
// QSSTV's and EasyPal's number for a file, from its name
uint16_t hamdrmTxTransportId(const std::string& name);
// the whole transmission at 12 kHz, analytic: the audio is the real part, the magnitude what a SSB transmitter puts out
std::vector<std::complex<float>> hamdrmTransmission(const HamdrmTxFormat& format, const std::string& name, const std::string& callsign, uint16_t transportId,
                                      const std::vector<uint8_t>& file, const std::vector<int>& only);
// the file as RS(255, dataBytes) with its extension inside, for the names .rs1 (224) .. .rs4 (128)
std::vector<uint8_t> hamdrmRsEncode(const std::vector<uint8_t>& file, const std::string& extension, int dataBytes);

} // namespace dect2
