// styxmtr-pathcheck: the path checker, layer A.
//
// A fixed sequence of test signals goes through the own TX chain into the
// own RX chain, without a Pluto. The received signal is aligned and
// evaluated, every run ends up in a history - this shows whether a
// code change made the signal processing better or worse.
//
// Usage: styxmtr-pathcheck [--mode USB|LSB] [--profile file.json]
//         [--config file.json] [--as-configured] [--tbw WIDE|MID|NAR]
//         [--runs n] [--baseline] [--data-dir folder] [--speech file.wav]
//
// Without --config the configuration defaults apply: a run then depends only
// on the code, not on the own settings.
#include <QCoreApplication>

#include <clocale>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "core/config.h"
#include "pathcheck/run.h"
#include "wire/json.h"

#ifdef _WIN32
#include <windows.h>
#endif

using namespace styxmtr;

namespace {

std::string option(const std::vector<std::string>& args, const std::string& name) {
    for (std::size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] == name) {
            return args[i + 1];
        }
    }
    return {};
}

bool flag(const std::vector<std::string>& args, const std::string& name) {
    for (const std::string& a : args) {
        if (a == name) {
            return true;
        }
    }
    return false;
}

void usage() {
    std::fprintf(stderr, "Aufruf: styxmtr-pathcheck [--level A] [--mode USB|LSB] [--profile datei.json]\n"
                         "        [--config datei.json] [--as-configured] [--tbw WIDE|MID|NAR] [--runs n]\n"
                         "        [--baseline] [--data-dir ordner] [--speech datei.wav]\n"
                         "Ebene A: Sendekette in Empfangskette, ohne Pluto. Gesendet wird nie.\n");
}

} // namespace

int main(int argc, char** argv) {
    Q_INIT_RESOURCE(pathcheck_data);
    Q_INIT_RESOURCE(core_resources);
    QCoreApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C");
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    const std::vector<std::string> args(argv + 1, argv + argc);
    if (flag(args, "--help") || flag(args, "-h")) {
        usage();
        return 2;
    }
    try {
        pathcheck::Profile profile = pathcheck::loadProfile(option(args, "--profile"));
        if (const std::string speech = option(args, "--speech"); !speech.empty()) {
            profile.sequence.speechWav = speech;
        }
        core::Config config;
        if (const std::string file = option(args, "--config"); !file.empty()) {
            std::ifstream in(file, std::ios::binary);
            if (!in) {
                std::fprintf(stderr, "Konfiguration %s lässt sich nicht lesen\n", file.c_str());
                return 2;
            }
            std::stringstream text;
            text << in.rdbuf();
            config = core::Config::fromDict(wire::parseJson(text.str()));
        }
        pathcheck::RunOptions options;
        if (const std::string v = option(args, "--level"); !v.empty()) {
            options.level = v;
        }
        if (const std::string v = option(args, "--mode"); !v.empty()) {
            options.mode = v;
        }
        if (const std::string v = option(args, "--runs"); !v.empty()) {
            options.runs = std::stoi(v);
        }
        options.dataDir = option(args, "--data-dir");
        options.asConfigured = flag(args, "--as-configured");
        options.tbw = option(args, "--tbw");
        options.baseline = flag(args, "--baseline");

        std::printf("Pfadprüfer, Ebene %s, %s - Profil %s\n", options.level.c_str(), options.mode.c_str(),
                    profile.name.c_str());
        std::fflush(stdout);
        const pathcheck::RunResult r = pathcheck::run(profile, config, options);
        std::printf("Lauf %d, abgelegt in %s\n\n%s", r.runId, r.folder.c_str(), r.console.c_str());
        for (const std::string& n : r.notes) {
            std::printf("Hinweis: %s\n", n.c_str());
        }
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "Pfadprüfer: %s\n", error.what());
        return 1;
    }
}
