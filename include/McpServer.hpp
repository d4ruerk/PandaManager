// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>

class QTcpServer;

namespace PandaManager {

class FastSearchEngine;

/// Model Context Protocol (MCP) JSON-RPC 2.0 server for PandaManager.
/// Supports stdio transport (`--mcp-server`) and optional localhost TCP transport.
class McpServer : public QObject {
    Q_OBJECT
public:
    static constexpr quint16 kDefaultPort = 47291;

    explicit McpServer(QObject* parent = nullptr);
    ~McpServer() override;

    bool startTcp(quint16 port = kDefaultPort);
    void stopTcp();
    bool isListening() const;
    quint16 port() const;

    void setReadOnly(bool readOnly);
    bool isReadOnly() const;

    /// Runs blocking JSON-RPC 2.0 loop over stdin/stdout (for AI desktop clients).
    int runStdio();

    /// Processes a single JSON-RPC 2.0 request object and returns the response object
    /// (empty object if notification with no id).
    QJsonObject handleRequest(const QJsonObject& req);

    static QString sampleClientConfigJson(const QString& binaryPath = QStringLiteral("pandamanager"));

signals:
    void statusChanged(bool listening);
    void requestHandled(const QString& method);

private:
    QJsonObject handleToolsCall(const QJsonObject& params);

    QTcpServer*       m_tcpServer = nullptr;
    FastSearchEngine* m_search    = nullptr;
    quint16           m_port      = kDefaultPort;
    bool              m_readOnly  = true;
};

} // namespace PandaManager
