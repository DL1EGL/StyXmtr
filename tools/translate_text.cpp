// Translates the lines of a text file as the transcription does (dsp/translation.h),
// for comparing with the reference and for timing, without a device.
//
//   styxmtr-translate-text <file> --from fr --to de [--threads N] [--ids] [--models DIR]
//
// --ids prints the token ids of the source instead (compared with SentencePiece).
#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "dsp/translation.h"

using namespace styxmtr::dsp::translation;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: styxmtr-translate-text <file> --from fr --to de [--threads N] [--ids] "
                             "[--models DIR]\n");
        return 2;
    }
    std::string from = "fr";
    std::string to = "de";
    int threads = 4;
    bool ids = false;
    std::vector<std::string> folders = developmentModelDirs();
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--from" && i + 1 < argc) {
            from = argv[++i];
        } else if (a == "--to" && i + 1 < argc) {
            to = argv[++i];
        } else if (a == "--threads" && i + 1 < argc) {
            threads = std::stoi(argv[++i]);
        } else if (a == "--ids") {
            ids = true;
        } else if (a == "--models" && i + 1 < argc) {
            folders.insert(folders.begin(), argv[++i]);
        }
    }
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) {
        std::fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }
    try {
        Translator translator(folders, threads);
        std::unique_ptr<MarianModel> model;
        if (ids) {
            model = std::make_unique<MarianModel>(translator.folderOf(from + "-" + to), threads);
        }
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (line.empty()) {
                continue;
            }
            if (ids) {
                std::string out;
                for (std::int64_t id : model->sourceIds(line)) {
                    out += (out.empty() ? "" : " ") + std::to_string(id);
                }
                std::printf("%s\n", out.c_str());
                continue;
            }
            const auto t0 = std::chrono::steady_clock::now();
            std::string why;
            const std::string text = translator.translate(line, from, to, &why);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            std::printf("%5.0f ms %s%s\n", ms, text.c_str(), why.empty() ? "" : (" [" + why + "]").c_str());
            std::fflush(stdout);
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
