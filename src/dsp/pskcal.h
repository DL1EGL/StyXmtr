// The measuring signal of the TX offset calibration and the search for its echo.
//
// The signal is BPSK, spread with a 31-chip m-sequence at 1000 chips/s and
// shaped with a root raised cosine (roll-off 0.5). In the audio path it sits on
// a 1500 Hz subcarrier, so in USB it occupies 750 to 2250 Hz above the dial
// frequency. Spreading is the point: at the same transmit power the signal
// lies about 17 dB lower in the waterfall than a plain carrier, below the
// beacon and close to the noise, and correlating with the known code collects
// the energy again.
//
// One frame, period by period (one period = one pass of the code, 31 ms):
//   preamble   48 periods, all with the same sign
//   sync       13 periods, a negated Barker 13, differentially encoded
//   payload    80 periods, differentially encoded: callsign (10 characters of
//              6 bits), run number (4 bits), CRC-16/CCITT-FALSE over both
// Together 141 periods, 4.37 s.
//
// The search (findPskEcho) works on the received downlink, beacon-corrected and
// mixed so that the echo would sit at expectedHz without a transmit error:
//   1. coarse: per 31 ms block a circular correlation with the code for every
//      frequency hypothesis (half-bin steps of 16 Hz), magnitudes summed over
//      all blocks; segments of 2 kHz cover the search window.
//   2. symbols: despread period by period at the best code phase.
//   3. frame: differential decisions, the preamble and the sync word locate
//      the frame.
//   4. fine: the preamble despread is a plain carrier; its frequency is
//      measured over the whole preamble and over its four quarters.
//   5. payload: callsign, run number and CRC must match what was sent.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp {

namespace pskcal {

inline constexpr double kChipRateHz = 1'000.0;
inline constexpr int kCodeChips = 31;
inline constexpr double kPeriodS = kCodeChips / kChipRateHz;
inline constexpr double kSubcarrierHz = 1'500.0;
inline constexpr double kRolloff = 0.5;
inline constexpr int kPulseSpanChips = 8;
inline constexpr int kPreamblePeriods = 48;
inline constexpr int kSyncPeriods = 13;
inline constexpr int kCallsignChars = 10;
inline constexpr int kRunBits = 4;
inline constexpr int kPayloadBits = 6 * kCallsignChars + kRunBits + 16;
inline constexpr int kFramePeriods = kPreamblePeriods + kSyncPeriods + kPayloadBits;
// Occupied bandwidth (chip rate times 1 + roll-off).
inline constexpr double kOccupiedHz = kChipRateHz * (1.0 + kRolloff);

// The m-sequence, +1/-1.
const std::array<int, kCodeChips>& code();
// The sync word as differential values (+1 = same sign as the period before).
const std::array<int, kSyncPeriods>& syncPattern();

// Upper case, only characters of the 6-bit alphabet (A-Z, 0-9, '/', '-'),
// at most 10 characters. Everything else is dropped.
std::string normalizeCallsign(const std::string& callsign);
// 80 bits (0/1): callsign, run number (0-15), CRC.
std::vector<std::uint8_t> payloadBits(const std::string& callsign, int run);
struct Payload {
    std::string callsign;
    int run = 0;
};
// Nothing if the CRC does not match.
std::optional<Payload> parsePayload(const std::vector<std::uint8_t>& bits);
// The sign of every period of the frame (141 values).
std::vector<int> periodSigns(const std::string& callsign, int run);
// Root raised cosine at rateHz, kPulseSpanChips long, peak 1.
DVec pulse(double rateHz);
// The whole frame in the baseband at rateHz, before the subcarrier. The code of
// the first period starts kPulseSpanChips / 2 chips after the first sample.
DVec baseband(double rateHz, const std::string& callsign, int run);
// The same as audio on the subcarrier, peak 1.
FVec audio(double rateHz, const std::string& callsign, int run);
// Length of audio() in seconds.
double frameS();

} // namespace pskcal

struct PskEchoOptions {
    double expectedHz = 0.0;  // where the echo would sit without a transmit error
    double searchHz = 5'000.0; // searched this far on either side
    std::string callsign;     // what was sent
    int run = 0;
    // Reading someone else's frame (QTOC-Decode): any callsign and run, read
    // by CRC only (nothing to compare with), no check of the delay or the
    // drift.
    bool decode = false;
    // Where the frame started in the capture (s from the first sample) and how
    // late its echo may arrive after that.
    double txStartS = 0.0;
    double delayMinS = 0.1;
    double delayMaxS = 3.0;
    // Coarse correlation peak above the median. Low on purpose: preamble and
    // sync, then the comparison of the payload with what was sent, keep noise
    // and other stations out (tests/tst_txcal.cpp, weakEchoSweep).
    double minProminenceDb = 5.0;
    // The four quarters of the preamble may differ this much. A Pluto without
    // an external reference drifts by a few hertz while it warms up on
    // transmit (2.9 Hz seen at the station with a correct reading).
    double maxSpreadHz = 5.0;
};

struct PskEchoResult {
    bool found = false;
    std::string reason;       // empty if found
    double frequencyHz = 0.0; // measured, in the baseband of the capture
    double offsetHz = 0.0;    // frequencyHz - expectedHz: the transmit error
    double delayS = 0.0;      // from the start of transmitting to the start of the echo
    double prominenceDb = 0.0;
    double spreadHz = 0.0;
    std::vector<double> quarterHz;
    // Refused because the quarters lay further apart than this (the transmitter
    // wandered during the frame); 0 if not refused for that.
    double driftLimitHz = 0.0;
    double cn0DbHz = 0.0;     // carrier to noise density of the echo
    std::string callsign;     // as read from the echo
    int run = -1;
    // How many of the 80 payload bits agree with what was sent (best of the
    // coherent and the differential reading); -1 before the payload.
    int payloadMatches = -1;
    bool payloadByCrc = false; // read with a valid CRC, not only compared
};

PskEchoResult findPskEcho(const CVec& iq, double rateHz, const PskEchoOptions& options);

} // namespace styxmtr::dsp
