// The language of the user interface: German is the source, plus English,
// Spanish, French, Italian and Portuguese from src/app/i18n/*.qm (built in as
// a resource). "system" takes the language of the operating system if it is
// available, otherwise English.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;
class QTranslator;

namespace styxmtr::app {

class Translations : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QStringList languages READ languages CONSTANT)

public:
    static Translations* create(QQmlEngine* engine, QJSEngine*);
    // Before loading the QML: apply the saved language.
    static void installSaved();
    // The language that "system" (or a saved choice) really means.
    static QString resolve(const QString& choice);

    QString language() const;
    void setLanguage(const QString& choice);
    QStringList languages() const;

Q_SIGNALS:
    void languageChanged();

private:
    explicit Translations(QQmlEngine* engine);
    static void apply(const QString& code);

    QQmlEngine* engine_;
};

} // namespace styxmtr::app
