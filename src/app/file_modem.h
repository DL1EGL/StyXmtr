// Pictures, small files and short messages over a data signal in the audio: everything
// that HamDRM (app/hamdrm.h) and the ALT-Modem (app/alt_modem.h) have in common. What
// they put on the air is up to them, see the virtual functions below.
//
// The receive audio is tapped where the recorder and the transcription get it. The
// receiver (Ear) runs in a thread of its own; while a file arrives it tells which parts
// are there and, where the file allows it, the picture so far. A complete picture goes
// into a folder below the recordings. Its name is made here from time, frequency and
// callsign; the name from the air is only shown. What is no picture is not kept.
//
// While PTT is pressed and for kAfterTxS afterwards nothing goes in, so that the own
// picture coming back from the satellite does not end up among the received ones.
// With `monitor` a second receiver listens to it on QO-100, only for the display: the
// picture, its segments and the S/N. It is neither stored nor listed, a message does
// not appear twice, and what another station has sent so far stays as it is.
//
// With `selfTest` the station answers itself over QO-100: a third receiver takes the own
// picture for that of another station, with a hole in it (setTransmitting()), so that
// requests and sending segments again can be tried alone. An own message is listed as
// received, too, and has no hole. Nothing of it is stored, and it ends as soon as another
// station is heard.
//
// Sending: every ticked picture is scaled down and compressed beforehand (in pool_),
// so the panel knows how long it takes. send() then makes the audio of one whole
// transmission and hands it to the transmitter (setSender()), one PTT per picture.
// Nothing is ever sent without the operator: only send() starts it, or one of the two
// ticks below, which are off after every start. With "repeat" the round then begins again
// until stopSending(); without it an entry loses its tick once it has gone out.
//
// Requests: if segments are missing, requestMissing() asks the sender for them, one
// picture after the other if several of a series have gaps: the first at once, the others
// each after the answer to the one before or when none came. If another station asks for segments of a picture sent
// from here, that is shown, and resend() sends them, for all who asked together. Both
// only on the operator's click, or without it with "autoRequest" and "autoResend".
// Between two pictures
// the rest of them waits meanwhile and goes out afterwards.
//
// Messages: a short text goes out as a small text file, the way EasyPal does it
// (sendMessage()). Received text files up to kMaxMessageBytes are shown as messages
// too, besides being stored. The list lasts until the program ends.
//
// Threads: feed() from the audio thread, everything else from the event loop. The
// audio thread never waits: if the receiver falls behind, the oldest audio is
// dropped and counted. Pictures are decoded in the receiver's thread or in pool_,
// never in the event loop: a damaged one can take seconds.
#pragma once

#include <QCache>
#include <QDateTime>
#include <QImage>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "app/sstv_image.h"
#include "dsp/types.h"

namespace styxmtr::app {

class FileModem : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("FileModem ist nur die Basis")

    // running, signal ("searching", "receiving", "ended"), what the signal says about
    // itself (Heard::details), snrDb, offsetHz, name, callsign, received, total (0 = not known
    // yet), done, segments (one character per segment, "1" = received), droppedS,
    // rejected (name of the last file that was neither a picture nor allowed), file (what
    // arrives is a file by its name), error (saving failed),
    // missing (segments of this file that can be asked for, 0 = none), open (number of
    // files with gaps that requestMissing() asks for, this one among them), own (this is the own
    // transmission coming back, see monitor), autoS (seconds until the missing segments
    // are asked for without a click, 0 = nothing pending), autoResendS (the same until
    // requested segments are sent again)
    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)
    // Received pictures and files, newest first: path, name, utc (QDateTime), callsign,
    // kind ("PDF" and so on, empty for a picture)
    Q_PROPERTY(QVariantList received READ received NOTIFY receivedChanged)
    // The picture shown: the one arriving, the last one or the one chosen in the list
    Q_PROPERTY(QImage picture READ picture NOTIFY pictureChanged)
    // path (empty while it arrives), partial, error ("", "unsupported", "tooLarge",
    // "damaged"), loading, empty (nothing to show), file (no picture, a file of the list),
    // own (the own transmission, never stored)
    Q_PROPERTY(QVariantMap pictureInfo READ pictureInfo NOTIFY pictureChanged)
    // How to send, remembered:
    // what the modem has to choose, size (pixels
    // of the longer side), quality ("low", "normal", "high")
    Q_PROPERTY(QVariantMap txFormat READ txFormat NOTIFY sendSettingsChanged)
    // Before sending: count, seconds (all ticked pictures), longestS, preparing, failed
    // (name of a picture that cannot be read), problem ("" or why it cannot be sent:
    // "disconnected", "locked", "callsign", "busy", "tooLong", "none"; another mode is
    // none, sending changes it), station (like problem, but only what concerns the
    // station, not the pictures)
    Q_PROPERTY(QVariantMap sendInfo READ sendInfo NOTIFY sendInfoChanged)
    // While sending: phase ("", "preparing", "sending", "waiting"), kind ("picture",
    // "request", "resend", "message"), name, index, count, bytes (of this transmission),
    // positionS, lengthS, nextS (until the next picture or round), limited (ALC or limiter acts);
    // afterwards error ("", "aborted", "refused" or a problem from sendInfo)
    Q_PROPERTY(QVariantMap sending READ sending NOTIFY sendingChanged)
    // Segments of own pictures that others asked for, the latest first: name, callsigns,
    // missing, total, seconds
    Q_PROPERTY(QVariantList requests READ requests NOTIFY requestsChanged)
    // Which way of sending suits the own signal best on QO-100, from the last monitored own
    // transmission: state ("" = not on QO-100, "unknown" = nothing measured yet, "known"),
    // snrDb, utc (QDateTime), fits (already set so) and what adviceFor() says
    Q_PROPERTY(QVariantMap advice READ advice NOTIFY adviceChanged)
    // Messages, newest first: utc (QDateTime), callsign, text, own
    Q_PROPERTY(QVariantList messages READ messages NOTIFY messagesChanged)
    Q_PROPERTY(int maxMessage READ maxMessage CONSTANT)
    // Whether parts of a file are counted in bytes instead of segments
    Q_PROPERTY(bool inBytes READ inBytes CONSTANT)
    // Pictures and files to send: path, name, checked
    Q_PROPERTY(QVariantList sendFiles READ sendFiles NOTIFY sendFilesChanged)
    // The ticked entries again after this many minutes, both remembered
    Q_PROPERTY(bool repeat READ repeat WRITE setRepeat NOTIFY repeatChanged)
    Q_PROPERTY(int repeatMinutes READ repeatMinutes WRITE setRepeatMinutes NOTIFY repeatChanged)
    // Shows the own transmission coming back from QO-100, remembered; needs Receive
    Q_PROPERTY(bool monitor READ monitor WRITE setMonitor NOTIFY monitorChanged)
    // Hears the own pictures as if from another station, with a hole. Off after every start
    // and when the panel closes.
    Q_PROPERTY(bool selfTest READ selfTest WRITE setSelfTest NOTIFY selfTestChanged)
    // Asks for missing segments without a click. Off after every start: it makes the
    // station transmit, so somebody has to be there who wants it now.
    Q_PROPERTY(bool autoRequest READ autoRequest WRITE setAutoRequest NOTIFY autoRequestChanged)
    // Sends requested segments again without a click. Off after every start, for the same
    // reason, and when the panel closes (FileModemPanel.qml): Stop has to be in sight.
    Q_PROPERTY(bool autoResend READ autoResend WRITE setAutoResend NOTIFY autoResendChanged)

public:
    static constexpr int kFeedRateHz = 48'000;
    static constexpr double kAfterTxS = 1.0;
    static constexpr double kMaxBacklogS = 10.0;
    static constexpr double kTestHoleS = 3.0; // at least, in a picture of the self test
    static constexpr int kMaxListed = 200;
    static constexpr int kMaxThumbnails = 300; // kept in memory, about 60 kB each
    static constexpr int kMaxSendFiles = 100;
    static constexpr qint64 kMaxFileBytes = 8'000'000;
    static constexpr qint64 kMaxOwnBytes = 100'000'000;
    static constexpr double kBetweenS = 2.0; // from one picture to the next
    static constexpr int kMaxAutoRequests = 2;       // for one picture, then the operator decides
    static constexpr int kMaxAutoResends = 3;        // for one picture, likewise
    static constexpr double kFreeSnrDb = 3.0; // as strong as the noise; an empty channel shows 0
    // Older gaps are not asked for any more: the sender is hardly still waiting.
    static constexpr double kAskWithinS = 3'600.0;
    static constexpr double kAutoToleranceHz = 100.0; // still the frequency of the picture
    static constexpr std::size_t kMaxSent = 8; // pictures that can still be asked for

    static constexpr int kMaxMessage = 200;                // characters to send
    static constexpr std::size_t kMaxMessageBytes = 1'000; // received; what is longer is only a file
    static constexpr int kMaxMessages = 100;

    // Waiting before a request without a click: after the transmission has ended, with
    // chance added so that several stations do not ask at once, and for an answer.
    // waitS has to outlast the pause to a next picture (kBetweenS, heard about 3.5 s
    // after the end of the last one with the ALT-Modem), or the request goes into it.
    struct AutoTiming {
        double waitS = 4.0;
        double spreadS = 3.0;
        // For an answer: resendS and about 3 s until it is heard here, plus a reserve. Counts
        // anew after every signal of others, because the answer waits for them, too.
        double answerS = 15.0;
        // Before sending segments again: longer than waitS + spreadS, so that all others
        // have asked by then and one repetition serves them all. The 2 s on top are what it
        // takes until a request begun at the last moment is noticed here.
        double resendS = 9.0;
        double minuteS = 60.0; // of repeatMinutes
        double freeS = 3.0;    // nothing heard for that long: the frequency is free
    };

    // -- What the modems put in and out ------------------------------------------

    // Parts of a file as it travels, counted in units: segments or bytes.
    struct Part {
        int from = 0;
        int count = 0;
        bool operator==(const Part&) const = default;
    };
    using Parts = std::vector<Part>; // ascending, never touching
    static int countOf(const Parts& parts);
    static Parts united(const Parts& a, const Parts& b);

    struct AirFile {
        std::string name;
        std::string callsign;
        std::vector<std::uint8_t> data;
        int number = -1; // of a request, counts 0 to 2; -1 for everything else
    };
    // The audio of one transmission.
    struct Made {
        dsp::FVec audio; // -1..1 at 16 kHz
        double seconds = 0.0;
        std::int64_t id = 0; // tells one file from the next, as the receiver sees it
        int units = 0;
        int unitBytes = 0;
    };
    // One way of sending, ready to use. Thread safe: no shared state.
    struct Way {
        std::function<Made(const AirFile&, const Parts&)> make; // no parts: the whole file
        std::function<double(const std::string& name, std::size_t bytes, const Parts&)> seconds;
        int step = 0; // for the modem itself, see wayToRepeat()
        double spare = 0.0; // share of the transmission that may be lost without a gap
    };
    // What is missing of a file.
    struct Gap {
        std::int64_t id = 0;
        int unitBytes = 0;
        int units = 0;
        Parts missing; // empty = nothing to ask for
        std::string name;
        std::function<AirFile()> request; // what asks for it
        Way way;                          // and how it goes out
    };
    struct Request {
        std::int64_t id = 0;
        int unitBytes = 0;
        Parts missing; // never empty
    };
    struct Heard {
        enum class Signal { Searching, Receiving, Ended };
        Signal signal = Signal::Searching;
        QVariantMap details; // of the signal, goes into state() as it is
        bool measured = false; // snrDb is of this signal
        double snrDb = 0.0;    // in 3 kHz
        double offsetHz = 0.0;
        // The current or the last file; id -1 = none yet.
        std::int64_t id = -1;
        std::string name;
        std::string callsign;
        int received = 0;
        int total = 0;
        bool done = false;
        std::vector<std::uint8_t> segments; // for the strip, 1 = received
        std::vector<std::uint8_t> start;    // the file up to the last byte received
        Parts holes;                        // bytes of `start` that are missing
        Gap gap;                            // of this file
        std::vector<Gap> older;             // of others, the latest heard first
        bool request = false; // the signal is a request; the file is the one before it
    };
    // A receiver. Belongs to the thread that makes it.
    class Ear {
    public:
        virtual ~Ear() = default;
        virtual void feed(const float* samples, std::size_t count) = 0; // 48 kHz
        virtual void reset() = 0; // the signal is cut here; what has arrived stays
        virtual Heard heard() const = 0;
    };

    // The way to the transmitter, from Radio.
    struct Station {
        bool connected = false;
        bool txAllowed = false;
        bool onAir = false;
        QString mode;
        QString callsign;
        double frequencyHz = 0.0;
        int pttLimitS = 0; // 0 = none
        QString power{};   // only compared: with another one the measured S/N is void
    };
    struct Sender {
        std::function<Station()> station;
        std::function<bool(std::vector<std::int16_t>)> play; // false: refused
        std::function<void()> stop;
        std::function<double()> seconds; // played so far
        std::function<void(const QString&)> setMode; // for as long as inUse()
    };

    void setFrequencySource(std::function<double()> source) { frequency_ = std::move(source); }
    // The folder of the recordings; the pictures go into one below it.
    void setFolderSource(std::function<QString()> source);

    void setSender(Sender sender);
    // Mode, frequency, connection or PTT have changed.
    void stationChanged();
    // The transmitter is done with what play() gave it, or was broken off.
    void played(bool complete);
    // ALC or limiter reduce the signal by this much, in dB.
    void reduced(double db);
    // (S+N)/N in the channel, several times a second; NaN = not known.
    void listened(double snrDb);
    // Nothing was heard here for a while: no signal of this modem and nothing else above
    // the noise. Not known counts as not free.
    bool frequencyFree() const;

    // Receive audio (16 bit little endian, 48 kHz) - from the audio thread.
    void feed(const std::string& pcm);
    // PTT of the own station - from the event loop.
    void setTransmitting(bool on);

    QVariantMap state() const { return state_; }
    QVariantList received() const { return received_; }
    QImage picture() const { return picture_; }
    QVariantMap pictureInfo() const { return pictureInfo_; }
    QVariantMap txFormat() const;
    QVariantMap sendInfo() const { return sendInfo_; }
    QVariantMap sending() const { return sending_; }
    QVariantList requests() const { return requests_; }
    QVariantMap advice() const { return advice_; }
    QVariantList messages() const { return messages_; }
    int maxMessage() const { return kMaxMessage; }
    bool inBytes() const { return traits_.inBytes; }
    // How long this text takes to send, in seconds.
    Q_INVOKABLE double messageSeconds(const QString& text) const;
    // sendMessage() for the Enter key: only on a free frequency. False: not sent, not free.
    Q_INVOKABLE bool sendMessageIfFree(const QString& text);
    QVariantList sendFiles() const { return sendFiles_; }
    // The small picture for a row of one of the lists. Null while it is still being read
    // (thumbnailReady() follows) and for what is no readable picture.
    Q_INVOKABLE QImage thumbnail(const QString& path);
    bool repeat() const { return repeat_; }
    void setRepeat(bool on);
    int repeatMinutes() const { return repeatMinutes_; }
    void setRepeatMinutes(int minutes);
    bool monitor() const { return monitor_; }
    void setMonitor(bool on);
    bool selfTest() const { return selfTest_; }
    void setSelfTest(bool on);
    bool autoRequest() const { return autoRequest_; }
    void setAutoRequest(bool on);
    bool autoResend() const { return autoResend_; }
    void setAutoResend(bool on);
    const AutoTiming& autoTiming() const { return autoTiming_; }
    void setAutoTiming(const AutoTiming& timing) { autoTiming_ = timing; }
    bool running() const { return running_; }
    // Needs a data mode: Receive is on and a panel in sight, or something is going out.
    // Receive alone does not count, it is on from the start and would rule out speech.
    bool inUse() const;
    // A panel of this modem came into sight or went out of it; they are counted.
    Q_INVOKABLE void panelShown(bool on);
    static bool isDataMode(const QString& mode);
    // Receives already when the program starts: until it is switched off, then no more.
    bool receivesFromStart() const;
    QString pictureFolder() const;
    QString fileFolder() const; // below it, for what is no picture

    // Name of a received file: time in UTC, frequency, callsign and the extension.
    static QString fileName(const QDateTime& utc, double frequencyHz, const QString& callsign,
                            const QString& extension);

public Q_SLOTS:
    void start();
    void stop();
    // Receive switched by the operator or the preset for weak computers: kept over a
    // restart.
    void setReceive(bool on);
    // Reads the folder again.
    void refresh();
    // Shows a picture from the list of received ones.
    void show(const QString& path);
    // The folder of what is shown.
    void openFolder() const;
    void addSendFiles(const QList<QUrl>& files);
    void setSendChecked(int index, bool on);
    void removeSendFile(int index);
    void setTxFormat(const QString& key, const QVariant& value);
    // Sets what is recommended.
    void applyAdvice();
    // Sends the ticked pictures one after the other, and again if `repeat` is on.
    void send();
    void stopSending();
    // Asks for the missing segments of all files with gaps, one after the other.
    void requestMissing();
    // Drops what is still to be asked for; for these files nothing follows without a click.
    void cancelAutoRequest();
    // Sends the segments of requests()[0].
    void resend();
    // Drops a pending repetition; what is asked for now goes out only on a click.
    void cancelAutoResend();
    // Sends one message, also between two pictures or rounds.
    void sendMessage(const QString& text);

Q_SIGNALS:
    void stateChanged();
    void receivedChanged();
    void pictureChanged();
    void sendFilesChanged();
    void thumbnailReady(const QString& path);
    void sendSettingsChanged();
    void repeatChanged();
    void monitorChanged();
    void selfTestChanged();
    void autoRequestChanged();
    void autoResendChanged();
    void sendInfoChanged();
    void sendingChanged();
    void requestsChanged();
    void adviceChanged();
    void messagesChanged();
    void messageSent(); // it went out completely
    void panelsChanged();

protected:
    struct Traits {
        QString key;       // of the settings
        QString folder;    // below the recordings
        std::string log;   // logger
        std::string thread;
        bool inBytes = false;
        std::size_t enough = 1; // reports with an S/N before it counts, four a second
    };
    FileModem(Traits traits, QObject* parent);
    ~FileModem() override;
    // Last in the constructor: reads what is remembered. `defaults`: all of txFormat().
    void begin(const QVariantMap& defaults);
    // First in the destructor: afterwards nobody calls the functions below any more.
    void shutDown();

    // Called in the receiver's thread.
    virtual std::unique_ptr<Ear> makeEar(std::function<void(const AirFile&)> onFile) const = 0;
    virtual bool isRequest(const std::string& name) const = 0;
    // Nothing if it is none. The content comes from the air.
    virtual std::optional<Request> readRequest(const AirFile& file) const = 0;
    // Whether a value of txFormat() is one of those the panel offers, except size and quality.
    virtual bool allowed(const QString& key, const QVariant& value) const = 0;
    // With txFormat(), for a file of that size.
    virtual Way wayFor(std::size_t bytes) const = 0;
    // Parts that did not arrive, sent before with `way`.
    virtual Way wayToRepeat(const Way& way) const { return way; }
    // The name on the air for a picture or file of the list.
    virtual std::string airName(const QString& path, const sstvimage::Prepared& file) const = 0;
    // A picture as it goes out. Called on another thread.
    virtual sstvimage::Prepared prepare(const std::vector<std::uint8_t>& file, int size,
                                        strippicture::Quality quality) const;
    // For advice(), the keys of txFormat() to set among them.
    virtual QVariantMap adviceFor(double snrDb) const = 0;
    virtual QStringList adviceKeys() const = 0;

private:
    // An own picture, ready to send.
    struct Ready {
        sstvimage::Prepared picture;
        QString path;
    };
    // What the receiver's thread hands to the event loop.
    struct Report {
        Heard heard;
        // Of the receiver of the others, also while the own transmission is heard.
        Gap gap;
        std::vector<Gap> older;
        QImage start; // the picture so far, null if there is nothing new
        bool newFile = false;
        bool own = false; // from the receiver of the own transmission
        bool test = false; // from that of the self test
    };
    // What the display showed before the own transmission.
    struct View {
        QImage picture;
        QVariantMap info;
    };

    enum class Job { Picture, Request, Resend, Message };
    // A picture as it went out. A request names only its id.
    struct Sent {
        std::int64_t id = 0;
        int units = 0;
        int unitBytes = 0;
        Way way;
        AirFile file;
        QString name;
        QStringList callsigns;    // who asked
        Parts missing;            // what they asked for together
        double frequencyHz = 0.0; // where it went out
        int autoResends = 0;      // segments sent again without a click so far
    };

    // A file with gaps and how far asking for it has come.
    struct Open {
        Gap gap;
        double frequencyHz = 0.0; // where it was heard
        std::int64_t heardMs = 0; // steady clock, when something of it came last
        std::int64_t askedMs = 0; // likewise, 0 = never
        int autoCount = 0;        // asked without a click
        bool due = false;         // the operator has asked for all, this one is still to come
    };

    void work();
    void take(const Report& report);
    void updateOpen(const Report& report);
    bool canAsk(const Open& open, const Station& station) const;
    Open* nextToAsk(bool onlyPending);
    bool request(Open& open); // false: not now
    void leaveOwn(bool receiving);
    void updateAutoRequest(const Report& report);
    void updateAutoResend(const Report& report);
    bool resend(const Sent& wanted);
    void takeOwnFile(const sstvimage::Picture& picture);
    void takeTestFile(const AirFile& file, const sstvimage::Picture& picture);
    void finishMeasuring();
    void updateAdvice();
    void takeFile(const AirFile& file, const sstvimage::Picture& picture, const QString& extension);
    void takeRequest(const AirFile& file);
    void showRequests();
    void addMessage(const QDateTime& utc, const QString& callsign, const QString& text, bool own);
    void setPicture(const QImage& image, const QVariantMap& info);
    void saveSendList() const;

    bool offered(const QString& key, const QVariant& value) const;
    QString setting(const char* key) const; // its name in the settings
    QString readyKey(const QString& path) const;
    QStringList ticked() const;
    void updateSendInfo();
    QString problem() const;
    QString problemBesidesMode() const;
    bool enterDataMode();
    void nextRound();
    void nextPicture();
    void untickSent();
    bool beginExtra();
    // Also played(), for an entry that was passed over.
    void next(bool complete);
    void transmit(Job job, const Way& way, const AirFile& file, const QString& name, const Parts& only = {});
    void finishSending(const QString& error);
    void showProgress();

    const Traits traits_;
    std::function<double()> frequency_;
    std::function<QString()> folder_;

    std::atomic<bool> running_{false};
    std::atomic<bool> transmitting_{false};
    std::atomic<bool> watched_{false}; // the current or last own transmission is monitored
    std::atomic<bool> selfTest_{false};
    std::atomic<std::int64_t> txEndMs_{0}; // steady clock, end of the last PTT
    std::atomic<double> droppedS_{0.0};

    std::mutex mutex_;
    std::condition_variable wake_;
    // Whether the self test needs a new receiver: for a picture always, so that it starts
    // empty, for a message only if there is none.
    enum class Begin { No, IfNone, Anew };
    struct Chunk {
        std::string pcm;
        bool own = false;     // arrived during PTT or within kAfterTxS after it
        bool watched = false; // and is monitored
        bool test = false;    // and is for the self test
        Begin begin = Begin::No;
    };
    std::deque<Chunk> queue_;     // under mutex_
    std::size_t queuedBytes_ = 0; // under mutex_
    bool stopWanted_ = false;     // under mutex_
    bool testing_ = false;        // under mutex_: the current or last own transmission is for the self test
    Begin testBegin_ = Begin::No; // under mutex_
    double txHeardS_ = 0.0;       // under mutex_: audio since PTT
    double holeFromS_ = 0.0;      // under mutex_: lost in the self test, from here
    double holeToS_ = 0.0;        // under mutex_: to here
    std::thread worker_;

    QVariantMap state_;
    QStringList detailKeys_; // in state_, from Heard::details
    QVariantList received_;
    QImage picture_;
    QVariantMap pictureInfo_;
    bool showsOwn_ = false; // state_ and the segments are of the own transmission
    View before_;
    std::vector<double> ownSnr_; // of the own transmission coming in, four a second
    QString ownPower_;           // it was sent with
    double measuredDb_ = 0.0;
    QDateTime measuredAt_; // invalid: nothing measured, or void by now
    QString measuredPower_;
    QVariantMap advice_;
    int showing_ = 0; // counts the requests to show(), so that a late one is dropped
    QVariantMap format_;
    Sender sender_;
    QMap<QString, Ready> ready_;  // by readyKey()
    QStringList inWork_;          // readyKey() of the pictures being prepared
    QVariantMap sendInfo_;
    QVariantMap sending_;
    QStringList round_;           // paths still to send in this round
    QString path_;                // the one on the air
    QStringList gone_;            // sent completely since send(), still ticked
    std::deque<Sent> sent_;       // the last one asked for first
    QVariantList requests_;
    QVariantList messages_;
    QString messageText_;         // the one being sent
    Gap gap_;
    int requestNumber_ = 0;       // of the next request, 0 to 2
    Job job_ = Job::Picture;
    bool resume_ = false;         // back to waiting for the next picture afterwards
    int sendRun_ = 0;             // counts send() and its end: late results are dropped
    QString stationShown_;
    int panels_ = 0;              // in sight
    bool playing_ = false;        // the transmitter has a picture
    double lengthS_ = 0.0;        // of the signal being sent
    double spare_ = 0.0;          // Way::spare of it
    QDateTime nextAt_;
    QTimer progress_;
    QVariantList sendFiles_;
    bool repeat_ = false;
    int repeatMinutes_ = 5;
    bool monitor_ = false;
    bool autoRequest_ = false;
    AutoTiming autoTiming_;
    std::int64_t autoAtMs_ = 0;        // steady clock, when to ask; 0 = nothing pending
    std::int64_t autoNotBeforeMs_ = 0; // the answer to the last request may still come
    std::vector<Open> open_;           // gap_ first if it has any, then the latest heard first
    std::int64_t askedId_ = -1;        // the file of the last request
    int askedMissing_ = 0;             // and what was missing of it then
    std::int64_t busyMs_ = 0;  // steady clock, when something was heard last; 0 = not listened yet
    double listenedHz_ = 0.0;
    bool autoResend_ = false;
    std::int64_t autoResendAtMs_ = 0;  // steady clock, when to send again; 0 = nothing pending
    std::int64_t resendId_ = 0;        // of the picture being repeated
    QCache<QString, QImage> thumbnails_{kMaxThumbnails}; // by path, time and size of the file
    QStringList thumbnailsInWork_;                       // the same keys
    QThreadPool pool_;
    QThreadPool thumbnailPool_; // apart, so that a transmission never waits for the lists
};

} // namespace styxmtr::app
