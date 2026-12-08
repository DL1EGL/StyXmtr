#include "app/ptt_key.h"

#ifdef _WIN32
#include <qt_windows.h>
#endif
#ifdef __APPLE__
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <QCoreApplication>
#include <QKeyEvent>

#include <string>

#include "base/log.h"

namespace styxmtr::app {

namespace {
constexpr char16_t kCombiningCircumflex = 0x0302;
// The position left of 1 as a scan code: Windows (Set 1) and evdev+8 (X11/Wayland).
#if defined(_WIN32)
constexpr quint32 kScanCode = 0x29;
#elif defined(__linux__)
constexpr quint32 kScanCode = 49;
#else
constexpr quint32 kScanCode = 0;
#endif
} // namespace

PttKeyFilter::PttKeyFilter(std::function<void()> toggle, QObject* parent)
    : QObject(parent), toggle_(std::move(toggle)) {}

bool PttKeyFilter::isPttKey(const QKeyEvent& event) {
    if (event.modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) {
        return false;
    }
    if (kScanCode != 0 && event.nativeScanCode() == kScanCode) {
        return true;
    }
    const int key = event.key();
    return key == Qt::Key_Dead_Circumflex || key == Qt::Key_AsciiCircum || key == Qt::Key_QuoteLeft;
}

QString PttKeyFilter::withoutCircumflex(const QString& text) {
    if (text == QStringLiteral("^")) {
        return {};
    }
    QString parts = text.normalized(QString::NormalizationForm_D);
    parts.remove(QChar(kCombiningCircumflex));
    return parts.normalized(QString::NormalizationForm_C);
}

bool PttKeyFilter::handleWindowsKey(unsigned int message, quint64 lParam, bool modifiers) {
    constexpr unsigned int kKeyDown = 0x0100; // WM_KEYDOWN
    constexpr unsigned int kKeyUp = 0x0101;   // WM_KEYUP
    if (message != kKeyDown && message != kKeyUp) {
        return false;
    }
    // Bits 16-23 scan code, bit 24 extended key: 0x29 without extension is the
    // key left of 1, in every keyboard layout.
    const unsigned scan = unsigned((lParam >> 16) & 0xFF);
    const bool extended = ((lParam >> 24) & 1) != 0;
    if (scan != 0x29 || extended || modifiers) {
        return false;
    }
    if (message == kKeyDown) {
        const bool repeat = ((lParam >> 30) & 1) != 0; // was already pressed
        if (!repeat && !nativeDown_) {
            nativeDown_ = true;
            if (qEnvironmentVariableIsSet("STYXMTR_KEYLOG")) {
                log::info("styxmtr.keys", "PTT umgeschaltet (Windows-Rohnachricht)");
            }
            toggle_();
        }
    } else {
        nativeDown_ = false;
    }
    return true; // swallowed: no TranslateMessage, hence no dead key and no ^
}

// The key left of 1 on the Mac: kVK_ISO_Section (0x0A) on ISO keyboards such as
// the German one. Measured on a Mac: ^ reports keyCode 10 without a character
// (dead key), the < key next to it 50.
constexpr unsigned kMacPttKeyCode = 0x0A;

bool PttKeyFilter::handleMacKey(bool down, unsigned keyCode, bool repeat, bool modifiers) {
    if (keyCode != kMacPttKeyCode || modifiers) {
        return false;
    }
    if (down) {
        if (!repeat && !nativeDown_) {
            nativeDown_ = true;
            if (qEnvironmentVariableIsSet("STYXMTR_KEYLOG")) {
                log::info("styxmtr.keys", "PTT umgeschaltet (NSEvent)");
            }
            toggle_();
        }
    } else {
        nativeDown_ = false;
    }
    return true; // swallowed: macOS does not hold a ^, no character into the field
}

bool PttKeyFilter::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) {
    Q_UNUSED(result);
#ifdef __APPLE__
    // Qt passes every NSEvent through as "mac_generic_NSEvent" before processing it.
    if (eventType == "mac_generic_NSEvent" && message != nullptr) {
        id event = static_cast<id>(message);
        const auto type = reinterpret_cast<unsigned long (*)(id, SEL)>(objc_msgSend)(event, sel_registerName("type"));
        constexpr unsigned long kKeyDown = 10; // NSEventTypeKeyDown
        constexpr unsigned long kKeyUp = 11;   // NSEventTypeKeyUp
        if (type != kKeyDown && type != kKeyUp) {
            return false;
        }
        const auto code = reinterpret_cast<unsigned short (*)(id, SEL)>(objc_msgSend)(event,
                                                                                      sel_registerName("keyCode"));
        const auto flags = reinterpret_cast<unsigned long (*)(id, SEL)>(objc_msgSend)(
            event, sel_registerName("modifierFlags"));
        const bool repeat = type == kKeyDown &&
                            reinterpret_cast<BOOL (*)(id, SEL)>(objc_msgSend)(event, sel_registerName("isARepeat"));
        // Control, Option, Command (NSEventModifierFlag*): then it is not a PTT.
        const bool modifiers = (flags & ((1UL << 18) | (1UL << 19) | (1UL << 20))) != 0;
        if (qEnvironmentVariableIsSet("STYXMTR_KEYLOG")) {
            log::info("styxmtr.keys", std::string("NSEvent ") + (type == kKeyDown ? "down" : "up") + " keyCode=0x" +
                                          QString::number(code, 16).toStdString() + " flags=0x" +
                                          QString::number(flags, 16).toStdString() +
                                          " repeat=" + std::to_string(repeat));
        }
        return handleMacKey(type == kKeyDown, code, repeat, modifiers);
    }
    return false;
#endif
#ifdef _WIN32
    // Before Qt's own key translation: the dispatcher (before TranslateMessage)
    // and the window message (before QWindowsKeyMapper). Measured: Qt 6.8 reports
    // the key only via windows_generic_MSG.
    if ((eventType == "windows_dispatcher_MSG" || eventType == "windows_generic_MSG") && message != nullptr) {
        const MSG* msg = static_cast<const MSG*>(message);
        const bool modifiers = (GetKeyState(VK_CONTROL) & 0x8000) || (GetKeyState(VK_MENU) & 0x8000) ||
                               (GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000);
        return handleWindowsKey(msg->message, quint64(msg->lParam), modifiers);
    }
#elif !defined(__APPLE__)
    Q_UNUSED(eventType);
    Q_UNUSED(message);
#endif
#ifndef __APPLE__
    return false;
#endif
}

bool PttKeyFilter::eventFilter(QObject* watched, QEvent* event) {
    // Trace for debugging (STYXMTR_KEYLOG=1): what Qt reports for a key.
    static const bool keyLog = qEnvironmentVariableIsSet("STYXMTR_KEYLOG");
    if (keyLog && (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease ||
                   event->type() == QEvent::ShortcutOverride || event->type() == QEvent::InputMethod)) {
        std::string line = "Taste typ=" + std::to_string(int(event->type()));
        if (event->type() != QEvent::InputMethod) {
            auto* k = static_cast<QKeyEvent*>(event);
            line += " key=0x" + QString::number(k->key(), 16).toStdString() + " scan=0x" +
                    QString::number(k->nativeScanCode(), 16).toStdString() + " vk=0x" +
                    QString::number(k->nativeVirtualKey(), 16).toStdString() + " text='" + k->text().toStdString() +
                    "' repeat=" + std::to_string(k->isAutoRepeat());
        }
        line += " an " + std::string(watched->metaObject()->className());
        log::info("styxmtr.keys", line);
    }
    if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease) {
        return QObject::eventFilter(watched, event);
    }
    auto* key = static_cast<QKeyEvent*>(event);
    if (isPttKey(*key)) {
        // One press toggles exactly once. On Windows Qt reports ^ as two presses
        // (key 0x5e, then key 0 with the same scan code 0x29) and two releases -
        // measured; otherwise one press would toggle and immediately toggle back.
        // Further presses only count after the release.
        if (event->type() == QEvent::KeyPress && !key->isAutoRepeat() && !keyDown_) {
            keyDown_ = true;
            // On some systems an accent stays pending (dead key).
            caretPending_ = key->key() == Qt::Key_Dead_Circumflex;
            if (keyLog) {
                log::info("styxmtr.keys", "PTT umgeschaltet");
            }
            toggle_();
        } else if (event->type() == QEvent::KeyRelease && !key->isAutoRepeat()) {
            keyDown_ = false;
        }
        return true; // the key belongs to the PTT, no character into the field
    }
    if (caretPending_ && event->type() == QEvent::KeyPress && !key->text().isEmpty()) {
        caretPending_ = false;
        const QString clean = withoutCircumflex(key->text());
        if (clean != key->text()) {
            if (!clean.isEmpty()) {
                QKeyEvent replaced(QEvent::KeyPress, key->key(), key->modifiers(), clean, key->isAutoRepeat(),
                                   ushort(key->count()));
                QCoreApplication::sendEvent(watched, &replaced);
            }
            return true;
        }
    }
    return QObject::eventFilter(watched, event);
}

} // namespace styxmtr::app
