// Digital SSTV (HamDRM) in the program, as QSSTV and EasyPal send it. Everything a file
// modem does stands in app/file_modem.h; here is what belongs to HamDRM alone: its
// receiver (dsp/hamdrm.h), the choice of mode, QAM, width and Reed-Solomon, requests as
// "Bad Segment Report" (dsp/hamdrm_bsr.h) and the names on the air.
//
// Messages are small text files, the way EasyPal does it.
#pragma once

#include "app/file_modem.h"
#include "dsp/hamdrm_tx.h"

namespace styxmtr::app {

class HamDrm : public FileModem {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("HamDrm kommt aus Radio")

public:
    // What to send with at this S/N (in 3 kHz) on QO-100. Always mode A: B and E need as
    // much, are slower, and what they are good for, echoes, the satellite does not have.
    struct Advice {
        int qam = 4;
        int rs = 1;
        bool weak = false;
        int nextQam = 0; // 0: none faster
        double missingDb = 0.0;
    };
    static constexpr double kReserveDb = 3.0; // above what was measured to be enough
    static Advice adviseFor(double snrDb);

    explicit HamDrm(QObject* parent = nullptr);
    ~HamDrm() override;

protected:
    std::unique_ptr<Ear> makeEar(std::function<void(const AirFile&)> onFile) const override;
    bool isRequest(const std::string& name) const override;
    std::optional<Request> readRequest(const AirFile& file) const override;
    // mode ("A", "B", "E"), qam (4, 16, 64), khz (2.3, 2.5), rs (0 to 4)
    bool allowed(const QString& key, const QVariant& value) const override;
    Way wayFor(std::size_t bytes) const override;
    std::string airName(const QString& path, const sstvimage::Prepared& file) const override;
    // mode, qam, rs, weak, nextQam and missingDb (what the next faster one needs in addition)
    QVariantMap adviceFor(double snrDb) const override;
    QStringList adviceKeys() const override;

private:
    dsp::hamdrm::TxFormat modemFormat(std::size_t bytes) const;
};

} // namespace styxmtr::app
