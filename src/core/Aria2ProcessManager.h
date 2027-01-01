#pragma once

#include <QObject>
#include <QString>

#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
#include <QProcess>
#endif

class Aria2ProcessManager : public QObject {
    Q_OBJECT
public:
    explicit Aria2ProcessManager(QObject *parent = nullptr);
    ~Aria2ProcessManager() override;

    bool startLocalDaemon(int rpcPort = 6800,
                          const QString &secret = QString(),
                          const QString &proxyUrl = QString(),
                          const QString &btTrackers = QString());
    void stopLocalDaemon();
    bool isRunning() const;
    bool hasLocalBinary() const;
    QString binaryPath() const { return m_binaryPath; }
    QString statusMessage() const { return m_statusMessage; }

signals:
    void daemonStatusChanged(bool running, const QString &message);

private:
    QString findAria2Binary() const;

    QString m_binaryPath;
    QString m_statusMessage;
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
    QProcess m_process;
#endif
};
