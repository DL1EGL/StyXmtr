#include "app/tcp_link.h"

#include <cerrno>
#include <cstring>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace styxmtr::app {

namespace {

// The platform part: Winsock or BSD sockets. Below it the code is the same
// for all platforms.
#ifdef _WIN32
// Winsock counts WSAStartup calls; once per program is enough.
struct WinsockInit {
    WinsockInit() {
        WSADATA data;
        WSAStartup(MAKEWORD(2, 2), &data);
    }
    ~WinsockInit() { WSACleanup(); }
};
void ensureWinsock() {
    static WinsockInit init;
}
int lastError() {
    return WSAGetLastError();
}
std::string errorText(int code) {
    char* text = nullptr;
    FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
                   DWORD(code), 0, reinterpret_cast<LPSTR>(&text), 0, nullptr);
    std::string out = text != nullptr ? text : ("Fehler " + std::to_string(code));
    LocalFree(text);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r' || out.back() == '.')) {
        out.pop_back();
    }
    return out;
}
bool timedOut(int code) {
    return code == WSAETIMEDOUT;
}
using Native = SOCKET;
// Non-blocking on; returns what restoreBlocking needs.
int makeNonBlocking(Native s) {
    u_long nonBlocking = 1;
    ioctlsocket(s, FIONBIO, &nonBlocking);
    return 0;
}
void restoreBlocking(Native s, int /*flags*/) {
    u_long nonBlocking = 0;
    ioctlsocket(s, FIONBIO, &nonBlocking);
}
bool connectPending() {
    return lastError() == WSAEWOULDBLOCK;
}
int waitWritable(Native s, int ms) {
    WSAPOLLFD poll{};
    poll.fd = s;
    poll.events = POLLWRNORM;
    return WSAPoll(&poll, 1, ms);
}
void closeNative(Native s) {
    closesocket(s);
}
void receiveTimeout(Native s, double seconds) {
    const DWORD ms = DWORD(seconds * 1000.0);
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&ms), sizeof(ms));
}
std::int64_t sendSome(Native s, const char* data, std::size_t size) {
    return ::send(s, data, int(size), 0);
}
std::int64_t recvSome(Native s, char* buffer, std::size_t size) {
    return ::recv(s, buffer, int(std::min<std::size_t>(size, 1U << 30U)), 0);
}
void shutdownBoth(Native s) {
    ::shutdown(s, SD_BOTH);
}
#else
void ensureWinsock() {}
int lastError() {
    return errno;
}
std::string errorText(int code) {
    return std::strerror(code);
}
bool timedOut(int code) {
    return code == EAGAIN || code == EWOULDBLOCK;
}
using Native = int;
int makeNonBlocking(Native s) {
    const int flags = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, flags | O_NONBLOCK);
    return flags;
}
void restoreBlocking(Native s, int flags) {
    fcntl(s, F_SETFL, flags);
}
bool connectPending() {
    return errno == EINPROGRESS;
}
int waitWritable(Native s, int ms) {
    pollfd poll{};
    poll.fd = s;
    poll.events = POLLOUT;
    return ::poll(&poll, 1, ms);
}
void closeNative(Native s) {
    ::close(s);
}
void receiveTimeout(Native s, double seconds) {
    timeval value{};
    value.tv_sec = static_cast<time_t>(seconds);
    value.tv_usec = static_cast<suseconds_t>((seconds - double(value.tv_sec)) * 1e6);
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &value, sizeof(value));
}
std::int64_t sendSome(Native s, const char* data, std::size_t size) {
    return ::send(s, data, size, MSG_NOSIGNAL);
}
std::int64_t recvSome(Native s, char* buffer, std::size_t size) {
    return ::recv(s, buffer, size, 0);
}
void shutdownBoth(Native s) {
    ::shutdown(s, SHUT_RDWR);
}
#endif

} // namespace

TcpLink::~TcpLink() {
    close();
}

void TcpLink::connect(const std::string& host, std::uint16_t port, double timeoutS) {
    ensureWinsock();
    close();
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    addrinfo* found = nullptr;
    const std::string service = std::to_string(port);
    const int lookup = getaddrinfo(host.c_str(), service.c_str(), &hints, &found);
    if (lookup != 0 || found == nullptr) {
        throw LinkError(host + ": Name nicht gefunden");
    }
    std::string why = "keine Adresse";
    for (addrinfo* item = found; item != nullptr; item = item->ai_next) {
        const auto handle = static_cast<Handle>(::socket(item->ai_family, item->ai_socktype, item->ai_protocol));
        if (handle == kInvalid) {
            why = errorText(lastError());
            continue;
        }
        // Connect non-blocking so that the timeout applies.
        const int flags = makeNonBlocking(Native(handle));
        int result = ::connect(static_cast<decltype(::socket(0, 0, 0))>(handle), item->ai_addr,
                               static_cast<int>(item->ai_addrlen));
        bool ok = result == 0;
        if (!ok) {
            const bool pending = connectPending();
            if (pending) {
                const int ms = static_cast<int>(timeoutS * 1000.0);
                result = waitWritable(Native(handle), ms);
                if (result == 0) {
                    why = "keine Antwort in " + std::to_string(int(timeoutS)) + " s";
                } else if (result > 0) {
                    int code = 0;
                    socklen_t length = sizeof(code);
                    getsockopt(static_cast<decltype(::socket(0, 0, 0))>(handle), SOL_SOCKET, SO_ERROR,
                               reinterpret_cast<char*>(&code), &length);
                    ok = code == 0;
                    if (!ok) {
                        why = errorText(code);
                    }
                } else {
                    why = errorText(lastError());
                }
            } else {
                why = errorText(lastError());
            }
        }
        if (!ok) {
            closeNative(Native(handle));
            continue;
        }
        restoreBlocking(Native(handle), flags);
        socket_ = handle;
        break;
    }
    freeaddrinfo(found);
    if (socket_ == kInvalid) {
        throw LinkError(host + ":" + service + ": " + why);
    }
    const int on = 1;
    setsockopt(static_cast<decltype(::socket(0, 0, 0))>(socket_), IPPROTO_TCP, TCP_NODELAY,
               reinterpret_cast<const char*>(&on), sizeof(on));
    setsockopt(static_cast<decltype(::socket(0, 0, 0))>(socket_), SOL_SOCKET, SO_KEEPALIVE,
               reinterpret_cast<const char*>(&on), sizeof(on));
}

void TcpLink::setReceiveTimeout(double seconds) {
    if (socket_ == kInvalid) {
        return;
    }
    receiveTimeout(Native(socket_), seconds);
}

void TcpLink::sendAll(const std::string& data) {
    std::size_t done = 0;
    while (done < data.size()) {
        if (socket_ == kInvalid) {
            throw LinkError("Leitung geschlossen");
        }
        const std::size_t chunk = std::min<std::size_t>(data.size() - done, 1U << 20U);
        const std::int64_t sent = sendSome(Native(socket_), data.data() + done, chunk);
        if (sent <= 0) {
            throw LinkError(errorText(lastError()));
        }
        done += std::size_t(sent);
    }
}

std::size_t TcpLink::recv(char* buffer, std::size_t size) {
    if (socket_ == kInvalid) {
        return 0;
    }
    const std::int64_t got = recvSome(Native(socket_), buffer, size);
    if (got < 0) {
        const int code = lastError();
        throw LinkError(timedOut(code) ? std::string("keine Nachricht in der Frist") : errorText(code));
    }
    return std::size_t(got);
}

void TcpLink::shutdown() {
    if (socket_ == kInvalid) {
        return;
    }
    shutdownBoth(Native(socket_));
}

void TcpLink::close() {
    if (socket_ == kInvalid) {
        return;
    }
    closeNative(Native(socket_));
    socket_ = kInvalid;
}

void splitHostPort(const std::string& text, std::uint16_t defaultPort, std::string& host, std::uint16_t& port) {
    port = defaultPort;
    host = text;
    if (!text.empty() && text.front() == '[') {
        const std::size_t close = text.find(']');
        if (close != std::string::npos) {
            host = text.substr(1, close - 1);
            if (close + 2 <= text.size() && text[close + 1] == ':') {
                port = static_cast<std::uint16_t>(std::stoi(text.substr(close + 2)));
            }
        }
        return;
    }
    const std::size_t colon = text.rfind(':');
    if (colon != std::string::npos && text.find(':') == colon) { // exactly one colon: port
        host = text.substr(0, colon);
        if (colon + 1 < text.size()) {
            port = static_cast<std::uint16_t>(std::stoi(text.substr(colon + 1)));
        }
    }
}

} // namespace styxmtr::app
