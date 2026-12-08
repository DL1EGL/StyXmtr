#include "app/translations.h"

#include <QCoreApplication>
#include <QLocale>
#include <QQmlEngine>
#include <QSettings>
#include <QTranslator>

namespace styxmtr::app {

namespace {

const QStringList kCodes = {QStringLiteral("de"), QStringLiteral("en"), QStringLiteral("es"),
                            QStringLiteral("fr"), QStringLiteral("it"), QStringLiteral("pt")};

QTranslator*& current() {
    static QTranslator* translator = nullptr;
    return translator;
}

} // namespace

Translations::Translations(QQmlEngine* engine) : engine_(engine) {}

Translations* Translations::create(QQmlEngine* engine, QJSEngine*) {
    return new Translations(engine);
}

QString Translations::resolve(const QString& choice) {
    if (kCodes.contains(choice)) {
        return choice;
    }
    const QString system = QLocale::system().name().left(2);
    return kCodes.contains(system) ? system : QStringLiteral("en");
}

void Translations::apply(const QString& code) {
    // Numbers follow the chosen language, not the system setting: QML displays
    // via Theme.num, drawn scales via QLocale().
    QLocale::setDefault(QLocale(code));
    if (current() != nullptr) {
        QCoreApplication::removeTranslator(current());
        delete current();
        current() = nullptr;
    }
    if (code == QStringLiteral("de")) {
        return; // the source
    }
    auto* translator = new QTranslator();
    if (translator->load(QStringLiteral(":/i18n/styxmtr_%1.qm").arg(code))) {
        QCoreApplication::installTranslator(translator);
        current() = translator;
    } else {
        delete translator;
    }
}

void Translations::installSaved() {
    apply(resolve(QSettings().value(QStringLiteral("ui/language"), QStringLiteral("system")).toString()));
}

QString Translations::language() const {
    return QSettings().value(QStringLiteral("ui/language"), QStringLiteral("system")).toString();
}

void Translations::setLanguage(const QString& choice) {
    QSettings().setValue(QStringLiteral("ui/language"), choice);
    apply(resolve(choice));
    if (engine_ != nullptr) {
        engine_->retranslate();
    }
    Q_EMIT languageChanged();
}

QStringList Translations::languages() const {
    return QStringList{QStringLiteral("system")} + kCodes;
}

} // namespace styxmtr::app
