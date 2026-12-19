#include "app/quit_signal.h"

#ifndef _WIN32
#include <QSocketNotifier>

#include <cerrno>
#include <csignal>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace styxmtr::app {

#ifndef _WIN32
namespace {

// [0] is read in the event loop, [1] written by the handler.
int pipeEnds[2] = {-1, -1};
struct sigaction previousTerm;
struct sigaction previousInt;

// Only async-signal-safe calls: write() and errno.
void onSignal(int signalNumber) {
    const int saved = errno;
    const auto byte = static_cast<unsigned char>(signalNumber);
    [[maybe_unused]] const auto written = ::write(pipeEnds[1], &byte, 1);
    errno = saved;
}

} // namespace
#endif

QuitSignal::QuitSignal(QObject* parent) : QObject(parent) {
#ifndef _WIN32
    // One per process: a second one would steal the handlers of the first.
    if (pipeEnds[0] >= 0 || ::socketpair(AF_UNIX, SOCK_STREAM, 0, pipeEnds) != 0) {
        return;
    }
    notifier_ = new QSocketNotifier(pipeEnds[0], QSocketNotifier::Read, this);
    connect(notifier_, &QSocketNotifier::activated, this, &QuitSignal::readPending);
    struct sigaction action{};
    action.sa_handler = onSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    ::sigaction(SIGTERM, &action, &previousTerm);
    ::sigaction(SIGINT, &action, &previousInt);
#endif
}

QuitSignal::~QuitSignal() {
#ifndef _WIN32
    if (notifier_ == nullptr) {
        return;
    }
    ::sigaction(SIGTERM, &previousTerm, nullptr);
    ::sigaction(SIGINT, &previousInt, nullptr);
    delete notifier_;
    notifier_ = nullptr;
    ::close(pipeEnds[0]);
    ::close(pipeEnds[1]);
    pipeEnds[0] = pipeEnds[1] = -1;
#endif
}

void QuitSignal::readPending() {
#ifndef _WIN32
    unsigned char byte = 0;
    if (::read(pipeEnds[0], &byte, 1) == 1) {
        Q_EMIT requested(byte);
    }
#endif
}

} // namespace styxmtr::app
