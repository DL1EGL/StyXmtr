#include "app/hamdrm.h"

#include <QByteArray>
#include <QFileInfo>

#include <utility>

#include "dsp/hamdrm.h"
#include "dsp/hamdrm_bsr.h"

namespace styxmtr::app {

namespace {

// Shorter transmissions go out without Reed-Solomon: EasyPal unpacks before the last
// segments are in and does not try again, so it often loses short ones (measured). It
// leaves Reed-Solomon away for small pictures itself.
constexpr int kRsFromSegments = 45;

std::vector<int> numbersOf(const FileModem::Parts& parts) {
    std::vector<int> out;
    for (const FileModem::Part& p : parts) {
        for (int i = 0; i < p.count; ++i) {
            out.push_back(p.from + i);
        }
    }
    return out;
}

FileModem::Parts partsOf(const std::vector<int>& numbers) {
    FileModem::Parts out;
    for (const int n : numbers) {
        if (!out.empty() && n == out.back().from + out.back().count) {
            ++out.back().count;
        } else {
            out.push_back({n, 1});
        }
    }
    return out;
}

FileModem::Way wayWith(const dsp::hamdrm::TxFormat& modem) {
    return {[modem](const FileModem::AirFile& file, const FileModem::Parts& only) {
                dsp::hamdrm::Transmission t = dsp::hamdrm::transmission(
                    modem, {file.name, file.callsign, file.data, file.number}, numbersOf(only));
                return FileModem::Made{std::move(t.audio), t.seconds, t.transportId, t.segments, t.segmentBytes};
            },
            [modem](const std::string& name, std::size_t bytes, const FileModem::Parts& only) {
                return dsp::hamdrm::txSeconds(modem, name, bytes, numbersOf(only));
            },
            0,
            modem.reedSolomon * 32.0 / 255.0}; // RS1: 224 of 255 are enough
}

class HamDrmEar : public FileModem::Ear {
public:
    explicit HamDrmEar(std::function<void(const FileModem::AirFile&)> onFile) : receiver_(FileModem::kFeedRateHz) {
        receiver_.onFile([onFile = std::move(onFile)](const dsp::hamdrm::File& file) {
            onFile({file.name, file.callsign, file.data, -1});
        });
    }
    void feed(const float* samples, std::size_t count) override { receiver_.feed(samples, count); }
    void reset() override { receiver_.reset(); }
    FileModem::Heard heard() const override {
        using State = dsp::hamdrm::Status::State;
        using Signal = FileModem::Heard::Signal;
        const dsp::hamdrm::Status s = receiver_.status();
        dsp::hamdrm::Progress progress = receiver_.progress();
        FileModem::Heard out;
        out.signal = s.state == State::Searching   ? Signal::Searching
                     : s.state == State::Receiving ? Signal::Receiving
                                                   : Signal::Ended;
        out.details = {{QStringLiteral("mode"), s.mode != '\0' ? QString(QLatin1Char(s.mode)) : QString()},
                       {QStringLiteral("bandwidthKhz"), s.bandwidthKhz},
                       {QStringLiteral("qam"), s.qam},
                       {QStringLiteral("highProtection"), s.highProtection}};
        out.measured = s.qam > 0;
        out.snrDb = s.snrDb;
        out.offsetHz = s.offsetHz;
        out.id = s.transportId;
        out.name = s.name;
        out.callsign = s.callsign;
        out.received = s.segmentsReceived;
        out.total = s.segmentsTotal;
        out.done = s.fileDone;
        out.segments = std::move(progress.segments);
        out.start = std::move(progress.start);

        const dsp::hamdrm::Gap current = receiver_.gap();
        out.gap = gapOf(current);
        for (const dsp::hamdrm::Gap& gap : receiver_.gaps()) {
            if (current.missing.empty() || gap.transportId != current.transportId) {
                out.older.push_back(gapOf(gap));
            }
        }
        return out;
    }

private:
    static FileModem::Gap gapOf(const dsp::hamdrm::Gap& gap) {
        // In the format of the picture: the sender was heard with it, so it hears it too.
        const dsp::hamdrm::TxFormat modem{gap.mode, gap.bandwidthKhz, gap.qam, gap.highProtection, 0};
        return {gap.transportId,
                gap.segmentBytes,
                gap.segmentsTotal,
                partsOf(gap.missing),
                gap.name,
                [gap, modem] {
                    return FileModem::AirFile{
                        dsp::hamdrm::kRequestName,
                        {},
                        dsp::hamdrm::writeRequest({gap.transportId, gap.segmentBytes, gap.missing, gap.name}, modem),
                        -1};
                },
                wayWith(modem)};
    }

    dsp::hamdrm::Receiver receiver_;
};

} // namespace

HamDrm::HamDrm(QObject* parent)
    : FileModem({QStringLiteral("hamdrm"), QStringLiteral("HamDRM"), "styxmtr.hamdrm", "plutotrx-hamdrm", false, 8},
                parent) {
    // Notices a signal after 1.2 s, the ALT-Modem after 0.5 s.
    AutoTiming timing;
    timing.waitS = 5.0;
    timing.resendS = 10.0;
    setAutoTiming(timing);
    begin({{QStringLiteral("mode"), QStringLiteral("A")},
           {QStringLiteral("qam"), 4},
           {QStringLiteral("khz"), 2.5},
           {QStringLiteral("rs"), 1},
           {QStringLiteral("size"), 320},
           {QStringLiteral("quality"), QStringLiteral("normal")}});
}

HamDrm::~HamDrm() {
    shutDown();
}

std::unique_ptr<FileModem::Ear> HamDrm::makeEar(std::function<void(const AirFile&)> onFile) const {
    return std::make_unique<HamDrmEar>(std::move(onFile));
}

bool HamDrm::isRequest(const std::string& name) const {
    return QString::fromStdString(name).startsWith(QLatin1String("bsr."), Qt::CaseInsensitive);
}

std::optional<FileModem::Request> HamDrm::readRequest(const AirFile& file) const {
    const std::optional<dsp::hamdrm::Request> request = dsp::hamdrm::readRequest(file.data);
    if (!request || request->missing.empty()) {
        return std::nullopt;
    }
    return Request{request->transportId, request->segmentBytes, partsOf(request->missing)};
}

bool HamDrm::allowed(const QString& key, const QVariant& value) const {
    if (key == QLatin1String("mode")) {
        return QStringList{QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("E")}.contains(value.toString());
    }
    if (key == QLatin1String("khz")) {
        return value.toDouble() == 2.3 || value.toDouble() == 2.5;
    }
    const int number = value.toInt();
    if (key == QLatin1String("qam")) {
        return number == 4 || number == 16 || number == 64;
    }
    return key == QLatin1String("rs") && number >= 0 && number <= 4;
}

dsp::hamdrm::TxFormat HamDrm::modemFormat(std::size_t bytes) const {
    const QVariantMap f = txFormat();
    dsp::hamdrm::TxFormat modem{f.value(QStringLiteral("mode")).toString().at(0).toLatin1(),
                                f.value(QStringLiteral("khz")).toDouble(), f.value(QStringLiteral("qam")).toInt(),
                                false, f.value(QStringLiteral("rs")).toInt()};
    if (dsp::hamdrm::txSegments(modem, bytes) < kRsFromSegments) {
        modem.reedSolomon = 0;
    }
    return modem;
}

FileModem::Way HamDrm::wayFor(std::size_t bytes) const {
    return wayWith(modemFormat(bytes));
}

// The own name, and four digits from content and settings. Receivers put segments
// together by a number made from the name, so the same picture in another size must not
// come under the same name.
std::string HamDrm::airName(const QString& path, const sstvimage::Prepared& file) const {
    const dsp::hamdrm::TxFormat format = modemFormat(file.data.size());
    QByteArray all(reinterpret_cast<const char*>(file.data.data()), qsizetype(file.data.size()));
    all += QByteArray::number(int(format.mode)) + ' ' + QByteArray::number(format.qam) + ' ' +
           QByteArray::number(format.bandwidthKhz) + ' ' + QByteArray::number(format.reedSolomon);
    const auto digits = QString::number(qChecksum(all), 16).rightJustified(4, QLatin1Char('0'));
    return (QFileInfo(path).completeBaseName().left(40) + QLatin1Char('-') + digits + QLatin1Char('.')).toStdString() +
           file.extension;
}

HamDrm::Advice HamDrm::adviseFor(double snrDb) {
    // Enough for 95 % of the frames with white noise (measured).
    constexpr double k4 = 5.0 + kReserveDb;
    constexpr double k16 = 11.0 + kReserveDb;
    constexpr double k64 = 16.0 + kReserveDb;
    if (snrDb >= k64) {
        return {64, 1, false, 0, 0.0};
    }
    if (snrDb >= k16) {
        return {16, 1, false, 64, k64 - snrDb};
    }
    const bool weak = snrDb < k4;
    return {4, weak ? 2 : 1, weak, 16, k16 - snrDb};
}

QVariantMap HamDrm::adviceFor(double snrDb) const {
    const Advice a = adviseFor(snrDb);
    return {{QStringLiteral("mode"), QStringLiteral("A")},
            {QStringLiteral("qam"), a.qam},
            {QStringLiteral("rs"), a.rs},
            {QStringLiteral("weak"), a.weak},
            {QStringLiteral("nextQam"), a.nextQam},
            {QStringLiteral("missingDb"), a.missingDb}};
}

QStringList HamDrm::adviceKeys() const {
    return {QStringLiteral("mode"), QStringLiteral("qam"), QStringLiteral("rs")};
}

} // namespace styxmtr::app
