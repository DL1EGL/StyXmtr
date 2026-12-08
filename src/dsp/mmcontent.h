// What the multimedia beacon transmits: DX cluster, skimmer, spectra, files.
// Port of plutotrx/dsp/mmcontent.py (the Python predecessor in the AdalmPluto
// project); the format and the reasoning are documented there.
//
// Files arrive in frames; incomplete ones are kept in <store>/.partial as one
// JSON file per file (the same format as in Python, each reads the other's store)
// and survive a restart. Pieces without a header are only assigned when one of
// them matches a known file by content.
#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "dsp/hsframe.h"
#include "wire/value.h"

namespace styxmtr::dsp::mmcontent {

using hsframe::Bytes;

inline constexpr int kSubDx = 0;
inline constexpr int kSubNb = 1;
inline constexpr int kSubSkimmer = 2;
inline constexpr int kSubWb = 3;
inline constexpr double kNbStartHz = 10'489'475'000.0;
inline constexpr double kNbStepHz = 2'000.0;
inline constexpr int kNbValues = 275;
inline constexpr double kWbStartHz = 10'491'500'000.0;
inline constexpr double kWbStepHz = 30'000.0;
inline constexpr int kWbValues = 266;
inline constexpr std::size_t kKeepLines = 100;
inline constexpr int kFirstData = 164;
inline constexpr int kNextData = hsframe::kPayloadLen;
inline constexpr int kMaxFileBytes = 200'000;
inline constexpr std::uint64_t kMaxUnpackedBytes = 2'000'000;
inline constexpr double kRunGapS = 30.0;
inline constexpr std::size_t kKeepOrphans = 20;
inline const std::string kPartialDir = ".partial";
inline constexpr double kSaveEveryS = 10.0;
inline constexpr double kKeepPartialS = 3 * 86'400.0;

std::vector<int> unpack6(const Bytes& data, int count);
// A file name received over the air, made safe so it leads nowhere but into the folder.
// name is Latin-1 (like Python's decode("latin-1")).
std::string safeName(const std::string& name, const std::string& fallback, bool utf8 = false);
int framesFor(int size);
// Latin-1 to UTF-8 (for the wire protocol).
std::string latin1ToUtf8(const std::string& text);

struct FileInfo {
    std::string name; // Latin-1
    int size = 0;
    int fileType = 0;
    int fileId = 0;
    std::map<int, Bytes> parts;
    bool complete = false;
    std::vector<std::string> saved;
    double lastSeen = 0.0;
    int frames() const { return framesFor(size); }
};

class FileCollector {
public:
    explicit FileCollector(std::optional<std::filesystem::path> storeDir, double now);

    void add(const hsframe::Frame& frame, double now);
    void flush(double now);
    wire::Value status() const;

private:
    using Key = std::pair<int, int>;
    struct Run {
        std::optional<Key> key;
        int lastCounter = 0;
        double lastTime = 0.0;
        std::map<int, Bytes> parts;
    };

    bool continues(const Run& run, const hsframe::Frame& frame, double now) const;
    void first(const hsframe::Frame& frame, double now);
    void store(FileInfo& info, int counter, const Bytes& payload, double now);
    void closeRun();
    void adoptOrphans(FileInfo& info, double now);
    void finish(FileInfo& info);
    void saveDue(double now);
    std::filesystem::path partialPath(const Key& key) const;
    void load(double now);
    FileInfo& info(const Key& key) { return files_.at(key); }

    std::optional<std::filesystem::path> storeDir_;
    std::map<Key, FileInfo> files_;
    std::vector<Key> order_; // order of creation (like a dict)
    std::optional<Run> run_;
    std::deque<Run> orphans_;
    std::set<Key> dirty_;
    double savedAt_ = 0.0;
};

// Everything that was read, kept across device changes.
class BeaconContent {
public:
    explicit BeaconContent(std::optional<std::filesystem::path> storeDir, std::optional<double> loadNow = {});

    void add(const hsframe::Frame& frame, double now);
    void flush();
    void flush(double now);
    wire::Value status() const;

private:
    void external(const Bytes& payload, double now);

    mutable std::mutex mutex_;
    FileCollector files_;
    std::deque<wire::Value> spots_;
    std::deque<wire::Value> skimmer_;
    std::optional<wire::Value> nb_;
    std::optional<wire::Value> wb_;
    std::int64_t frames_ = 0;
    std::map<int, std::int64_t> byType_;
    std::deque<std::pair<int, Bytes>> seenText_;
};

} // namespace styxmtr::dsp::mmcontent
