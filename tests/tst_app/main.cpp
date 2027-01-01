// tst_app: Set-up of the test run and main().
#include "tst_app.h"

Q_IMPORT_QML_PLUGIN(StyxMTRPlugin)

// Every test starts without remembered waterfall settings: Radio restores them on
// opening, and an earlier test would otherwise change the next one.
void TstApp::init() {
    // Not between the steps of the main window: they are one test that shares its state.
    if (mainWindow_) {
        return;
    }
    QSettings().remove(QStringLiteral("scope"));
}

void TstApp::initTestCase() {
    Q_INIT_RESOURCE(core_resources);
    Q_INIT_RESOURCE(fake_defaults); // the stub (fake:) for radio_selector.cpp
    app::RadioProfiles::offerWeb(true); // tested in public builds too, which do not offer it
    // Own settings, so the test does not touch the remembered address.
    QCoreApplication::setOrganizationName(QStringLiteral("DL1EGL-Test"));
    QCoreApplication::setApplicationName(QStringLiteral("tst_app"));
    // StyXmtr remembers everything - so the test starts empty, otherwise a run finds the
    // values of the previous one (for example split on from the window test).
    // Only the test branch DL1EGL-Test/tst_app, never the user's.
    QVERIFY(QSettings().organizationName() == QStringLiteral("DL1EGL-Test"));
    QSettings().clear();
    // firstRunDefaults checks the defaults for the first setup; all other tests run with
    // the values of the configuration.
    QSettings().setValue(QStringLiteral("setup/first_run_defaults"), true);
    // The windows start in an own layout "Test" holding the factory values (tst_app.h);
    // tests of the standard layouts choose one and return to "Test" afterwards.
    useTestLayout();
    // Nothing of a test reaches the StyXmtr-Reporter on the web.
    qputenv("STYXMTR_REPORTER_URL", "http://127.0.0.1:9");
    // Do not touch a real MX Console: it may be operating a running StyXmtr right now.
    qputenv("STYXMTR_NO_CONSOLE", "1");
    // The voice keyer stores in ~/StyXmtr/voicekeyer and takes over old recordings from
    // next to the configuration - in the test both in a folder of its own, never in the user's.
    QVERIFY(configDir_.isValid());
    qputenv("PLUTOTRX_CONFIG", QDir(configDir_.path()).filePath(QStringLiteral("config.json")).toLocal8Bit());
    qputenv("STYXMTR_HOME", configDir_.path().toLocal8Bit());
    // Own colour schemes likewise: never the user's folder.
    app::ScopeSchemes::instance()->setFolder(QDir(configDir_.path()).filePath(QStringLiteral("ColorSchemes")));
}

int main(int argc, char* argv[]) {
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
#ifdef _WIN32
    // offscreen looks for fonts next to Qt, which no longer ships any.
    if (!qEnvironmentVariableIsSet("QT_QPA_FONTDIR")) {
        qputenv("QT_QPA_FONTDIR", "C:/Windows/Fonts");
    }
#endif
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    QQuickStyle::setStyle(QStringLiteral("Fusion"));
    QtWebEngineQuick::initialize();
    QGuiApplication app(argc, argv);
    TstApp test;
    return QTest::qExec(&test, argc, argv);
}
