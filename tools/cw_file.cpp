// Reads CW from a recording the way the live path will: receive filter at the pitch, a
// slow level control, then dsp::cw::Decoder. Takes I/Q files.
//
//   styxmtr-cw-file <model.onnx> <file> [--khz F] [--from S] [--seconds S] [--pitch HZ] [--width HZ]
//
// --khz is the frequency of the station (the carrier) in an I/Q file. Prints one line per
// transmission with time, tone and text, then the computing time.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "core/numtext.h"
#include "dsp/cw_decoder.h"
#include "dsp/filters.h"
#include "dsp/resample.h"
#include "iq/wav_iq.h"

using namespace styxmtr;

namespace {

double number(const char* text) {
    return numtext::parseDouble(text);
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: styxmtr-cw-file <model.onnx> <file> [--khz F] [--from S] [--seconds S] "
                             "[--pitch HZ] [--width HZ]\n");
        return 2;
    }
    double khz = 0.0;
    double from = 0.0;
    double seconds = 1e9;
    double pitch = 600.0;
    double width = 500.0;
    for (int i = 3; i + 1 < argc; i += 2) {
        const std::string key = argv[i];
        double* target = key == "--khz"       ? &khz
                         : key == "--from"    ? &from
                         : key == "--seconds" ? &seconds
                         : key == "--pitch"   ? &pitch
                         : key == "--width"   ? &width
                                              : nullptr;
        if (target == nullptr) {
            std::fprintf(stderr, "unknown option %s\n", key.c_str());
            return 2;
        }
        *target = number(argv[i + 1]);
    }
    try {
        std::ifstream modelFile(argv[1], std::ios::binary);
        const std::vector<char> model((std::istreambuf_iterator<char>(modelFile)), std::istreambuf_iterator<char>());
        dsp::cw::Decoder decoder(model, pitch);
        iq::WavIqReader reader;
        if (const std::string error = reader.open(argv[2]); !error.empty()) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        const double rate = reader.sampleRateHz();
        dsp::Nco nco(rate, reader.centerHz() - khz * 1000.0);
        dsp::Decimator down(rate, dsp::kAudioRateHz, 5000.0);
        dsp::FractionalResampler exact(down.rateOut(), dsp::kAudioRateHz);
        dsp::Fir filter(dsp::lowpass(width / 2.0, dsp::kAudioRateHz, dsp::windowTaps(100.0, dsp::kAudioRateHz)));
        dsp::Nco toPitch(dsp::kAudioRateHz, pitch);
        dsp::CVec block(std::size_t(rate / 10.0));
        double level = 0.0;
        double at = 0.0;
        double spent = 0.0;
        std::int64_t audioSamples = 0;
        std::string line;
        double tone = 0.0;
        double begun = 0.0;
        const auto show = [&](const std::vector<dsp::cw::Event>& events) {
            for (const dsp::cw::Event& e : events) {
                switch (e.kind) {
                case dsp::cw::Event::Kind::Begin:
                    line.clear();
                    tone = e.toneHz;
                    begun = at;
                    break;
                case dsp::cw::Event::Kind::Text:
                    line += e.text;
                    break;
                case dsp::cw::Event::Kind::End:
                    std::printf("%7s s  %6s Hz  %s\n", numtext::fixed(begun, 1).c_str(),
                                numtext::fixed(tone, 1).c_str(), line.c_str());
                    break;
                }
            }
        };
        while (at < from + seconds && reader.read(block) == block.size()) {
            at += double(block.size()) / rate;
            if (at < from) {
                continue;
            }
            dsp::CVec iq48 = toPitch(filter(exact(down(nco(block)))));
            dsp::FVec audio(iq48.size());
            for (std::size_t i = 0; i < audio.size(); ++i) {
                level = std::max(double(std::abs(iq48[i])), level * (1.0 - 1.0 / dsp::kAudioRateHz));
                audio[i] = float(iq48[i].real() / std::max(level, 1e-9) * 0.3);
            }
            audioSamples += std::int64_t(audio.size());
            const auto start = std::chrono::steady_clock::now();
            const auto events = decoder.feed(audio);
            spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            show(events);
        }
        show(decoder.flush());
        const double audioS = double(audioSamples) / dsp::kAudioRateHz;
        std::printf("%s s audio, %d windows, %s %% of one core\n", numtext::fixed(audioS, 1).c_str(),
                    decoder.windowsRun(), numtext::fixed(100.0 * spent / std::max(audioS, 0.1), 2).c_str());
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
