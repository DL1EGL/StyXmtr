// The ALT-Modem (Adaptive LDPC Transfer) in the program: pictures, small files and
// messages with the own data mode of dsp/datalink.h, from one StyXmtr to another.
// Everything a file modem does stands in app/file_modem.h; here is what belongs to this
// one: the choice of the stage and of the spare blocks, requests by bytes (dsp/datalink_request.h) and what suits
// the measured S/N.
//
// Missing parts go out one stage sturdier than the first time, as that one was too fast
// for somebody. The receiver needs no setting: every block says how it was sent.
#pragma once

#include "app/file_modem.h"
#include "dsp/datalink.h"

namespace styxmtr::app {

class AltModem : public FileModem {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("AltModem kommt aus Radio")
    // The stages by name, slow and sturdy first; the index is the value of "stage"
    Q_PROPERTY(QStringList stages READ stages CONSTANT)

public:
    // What to send with at this S/N (in 3 kHz).
    struct Advice {
        int stage = 0;
        bool weak = false;       // not even the sturdiest one is safe
        int nextStage = -1;      // -1: none faster
        double missingDb = 0.0;  // what that one needs in addition
    };
    // Above the S/N at which 1500 of 1500 blocks came through.
    static constexpr double kReserveDb = 2.0;
    static Advice adviseFor(double snrDb);

    explicit AltModem(QObject* parent = nullptr);
    ~AltModem() override;

    QStringList stages() const;

protected:
    std::unique_ptr<Ear> makeEar(std::function<void(const AirFile&)> onFile) const override;
    bool isRequest(const std::string& name) const override;
    std::optional<Request> readRequest(const AirFile& file) const override;
    bool allowed(const QString& key, const QVariant& value) const override; // stage (0 to 5), reserve (percent)
    Way wayFor(std::size_t bytes) const override;
    Way wayToRepeat(const Way& way) const override;
    std::string airName(const QString& path, const sstvimage::Prepared& file) const override;
    // As a preview and strips (app/strip_picture.h): other modems do not listen here.
    sstvimage::Prepared prepare(const std::vector<std::uint8_t>& file, int size,
                                strippicture::Quality quality) const override;
    // stage, weak, nextStage and missingDb
    QVariantMap adviceFor(double snrDb) const override;
    QStringList adviceKeys() const override;
};

} // namespace styxmtr::app
