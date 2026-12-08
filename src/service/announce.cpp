#include "service/announce.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <QHostInfo>
#include <QNetworkInterface>
#include <QUdpSocket>

#include <cstring>

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include "mdns.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::service {

namespace {

// The address through which this computer reaches the network, like local_ip()
// in LogRunner: a UDP "connect" to the outside sends nothing, but reveals the
// own address on that route.
std::uint32_t localAddress() {
    QUdpSocket probe;
    probe.connectToHost(QHostAddress(QStringLiteral("192.0.2.1")), 9);
    QHostAddress address = probe.localAddress();
    probe.abort();
    if (address.protocol() != QAbstractSocket::IPv4Protocol || address.isLoopback() || address.isNull()) {
        address = QHostAddress();
        for (const QHostAddress& candidate : QNetworkInterface::allAddresses()) {
            if (candidate.protocol() == QAbstractSocket::IPv4Protocol && !candidate.isLoopback()) {
                address = candidate;
                break;
            }
        }
    }
    return address.isNull() ? 0 : htonl(address.toIPv4Address());
}

mdns_string_t str(const std::string& text) {
    return {text.c_str(), text.size()};
}

struct Records {
    mdns_record_t ptr{};
    mdns_record_t srv{};
    mdns_record_t a{};
    mdns_record_t txt[2]{};
    mdns_record_t servicesPtr{};
};

struct Context {
    const std::string* service;
    const std::string* instance;
    const std::string* hostLocal;
    Records* records;
    char sendBuffer[1024];
};

bool sameName(const mdns_string_t& name, const std::string& expected) {
    return name.length == expected.size() && std::strncmp(name.str, expected.c_str(), name.length) == 0;
}

int onQuery(int sock, const struct sockaddr* from, size_t addrlen, mdns_entry_type_t entry, uint16_t queryId,
            uint16_t rtype, uint16_t rclass, uint32_t, const void* data, size_t size, size_t nameOffset, size_t, size_t,
            size_t, void* userData) {
    if (entry != MDNS_ENTRYTYPE_QUESTION) {
        return 0;
    }
    auto* context = static_cast<Context*>(userData);
    Records& r = *context->records;
    char nameBuffer[256];
    size_t offset = nameOffset;
    const mdns_string_t name = mdns_string_extract(data, size, &offset, nameBuffer, sizeof nameBuffer);
    static const std::string dnsSd = "_services._dns-sd._udp.local.";
    const bool any = rtype == MDNS_RECORDTYPE_ANY;
    const bool unicast = (rclass & MDNS_UNICAST_RESPONSE) != 0;

    mdns_record_t answer{};
    mdns_record_t additional[4]{};
    size_t count = 0;
    if (sameName(name, dnsSd) && (rtype == MDNS_RECORDTYPE_PTR || any)) {
        answer = r.servicesPtr;
    } else if (sameName(name, *context->service) && (rtype == MDNS_RECORDTYPE_PTR || any)) {
        answer = r.ptr;
        additional[count++] = r.srv;
        additional[count++] = r.a;
        additional[count++] = r.txt[0];
        additional[count++] = r.txt[1];
    } else if (sameName(name, *context->instance) &&
               (rtype == MDNS_RECORDTYPE_SRV || rtype == MDNS_RECORDTYPE_TXT || any)) {
        // A TXT query is also answered with the SRV and everything else:
        // zeroconf takes whatever is in the answer.
        answer = r.srv;
        additional[count++] = r.a;
        additional[count++] = r.txt[0];
        additional[count++] = r.txt[1];
    } else if (sameName(name, *context->hostLocal) && (rtype == MDNS_RECORDTYPE_A || any)) {
        answer = r.a;
    } else {
        return 0;
    }
    if (unicast) {
        mdns_query_answer_unicast(sock, from, addrlen, context->sendBuffer, sizeof context->sendBuffer, queryId,
                                  static_cast<mdns_record_type_t>(rtype), name.str, name.length, answer, nullptr, 0,
                                  additional, count);
    } else {
        mdns_query_answer_multicast(sock, context->sendBuffer, sizeof context->sendBuffer, answer, nullptr, 0,
                                    additional, count);
    }
    return 0;
}

} // namespace

Announcement::~Announcement() {
    stop();
}

bool Announcement::start(std::uint16_t port, const std::string& version) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        log::warning(log::kService, "PlutoTRX-Dienst: Ankuendigung im Netz geht nicht (WSAStartup)");
        return false;
    }
#endif
    port_ = port;
    version_ = version;
    host_ = QHostInfo::localHostName().section('.', 0, 0).toStdString();
    if (host_.empty()) {
        host_ = "pluto";
    }
    hostLocal_ = host_ + ".local.";
    instance_ = "StyXmtr " + host_ + "." + kServiceType;
    address_ = localAddress();
    if (address_ == 0) {
        log::warning(log::kService, "PlutoTRX-Dienst: Ankuendigung im Netz geht nicht (keine Adresse)");
        return false;
    }
    sockaddr_in any{};
    any.sin_family = AF_INET;
    any.sin_addr.s_addr = INADDR_ANY;
    any.sin_port = htons(MDNS_PORT);
    socket_ = mdns_socket_open_ipv4(&any);
    if (socket_ < 0) {
        log::warning(log::kService, "PlutoTRX-Dienst: Ankuendigung im Netz geht nicht (Port 5353)");
        return false;
    }
    stopping_ = false;
    thread_ = std::thread([this] { run(); });
    log::info(log::kService, "PlutoTRX-Dienst: im Netz angekuendigt als " + instance_);
    return true;
}

void Announcement::stop() {
    if (!thread_.joinable()) {
        return;
    }
    stopping_ = true;
    thread_.join();
}

void Announcement::run() {
    threads::nameCurrentThread("pluto-mdns");
    const std::string service = kServiceType;
    const std::string dnsSd = "_services._dns-sd._udp.local.";
    const std::string keyVersion = "version";
    const std::string keyHost = "host";

    Records records;
    records.servicesPtr.name = str(dnsSd);
    records.servicesPtr.type = MDNS_RECORDTYPE_PTR;
    records.servicesPtr.data.ptr.name = str(service);
    records.ptr.name = str(service);
    records.ptr.type = MDNS_RECORDTYPE_PTR;
    records.ptr.data.ptr.name = str(instance_);
    records.srv.name = str(instance_);
    records.srv.type = MDNS_RECORDTYPE_SRV;
    records.srv.data.srv.port = port_;
    records.srv.data.srv.name = str(hostLocal_);
    records.a.name = str(hostLocal_);
    records.a.type = MDNS_RECORDTYPE_A;
    records.a.data.a.addr.sin_family = AF_INET;
    records.a.data.a.addr.sin_addr.s_addr = address_;
    records.txt[0].name = str(instance_);
    records.txt[0].type = MDNS_RECORDTYPE_TXT;
    records.txt[0].data.txt.key = str(keyVersion);
    records.txt[0].data.txt.value = str(version_);
    records.txt[1].name = str(instance_);
    records.txt[1].type = MDNS_RECORDTYPE_TXT;
    records.txt[1].data.txt.key = str(keyHost);
    records.txt[1].data.txt.value = str(host_);

    Context context{&service, &instance_, &hostLocal_, &records, {}};
    mdns_record_t additional[4] = {records.srv, records.a, records.txt[0], records.txt[1]};
    mdns_announce_multicast(socket_, context.sendBuffer, sizeof context.sendBuffer, records.ptr, nullptr, 0, additional,
                            4);

    alignas(4) char buffer[2048];
    while (!stopping_) {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(static_cast<unsigned>(socket_), &readable);
        timeval timeout{0, 200'000};
        const int ready = select(socket_ + 1, &readable, nullptr, nullptr, &timeout);
        if (ready > 0 && FD_ISSET(static_cast<unsigned>(socket_), &readable)) {
            mdns_socket_listen(socket_, buffer, sizeof buffer, onQuery, &context);
        }
    }
    mdns_goodbye_multicast(socket_, context.sendBuffer, sizeof context.sendBuffer, records.ptr, nullptr, 0, additional,
                           4);
    mdns_socket_close(socket_);
    socket_ = -1;
}

} // namespace styxmtr::service
