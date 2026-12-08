// Style guide fonts: the same rule as StyXmtr (src/app/ui_fonts.h),
// rewritten here so that the theme does without StyXmtr code.
//
// Consolas exists only on Windows. QML cannot give a font a
// fallback hint (styleHint), so C++ chooses here.
#pragma once

#include <QFontDatabase>
#include <QObject>
#include <QtQml/qqmlregistration.h>

class SgFonts : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString mono READ mono CONSTANT)

public:
    explicit SgFonts(QObject* parent = nullptr) : QObject(parent) {}

    // Consolas, otherwise the system's fixed-width font.
    static QString mono() {
        static const QString family = QFontDatabase::hasFamily(QStringLiteral("Consolas"))
                                          ? QStringLiteral("Consolas")
                                          : QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
        return family;
    }
};
