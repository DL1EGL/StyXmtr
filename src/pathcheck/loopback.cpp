#include "pathcheck/loopback.h"

#include <stdexcept>

#include "core/bands.h"
#include "core/qo100.h"
#include "dsp/rx_chain.h"
#include "dsp/txchain.h"
#include "wire/value.h"

namespace styxmtr::pathcheck {

core::Config neutralConfig(const core::Config& cfg) {
    wire::Value values = cfg.values();
    values.set("tx_comp_level", wire::Value::integer(0));
    values.set("tx_clip_db", wire::Value::number(0.0));
    values.set("tx_presence_db", wire::Value::number(0.0));
    values.set("tx_highpass_hz", wire::Value::number(100.0));
    values.set("agc_mode", wire::Value::string("aus"));
    return core::Config::fromDict(values);
}

LevelARun runLevelA(const FVec& audio, const core::Config& cfg, const std::string& mode, double downlinkHz,
                    const std::string& tbw, double pilotHz) {
    if (bands::directBand(downlinkHz)) {
        throw std::invalid_argument("Ebene A misst auf QO-100, nicht auf einem direkten Band");
    }
    const double rate = cfg.number("tx_sample_rate_hz");
    const double txLo = cfg.effectiveTxLoHz(qo100::downlinkToUplink(downlinkHz));
    dsp::TxChain tx(rate, txLo, mode, cfg, double(cfg.integer("audio_rate_hz")));
    const double verschiebung = tx.tune(downlinkHz);
    if (!tbw.empty()) {
        tx.setBandwidth(tbw);
    }
    dsp::TxAudioChain& a = tx.audio();
    a.setCompLevel(int(cfg.integer("tx_comp_level")));
    a.setClip(cfg.number("tx_clip_db"));
    a.setPresence(cfg.number("tx_presence_db"));
    a.setHighpass(cfg.number("tx_highpass_hz"));
    const double rxLo = qo100::downlinkToIf(downlinkHz, cfg.number("lnb_lo_hz")) - verschiebung;
    dsp::RxChain rx(tx.deviceRateHz(), rxLo, cfg, mode);
    rx.tune(downlinkHz, 0.0);

    LevelARun out;
    out.tap = std::make_unique<IqTap>(tx.deviceRateHz(), tapCentres(verschiebung, mode, pilotHz));
    FVec block;
    for (std::size_t i = 0; i < audio.size(); i += kBlock) {
        block.assign(audio.begin() + std::ptrdiff_t(i),
                     audio.begin() + std::ptrdiff_t(std::min(audio.size(), i + kBlock)));
        const dsp::CVec iq = tx(block);
        if (iq.empty()) {
            continue;
        }
        out.tap->feed(iq);
        const FVec y = rx(iq);
        out.audio.insert(out.audio.end(), y.begin(), y.end());
    }
    Stages& s = out.stages;
    s.mode = mode;
    s.tbw = a.bandwidth();
    s.compLevel = a.compressor().level();
    s.clipDb = a.clipDb();
    s.presenceDb = a.presenceDb();
    s.highpassHz = a.highpassHz();
    s.alc = tx.alc() != nullptr;
    s.driveDbfs = cfg.number("tx_drive_dbfs");
    s.rxAgc = cfg.text("agc_mode");
    s.rxFilter = rx.channel().preset();
    s.rxNr = "aus";
    s.txRateHz = tx.deviceRateHz();
    return out;
}

} // namespace styxmtr::pathcheck
