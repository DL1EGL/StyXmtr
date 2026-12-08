// StyleGallery: program start. Same as StyXmtr: Fusion style before loading,
// no custom font, no DPI setting (Qt 6 default).
//
//   stylegallery [--theme dunkel|hell] [--page main|components]
//                [--size 1280x1000] [--scroll px] [--screenshot file.png] [--after ms]
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("StyleGallery"));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/logo/icon_256.png")));

    QCommandLineParser parser;
    parser.addHelpOption();
    QCommandLineOption theme(QStringLiteral("theme"), QStringLiteral("dunkel oder hell"), QStringLiteral("name"), QStringLiteral("dunkel"));
    QCommandLineOption page(QStringLiteral("page"), QStringLiteral("main oder components"), QStringLiteral("name"), QStringLiteral("components"));
    QCommandLineOption size(QStringLiteral("size"), QStringLiteral("Fenstergroesse BxH"), QStringLiteral("size"), QStringLiteral("1280x1000"));
    QCommandLineOption shot(QStringLiteral("screenshot"), QStringLiteral("Bild speichern und beenden"), QStringLiteral("file"));
    QCommandLineOption after(QStringLiteral("after"), QStringLiteral("Wartezeit vor dem Bild in ms"), QStringLiteral("ms"), QStringLiteral("1500"));
    QCommandLineOption scroll(QStringLiteral("scroll"), QStringLiteral("Seite um so viele Pixel rollen"), QStringLiteral("px"), QStringLiteral("0"));
    parser.addOptions({theme, page, size, shot, after, scroll});
    parser.process(app);

    QQuickStyle::setStyle(QStringLiteral("Fusion"));

    const QStringList wh = parser.value(size).split(QLatin1Char('x'));
    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("themeChoice"), parser.value(theme)},
        {QStringLiteral("page"), parser.value(page)},
        {QStringLiteral("width"), wh.value(0).toInt()},
        {QStringLiteral("height"), wh.value(1).toInt()},
        {QStringLiteral("scrollY"), parser.value(scroll).toInt()},
    });
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
                     Qt::QueuedConnection);
    engine.loadFromModule("Gallery", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

    if (parser.isSet(shot)) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        const QString file = parser.value(shot);
        QTimer::singleShot(parser.value(after).toInt(), &app, [window, file] {
            const bool ok = window->grabWindow().save(file);
            QCoreApplication::exit(ok ? 0 : 2);
        });
    }
    return app.exec();
}
