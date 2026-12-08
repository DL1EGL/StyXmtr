// The service log: file (rotating), stderr and forwarding to the connected
// session (event "log").
//
// **A log line never blocks**: a test had stderr of the Python service as an
// unread pipe; when its buffer was full, every further line stalled and the
// service with it. Here a dedicated thread writes file and stderr from a
// bounded queue; if it is full, the oldest line is dropped.
#pragma once

#include <functional>
#include <string>

namespace styxmtr::log {

// The numbers of Python's logging; this is how they arrive in LogRunner.
enum Level : int { Debug = 10, Info = 20, Warning = 30, Error = 40 };

const char* levelName(int level);

enum class Format {
    Plain,     // "INFO name: text", like basicConfig in its own process
    Timestamp, // "2026-11-12 20:51:06,051 INFO name: text", as over the network
};

// Where to write. Empty path: no file.
void setup(const std::string& filePath, bool toStderr, Format format);
// stderr off from now on (in its own process after the connection: then the
// log goes over the wire protocol, otherwise every line would appear twice in
// LogRunner).
void stopStderr();
// Writes everything pending, ends the thread.
void shutdown();

void write(int level, const std::string& name, const std::string& text);
// A line that came from another service: to file and stderr, but not to the
// forwarders; otherwise it would loop as soon as this process has guests of its
// own (sharing).
void writeRelayed(int level, const std::string& name, const std::string& text);

inline void info(const std::string& name, const std::string& text) {
    write(Info, name, text);
}
inline void warning(const std::string& name, const std::string& text) {
    write(Warning, name, text);
}
inline void error(const std::string& name, const std::string& text) {
    write(Error, name, text);
}

// Forwarding (INFO and above only). Called in the caller's thread and must
// not block.
using Sink = std::function<void(int level, const std::string& name, const std::string& text)>;
int addSink(Sink sink);
void removeSink(int id);

// The names under which LogRunner files the lines.
inline const std::string kService = "logrunner.pluto_service";
inline const std::string kRig = "plutotrx";

} // namespace styxmtr::log
