#include "app/alt_modem.h"

#include <QFileInfo>

#include <algorithm>
#include <array>
#include <utility>

#include "dsp/datalink_request.h"

namespace styxmtr::app {

namespace {

namespace dl = dsp::datalink;

// S/N in 3 kHz at which 1500 of 1500 blocks came through, by stage (measured).
constexpr std::array<double, std::size_t(dl::kStages)> kSafeDb{-2.8, 0.3, 3.4, 6.0, 8.3, 10.0};
constexpr int kBoxes = 32; // of the strip at most

std::vector<dl::Range> rangesOf(const FileModem::Parts& parts) {
    std::vector<dl::Range> out;
    out.reserve(parts.size());
    for (const FileModem::Part& p : parts) {
        out.push_back({p.from, p.count});
    }
    return out;
}

FileModem::Parts partsOf(const std::vector<dl::Range>& ranges) {
    FileModem::Parts out;
    out.reserve(ranges.size());
    for (const dl::Range& r : ranges) {
        out.push_back({r.from, r.bytes});
    }
    return out;
}

FileModem::Way wayWith(dl::Stage stage, int sparePercent = 0) {
    return {[stage, sparePercent](const FileModem::AirFile& file, const FileModem::Parts& only) {
                dl::Transmission t =
                    dl::transmission(stage, {file.name, file.callsign, file.data}, rangesOf(only), sparePercent);
                return FileModem::Made{std::move(t.audio), t.seconds, t.id, t.bytes, 1};
            },
            [stage, sparePercent](const std::string& name, std::size_t bytes, const FileModem::Parts& only) {
                return dl::txSeconds(stage, name, bytes, rangesOf(only), sparePercent);
            },
            int(stage)};
}

// One box for an equal share of the file, set once all of it is there.
std::vector<std::uint8_t> boxesOf(const dl::Status& s) {
    if (s.bytes == 0) {
        return {};
    }
    const int count = std::min(kBoxes, s.bytes);
    std::vector<std::uint8_t> out(std::size_t(count), 1);
    for (const dl::Range& r : s.missing) {
        const auto box = [&](int byte) { return int((std::int64_t(byte) * count) / s.bytes); };
        for (int i = box(r.from); i <= box(r.from + r.bytes - 1); ++i) {
            out[std::size_t(i)] = 0;
        }
    }
    return out;
}

class AltEar : public FileModem::Ear {
public:
    explicit AltEar(std::function<void(const FileModem::AirFile&)> onFile) : receiver_(FileModem::kFeedRateHz) {
        receiver_.onFile(
            [onFile = std::move(onFile)](const dl::File& file) { onFile({file.name, file.callsign, file.data, -1}); });
    }
    void feed(const float* samples, std::size_t count) override {
        receiver_.feed(samples, count);
        const dl::Status s = receiver_.status();
        if (s.blocksOk != blocks_) {
            // The short end of a file comes one stage lower; what counts is the rest.
            stage_ = newSignal_ ? s.stage : std::max(stage_, s.stage);
            blocks_ = s.blocksOk;
            newSignal_ = false;
        }
        sinceBlock_ = s.receiving ? 0 : std::min(sinceBlock_ + count, kHold);
        newSignal_ = newSignal_ || sinceBlock_ == kHold;
    }
    void reset() override {
        receiver_.reset();
        sinceBlock_ = kHold;
        blocks_ = 0;
        newSignal_ = true;
    }
    FileModem::Heard heard() const override {
        using Signal = FileModem::Heard::Signal;
        const dl::Status s = receiver_.status();
        const bool any = s.blocksOk > 0;
        FileModem::Heard out;
        out.signal = sinceBlock_ < kHold ? Signal::Receiving : any ? Signal::Ended : Signal::Searching;
        out.details[QStringLiteral("mode")] = any ? QString::fromLatin1(dl::stageName(stage_)) : QString();
        out.measured = any;
        out.snrDb = s.snrDb;
        out.offsetHz = s.offsetHz;
        out.id = s.bytes > 0 ? std::int64_t(s.id) : -1;
        out.name = s.name;
        out.callsign = s.callsign;
        out.received = s.bytesReceived;
        out.total = s.bytes;
        out.done = s.fileDone;
        out.segments = boxesOf(s);
        dl::Partial partial = receiver_.partial();
        out.start = std::move(partial.data);
        out.holes = partsOf(partial.missing);
        for (const dl::Unfinished& u : receiver_.unfinished()) {
            if (u.name == dl::kRequestName) {
                continue; // nobody can repeat a request
            }
            FileModem::Gap gap{std::int64_t(u.id), 1, u.bytes, partsOf(u.missing), u.name,
                               [request = dl::Request{u.id, u.bytes, u.missing}] {
                                   return FileModem::AirFile{dl::kRequestName, {}, dl::writeRequest(request), -1};
                               },
                               // Short anyway, so never faster than QPSK 1/2.
                               wayWith(std::min(u.stage, dl::Stage::Qpsk1_2))};
            if (gap.id == out.id) {
                out.gap = std::move(gap);
            } else {
                out.older.push_back(std::move(gap));
            }
        }
        return out;
    }

private:
    // Between two blocks the next one is not known yet for a moment.
    static constexpr std::size_t kHold = FileModem::kFeedRateHz / 2;
    dl::Receiver receiver_;
    std::size_t sinceBlock_ = kHold; // samples
    std::uint64_t blocks_ = 0;       // received, at the last look
    bool newSignal_ = true;          // no block of it received yet
    dl::Stage stage_ = dl::Stage::Bpsk1_2;
};

} // namespace

AltModem::AltModem(QObject* parent)
    : FileModem({QStringLiteral("altmodem"), QStringLiteral("ALT-Modem"), "styxmtr.altmodem", "plutotrx-altmod", true,
                 1},
                parent) {
    begin({{QStringLiteral("stage"), int(dl::Stage::Qpsk1_2)},
           {QStringLiteral("reserve"), 10},
           {QStringLiteral("size"), 640},
           {QStringLiteral("quality"), QStringLiteral("normal")}});
}

AltModem::~AltModem() {
    shutDown();
}

QStringList AltModem::stages() const {
    QStringList out;
    for (int i = 0; i < dl::kStages; ++i) {
        out << QString::fromLatin1(dl::stageName(dl::Stage(i)));
    }
    return out;
}

std::unique_ptr<FileModem::Ear> AltModem::makeEar(std::function<void(const AirFile&)> onFile) const {
    return std::make_unique<AltEar>(std::move(onFile));
}

bool AltModem::isRequest(const std::string& name) const {
    return name == dl::kRequestName;
}

std::optional<FileModem::Request> AltModem::readRequest(const AirFile& file) const {
    const std::optional<dl::Request> request = dl::readRequest(file.data);
    if (!request) {
        return std::nullopt;
    }
    return Request{std::int64_t(request->id), 1, partsOf(request->missing)};
}

bool AltModem::allowed(const QString& key, const QVariant& value) const {
    bool number = false;
    const int n = value.toInt(&number);
    if (key == QLatin1String("reserve")) {
        return number && (n == 0 || n == 10 || n == 20);
    }
    return key == QLatin1String("stage") && number && n >= 0 && n < dl::kStages;
}

FileModem::Way AltModem::wayFor(std::size_t bytes) const {
    const auto stage = dl::Stage(txFormat().value(QStringLiteral("stage")).toInt());
    const int percent = txFormat().value(QStringLiteral("reserve")).toInt();
    Way way = wayWith(stage, percent);
    const std::string name(30, 'x'); // about as long as most
    if (const int spare = dl::spareBlocks(stage, 1 + name.size() + bytes, percent); spare > 0) {
        // Half a block more: a code word with less than half missing may still come through.
        const double with = way.seconds(name, bytes, {});
        const double block = (with - dl::txSeconds(stage, name, bytes)) / spare;
        way.spare = (spare + 0.5) * block / with;
    }
    return way;
}

FileModem::Way AltModem::wayToRepeat(const Way& way) const {
    return wayWith(dl::Stage(std::max(0, way.step - 1)));
}

// The number of a transfer comes from its content, so the name needs no digits.
std::string AltModem::airName(const QString& path, const sstvimage::Prepared& file) const {
    return (QFileInfo(path).completeBaseName().left(40) + QLatin1Char('.')).toStdString() + file.extension;
}

sstvimage::Prepared AltModem::prepare(const std::vector<std::uint8_t>& file, int size,
                                      strippicture::Quality quality) const {
    return sstvimage::prepareStrips(file, size, quality);
}

AltModem::Advice AltModem::adviseFor(double snrDb) {
    Advice out;
    out.weak = snrDb < kSafeDb[0] + kReserveDb;
    while (out.stage + 1 < dl::kStages && snrDb >= kSafeDb[std::size_t(out.stage) + 1] + kReserveDb) {
        ++out.stage;
    }
    if (out.stage + 1 < dl::kStages) {
        out.nextStage = out.stage + 1;
        out.missingDb = kSafeDb[std::size_t(out.nextStage)] + kReserveDb - snrDb;
    }
    return out;
}

QVariantMap AltModem::adviceFor(double snrDb) const {
    const Advice a = adviseFor(snrDb);
    return {{QStringLiteral("stage"), a.stage},
            {QStringLiteral("weak"), a.weak},
            {QStringLiteral("nextStage"), a.nextStage},
            {QStringLiteral("missingDb"), a.missingDb}};
}

QStringList AltModem::adviceKeys() const {
    return {QStringLiteral("stage")};
}

} // namespace styxmtr::app
