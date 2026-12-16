#include "device/iio_backend.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include "core/exe_dir.h"
#include "core/pluto_uri.h"
#include "base/log.h"

namespace styxmtr::device {

// The C interface of libiio 0.x, as far as it is needed. The pointers to
// context, device, channel and buffer are opaque to us.
struct IioApi {
    void* (*create_context_from_uri)(const char*);
    void (*context_destroy)(void*);
    int (*context_set_timeout)(void*, unsigned int);
    unsigned int (*context_get_attrs_count)(const void*);
    int (*context_get_attr)(const void*, unsigned int, const char**, const char**);
    unsigned int (*context_get_devices_count)(const void*);
    void* (*context_get_device)(const void*, unsigned int);
    void* (*context_find_device)(const void*, const char*);
    const char* (*device_get_name)(const void*);
    const char* (*device_get_id)(const void*);
    void* (*device_find_channel)(const void*, const char*, bool);
    long (*device_attr_read)(const void*, const char*, char*, size_t);
    long (*device_attr_write)(const void*, const char*, const char*);
    long (*device_debug_attr_read)(const void*, const char*, char*, size_t);
    long (*device_debug_attr_write)(const void*, const char*, const char*);
    long (*channel_attr_read)(const void*, const char*, char*, size_t);
    long (*channel_attr_write)(const void*, const char*, const char*);
    void (*channel_enable)(void*);
    void (*channel_disable)(void*);
    int (*device_set_kernel_buffers_count)(const void*, unsigned int);
    void* (*device_create_buffer)(const void*, size_t, bool);
    long (*buffer_refill)(void*);
    long (*buffer_push)(void*);
    void* (*buffer_start)(const void*);
    void* (*buffer_end)(const void*);
    long (*buffer_step)(const void*);
    void (*buffer_cancel)(void*);
    void (*buffer_destroy)(void*);
    void (*strerror_)(int, char*, size_t);
    void (*library_get_version)(unsigned int*, unsigned int*, char*);
    // Optional: register access for the underflow bit of the TX core.
    int (*device_reg_read)(void*, std::uint32_t, std::uint32_t*) = nullptr;
    int (*device_reg_write)(void*, std::uint32_t, std::uint32_t) = nullptr;
    // Optional: the device scan for the error report.
    void* (*create_scan_context)(const char*, unsigned int) = nullptr;
    void (*scan_context_destroy)(void*) = nullptr;
    long (*scan_context_get_info_list)(void*, void***) = nullptr;
    void (*context_info_list_free)(void**) = nullptr;
    const char* (*context_info_get_description)(const void*) = nullptr;
    const char* (*context_info_get_uri)(const void*) = nullptr;
    // Optional: walking all attributes, for the device state in the error report.
    unsigned int (*device_get_attrs_count)(const void*) = nullptr;
    const char* (*device_get_attr)(const void*, unsigned int) = nullptr;
    unsigned int (*device_get_debug_attrs_count)(const void*) = nullptr;
    const char* (*device_get_debug_attr)(const void*, unsigned int) = nullptr;
    unsigned int (*device_get_channels_count)(const void*) = nullptr;
    void* (*device_get_channel)(const void*, unsigned int) = nullptr;
    const char* (*channel_get_id)(const void*) = nullptr;
    const char* (*channel_get_name)(const void*) = nullptr;
    bool (*channel_is_output)(const void*) = nullptr;
    unsigned int (*channel_get_attrs_count)(const void*) = nullptr;
    const char* (*channel_get_attr)(const void*, unsigned int) = nullptr;
};

namespace {

#ifdef _WIN32
using Handle = HMODULE;
Handle openLibrary(const std::string& dir) {
    if (!dir.empty()) {
        const std::wstring wide(dir.begin(), dir.end());
        SetDllDirectoryW(wide.c_str());
    }
    return LoadLibraryA("libiio.dll");
}
void* symbol(Handle handle, const char* name) {
    return reinterpret_cast<void*>(GetProcAddress(handle, name));
}
#else
using Handle = void*;
Handle openLibrary(const std::string& dir) {
#ifdef __APPLE__
    // Without a folder, first the framework in the .app bundle, then the one from
    // Analog Devices under /Library/Frameworks (as LogRunner ships it).
    if (dir.empty()) {
        const std::filesystem::path here = core::exeDir();
        for (const std::filesystem::path& candidate :
             {here.parent_path() / "Frameworks" / "iio.framework" / "iio",
              std::filesystem::path("/Library/Frameworks/iio.framework/iio")}) {
            if (!here.empty() || candidate.is_absolute()) {
                if (Handle handle = dlopen(candidate.string().c_str(), RTLD_NOW)) {
                    return handle;
                }
            }
        }
    }
    const char* names[] = {"libiio.dylib", "libiio.0.dylib", "iio.framework/iio"};
#else
    const char* names[] = {"libiio.so.0", "libiio.so", nullptr};
#endif
    for (const char* name : names) {
        if (name == nullptr) {
            continue;
        }
        const std::string path = dir.empty() ? name : dir + "/" + name;
        if (Handle handle = dlopen(path.c_str(), RTLD_NOW)) {
            return handle;
        }
    }
    return nullptr;
}
void* symbol(Handle handle, const char* name) {
    return dlsym(handle, name);
}
#endif

template <typename T>
void bind(Handle handle, T& target, const char* name, std::string& missing) {
    void* found = symbol(handle, name);
    if (found == nullptr) {
        missing += (missing.empty() ? "" : ", ") + std::string(name);
    }
    target = reinterpret_cast<T>(found);
}

// On Windows and on the Mac, libiio ships with StyXmtr; if it is missing
// there, the installation is incomplete.
const char* const kInstallHint =
#if defined(_WIN32) || defined(__APPLE__)
    "Sie gehört zu StyXmtr: StyXmtr neu installieren, oder den Ordner einer "
    "libiio 0.x mit PLUTOTRX_LIBIIO_DIR nennen.";
#else
    "libiio 0.x installieren (apt install libiio0) oder den Ordner mit PLUTOTRX_LIBIIO_DIR nennen.";
#endif

// Load once per run; the result (or the reason for failure) is kept.
const IioApi* api(const std::string& dirHint, std::string* why) {
    static std::mutex mutex;
    static std::unique_ptr<IioApi> loaded;
    static std::string failure;
    std::lock_guard lock(mutex);
    if (loaded) {
        return loaded.get();
    }
    std::string dir = dirHint;
    if (dir.empty()) {
        if (const char* env = std::getenv("PLUTOTRX_LIBIIO_DIR")) {
            dir = env;
        }
    }
    Handle handle = openLibrary(dir);
    if (handle == nullptr) {
        failure = std::string("libiio nicht gefunden. ") + kInstallHint;
        if (why) {
            *why = failure;
        }
        return nullptr;
    }
    auto table = std::make_unique<IioApi>();
    std::string missing;
    bind(handle, table->create_context_from_uri, "iio_create_context_from_uri", missing);
    bind(handle, table->context_destroy, "iio_context_destroy", missing);
    bind(handle, table->context_set_timeout, "iio_context_set_timeout", missing);
    bind(handle, table->context_get_attrs_count, "iio_context_get_attrs_count", missing);
    bind(handle, table->context_get_attr, "iio_context_get_attr", missing);
    bind(handle, table->context_get_devices_count, "iio_context_get_devices_count", missing);
    bind(handle, table->context_get_device, "iio_context_get_device", missing);
    bind(handle, table->context_find_device, "iio_context_find_device", missing);
    bind(handle, table->device_get_name, "iio_device_get_name", missing);
    bind(handle, table->device_get_id, "iio_device_get_id", missing);
    bind(handle, table->device_find_channel, "iio_device_find_channel", missing);
    bind(handle, table->device_attr_read, "iio_device_attr_read", missing);
    bind(handle, table->device_attr_write, "iio_device_attr_write", missing);
    bind(handle, table->device_debug_attr_read, "iio_device_debug_attr_read", missing);
    bind(handle, table->device_debug_attr_write, "iio_device_debug_attr_write", missing);
    bind(handle, table->channel_attr_read, "iio_channel_attr_read", missing);
    bind(handle, table->channel_attr_write, "iio_channel_attr_write", missing);
    bind(handle, table->channel_enable, "iio_channel_enable", missing);
    bind(handle, table->channel_disable, "iio_channel_disable", missing);
    bind(handle, table->device_set_kernel_buffers_count, "iio_device_set_kernel_buffers_count", missing);
    bind(handle, table->device_create_buffer, "iio_device_create_buffer", missing);
    bind(handle, table->buffer_refill, "iio_buffer_refill", missing);
    bind(handle, table->buffer_push, "iio_buffer_push", missing);
    bind(handle, table->buffer_start, "iio_buffer_start", missing);
    bind(handle, table->buffer_end, "iio_buffer_end", missing);
    bind(handle, table->buffer_step, "iio_buffer_step", missing);
    bind(handle, table->buffer_cancel, "iio_buffer_cancel", missing);
    bind(handle, table->buffer_destroy, "iio_buffer_destroy", missing);
    bind(handle, table->strerror_, "iio_strerror", missing);
    bind(handle, table->library_get_version, "iio_library_get_version", missing);
    if (!missing.empty()) {
        // libiio 1.x has a different interface (and does not match iiod 0.25).
        failure = "libiio ist da, aber nicht in der 0.x-Reihe (es fehlen: " + missing + "). " + kInstallHint;
        if (why) {
            *why = failure;
        }
        return nullptr;
    }
    {
        std::string optional;
        bind(handle, table->device_reg_read, "iio_device_reg_read", optional);
        bind(handle, table->device_reg_write, "iio_device_reg_write", optional);
        bind(handle, table->create_scan_context, "iio_create_scan_context", optional);
        bind(handle, table->scan_context_destroy, "iio_scan_context_destroy", optional);
        bind(handle, table->scan_context_get_info_list, "iio_scan_context_get_info_list", optional);
        bind(handle, table->context_info_list_free, "iio_context_info_list_free", optional);
        bind(handle, table->context_info_get_description, "iio_context_info_get_description", optional);
        bind(handle, table->context_info_get_uri, "iio_context_info_get_uri", optional);
        bind(handle, table->device_get_attrs_count, "iio_device_get_attrs_count", optional);
        bind(handle, table->device_get_attr, "iio_device_get_attr", optional);
        bind(handle, table->device_get_debug_attrs_count, "iio_device_get_debug_attrs_count", optional);
        bind(handle, table->device_get_debug_attr, "iio_device_get_debug_attr", optional);
        bind(handle, table->device_get_channels_count, "iio_device_get_channels_count", optional);
        bind(handle, table->device_get_channel, "iio_device_get_channel", optional);
        bind(handle, table->channel_get_id, "iio_channel_get_id", optional);
        bind(handle, table->channel_get_name, "iio_channel_get_name", optional);
        bind(handle, table->channel_is_output, "iio_channel_is_output", optional);
        bind(handle, table->channel_get_attrs_count, "iio_channel_get_attrs_count", optional);
        bind(handle, table->channel_get_attr, "iio_channel_get_attr", optional);
    }
    loaded = std::move(table);
    return loaded.get();
}

std::string redact(const std::string& uri) {
    return uri.rfind("ip:", 0) == 0 ? "ip:<adresse>" : uri;
}

// The schemes libiio 0.x knows, plus our own fakes.
} // namespace

std::string IioBackend::libraryVersion(const std::string& libiioDir) {
    std::string why;
    const IioApi* table = api(libiioDir, &why);
    if (table == nullptr) {
        return why;
    }
    unsigned int major = 0;
    unsigned int minor = 0;
    char tag[8] = {};
    table->library_get_version(&major, &minor, tag);
    return std::to_string(major) + "." + std::to_string(minor) + " (" + std::string(tag, strnlen(tag, 8)) + ")";
}

std::vector<std::pair<std::string, std::string>> IioBackend::scan(const std::string& backends,
                                                                  const std::string& libiioDir) {
    std::string why;
    const IioApi* table = api(libiioDir, &why);
    if (table == nullptr) {
        throw DeviceError(why);
    }
    if (table->create_scan_context == nullptr || table->scan_context_get_info_list == nullptr ||
        table->context_info_get_uri == nullptr) {
        throw DeviceError("Diese libiio kann nicht nach Geräten suchen.");
    }
    errno = 0;
    void* context = table->create_scan_context(backends.empty() ? nullptr : backends.c_str(), 0);
    if (context == nullptr) {
        char text[256] = {};
        table->strerror_(errno != 0 ? errno : EIO, text, sizeof text);
        throw DeviceError(std::string("Gerätesuche nicht möglich: ") + text);
    }
    void** list = nullptr;
    const long count = table->scan_context_get_info_list(context, &list);
    std::vector<std::pair<std::string, std::string>> found;
    if (count < 0) {
        char text[256] = {};
        table->strerror_(static_cast<int>(-count), text, sizeof text);
        table->scan_context_destroy(context);
        throw DeviceError(std::string("Gerätesuche gescheitert: ") + text);
    }
    for (long i = 0; i < count; ++i) {
        const char* uri = table->context_info_get_uri(list[i]);
        const char* text = table->context_info_get_description != nullptr ? table->context_info_get_description(list[i])
                                                                          : nullptr;
        found.emplace_back(uri != nullptr ? uri : "", text != nullptr ? text : "");
    }
    if (list != nullptr && table->context_info_list_free != nullptr) {
        table->context_info_list_free(list);
    }
    table->scan_context_destroy(context);
    return found;
}

std::string IioBackend::normalizeUri(const std::string& uri) {
    return core::normalizePlutoUri(uri);
}

std::string IioBackend::openFailureText(const std::string& uri, int error, const std::string& libiioText) {
    const std::string head = "Pluto unter " + redact(uri) + " nicht erreichbar: ";
    if (error != ENOSYS) {
        return head + libiioText;
    }
    // With libiio 0.x, ENOSYS means: no backend for this scheme. The network
    // and the Pluto were never queried in that case (user reports).
    const std::size_t colon = uri.find(':');
    const std::string scheme = colon == std::string::npos ? uri : uri.substr(0, colon + 1);
    return head + "Die geladene libiio kennt das Verfahren \"" + scheme + "\" nicht (" + libiioText +
           "). Netz und Pluto sind dabei noch gar nicht gefragt worden. Meist liegt eine "
           "fremde libiio ohne Netzunterstützung im Weg, etwa von einem anderen SDR-Programm. " +
           kInstallHint;
}

std::unique_ptr<IioBackend> IioBackend::open(const std::string& rawUri, double timeoutS, const std::string& libiioDir) {
    const std::string uri = normalizeUri(rawUri);
    if (uri.empty()) {
        throw DeviceError("Keine Geräteadresse. Im Koffer hängt der Pluto am Ethernet mit fester IP: "
                          "'ip:<adresse>' in die Konfiguration eintragen.");
    }
    std::string why;
    const IioApi* table = api(libiioDir, &why);
    if (table == nullptr) {
        throw DeviceError(why);
    }
    errno = 0;
    void* context = table->create_context_from_uri(uri.c_str());
    if (context == nullptr) {
        const int error = errno != 0 ? errno : EIO;
        char text[256] = {};
        table->strerror_(error, text, sizeof text);
        throw DeviceError(openFailureText(uri, error, text));
    }
    table->context_set_timeout(context, static_cast<unsigned int>(timeoutS * 1000.0));
    std::unique_ptr<IioBackend> backend(new IioBackend(table, context, uri));
    std::string attrs;
    for (const auto& [key, value] : backend->contextAttrs()) {
        attrs += (attrs.empty() ? "" : ", ") + key + "=" + value;
    }
    log::info(log::kRig, "verbunden: " + attrs);
    return backend;
}

IioBackend::IioBackend(const IioApi* api, void* context, std::string uri)
    : api_(api), context_(context), redactedUri_(redact(uri)), network_(uri.rfind("ip:", 0) == 0) {}

IioBackend::~IioBackend() {
    close();
}

std::string IioBackend::errorText(long code) const {
    char text[256] = {};
    api_->strerror_(static_cast<int>(code < 0 ? -code : code), text, sizeof text);
    return text;
}

void* IioBackend::device(const std::string& name) {
    if (context_ == nullptr) {
        throw DeviceError("Gerät ist geschlossen");
    }
    void* found = api_->context_find_device(context_, name.c_str());
    if (found == nullptr) {
        std::string known;
        for (const std::string& device : listDevices()) {
            known += (known.empty() ? "" : ", ") + device;
        }
        throw DeviceError("Device '" + name + "' nicht gefunden. Vorhanden: " + known);
    }
    return found;
}

void* IioBackend::channel(const std::string& deviceName, const std::string& name, bool output) {
    void* found = api_->device_find_channel(device(deviceName), name.c_str(), output);
    if (found == nullptr) {
        throw DeviceError("Kanal '" + name + "' (" + (output ? "out" : "in") + ") in '" + deviceName +
                          "' nicht gefunden");
    }
    return found;
}

std::vector<std::pair<std::string, std::string>> IioBackend::contextAttrs() {
    std::vector<std::pair<std::string, std::string>> out;
    const unsigned int count = api_->context_get_attrs_count(context_);
    for (unsigned int i = 0; i < count; ++i) {
        const char* name = nullptr;
        const char* value = nullptr;
        if (api_->context_get_attr(context_, i, &name, &value) == 0 && name != nullptr) {
            out.emplace_back(name, value != nullptr ? value : "");
        }
    }
    return out;
}

std::vector<std::string> IioBackend::listDevices() {
    std::vector<std::string> out;
    const unsigned int count = api_->context_get_devices_count(context_);
    for (unsigned int i = 0; i < count; ++i) {
        const void* dev = api_->context_get_device(context_, i);
        const char* name = api_->device_get_name(dev);
        out.emplace_back(name != nullptr ? name : api_->device_get_id(dev));
    }
    return out;
}

std::string IioBackend::readAttr(const std::string& deviceName, const std::string& attr, const std::string& channelName,
                                 bool output) {
    std::vector<char> buffer(16384);
    long got = 0;
    if (channelName.empty()) {
        got = api_->device_attr_read(device(deviceName), attr.c_str(), buffer.data(), buffer.size());
    } else {
        got = api_->channel_attr_read(channel(deviceName, channelName, output), attr.c_str(), buffer.data(),
                                      buffer.size());
    }
    if (got < 0) {
        const std::string where = channelName.empty() ? deviceName : deviceName + "/" + channelName;
        throw DeviceError(where + "/" + attr + " nicht lesbar: " + errorText(got));
    }
    return std::string(buffer.data(), strnlen(buffer.data(), buffer.size()));
}

void IioBackend::writeAttr(const std::string& deviceName, const std::string& attr, const std::string& value,
                           const std::string& channelName, bool output) {
    long got = 0;
    if (channelName.empty()) {
        got = api_->device_attr_write(device(deviceName), attr.c_str(), value.c_str());
    } else {
        got = api_->channel_attr_write(channel(deviceName, channelName, output), attr.c_str(), value.c_str());
    }
    if (got < 0) {
        throw DeviceError(deviceName + "/" + attr + " = '" + value.substr(0, 60) + "' abgelehnt: " + errorText(got));
    }
}

std::string IioBackend::readDebugAttr(const std::string& deviceName, const std::string& attr) {
    std::vector<char> buffer(4096);
    const long got = api_->device_debug_attr_read(device(deviceName), attr.c_str(), buffer.data(), buffer.size());
    if (got < 0) {
        throw DeviceError(deviceName + " Debug-Attribut '" + attr + "' nicht lesbar: " + errorText(got));
    }
    return std::string(buffer.data(), strnlen(buffer.data(), buffer.size()));
}

void IioBackend::writeDebugAttr(const std::string& deviceName, const std::string& attr, const std::string& value) {
    const long got = api_->device_debug_attr_write(device(deviceName), attr.c_str(), value.c_str());
    if (got < 0) {
        throw DeviceError(deviceName + " Debug-Attribut '" + attr + "' = '" + value + "' abgelehnt: " + errorText(got));
    }
}

std::string IioBackend::reportValue(const std::string& raw) {
    constexpr std::size_t kMaxChars = 200;
    std::string text = raw;
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.pop_back();
    }
    // Tables (gain table, FIR coefficients, calibration data) span many lines;
    // their first line names them, the rest would bury the values that matter.
    const std::size_t newline = text.find('\n');
    std::string suffix;
    if (newline != std::string::npos) {
        const auto lines = static_cast<long>(std::count(text.begin(), text.end(), '\n')) + 1;
        text.resize(newline);
        suffix = " (" + std::to_string(lines) + " Zeilen)";
    }
    if (text.size() > kMaxChars) {
        suffix = " (" + std::to_string(text.size()) + " Zeichen)" + suffix;
        text.resize(kMaxChars);
        text += "…";
    }
    return text + suffix;
}

std::vector<std::string> IioBackend::stateLines() {
    std::vector<std::string> out;
    if (context_ == nullptr) {
        return out;
    }
    if (api_->device_get_attrs_count == nullptr || api_->device_get_attr == nullptr ||
        api_->device_get_channels_count == nullptr || api_->device_get_channel == nullptr ||
        api_->channel_get_id == nullptr || api_->channel_is_output == nullptr ||
        api_->channel_get_attrs_count == nullptr || api_->channel_get_attr == nullptr) {
        out.emplace_back("Diese libiio kann die Attribute nicht aufzählen.");
        return out;
    }
    std::vector<char> buffer(16384);
    const auto value = [&](long got) {
        return got < 0 ? "nicht lesbar (" + errorText(got) + ")"
                       : reportValue(std::string(buffer.data(), strnlen(buffer.data(), buffer.size())));
    };
    const unsigned int devices = api_->context_get_devices_count(context_);
    for (unsigned int d = 0; d < devices; ++d) {
        const void* dev = api_->context_get_device(context_, d);
        const char* rawName = api_->device_get_name(dev);
        const std::string name = rawName != nullptr ? rawName : api_->device_get_id(dev);
        for (unsigned int a = 0; a < api_->device_get_attrs_count(dev); ++a) {
            const char* attr = api_->device_get_attr(dev, a);
            out.push_back(name + ": " + attr + " = " +
                          value(api_->device_attr_read(dev, attr, buffer.data(), buffer.size())));
        }
        for (unsigned int c = 0; c < api_->device_get_channels_count(dev); ++c) {
            const void* chn = api_->device_get_channel(dev, c);
            const char* label = api_->channel_get_name != nullptr ? api_->channel_get_name(chn) : nullptr;
            const std::string where = name + "/" + api_->channel_get_id(chn) + " (" +
                                      (label != nullptr ? std::string(label) + ", " : std::string()) +
                                      (api_->channel_is_output(chn) ? "out" : "in") + ")";
            for (unsigned int a = 0; a < api_->channel_get_attrs_count(chn); ++a) {
                const char* attr = api_->channel_get_attr(chn, a);
                out.push_back(where + ": " + attr + " = " +
                              value(api_->channel_attr_read(chn, attr, buffer.data(), buffer.size())));
            }
        }
        // The debug attributes of the transceiver hold its device-tree setup
        // (chip mode, 2r2t, ports). direct_reg_access only echoes the last
        // register asked for; the registers follow below instead.
        if (name == kPhy && api_->device_get_debug_attrs_count != nullptr && api_->device_get_debug_attr != nullptr) {
            for (unsigned int a = 0; a < api_->device_get_debug_attrs_count(dev); ++a) {
                const char* attr = api_->device_get_debug_attr(dev, a);
                if (std::string_view(attr) == "direct_reg_access") {
                    continue;
                }
                out.push_back(name + " (debug): " + attr + " = " +
                              value(api_->device_debug_attr_read(dev, attr, buffer.data(), buffer.size())));
            }
        }
    }
    // Channel enables (0x002 TX, 0x003 RX), GPO (0x027), TX attenuation
    // (0x073-0x076), synthesizer lock and calibration (RX 0x244/0x247, TX 0x284/0x287).
    // Reading one register writes its address to direct_reg_access first; a
    // program connected at the same time only reads registers while connecting.
    const auto hex = [](int number, std::size_t width) {
        char digits[16] = {};
        const auto end = std::to_chars(digits, digits + sizeof digits, number, 16).ptr;
        std::string text(digits, end);
        return "0x" + std::string(text.size() < width ? width - text.size() : 0, '0') + text;
    };
    for (const int address : {0x002, 0x003, 0x027, 0x057, 0x073, 0x074, 0x075, 0x076, 0x244, 0x247, 0x284, 0x287}) {
        const std::string label = hex(address, 3);
        try {
            out.push_back(kPhy + " Register " + label + " = " + hex(readRegister(address), 2));
        } catch (const DeviceError& error) {
            out.push_back(kPhy + " Register " + label + " nicht lesbar: " + error.what());
        }
    }
    return out;
}

void IioBackend::startRx(const StreamPlan& plan) {
    if (rxBuffer_ != nullptr) {
        throw DeviceError("RX läuft schon");
    }
    setLoHz(plan.loHz, false);
    prepareRate(plan.sampleRateHz);
    const double got = setSampleRateHz(plan.sampleRateHz, false);
    if (std::abs(got - plan.sampleRateHz) > 1.0) {
        log::warning(log::kRig,
                     "RX-Rate: " + fixed(plan.sampleRateHz, 0) + " Hz gewünscht, " + fixed(got, 0) + " Hz eingerastet");
    }
    writeAttr(kPhy, "rf_bandwidth", std::to_string(static_cast<long long>(plan.bandwidthHz)), kRfChannel, false);
    // Gain and AGC exist per receive channel (voltage0 = RX1,
    // voltage1 = RX2); rate, bandwidth and FIR apply to the whole chip.
    if (plan.rxPort != 0 && plan.rxPort != 1) {
        throw DeviceError("RX-Kanal " + std::to_string(plan.rxPort) + " gibt es nicht (0 = RX1, 1 = RX2)");
    }
    if (plan.rxPort == 1 && !hasRx2()) {
        throw DeviceError("RX2 fehlt: Die Firmware des Pluto steht nicht auf 2r2t "
                          "(fw_setenv mode 2r2t, dann Neustart)");
    }
    const std::string gainChannel = "voltage" + std::to_string(plan.rxPort);
    if (plan.rxPort != 0) {
        // The tracking is configured on RX1 by the startup (startup.cpp).
        copyRxChannelState(kRfChannel, gainChannel);
    }
    writeAttr(kPhy, "gain_control_mode", plan.gainMode, gainChannel, false);
    if (plan.gainMode == "manual") {
        writeAttr(kPhy, "hardwaregain", fixed(plan.gainDb, 2), gainChannel, false);
    }
    void* dev = device(kRxDev);
    selectRxChannels(plan.rxPort);
    rxPort_ = plan.rxPort;
    errno = 0;
    void* buffer = api_->device_create_buffer(dev, static_cast<size_t>(plan.bufferSamples), false);
    if (buffer == nullptr) {
        throw DeviceError("RX-Puffer konnte nicht angelegt werden: " + errorText(errno != 0 ? errno : EIO));
    }
    std::lock_guard lock(streamMutex_);
    rxBuffer_ = buffer;
    rxPlan_ = plan;
    rxStats_ = StreamStats();
    rxT0_ = std::chrono::steady_clock::now();
    log::info(log::kRig, "RX" + std::to_string(plan.rxPort + 1) + " läuft: " + fixed(got / 1e6, 3) + " MS/s, LO " +
                             fixed(plan.loHz / 1e6, 6) + " MHz, Block " + std::to_string(plan.bufferSamples) + " (" +
                             fixed(plan.secondsPerBuffer() * 1e3, 1) + " ms, " +
                             fixed(plan.sampleRateHz * 4.0 / 1e6, 1) + " MB/s)");
}

namespace {
struct Using {
    std::atomic<int>& users;
    explicit Using(std::atomic<int>& u) : users(u) { ++users; }
    ~Using() { --users; }
};
// An attribute value without line ending and surrounding spaces.
std::string trimmedValue(std::string text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
        text.pop_back();
    }
    std::size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start])) != 0) {
        ++start;
    }
    return text.substr(start);
}
bool waitUnused(std::atomic<int>& users, std::chrono::milliseconds limit) {
    const auto end = std::chrono::steady_clock::now() + limit;
    while (users.load() > 0) {
        if (std::chrono::steady_clock::now() >= end) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}
} // namespace

// Releases a buffer that has already been taken out of rxBuffer_/txBuffer_.
// First the block currently being read or written runs out; new accesses see
// the null pointer. Cancelling (iio_buffer_cancel) only happens if the block
// hangs: after a cancel, libiio can no longer say goodbye to iiod cleanly and
// writes "ERROR: READ LINE: -9" to stderr.
void IioBackend::releaseBuffer(void* buffer, std::atomic<int>& users, const StreamPlan& plan) {
    const auto drain = std::chrono::milliseconds(
        (std::max)(250LL, static_cast<long long>(plan.secondsPerBuffer() * 4000.0)));
    if (!waitUnused(users, drain)) {
        api_->buffer_cancel(buffer);
        waitUnused(users, std::chrono::milliseconds(2000));
    }
    api_->buffer_destroy(buffer);
}

Samples IioBackend::readRx() {
    // While switchRxPort rebuilds the buffer, the reader waits here; if it wants
    // to rebuild, the reader gives it priority before the next block.
    const auto switching = rxSwitch_.enterBlock();
    Using inUse(rxUsers_);
    void* buffer = nullptr;
    {
        std::lock_guard lock(streamMutex_);
        buffer = rxBuffer_;
    }
    if (buffer == nullptr) {
        throw DeviceError("RX läuft nicht");
    }
    if (lastRefillEnd_ != std::chrono::steady_clock::time_point{}) {
        const double since =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - lastRefillEnd_).count();
        const double wait = refillWaitMs(since, network_);
        if (wait > 0.0) {
            std::this_thread::sleep_for(std::chrono::duration<double, std::milli>(wait));
        }
    }
    const auto start = std::chrono::steady_clock::now();
    const long got = api_->buffer_refill(buffer);
    lastRefillEnd_ = std::chrono::steady_clock::now();
    if (got < 0) {
        std::lock_guard lock(streamMutex_);
        rxStats_.errors.push_back("refill: " + errorText(got));
        throw DeviceError("RX-Block nicht gelesen: " + errorText(got));
    }
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    const auto* first = static_cast<const std::int16_t*>(api_->buffer_start(buffer));
    const auto* last = static_cast<const std::int16_t*>(api_->buffer_end(buffer));
    const std::size_t pairs = static_cast<std::size_t>(last - first) / 2;
    Samples samples(pairs);
    for (std::size_t i = 0; i < pairs; ++i) {
        samples[i] = {static_cast<float>(first[2 * i] / kRxFullScale),
                      static_cast<float>(first[2 * i + 1] / kRxFullScale)};
    }
    std::lock_guard lock(streamMutex_);
    if (took > kLateFactor * rxPlan_.secondsPerBuffer()) {
        ++rxStats_.lateBuffers;
    }
    ++rxStats_.buffers;
    rxStats_.samples += static_cast<std::int64_t>(pairs);
    rxStats_.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - rxT0_).count();
    return samples;
}

void IioBackend::stopRx() {
    void* buffer = nullptr;
    {
        std::lock_guard lock(streamMutex_);
        buffer = rxBuffer_;
        rxBuffer_ = nullptr;
    }
    if (buffer != nullptr) {
        releaseBuffer(buffer, rxUsers_, rxPlan_);
    }
}

bool IioBackend::hasRx2() {
    void* dev = device(kRxDev);
    return api_->device_find_channel(dev, "voltage2", false) != nullptr &&
           api_->device_find_channel(dev, "voltage3", false) != nullptr;
}

void IioBackend::selectRxChannels(int port) {
    // libiio remembers enabled channels beyond the buffer: first all I/Q
    // channels off, then only the pair of the selected receiver on.
    void* dev = device(kRxDev);
    for (const char* name : {"voltage0", "voltage1", "voltage2", "voltage3"}) {
        if (void* ch = api_->device_find_channel(dev, name, false)) {
            api_->channel_disable(ch);
        }
    }
    const int first = 2 * port;
    for (int i = first; i < first + 2; ++i) {
        api_->channel_enable(channel(kRxDev, "voltage" + std::to_string(i), false));
    }
}

void IioBackend::copyRxChannelState(const std::string& from, const std::string& to) {
    for (const char* attr : {"quadrature_tracking_en", "rf_dc_offset_tracking_en", "bb_dc_offset_tracking_en"}) {
        try {
            writeAttr(kPhy, attr, trimmedValue(readAttr(kPhy, attr, from, false)), to, false);
        } catch (const DeviceError& error) {
            log::warning(log::kRig, std::string("RX-Kanalwechsel: ") + attr + " nicht uebernommen: " + error.what());
        }
    }
    const std::string mode = trimmedValue(readAttr(kPhy, "gain_control_mode", from, false));
    writeAttr(kPhy, "gain_control_mode", mode, to, false);
    if (mode == "manual") {
        const double gain = readFloat(kPhy, "hardwaregain", from, false);
        writeAttr(kPhy, "hardwaregain", fixed(gain, 2), to, false);
    }
}

// Measured (Pluto Plus, 2r2t): a full restart of reception cost an 80 ms gap,
// 78 ms of it for LO, rate and bandwidth. Here only the buffer is recreated
// between two blocks; LO and rate stay.
void IioBackend::switchRxPort(int port) {
    if (port == rxPort_) {
        return;
    }
    if (port != 0 && port != 1) {
        throw DeviceError("RX-Kanal " + std::to_string(port) + " gibt es nicht (0 = RX1, 1 = RX2)");
    }
    if (port == 1 && !hasRx2()) {
        throw DeviceError("RX2 fehlt: Die Firmware des Pluto steht nicht auf 2r2t "
                          "(fw_setenv mode 2r2t, dann Neustart)");
    }
    const auto switching = rxSwitch_.claim(std::chrono::seconds(2));
    if (!switching.owns_lock()) {
        throw DeviceError("RX-Kanalwechsel: Der Empfang haengt seit 2 s in einem Block");
    }
    const std::string from = rxGainChannel();
    const std::string to = "voltage" + std::to_string(port);
    copyRxChannelState(from, to);
    void* old = nullptr;
    StreamPlan plan;
    {
        std::lock_guard lock(streamMutex_);
        old = rxBuffer_;
        rxBuffer_ = nullptr;
        plan = rxPlan_;
    }
    if (old != nullptr) {
        // Nobody is inside refill: readRx waits in front of rxSwitch_.
        waitUnused(rxUsers_, std::chrono::milliseconds(2000));
        api_->buffer_destroy(old);
    }
    selectRxChannels(port);
    rxPort_ = port;
    if (old == nullptr) {
        return; // no reception open: applies at the next startRx
    }
    errno = 0;
    void* buffer = api_->device_create_buffer(device(kRxDev), static_cast<size_t>(plan.bufferSamples), false);
    if (buffer == nullptr) {
        throw DeviceError("RX-Puffer nach dem Kanalwechsel nicht angelegt: " + errorText(errno != 0 ? errno : EIO));
    }
    std::lock_guard lock(streamMutex_);
    rxBuffer_ = buffer;
    rxPlan_.rxPort = port;
    log::info(log::kRig, "Empfang jetzt ueber RX" + std::to_string(port + 1));
}

bool IioBackend::hasTx2() {
    void* dev = device(kTxDev);
    return api_->device_find_channel(dev, "voltage2", true) != nullptr &&
           api_->device_find_channel(dev, "voltage3", true) != nullptr;
}

void IioBackend::selectTxChannels(int port) {
    void* dev = device(kTxDev);
    for (const char* name : {"voltage0", "voltage1", "voltage2", "voltage3"}) {
        if (void* ch = api_->device_find_channel(dev, name, true)) {
            api_->channel_disable(ch);
        }
    }
    const int first = 2 * port;
    for (int i = first; i < first + 2; ++i) {
        api_->channel_enable(channel(kTxDev, "voltage" + std::to_string(i), true));
    }
}

// Only while not keyed (TxGuard::switchPort checks that). First both
// transmitters fully closed, then the buffer moves to the other channel pair
// between two blocks; the TX guard then sets the idle value of the new
// transmitter (mute).
void IioBackend::switchTxPort(int port) {
    if (port == txPort_) {
        return;
    }
    if (port != 0 && port != 1) {
        throw DeviceError("TX-Kanal " + std::to_string(port) + " gibt es nicht (0 = TX1, 1 = TX2)");
    }
    if (port == 1 && !hasTx2()) {
        throw DeviceError("TX2 fehlt: Die Firmware des Pluto steht nicht auf 2r2t "
                          "(fw_setenv mode 2r2t, dann Neustart)");
    }
    const auto switching = txSwitch_.claim(std::chrono::seconds(2));
    if (!switching.owns_lock()) {
        throw DeviceError("TX-Kanalwechsel: Der Sendestrom haengt seit 2 s in einem Block");
    }
    for (const char* ch : {"voltage0", "voltage1"}) {
        writeAttr(kPhy, "hardwaregain", fixed(kTxClosedDb, 2), ch, true);
    }
    void* old = nullptr;
    StreamPlan plan;
    {
        std::lock_guard lock(streamMutex_);
        old = txBuffer_;
        txBuffer_ = nullptr;
        plan = txPlan_;
    }
    if (old != nullptr) {
        waitUnused(txUsers_, std::chrono::milliseconds(2000));
        api_->buffer_destroy(old);
    }
    selectTxChannels(port);
    txPort_ = port;
    if (old == nullptr) {
        return; // no TX stream open: applies at the next startTx
    }
    void* dev = device(kTxDev);
    if (plan.kernelBuffers > 0) {
        api_->device_set_kernel_buffers_count(dev, static_cast<unsigned int>(plan.kernelBuffers));
    }
    errno = 0;
    void* buffer = api_->device_create_buffer(dev, static_cast<size_t>(plan.bufferSamples), false);
    if (buffer == nullptr) {
        throw DeviceError("TX-Puffer nach dem Kanalwechsel nicht angelegt: " + errorText(errno != 0 ? errno : EIO));
    }
    std::lock_guard lock(streamMutex_);
    txBuffer_ = buffer;
    txPlan_.txPort = port;
    log::info(log::kRig, "Senden jetzt ueber TX" + std::to_string(port + 1) + " (beide noch zu)");
}

StreamStats IioBackend::rxStats() {
    std::lock_guard lock(streamMutex_);
    return rxStats_;
}

void IioBackend::startTx(const StreamPlan& plan) {
    if (txBuffer_ != nullptr) {
        throw DeviceError("TX läuft schon");
    }
    setLoHz(plan.loHz, true);
    prepareRate(plan.sampleRateHz);
    const double got = setSampleRateHz(plan.sampleRateHz, true);
    writeAttr(kPhy, "rf_bandwidth", std::to_string(static_cast<long long>(plan.bandwidthHz)), kRfChannel, true);
    if (plan.txPort != 0 && plan.txPort != 1) {
        throw DeviceError("TX-Kanal " + std::to_string(plan.txPort) + " gibt es nicht (0 = TX1, 1 = TX2)");
    }
    if (plan.txPort == 1 && !hasTx2()) {
        throw DeviceError("TX2 fehlt: Die Firmware des Pluto steht nicht auf 2r2t "
                          "(fw_setenv mode 2r2t, dann Neustart)");
    }
    if (plan.txPort != txPort_) {
        // The idle value belongs to the transmitter that will transmit.
        const double idle = txHardwaregainDb();
        txPort_ = plan.txPort;
        setTxHardwaregainDb(idle);
    }
    // Before the TX LO gets data: close the other transmitter (2r2t firmware).
    // If it cannot be closed, nothing is transmitted.
    if (!holdOtherTxClosed()) {
        throw DeviceError("TX" + std::to_string(2 - txPort_) + " laesst sich nicht auf " + fixed(kTxClosedDb, 2) +
                          " dB setzen - Senden gesperrt");
    }
    // After every rate and FIR change of this start: do the samples reach the
    // chosen transmitter? Uses the RX buffer, which nobody reads yet.
    if (plan.checkTxSlot && rxBuffer_ != nullptr) {
        checkTxSlot(plan.sampleRateHz);
    }
    void* dev = device(kTxDev);
    selectTxChannels(plan.txPort);
    if (plan.kernelBuffers > 0) {
        const int result = api_->device_set_kernel_buffers_count(dev, static_cast<unsigned int>(plan.kernelBuffers));
        if (result < 0) {
            log::warning(log::kRig, "Pufferzahl des Sendestroms nicht gesetzt: " + errorText(result));
        }
    }
    errno = 0;
    void* buffer = api_->device_create_buffer(dev, static_cast<size_t>(plan.bufferSamples), false);
    if (buffer == nullptr) {
        throw DeviceError("TX-Puffer konnte nicht angelegt werden: " + errorText(errno != 0 ? errno : EIO));
    }
    std::lock_guard lock(streamMutex_);
    txBuffer_ = buffer;
    txPlan_ = plan;
    txStats_ = StreamStats();
    txT0_ = std::chrono::steady_clock::now();
    log::info(log::kRig,
              "TX-Strom offen (noch stumm): " + fixed(got / 1e6, 3) + " MS/s, LO " + fixed(plan.loHz / 1e6, 6) +
                  " MHz, Block " + std::to_string(plan.bufferSamples) + ", " +
                  (plan.kernelBuffers > 0 ? std::to_string(plan.kernelBuffers) : std::string("4 (Standard)")) +
                  " Puffer");
}

void IioBackend::writeTx(const Samples& samples) {
    // While switchTxPort rebuilds the buffer, the TX thread waits here.
    const auto switching = txSwitch_.enterBlock();
    Using inUse(txUsers_);
    void* buffer = nullptr;
    {
        std::lock_guard lock(streamMutex_);
        buffer = txBuffer_;
    }
    if (buffer == nullptr) {
        throw DeviceError("TX läuft nicht");
    }
    if (static_cast<std::int64_t>(samples.size()) != txPlan_.bufferSamples) {
        throw DeviceError("TX-Block braucht genau " + std::to_string(txPlan_.bufferSamples) + " Werte, nicht " +
                          std::to_string(samples.size()));
    }
    auto* out = static_cast<std::int16_t*>(api_->buffer_start(buffer));
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const double re = std::clamp(static_cast<double>(samples[i].real()), -1.0, 1.0);
        const double im = std::clamp(static_cast<double>(samples[i].imag()), -1.0, 1.0);
        out[2 * i] = static_cast<std::int16_t>(std::nearbyint(re * kTxFullScale));
        out[2 * i + 1] = static_cast<std::int16_t>(std::nearbyint(im * kTxFullScale));
    }
    const auto start = std::chrono::steady_clock::now();
    const long got = api_->buffer_push(buffer);
    std::lock_guard lock(streamMutex_);
    if (got < 0) {
        txStats_.errors.push_back("push: " + errorText(got));
        throw DeviceError("TX-Block nicht abgeliefert: " + errorText(got));
    }
    if (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() >
        kLateFactor * txPlan_.secondsPerBuffer()) {
        ++txStats_.lateBuffers;
    }
    ++txStats_.buffers;
    txStats_.samples += static_cast<std::int64_t>(samples.size());
    txStats_.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - txT0_).count();
}

void IioBackend::stopTx() {
    void* buffer = nullptr;
    {
        std::lock_guard lock(streamMutex_);
        buffer = txBuffer_;
        txBuffer_ = nullptr;
    }
    if (buffer != nullptr) {
        releaseBuffer(buffer, txUsers_, txPlan_);
    }
}

// Reads, counts and clears the underflow bit of the TX core (like
// poll_tx_underflow). Not readable: logged once, then no longer queried.
bool IioBackend::pollTxUnderflow() {
    constexpr std::uint32_t kDmaStatusReg = 0x80000088;
    constexpr std::uint32_t kDmaStatusTxUnderflow = 0x1;
    {
        std::lock_guard lock(streamMutex_);
        if (txBuffer_ == nullptr || !underflowReadable_) {
            return false;
        }
    }
    if (api_->device_reg_read == nullptr || api_->device_reg_write == nullptr) {
        underflowReadable_ = false;
        log::warning(log::kRig, "Unterläufe des Sendestroms nicht lesbar: libiio ohne Registerzugriff");
        return false;
    }
    std::uint32_t status = 0;
    void* dev = device(kTxDev);
    int result = api_->device_reg_read(dev, kDmaStatusReg, &status);
    if (result == 0 && status != 0) {
        result = api_->device_reg_write(dev, kDmaStatusReg, status);
    }
    if (result < 0) {
        underflowReadable_ = false;
        log::warning(log::kRig, "Unterläufe des Sendestroms nicht lesbar: " + errorText(result));
        return false;
    }
    if ((status & kDmaStatusTxUnderflow) != 0) {
        std::lock_guard lock(streamMutex_);
        ++txStats_.underflows;
        return true;
    }
    return false;
}

StreamStats IioBackend::txStats() {
    std::lock_guard lock(streamMutex_);
    return txStats_;
}

void IioBackend::close() {
    stopRx();
    stopTx();
    if (context_ != nullptr) {
        api_->context_destroy(context_);
        context_ = nullptr;
    }
}

} // namespace styxmtr::device
