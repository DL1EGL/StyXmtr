// Decodes HamDRM (digital SSTV) from a recording, WAV or MP3, without a device, or
// writes the audio of a transmission to a WAV file.
//
//   styxmtr-hamdrm-file <recording> [--out <folder>]
//   styxmtr-hamdrm-file --send <file> <new.wav> <callsign> <mode> <kHz> <QAM> <normal|high> <RS 0-4>
//
// Prints what was received. With --out it writes the files into the folder; an
// existing file is never overwritten, the new one gets a number. Exit code 0 if
// at least one file is complete, otherwise 1.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include <QCoreApplication>
#include <QStringList>

#include "app/audio_file.h"
#include "app/sstv_image.h"
#include "core/numtext.h"
#include "dsp/hamdrm.h"
#include "dsp/hamdrm_tx.h"

using namespace styxmtr;
namespace fs = std::filesystem;

namespace {

fs::path freePath(const fs::path& folder, const std::string& name) {
    fs::path path = folder / name;
    for (int n = 2; fs::exists(path); ++n) {
        path = folder /
               (fs::path(name).stem().string() + "-" + std::to_string(n) + fs::path(name).extension().string());
    }
    return path;
}

const char* pictureError(app::sstvimage::Error error) {
    using app::sstvimage::Error;
    switch (error) {
    case Error::Unsupported:
        return "picture in a format without a decoder here";
    case Error::TooLarge:
        return "picture too large";
    case Error::Damaged:
        return "damaged picture";
    case Error::NotAPicture:
    case Error::None:
        break;
    }
    return "not a picture";
}

int send(const QStringList& args) {
    std::ifstream in(fs::path(args[2].toStdWString()), std::ios::binary);
    dsp::hamdrm::TxFile file;
    file.name = fs::path(args[2].toStdWString()).filename().string();
    file.callsign = args[4].toStdString();
    file.data.assign(std::istreambuf_iterator<char>(in), {});
    dsp::hamdrm::TxFormat format;
    format.mode = args[5].isEmpty() ? ' ' : args[5][0].toLatin1();
    format.bandwidthKhz = args[6].toDouble();
    format.qam = args[7].toInt();
    format.highProtection = args[8] == QLatin1String("high");
    format.reedSolomon = args[9].toInt();
    try {
        const dsp::hamdrm::Transmission t = dsp::hamdrm::transmission(format, file);
        std::vector<std::int16_t> pcm;
        pcm.reserve(t.audio.size());
        for (const float v : t.audio) {
            pcm.push_back(std::int16_t(std::lround(double(v) * 32'767.0)));
        }
        app::audiofile::WavWriter out;
        if (!out.open(fs::path(args[3].toStdWString()), dsp::hamdrm::kTxRateHz) || !out.write(pcm.data(), pcm.size()) ||
            !out.close()) {
            std::fprintf(stderr, "cannot write the WAV file\n");
            return 2;
        }
        std::printf("%zu bytes, %d segments, %s s, peak %s dB over mean\n", file.data.size(), t.segments,
                    numtext::fixed(t.seconds, 1).c_str(), numtext::fixed(t.crestDb, 1).c_str());
        return 0;
    } catch (const std::invalid_argument& why) {
        std::fprintf(stderr, "%s\n", why.what());
        return 2;
    }
}

} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() == 10 && args[1] == QLatin1String("--send")) {
        return send(args);
    }
    const bool toFolder = args.size() == 4 && args[2] == QLatin1String("--out");
    if (args.size() != 2 && !toFolder) {
        std::fprintf(stderr,
                     "usage: styxmtr-hamdrm-file <recording> [--out <folder>]\n"
                     "       styxmtr-hamdrm-file --send <file> <new.wav> <callsign> <A|B|E> <2.3|2.5> <4|16|64> "
                     "<normal|high> <RS 0-4>\n");
        return 2;
    }
    constexpr int kRate = 48'000;
    app::audiofile::Reader reader;
    const std::string why = reader.open(fs::path(args[1].toStdWString()), kRate);
    if (!why.empty()) {
        std::fprintf(stderr, "%s\n", why.c_str());
        return 2;
    }
    const fs::path folder = toFolder ? fs::path(args[3].toStdWString()) : fs::path();
    int files = 0;
    bool writeFailed = false;
    dsp::hamdrm::Receiver receiver(kRate);
    receiver.onFile([&](const dsp::hamdrm::File& f) {
        ++files;
        std::printf("%s  %zu bytes  %s  from %s\n", f.name.c_str(), f.data.size(), f.mime.c_str(),
                    f.callsign.empty() ? "?" : f.callsign.c_str());
        const app::sstvimage::Picture picture = app::sstvimage::decode(f.data);
        if (picture.error == app::sstvimage::Error::None) {
            std::printf("  picture, %d x %d\n", picture.image.width(), picture.image.height());
        } else {
            std::printf("  %s\n", pictureError(picture.error));
        }
        if (!toFolder) {
            return;
        }
        std::error_code ec;
        fs::create_directories(folder, ec);
        std::ofstream out(freePath(folder, f.name), std::ios::binary);
        out.write(reinterpret_cast<const char*>(f.data.data()), std::streamsize(f.data.size()));
        out.close();
        if (!out) {
            std::fprintf(stderr, "cannot write %s\n", f.name.c_str());
            writeFailed = true;
        }
    });
    std::array<std::int16_t, 4'800> pcm{};
    std::vector<float> x;
    const auto feed = [&](std::size_t n) {
        x.assign(n, 0.0F);
        for (std::size_t i = 0; i < n; ++i) {
            x[i] = float(pcm[i]) / 32'768.0F;
        }
        receiver.feed(x.data(), n);
    };
    while (const std::size_t n = reader.read(pcm.data(), pcm.size())) {
        feed(n);
    }
    const dsp::hamdrm::Status s = receiver.status();
    // The receiver decodes a frame only when the symbols after it are in.
    pcm.fill(0);
    for (int i = 0; i < 20; ++i) {
        feed(pcm.size());
    }
    if (s.mode == '\0') {
        std::printf("no HamDRM signal found\n");
        return writeFailed ? 2 : 1;
    }
    const dsp::hamdrm::Status end = receiver.status();
    std::printf("mode %c, %s kHz, %d-QAM, %s protection, S/N %s dB, offset %s Hz, frames %llu good %llu bad\n", s.mode,
                numtext::fixed(s.bandwidthKhz, 1).c_str(), s.qam, s.highProtection ? "high" : "normal",
                numtext::fixed(s.snrDb, 1).c_str(), numtext::fixed(s.offsetHz, 1).c_str(),
                static_cast<unsigned long long>(end.framesOk), static_cast<unsigned long long>(end.framesBad));
    if (!end.fileDone && end.segmentsReceived > 0) {
        std::printf("incomplete: %s, %d of %s segments\n", end.name.empty() ? "?" : end.name.c_str(),
                    end.segmentsReceived, end.segmentsTotal > 0 ? std::to_string(end.segmentsTotal).c_str() : "?");
    }
    return writeFailed ? 2 : files > 0 ? 0 : 1;
}
