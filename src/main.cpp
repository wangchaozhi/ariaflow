#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickStyle>
#include <QSqlDatabase>
#include <QSslSocket>
#include <QTextStream>
#include <QTimer>

#include "core/AppController.h"
#include "core/Aria2EngineInstaller.h"
#include "core/Aria2ProcessManager.h"
#include "core/LibtorrentEngine.h"

#ifndef ARIAFLOW_VERSION
#define ARIAFLOW_VERSION "0.1.0"
#endif

namespace {

void configureSystemCaCertificates() {
    if (!qEnvironmentVariableIsEmpty("SSL_CERT_FILE")) {
        return;
    }
    const QString caBundle = Aria2ProcessManager::systemCaBundlePath();
    if (!caBundle.isEmpty()) {
        qputenv("SSL_CERT_FILE", caBundle.toUtf8());
    }
}

} // namespace

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    configureSystemCaCertificates();
    app.setOrganizationName(QStringLiteral("AriaFlow"));
    app.setApplicationName(QStringLiteral("AriaFlow"));
    app.setApplicationVersion(QStringLiteral(ARIAFLOW_VERSION));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/appicon.png")));

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    const QStringList args = app.arguments();
    const bool smokeTest = args.contains(QStringLiteral("--smoke-test")) ||
                           qEnvironmentVariableIntValue("ARIAFLOW_SMOKE_TEST") == 1;
    const bool requireBundledAria2 = args.contains(QStringLiteral("--require-bundled-aria2")) ||
                                     qEnvironmentVariableIntValue("ARIAFLOW_SMOKE_REQUIRE_ARIA2") == 1;

    AppController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("appController"), &controller);

    QStringList qmlWarnings;
    if (smokeTest) {
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, &app, [&](const QList<QQmlError> &warnings) {
            for (const QQmlError &w : warnings) {
                qmlWarnings.append(w.toString());
            }
        });
    }

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection
    );

    engine.loadFromModule(QStringLiteral("AriaFlow"), QStringLiteral("Main"));

    if (smokeTest) {
        QTextStream out(stdout);
        QTextStream err(stderr);
        bool ok = true;

        const bool hasSqlite = QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"));
        const bool hasSsl = QSslSocket::supportsSsl();
        const bool qmlLoaded = !engine.rootObjects().isEmpty();
        const QString bundledAria2 = Aria2EngineInstaller::bundledBinaryPath();
        const bool bundledAria2Ready = !bundledAria2.isEmpty() &&
                                       QFileInfo::exists(bundledAria2) &&
                                       QFileInfo(bundledAria2).isExecutable();

        out << "AriaFlow smoke test v" << ARIAFLOW_VERSION << "\n";
        out << "  QML loaded: " << (qmlLoaded ? "OK" : "FAIL") << "\n";
        out << "  QSQLITE driver: " << (hasSqlite ? "OK" : "FAIL") << "\n";
        out << "  TLS/SSL support: " << (hasSsl ? "OK" : "FAIL") << "\n";
        out << "  WebSocket push: " << (Aria2RpcClient::isWebSocketSupported() ? "YES" : "NO") << "\n";
        out << "  libtorrent enabled: " << (LibtorrentEngine::isAvailable() ? "YES" : "NO") << "\n";
        out << "  Bundled aria2c: " << (bundledAria2Ready ? bundledAria2 : QStringLiteral("NOT FOUND")) << "\n";
        out.flush();

        if (!qmlLoaded) {
            err << "ERROR: Failed to load AriaFlow.Main QML module\n";
            ok = false;
        }
        if (!qmlWarnings.isEmpty()) {
            err << "ERROR: QML runtime warnings detected:\n" << qmlWarnings.join(QLatin1Char('\n')) << "\n";
            ok = false;
        }
        if (!hasSqlite) {
            err << "ERROR: QSQLITE driver is not available\n";
            ok = false;
        }
        if (!hasSsl) {
            err << "ERROR: Qt TLS/SSL backend is not available\n";
            ok = false;
        }
        if (requireBundledAria2 && !bundledAria2Ready) {
            err << "ERROR: Bundled aria2c binary missing or not executable at: " << bundledAria2 << "\n";
            ok = false;
        }
        err.flush();
        return ok ? 0 : 1;
    }

    QTimer::singleShot(0, &controller, &AppController::initialize);
    return app.exec();
}
