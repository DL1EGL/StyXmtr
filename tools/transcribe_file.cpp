// Runs a recording (WAV or MP3) through the transcription the way the live path
// does: voice detector, cutting at speech pauses, Whisper at temperature 0,
// language lock, repeat guard. Prints one line per section and the speed.
//
//   styxmtr-transcribe-file <file> [--model turbo|small|<path>] [--language auto|de|...]
//                           [--beam N] [--threads N] [--pause S] [--runs N] [--translate de|en]
//
// --runs repeats the whole file and reports whether every run gave the same text.
// --translate adds the translation under each section, as in the window.
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QString>

#include <chrono>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

#include "app/audio_file.h"
#include "dsp/translation.h"
#include "app/transcriber.h"
#include "core/numtext.h"
#include "dsp/transcription.h"
#include "dsp/whisper_runtime.h"

using namespace styxmtr;

namespace {

std::string clock(double s) {
    const int minutes = int(s) / 60;
    const std::string sec = numtext::fixed(s - 60.0 * minutes, 1);
    return (minutes < 10 ? "0" : "") + std::to_string(minutes) + ":" + (sec.size() < 4 ? "0" : "") + sec;
}

std::string f(double v, int digits) {
    return numtext::fixed(v, digits);
}

} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() < 2) {
        std::fprintf(stderr, "usage: styxmtr-transcribe-file <file> [--model turbo|small|<path>] "
                             "[--language auto|de|...] [--beam N] [--threads N] [--pause S] [--runs N]\n");
        return 2;
    }
    QString file;
    QString model = QStringLiteral("turbo");
    std::string language = "auto";
    int beam = 5;
    int threads = 0;
    int runs = 1;
    dsp::transcription::PipelineOptions cut;
    bool fit = false;
    std::string translateTo;
    for (int i = 1; i < args.size(); ++i) {
        const QString& a = args[i];
        const QString next = i + 1 < args.size() ? args[i + 1] : QString();
        if (a == QLatin1String("--model")) {
            model = next;
            ++i;
        } else if (a == QLatin1String("--language")) {
            language = next.toStdString();
            ++i;
        } else if (a == QLatin1String("--beam")) {
            beam = next.toInt();
            ++i;
        } else if (a == QLatin1String("--threads")) {
            threads = next.toInt();
            ++i;
        } else if (a == QLatin1String("--fit")) {
            fit = true;
        } else if (a == QLatin1String("--pause")) {
            cut.pauseS = next.toDouble();
            ++i;
        } else if (a == QLatin1String("--translate")) {
            translateTo = next.toStdString();
            ++i;
        } else if (a == QLatin1String("--runs")) {
            runs = std::max(1, next.toInt());
            ++i;
        } else {
            file = a;
        }
    }

    app::Transcriber finder;
    const QString modelPath = QFileInfo(model).isFile() ? model : finder.findModel(app::Transcriber::modelFile(model));
    const QString detectorPath = finder.findModel(app::Transcriber::detectorFile());
    if (modelPath.isEmpty() || detectorPath.isEmpty()) {
        std::fprintf(stderr, "model not found\n");
        return 1;
    }

    app::audiofile::Reader reader;
    if (const std::string why = reader.open(file.toStdString(), dsp::transcription::kRateHz); !why.empty()) {
        std::fprintf(stderr, "%s\n", why.c_str());
        return 1;
    }
    dsp::FVec audio;
    std::vector<std::int16_t> block(16'000);
    for (;;) {
        const std::size_t n = reader.read(block.data(), block.size());
        for (std::size_t i = 0; i < n; ++i) {
            audio.push_back(float(block[i]) / 32768.0f);
        }
        if (n < block.size()) {
            break;
        }
    }
    const double lengthS = double(audio.size()) / dsp::transcription::kRateHz;

    try {
        dsp::whisper::EngineOptions options;
        options.modelPath = modelPath.toStdString();
        options.beamSize = beam;
        options.threads = threads;
        options.fitEncoder = fit;
        const auto t0 = std::chrono::steady_clock::now();
        dsp::whisper::WhisperEngine engine(options);
        dsp::whisper::SileroDetector detector(detectorPath.toStdString());
        const double loadS = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("# %s, %s s, model %s (loaded in %s s), whisper.cpp %s, beam %d\n",
                    QFileInfo(file).fileName().toUtf8().constData(), f(lengthS, 0).c_str(),
                    QFileInfo(modelPath).fileName().toUtf8().constData(), f(loadS, 1).c_str(),
                    dsp::whisper::version().c_str(), beam);

        std::vector<std::string> folders;
        for (const QString& folder : finder.translationFolders()) {
            folders.push_back(folder.toStdString());
        }
        dsp::translation::Translator translator(folders,
                                                options.threads > 0 ? options.threads : dsp::whisper::defaultThreads());
        std::vector<std::string> texts;
        for (int run = 0; run < runs; ++run) {
            std::string all;
            double compute = 0.0;
            double translateS = 0.0;
            dsp::transcription::Pipeline pipeline(
                detector, engine,
                [&](const dsp::transcription::Section& s) {
                    compute += s.computeS;
                    all += s.text + "\n";
                    std::string calls;
                    for (const std::string& c : s.callsigns) {
                        calls += (calls.empty() ? " {" : ", ") + c;
                    }
                    calls += calls.empty() ? "" : "}";
                    std::printf("%s-%s (%s)%s %s%s\n", clock(s.startS).c_str(), clock(s.startS + s.lengthS).c_str(),
                                s.language.c_str(), s.repeatsCut ? " [cut]" : "", s.text.c_str(), calls.c_str());
                    if (!translateTo.empty() && s.language != translateTo) {
                        const auto t0 = std::chrono::steady_clock::now();
                        std::string why;
                        const std::string text = translator.translate(
                            QString::fromStdString(s.text).normalized(QString::NormalizationForm_KC).toStdString(),
                            s.language, translateTo, &why);
                        const double took =
                            std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                        translateS += took;
                        std::printf("            %s  %s%s (%s s)\n", translateTo.c_str(), text.c_str(),
                                    why.empty() ? "" : (" [" + why + "]").c_str(), f(took, 2).c_str());
                    }
                    std::fflush(stdout);
                },
                cut);
            pipeline.setLanguage(language);
            const auto r0 = std::chrono::steady_clock::now();
            // In pieces of 20 ms, like the audio thread delivers.
            constexpr std::size_t kPiece = 320;
            for (std::size_t i = 0; i < audio.size(); i += kPiece) {
                pipeline.push(audio.data() + i, std::min(kPiece, audio.size() - i));
            }
            pipeline.flush();
            const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - r0).count();
            std::printf("# run %d: RTF %s (whisper %s s, translation %s s, all %s s for %s s)\n", run + 1,
                        f(wall / lengthS, 2).c_str(), f(compute, 1).c_str(), f(translateS, 1).c_str(),
                        f(wall, 1).c_str(), f(lengthS, 0).c_str());
            texts.push_back(all);
        }
        if (runs > 1) {
            bool same = true;
            for (const std::string& t : texts) {
                same = same && t == texts.front();
            }
            std::printf("# %d runs %s\n", runs, same ? "identical" : "DIFFERENT");
        }
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "%s\n", failure.what());
        return 1;
    }
    return 0;
}
