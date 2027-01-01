#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QString>

#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
#include <QProcess>
#endif

class Aria2EngineInstaller : public QObject {
    Q_OBJECT
public:
    explicit Aria2EngineInstaller(QObject *parent = nullptr);

    bool isInstalling() const { return m_installing; }
    static QString managedBinaryPath();
    static QString bundledBinaryPath();
    static QStringList candidateBinaryPaths();

    void install();

signals:
    void installingChanged(bool installing);
    void progressMessage(const QString &message);
    void installFinished(bool success, const QString &message);

private:
    void setInstalling(bool installing);
    void finish(bool success, const QString &message);

    bool m_installing = false;
    QNetworkAccessManager m_nam;
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
    QProcess m_process;
#endif
};
