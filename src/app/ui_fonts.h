// Fonts for QML that really exist on the computer.
//
// Consolas exists only on Windows. QML cannot give a font a fallback hint
// (styleHint), so C++ chooses it here.
#pragma once

#include <QFontDatabase>
#include <QObject>
#include <QtQml/qqmlregistration.h>

namespace styxmtr::app {

class UiFonts : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Fonts)
    QML_SINGLETON

    Q_PROPERTY(QString mono READ mono CONSTANT)

public:
    explicit UiFonts(QObject* parent = nullptr) : QObject(parent) {}

    // Consolas, otherwise the system's fixed-width font.
    static QString mono() {
        static const QString family = QFontDatabase::hasFamily(QStringLiteral("Consolas"))
                                          ? QStringLiteral("Consolas")
                                          : QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
        return family;
    }
};

} // namespace styxmtr::app
