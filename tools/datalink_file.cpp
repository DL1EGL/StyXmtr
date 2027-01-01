// The own data mode (src/dsp/datalink.h) without a device: decodes a recording, WAV or
// MP3, writes the audio of a transmission to a WAV file, or measures the mode on a
// simulated radio path.
//
//   styxmtr-datalink-file <recording> [--out <folder>]
//   styxmtr-datalink-file --send <file> <new.wav> <callsign> <stage 0-5> [reserve in percent]
//   styxmtr-datalink-file --measure <stage 0-5> <bytes> <S/N dB> <tries> [linewidth Hz] [offset Hz]
//   styxmtr-datalink-file --noise <minutes>     counts what the receiver takes for a signal
//
// With --out it writes the files into the folder; an existing file is never overwritten,
// the new one gets a number. Exit code 0 if at least one file is complete, otherwise 1.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <QCoreApplication>
#include <QStringList>

#include "app/audio_file.h"
#include "core/numtext.h"
#include "datalink_channel.h"
#include "dsp/datalink.h"

using namespace styxmtr;
namespace fs = std::filesystem;
namespace dl = dsp::datalink;

namespace {

fs::path freePath(const fs::path& folder, const std::string& name) {
    fs::path path = folder / name;
    for (int n = 2; fs::exists(path); ++n) {
        path = folder /
               (fs::path(name).stem().string() + "-" + std::to_string(n) + fs::path(name).extension().string());
    }
    return path;
}

// -1 if it is no stage.
int stageOf(const QString& text) {
    bool ok = false;
    const int number = text.toInt(&ok);
    return ok && number >= 0 && number < dl::kStages ? number : -1;
}

int send(const QStringList& args) {
    const int stage = stageOf(args[5]);
    const fs::path path(args[2].toStdWString());
    std::ifstream in(path, std::ios::binary);
    dl::TxFile file{path.filename().string(), args[4].toStdString(), {}};
    file.data.assign(std::istreambuf_iterator<char>(in), {});
    if (stage < 0) {
        std::fprintf(stderr, "no such stage\n");
        return 2;
    }
    try {
        const dl::Transmission t = dl::transmission(dl::Stage(stage), file, {}, args.size() > 6 ? args[6].toInt() : 0);
        std::vector<std::int16_t> pcm;
        pcm.reserve(t.audio.size());
        for (const float v : t.audio) {
            pcm.push_back(std::int16_t(std::lround(double(v) * 32'767.0)));
        }
        app::audiofile::WavWriter out;
        if (!out.open(fs::path(args[3].toStdWString()), dl::kTxRateHz) || !out.write(pcm.data(), pcm.size()) ||
            !out.close()) {
            std::fprintf(stderr, "cannot write the WAV file\n");
            return 2;
        }
        std::printf("%s, %zu bytes, %d blocks, %s s, peak %s dB over mean\n", dl::stageName(dl::Stage(stage)),
                    file.data.size(), t.blocks, numtext::fixed(t.seconds, 1).c_str(),
                    numtext::fixed(t.crestDb, 1).c_str());
        return 0;
    } catch (const std::invalid_argument& why) {
        std::fprintf(stderr, "%s\n", why.what());
        return 2;
    }
}

int measure(const QStringList& args) {
    const int stage = stageOf(args[2]);
    const int bytes = args[3].toInt();
    const double snr = args[4].toDouble();
    const int tries = args[5].toInt();
    const double linewidth = args.size() > 6 ? args[6].toDouble() : 0.0;
    const double offset = args.size() > 7 ? args[7].toDouble() : 0.0;
    if (stage < 0 || bytes < 1 || bytes > 1'000'000 || tries < 1) {
        std::fprintf(stderr, "wrong numbers\n");
        return 2;
    }
    std::atomic<int> next{0};
    std::atomic<int> good{0};
    std::atomic<long long> spent{0}; // microseconds in the receiver
    std::atomic<long long> signal{0};
    std::atomic<long long> snrSum{0};
    const auto work = [&] {
        for (int i = next++; i < tries; i = next++) {
            std::mt19937 random(std::uint32_t(i) + 1);
            const auto between = [&random](double low, double high) {
                return low + (high - low) * double(random()) / 4294967296.0;
            };
            dl::TxFile file{"m", "DL1EGL", {}};
            for (int b = 0; b < bytes; ++b) {
                file.data.push_back(std::uint8_t(random() >> 24U));
            }
            const dl::Transmission t = dl::transmission(dl::Stage(stage), file);
            datalinkchannel::Path path;
            path.snrDb = snr;
            path.offsetHz = offset + between(-30.0, 30.0);
            path.driftHzS = between(-0.5, 0.5);
            path.clockPpm = between(-20.0, 20.0);
            path.linewidthHz = linewidth;
            path.seed = random();
            const dsp::FVec audio = datalinkchannel::pass(t.audio, dl::kTxRateHz, path);
            dl::Receiver receiver(dl::kTxRateHz);
            bool same = false;
            receiver.onFile([&](const dl::File& f) { same = f.data == file.data; });
            const auto start = std::chrono::steady_clock::now();
            receiver.feed(audio.data(), audio.size());
            spent +=
                std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
            signal += (long long)(t.seconds * 1e6);
            if (same) {
                ++good;
                snrSum += std::llround(receiver.status().snrDb * 1'000.0);
            }
        }
    };
    std::vector<std::thread> threads;
    for (unsigned i = 0; i < std::max(1U, std::thread::hardware_concurrency() / 2); ++i) {
        threads.emplace_back(work);
    }
    for (std::thread& t : threads) {
        t.join();
    }
    std::printf("%-10s %6d bytes  S/N %5s dB  %d of %d  reads %s dB  load %s %%\n", dl::stageName(dl::Stage(stage)),
                bytes, numtext::fixed(snr, 1).c_str(), good.load(), tries,
                good > 0 ? numtext::fixed(double(snrSum) / 1'000.0 / good, 1).c_str() : "-",
                numtext::fixed(100.0 * double(spent) / double(signal), 1).c_str());
    return good > 0 ? 0 : 1;
}

int noise(int minutes) {
    std::atomic<int> next{0};
    std::atomic<unsigned long long> wrong{0};
    const auto work = [&] {
        for (int i = next++; i < minutes; i = next++) {
            datalinkchannel::Noise source(std::uint32_t(i) + 1);
            dsp::FVec audio(std::size_t(60 * dl::kTxRateHz));
            for (float& v : audio) {
                v = float(0.1 * source());
            }
            audio.resize(audio.size() + std::size_t(10 * dl::kTxRateHz), 0.0F); // the longest block
            dl::Receiver receiver(dl::kTxRateHz);
            receiver.feed(audio.data(), audio.size());
            wrong += receiver.status().blocksBad + receiver.status().blocksOk;
        }
    };
    std::vector<std::thread> threads;
    for (unsigned i = 0; i < std::max(1U, std::thread::hardware_concurrency() / 2); ++i) {
        threads.emplace_back(work);
    }
    for (std::thread& t : threads) {
        t.join();
    }
    std::printf("%d minutes of noise, %llu signals that were none\n", minutes, wrong.load());
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    if ((args.size() == 6 || args.size() == 7) && args[1] == QLatin1String("--send")) {
        return send(args);
    }
    if (args.size() >= 6 && args.size() <= 8 && args[1] == QLatin1String("--measure")) {
        return measure(args);
    }
    if (args.size() == 3 && args[1] == QLatin1String("--noise")) {
        return noise(args[2].toInt());
    }
    const bool toFolder = args.size() == 4 && args[2] == QLatin1String("--out");
    if (args.size() != 2 && !toFolder) {
        std::fprintf(
            stderr,
            "usage: styxmtr-datalink-file <recording> [--out <folder>]\n"
            "       styxmtr-datalink-file --send <file> <new.wav> <callsign> <stage 0-5> [reserve in percent]\n"
            "       styxmtr-datalink-file --measure <stage 0-5> <bytes> <S/N dB> <tries> [linewidth Hz] [offset Hz]\n"
            "       styxmtr-datalink-file --noise <minutes>\n"
            "stages:");
        for (int i = 0; i < dl::kStages; ++i) {
            std::fprintf(stderr, " %d %s%s", i, dl::stageName(dl::Stage(i)), i + 1 < dl::kStages ? "," : "\n");
        }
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
    dl::Receiver receiver(kRate);
    receiver.onFile([&](const dl::File& f) {
        ++files;
        std::printf("%s  %zu bytes  from %s\n", f.name.c_str(), f.data.size(),
                    f.callsign.empty() ? "?" : f.callsign.c_str());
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
    // The last block needs a few samples after it.
    pcm.fill(0);
    feed(pcm.size());
    const dl::Status s = receiver.status();
    if (s.blocksOk == 0) {
        std::printf("no signal found, %llu damaged blocks\n", static_cast<unsigned long long>(s.blocksBad));
        return writeFailed ? 2 : 1;
    }
    std::printf("%s, S/N %s dB, offset %s Hz, blocks %llu good %llu bad\n", dl::stageName(s.stage),
                numtext::fixed(s.snrDb, 1).c_str(), numtext::fixed(s.offsetHz, 1).c_str(),
                static_cast<unsigned long long>(s.blocksOk), static_cast<unsigned long long>(s.blocksBad));
    if (!s.fileDone) {
        std::printf("incomplete: %s, %d of %d bytes\n", s.name.empty() ? "?" : s.name.c_str(), s.bytesReceived,
                    s.bytes);
    }
    return writeFailed ? 2 : files > 0 ? 0 : 1;
}
