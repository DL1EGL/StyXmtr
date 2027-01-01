// The TCI protocol (Expert Electronics, version 2.1) as pure functions: command
// lines, the header of the binary frames, sample formats and the mode names. The
// server around it is in tci_server.h.
//
// Commands are ASCII, "name:arg1,arg2;", upper and lower case alike. Audio travels
// in binary frames: 16 little-endian 32-bit words, then the samples. The header
// counts samples over all channels, so a stereo frame of 2048 holds 1024 per side.
#pragma once

#include <array>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace styxmtr::app::tci {

struct Command {
    std::string name; // lower case
    std::vector<std::string> args;
};

std::string lower(std::string text);
// All commands of a message. Empty arguments are dropped, as the protocol says.
std::vector<Command> parseCommands(const std::string& text);
// "name:a,b;"
std::string command(const std::string& name, const std::vector<std::string>& args = {});

// true or 1, in any case; everything else is false.
bool parseBool(const std::string& text);
std::optional<std::int64_t> parseInteger(const std::string& text);
inline std::string boolText(bool on) {
    return on ? "true" : "false";
}

enum class Stream : std::uint32_t { Iq = 0, RxAudio = 1, TxAudio = 2, TxChrono = 3, LineOut = 4 };
enum class Format : std::uint32_t { Int16 = 0, Int24 = 1, Int32 = 2, Float32 = 3 };

std::string formatName(Format format);
std::optional<Format> formatFor(const std::string& name);
std::size_t bytesPerSample(Format format);

inline constexpr std::size_t kHeaderBytes = 64;

struct Header {
    std::uint32_t receiver = 0;
    std::uint32_t rateHz = 48'000;
    Format format = Format::Float32;
    std::uint32_t length = 0; // samples over all channels
    Stream type = Stream::RxAudio;
    std::uint32_t channels = 2;
    std::uint32_t count = 0;
};

std::string packHeader(const Header& header);
// Nothing if the frame is too short or names a format or stream that does not exist.
std::optional<Header> unpackHeader(const char* data, std::size_t size);

// A frame of receive audio: the mono samples on every channel, limited to -1..1.
std::string packAudio(Header header, const std::vector<float>& mono);
// A frame of I/Q: float, I and Q in turn; a signal above the centre turns forwards.
std::string packIq(Header header, const std::complex<float>* samples, std::size_t count);
// The first channel of a transmit frame as 16 bit. In the digital modes the second
// channel may carry the imaginary part, so it is never mixed in. `length` in the
// header counts, a longer frame is normal, a shorter one gives what is there. The
// samples are multiplied by `gain` and then limited to full scale.
std::vector<std::int16_t> unpackAudio(const Header& header, const char* data, std::size_t size, double gain = 1.0);

// The modes, in the order of MODULATIONS_LIST, and their names at the rigctld port.
const std::vector<std::pair<std::string, std::string>>& modes();
std::string modeName(const std::string& hamlibMode);
std::optional<std::string> hamlibMode(const std::string& modeName);

// What the clients see of the station.
struct Station {
    bool connected = false;
    std::int64_t hz = 0;
    std::int64_t centreHz = 0; // of the I/Q stream, 0 while none runs
    // The VFO that is not heard, channel 1; nothing: it cannot be set from outside.
    std::optional<std::int64_t> otherHz;
    std::string mode; // TCI name
    bool tx = false;
    bool txEnabled = false;
    bool split = false;
    bool rit = false;
    bool xit = false;
    int ritHz = 0;
    int xitHz = 0;
    int drive = -1; // percent, below 0: unknown
    std::int64_t txHz = 0; // on the scale of the VFO (QO-100: the downlink)
    bool tune = false;
    int tuneDrive = -1; // percent, below 0: unknown
    // Receiver; nothing: the rig does not say.
    std::optional<std::pair<int, int>> filterHz; // edges around the VFO
    std::optional<int> volumeDb;
    std::optional<bool> mute;
    std::optional<bool> nr;
    std::optional<bool> notch;
    std::optional<bool> squelch;
    std::optional<int> squelchDb;
    std::string agc; // TCI name
    std::optional<int> agcGainDb; // the RF gain, only with the AGC off
    bool operator==(const Station&) const = default;
};

// What the clients' meters show.
struct Meters {
    std::optional<double> rxDbm;
    bool tx = false;
    double micDb = -120.0;
    double txWatts = 0.0;
    bool operator==(const Meters&) const = default;
};

// VOLUME runs from -60 (silent) to 0 dB. 0 dB is 100 % on the AF slider, which goes
// further up: a program that sets full volume must not double it.
int volumeDb(double afPercent);
int afPercent(std::int64_t volumeDb);
// SQL_LEVEL runs from -140 to 0 dB; StyXmtr's 0 to 100 % spread over that range.
int squelchDb(double percent);
int squelchPercent(std::int64_t levelDb);
// AGC_MODE knows normal, fast and off; StyXmtr slow, fast and off.
std::string agcName(const std::string& rigMode);
std::optional<std::string> rigAgc(const std::string& name);
// AGC_GAIN runs from -20 to 120 dB; here it is the RF gain of 0 to 70 dB.
int rfGainDb(std::int64_t agcGainDb);
// The width that puts the outer edge where the client wants it: StyXmtr's filters keep
// their inner edge in SSB and their centre in the other modes. Nothing if it makes no sense.
std::optional<int> filterWidth(std::pair<int, int> now, std::int64_t lowHz, std::int64_t highHz);

// "rx_sensors:0,-71.5;rx_channel_sensors:0,0,-71.5;"
std::string rxSensors(double dbm);
// Microphone level, power as mean and peak, SWR. Only the peak is measured, it stands
// for both; the SWR is not measured and is 0.
std::string txSensors(const Meters& meters);

// The state as messages: the part that names the parameter -> the whole message.
// "vfo:0,0" -> "vfo:0,0,10489540000;". Two states compared key by key give what
// has to be announced.
std::map<std::string, std::string> stateMessages(const Station& station);
// The greeting: the initialization commands without READY.
// `iqRateHz`: IF_LIMITS are the edges of the I/Q section.
std::string ifLimits(int iqRateHz);
std::vector<std::string> greeting(const std::string& program, bool receiveOnly = false);

} // namespace styxmtr::app::tci
