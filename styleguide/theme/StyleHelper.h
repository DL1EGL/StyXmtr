// StyXmtr look for Qt Widgets: Fusion + palette, the same way StyXmtr does it in Qt
// Quick (Main.qml:83-95). Header only, needs tokens.h and Qt6::Widgets.
//
//   #include "StyleHelper.h"
//   QApplication app(argc, argv);
//   StyleHelper::apply(app, /*dark=*/true);   // Fusion, palette, font stays the system font
//   StyleHelper::setButtonOn(muteButton, true);
//   StyleHelper::setPtt(pttButton, true);
//
// Custom elements (status bar, section titles, frequency) get their
// look via theme/styxmtr-dark.qss or -light.qss and the property
// sxRole. Never colour buttons, fields and sliders via QSS (see there).
#pragma once

#include "../tokens.h"

#include <QApplication>
#include <QAbstractButton>
#include <QColor>
#include <QFile>
#include <QPalette>
#include <QStyleFactory>
#include <QWidget>

namespace StyleHelper {

inline QColor rgb(std::uint32_t argb) { return QColor::fromRgba(argb); }

// The palette from the theme roles; all three groups the same (disabled
// then only changes the frame in Fusion, as in StyXmtr).
template <typename Roles>
QPalette palette() {
    QPalette p;
    const auto set = [&p](QPalette::ColorRole role, std::uint32_t c) {
        for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
            p.setColor(group, role, rgb(c));
    };
    set(QPalette::Window, Roles::window);
    set(QPalette::WindowText, Roles::text);
    set(QPalette::Base, Roles::field);
    set(QPalette::AlternateBase, Roles::pane);
    set(QPalette::Text, Roles::text);
    set(QPalette::Button, Roles::button);
    set(QPalette::ButtonText, Roles::text);
    set(QPalette::Highlight, Roles::highlight);
    set(QPalette::HighlightedText, Roles::highlightText);
    set(QPalette::Mid, Roles::border);
    set(QPalette::Dark, Roles::shadow);
    set(QPalette::Light, Roles::light);
    set(QPalette::PlaceholderText, Roles::placeholder);
    return p;
}

inline void apply(QApplication& app, bool dark, const QString& qssPath = {}) {
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    app.setPalette(dark ? palette<Style::Dark>() : palette<Style::Light>());
    if (!qssPath.isEmpty()) {
        QFile file(qssPath);
        if (file.open(QIODevice::ReadOnly))
            app.setStyleSheet(QString::fromUtf8(file.readAll()));
    }
}

// Toggle button on: face buttonOn, text white; off: back to the app palette.
inline void setButtonOn(QAbstractButton* button, bool on, bool dark) {
    QPalette p = button->palette();
    const std::uint32_t fill = on ? (dark ? Style::Dark::buttonOn : Style::Light::buttonOn)
                                  : (dark ? Style::Dark::button : Style::Light::button);
    const std::uint32_t text = on ? (dark ? Style::Dark::textOnColor : Style::Light::textOnColor)
                                  : (dark ? Style::Dark::text : Style::Light::text);
    for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        p.setColor(group, QPalette::Button, rgb(fill));
        p.setColor(group, QPalette::ButtonText, rgb(text));
    }
    button->setPalette(p);
}

// PTT: while transmitting face tx, text white. (The solid red underlay that
// StyXmtr places behind the Fusion gradient in QML does not exist in Widgets;
// Fusion only draws the gradient from tx here. Deviation see STYLEGUIDE.md.)
inline void setPtt(QAbstractButton* button, bool lit, bool dark) {
    QPalette p = button->palette();
    const std::uint32_t fill = lit ? (dark ? Style::Dark::tx : Style::Light::tx)
                                   : (dark ? Style::Dark::button : Style::Light::button);
    const std::uint32_t text = lit ? (dark ? Style::Dark::textOnColor : Style::Light::textOnColor)
                                   : (dark ? Style::Dark::text : Style::Light::text);
    for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        p.setColor(group, QPalette::Button, rgb(fill));
        p.setColor(group, QPalette::ButtonText, rgb(text));
    }
    button->setPalette(p);
    QFont f = button->font();
    f.setBold(true);
    button->setFont(f);
}

} // namespace StyleHelper
