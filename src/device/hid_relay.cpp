#include "device/hid_relay.h"

#include <chrono>
#include <cwchar>
#include <stdexcept>
#include <thread>

#include "device/backend.h"
#include "base/log.h"

#ifndef STYXMTR_NO_HIDAPI
#include <hidapi.h>
#endif

namespace styxmtr::device {

namespace {

constexpr std::uint8_t kCommandOn = 0xFF;
constexpr std::uint8_t kCommandOff = 0xFD;
constexpr std::size_t kStateByte = 7; // data byte with the relay bits

// "USBRelay2" -> 2; 0 if the name is not one of these boards.
int relaysOf(const wchar_t* product) {
    if (product == nullptr || std::wcsncmp(product, L"USBRelay", 8) != 0) {
        return 0;
    }
    const wchar_t digit = product[8];
    return digit >= L'1' && digit <= L'8' ? int(digit - L'0') : 0;
}

bool printableSerial(const std::vector<std::uint8_t>& report, std::size_t at) {
    if (report.size() < at + kStateByte + 1) {
        return false;
    }
    for (std::size_t i = 0; i < kHidRelaySerialLength; ++i) {
        const auto c = report[at + i];
        if (c < 0x21 || c > 0x7E) {
            return false;
        }
    }
    return true;
}

#ifndef STYXMTR_NO_HIDAPI
bool hidReady() {
    static const bool ready = hid_init() == 0; // hid_init may be called more than once
    return ready;
}

std::vector<std::uint8_t> featureReport(hid_device* device) {
    std::vector<std::uint8_t> buffer(kHidRelayReportSize, 0);
    buffer[0] = 0x01; // as usbrelay; the systems put the report ID or the data here
    const int read = hid_get_feature_report(device, buffer.data(), buffer.size());
    if (read <= 0) {
        return {};
    }
    buffer.resize(std::min<std::size_t>(std::size_t(read), buffer.size()));
    return buffer;
}
#endif

} // namespace

std::vector<std::uint8_t> hidRelayCommand(int channel, bool on) {
    if (channel < 1 || channel > kHidRelayChannelMax) {
        throw std::invalid_argument("Relais-Kanal " + std::to_string(channel) + " gibt es nicht, nur 1 bis " +
                                    std::to_string(kHidRelayChannelMax));
    }
    std::vector<std::uint8_t> out(kHidRelayReportSize, 0);
    out[1] = on ? kCommandOn : kCommandOff;
    out[2] = static_cast<std::uint8_t>(channel);
    return out;
}

std::optional<HidRelayState> parseHidRelayReport(const std::vector<std::uint8_t>& report) {
    for (const std::size_t at : {std::size_t{0}, std::size_t{1}}) {
        if (printableSerial(report, at)) {
            HidRelayState state;
            state.serial.assign(report.begin() + std::ptrdiff_t(at),
                                report.begin() + std::ptrdiff_t(at + kHidRelaySerialLength));
            state.relays = report[at + kStateByte];
            return state;
        }
    }
    return std::nullopt;
}

std::vector<HidRelayBoard> findHidRelays() {
    std::vector<HidRelayBoard> out;
#ifndef STYXMTR_NO_HIDAPI
    if (!hidReady()) {
        return out;
    }
    hid_device_info* list = hid_enumerate(kHidRelayVendor, kHidRelayProduct);
    for (hid_device_info* d = list; d != nullptr; d = d->next) {
        const int relays = relaysOf(d->product_string);
        if (relays == 0) {
            continue;
        }
        HidRelayBoard board;
        board.relays = relays;
        board.path = d->path != nullptr ? d->path : "";
        if (hid_device* device = hid_open_path(d->path)) {
            if (const auto state = parseHidRelayReport(featureReport(device))) {
                board.serial = state->serial;
            }
            hid_close(device);
        }
        out.push_back(board);
    }
    hid_free_enumeration(list);
#endif
    return out;
}

// -- the board ---------------------------------------------------------------

struct HidRelayPtt::Handle {
#ifndef STYXMTR_NO_HIDAPI
    hid_device* device = nullptr;
    ~Handle() {
        if (device != nullptr) {
            hid_close(device);
        }
    }
#endif
    std::string path;
    int relays = 0;
};

std::string HidRelayPtt::resolveBoard(const std::string& wanted) {
    const auto found = findHidRelays();
    if (found.empty()) {
#ifdef STYXMTR_NO_HIDAPI
        throw DeviceError("USB-Relais (TINY45): ohne hidapi gebaut (libudev-dev fehlte)");
#else
        throw DeviceError("kein USB-Relais (TINY45) gefunden");
#endif
    }
    if (!wanted.empty() && wanted != kRelayAuto) {
        for (const auto& board : found) {
            if (board.serial == wanted) {
                return board.serial;
            }
        }
        throw DeviceError("USB-Relais (TINY45) " + wanted + " nicht gefunden");
    }
    if (found.size() > 1) {
        std::string list;
        for (const auto& board : found) {
            list += (list.empty() ? "" : ", ") + (board.serial.empty() ? std::string("?") : board.serial);
        }
        throw DeviceError("mehrere USB-Relais (TINY45) (" + list + "), bitte eines wählen");
    }
    return found.front().serial;
}

HidRelayPtt::HidRelayPtt(HidRelayOptions options) : options_(std::move(options)) {
    hidRelayCommand(options_.channel, false); // checks the channel
    if (options_.send) {
        resolved_ = "Test";
        send(hidRelayCommand(options_.channel, false));
        return;
    }
    // Try right away and bring it to idle; if the board is missing, report only when keying.
    try {
        ensureOpen();
        send(hidRelayCommand(options_.channel, false));
    } catch (const std::exception& error) {
        handle_.reset();
        log::warning(log::kRig,
                     std::string("PTT über USB-Relais (TINY45): ") + error.what() + " - neuer Versuch beim Tasten");
    }
}

HidRelayPtt::~HidRelayPtt() {
    close();
}

void HidRelayPtt::ensureOpen() {
    if (handle_ || options_.send) {
        return;
    }
#ifdef STYXMTR_NO_HIDAPI
    throw DeviceError("USB-Relais (TINY45): ohne hidapi gebaut (libudev-dev fehlte)");
#else
    const std::string serial = resolveBoard(options_.board);
    HidRelayBoard chosen;
    for (const auto& board : findHidRelays()) {
        if (board.serial == serial) {
            chosen = board;
            break;
        }
    }
    if (chosen.path.empty()) {
        throw DeviceError("USB-Relais (TINY45) " + serial + " nicht mehr da");
    }
    if (options_.channel > chosen.relays) {
        throw DeviceError("USB-Relais (TINY45) " + serial + " hat nur " + std::to_string(chosen.relays) + " Relais, Kanal " + std::to_string(options_.channel) +
                          " gibt es dort nicht");
    }
    auto handle = std::make_unique<Handle>();
    handle->device = hid_open_path(chosen.path.c_str());
    if (handle->device == nullptr) {
#ifdef __linux__
        throw DeviceError("USB-Relais (TINY45) " + serial +
                          " lässt sich nicht öffnen (Linux: Rechte auf /dev/hidraw*, install.sh legt die udev-Regel an)");
#else
        throw DeviceError("USB-Relais (TINY45) " + serial + " lässt sich nicht öffnen (von einem anderen Programm belegt?)");
#endif
    }
    handle->path = chosen.path;
    handle->relays = chosen.relays;
    handle_ = std::move(handle);
    resolved_ = serial;
    log::info(log::kRig, "PTT über USB-Relais (TINY45) " + resolved_ + ", Kanal " + std::to_string(options_.channel));
#endif
}

void HidRelayPtt::send(const std::vector<std::uint8_t>& command) {
    if (options_.send) {
        options_.send(command);
        return;
    }
#ifdef STYXMTR_NO_HIDAPI
    throw DeviceError("USB-Relais (TINY45): ohne hidapi gebaut");
#else
    if (!handle_) {
        throw DeviceError("USB-Relais (TINY45) nicht offen");
    }
    // As a feature report (like the manufacturer's Windows library); if the system
    // refuses, as an output report (like usbrelay on Linux).
    if (hid_send_feature_report(handle_->device, command.data(), command.size()) < 0 &&
        hid_write(handle_->device, command.data(), command.size()) < 0) {
        handle_.reset(); // unplugged? Reopen next time
        throw DeviceError("USB-Relais (TINY45) " + resolved_ + ": Schalten gescheitert (abgezogen?)");
    }
#endif
}

std::optional<HidRelayState> HidRelayPtt::readState() {
    if (options_.state) {
        return parseHidRelayReport(options_.state());
    }
#ifdef STYXMTR_NO_HIDAPI
    return std::nullopt;
#else
    if (!handle_) {
        return std::nullopt;
    }
    return parseHidRelayReport(featureReport(handle_->device));
#endif
}

void HidRelayPtt::set(bool keyed) {
    if (closed_) {
        throw DeviceError("schon geschlossen");
    }
    ensureOpen();
    send(hidRelayCommand(options_.channel, keyed));
    if (keyed && options_.settleS > 0.0) {
        std::this_thread::sleep_for(std::chrono::duration<double>(options_.settleS));
    }
    // Read back: the board says whether the relay pulled in. Unreadable: no check
    // (as with the CH340); a different answer: not keyed, so no power follows.
    if (const auto at = keyedAtDevice(); at && *at != keyed) {
        throw DeviceError("USB-Relais (TINY45) " + resolved_ + " meldet Kanal " + std::to_string(options_.channel) +
                          (keyed ? " nicht angezogen" : " noch angezogen"));
    }
}

std::optional<bool> HidRelayPtt::keyedAtDevice() {
    const auto state = readState();
    if (!state) {
        return std::nullopt;
    }
    return (state->relays >> (options_.channel - 1) & 1) != 0;
}

std::string HidRelayPtt::describe() const {
    const std::string where = resolved_.empty() ? options_.board : resolved_;
    return "USB-Relais (TINY45) " + where + " Kanal " + std::to_string(options_.channel);
}

void HidRelayPtt::close() {
    if (closed_) {
        return;
    }
    closed_ = true;
    try {
        if (handle_ || options_.send) {
            send(hidRelayCommand(options_.channel, false));
        }
    } catch (const std::exception& error) {
        log::error(log::kRig, std::string("USB-Relais (TINY45) beim Schliessen nicht gelöst: ") + error.what());
    }
    handle_.reset();
}

} // namespace styxmtr::device
