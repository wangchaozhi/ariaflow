#pragma once

#include <QObject>
#include <QString>
#include <QTcpServer>

class BrowserBridgeServer : public QObject {
    Q_OBJECT
public:
    static constexpr quint16 kDefaultPort = 16800;

    explicit BrowserBridgeServer(QObject *parent = nullptr);
    ~BrowserBridgeServer() override;

    bool start(quint16 port = kDefaultPort);
    void stop();

    bool isListening() const { return m_server.isListening(); }
    quint16 port() const { return m_server.serverPort(); }
    QString token() const { return m_token; }
    void setToken(const QString &token);
    QString regenerateToken();
    void setActiveNodeSummary(const QString &summary) { m_activeNodeSummary = summary; }

    static QString generateToken();
    static bool isAllowedDownloadUrl(const QString &rawUrl);

signals:
    void statusChanged();
    void tokenChanged();
    void downloadRequested(const QString &url, const QString &dir, int split, const QString &filenameHint);

private:
    void handleConnection(QTcpSocket *socket);
    void processHttpRequest(QTcpSocket *socket, const QByteArray &rawRequest);
    static void sendJsonResponse(QTcpSocket *socket,
                                 int statusCode,
                                 const QByteArray &statusText,
                                 const QByteArray &jsonBody);

    QTcpServer m_server;
    QString m_token;
    QString m_activeNodeSummary;
};
