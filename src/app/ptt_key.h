#pragma once
// The key left of 1 as PTT (as in LogRunner): one press switches to transmit,
// the next back to receive.
//
// The key is recognised by its position, not by its character: on the German
// keyboard it is ^ and a dead key, on US it is `, on AZERTY it is ². A dead key
// holds its accent in the operating system until the next key comes - without
// a countermeasure, "^" or "Â" would then end up in the next input field.
// Therefore exactly one pending accent is remembered and removed from the next
// character, without a time window (measured in LogRunner).

#include <QAbstractNativeEventFilter>
#include <QObject>

#include <functional>

class QKeyEvent;

namespace styxmtr::app {

class PttKeyFilter : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT

public:
    explicit PttKeyFilter(std::function<void()> toggle, QObject* parent = nullptr);

    // Is this the key left of 1?
    static bool isPttKey(const QKeyEvent& event);
    // Text without the attached circumflex ("Â" -> "A", "^" -> "").
    static QString withoutCircumflex(const QString& text);

    // Windows: the raw message, before TranslateMessage turns it into a dead key.
    // Measured: otherwise the first press of ^ does not reach Qt at all, the
    // second arrives as two ^ - you had to press twice.
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;
    // For the test: check a Windows key message (WM_KEYDOWN/WM_KEYUP).
    bool handleWindowsKey(unsigned int message, quint64 lParam, bool modifiers);
    // macOS: the NSEvent, before macOS holds the ^ as a dead key.
    // keyCode is the position of the key (Carbon kVK_*), not the character.
    bool handleMacKey(bool down, unsigned keyCode, bool repeat, bool modifiers);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    std::function<void()> toggle_;
    bool caretPending_ = false;
    bool keyDown_ = false; // the PTT key is pressed until a release comes
    bool nativeDown_ = false; // the same for the Windows raw message
};

} // namespace styxmtr::app
