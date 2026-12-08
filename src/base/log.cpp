#include "base/log.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <condition_variable>
#include <cstdio>
#include <deque>
#include <map>
#include <mutex>
#include <thread>

#include "base/threads.h"

namespace styxmtr::log {

namespace {

// Like LogRunner's RotatingFileHandler: 1 MB, three old files.
constexpr qint64 kFileBytes = 1'000'000;
constexpr int kBackups = 3;
// At most this many lines wait; beyond that the oldest one is dropped.
constexpr std::size_t kQueueLimit = 2000;

struct Line {
    std::string fileText;
    std::string stderrText;
};

class Writer {
public:
    void setup(const std::string& filePath, bool toStderr, Format format) {
        std::lock_guard lock(mutex_);
        filePath_ = filePath;
        toStderr_ = toStderr;
        format_ = format;
        if (!filePath_.empty()) {
            QDir().mkpath(QFileInfo(QString::fromStdString(filePath_)).absolutePath());
        }
        if (!thread_.joinable()) {
            stopping_ = false;
            thread_ = std::thread([this] { run(); });
        }
    }

    void stopStderr() {
        std::lock_guard lock(mutex_);
        toStderr_ = false;
    }

    void push(int level, const std::string& name, const std::string& text) {
        const std::string plain = std::string(levelName(level)) + " " + name + ": " + text;
        const QDateTime now = QDateTime::currentDateTime();
        const std::string stamped = now.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss,zzz")).toStdString() + " " + plain;
        {
            std::lock_guard lock(mutex_);
            if (filePath_.empty() && !toStderr_) {
                return;
            }
            Line line;
            if (!filePath_.empty()) {
                line.fileText = stamped + "\n";
            }
            if (toStderr_) {
                line.stderrText = (format_ == Format::Plain ? plain : stamped) + "\n";
            }
            if (queue_.size() >= kQueueLimit) {
                queue_.pop_front();
                ++dropped_;
            }
            queue_.push_back(std::move(line));
        }
        wake_.notify_one();
    }

    void shutdown() {
        {
            std::lock_guard lock(mutex_);
            stopping_ = true;
        }
        wake_.notify_one();
        if (thread_.joinable()) {
            thread_.join();
        }
    }

    ~Writer() { shutdown(); }

private:
    void rotate() {
        const QString path = QString::fromStdString(filePath_);
        if (QFileInfo(path).size() < kFileBytes) {
            return;
        }
        QFile::remove(path + "." + QString::number(kBackups));
        for (int i = kBackups - 1; i >= 1; --i) {
            QFile::rename(path + "." + QString::number(i), path + "." + QString::number(i + 1));
        }
        QFile::rename(path, path + ".1");
    }

    void run() {
        threads::nameCurrentThread("pluto-log");
        std::unique_lock lock(mutex_);
        while (true) {
            wake_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
            std::deque<Line> batch;
            batch.swap(queue_);
            const std::size_t dropped = dropped_;
            dropped_ = 0;
            const std::string path = filePath_;
            const bool stopping = stopping_;
            lock.unlock();
            write(batch, dropped, path);
            lock.lock();
            if (stopping && queue_.empty()) {
                return;
            }
        }
    }

    void write(const std::deque<Line>& batch, std::size_t dropped, const std::string& path) {
        std::string fileText;
        for (const Line& line : batch) {
            fileText += line.fileText;
            if (!line.stderrText.empty()) {
                std::fwrite(line.stderrText.data(), 1, line.stderrText.size(), stderr);
            }
        }
        std::fflush(stderr);
        if (dropped > 0) {
            fileText += "(" + std::to_string(dropped) + " Protokollzeilen verworfen)\n";
        }
        if (!path.empty() && !fileText.empty()) {
            rotate();
            QFile file(QString::fromStdString(path));
            if (file.open(QIODevice::Append)) {
                file.write(fileText.data(), static_cast<qint64>(fileText.size()));
            }
        }
    }

    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Line> queue_;
    std::size_t dropped_ = 0;
    std::string filePath_;
    bool toStderr_ = true;
    Format format_ = Format::Plain;
    bool stopping_ = false;
    std::thread thread_;
};

Writer& writer() {
    static Writer instance;
    return instance;
}

std::mutex sinkMutex;
std::map<int, Sink>& sinks() {
    static std::map<int, Sink> instance;
    return instance;
}
int nextSink = 1;

} // namespace

const char* levelName(int level) {
    if (level >= Error) {
        return "ERROR";
    }
    if (level >= Warning) {
        return "WARNING";
    }
    if (level >= Info) {
        return "INFO";
    }
    return "DEBUG";
}

void setup(const std::string& filePath, bool toStderr, Format format) {
    writer().setup(filePath, toStderr, format);
}

void stopStderr() {
    writer().stopStderr();
}

void shutdown() {
    writer().shutdown();
}

void write(int level, const std::string& name, const std::string& text) {
    if (level < Info) {
        return;
    }
    writer().push(level, name, text);
    std::lock_guard lock(sinkMutex);
    for (auto& [id, sink] : sinks()) {
        sink(level, name, text);
    }
}

void writeRelayed(int level, const std::string& name, const std::string& text) {
    if (level < Info) {
        return;
    }
    writer().push(level, name, text);
}

int addSink(Sink sink) {
    std::lock_guard lock(sinkMutex);
    const int id = nextSink++;
    sinks()[id] = std::move(sink);
    return id;
}

void removeSink(int id) {
    std::lock_guard lock(sinkMutex);
    sinks().erase(id);
}

} // namespace styxmtr::log
