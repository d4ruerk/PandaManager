// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#include "McpServer.hpp"
#include "FastSearchEngine.hpp"
#include "SafeFileOps.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMimeDatabase>
#include <QTcpServer>
#include <QTcpSocket>
#include <cstdio>
#include <iostream>
#include <string>

namespace PandaManager {

namespace {

QJsonObject makeResult(const QJsonValue& id, const QJsonObject& result)
{
    QJsonObject resp;
    resp.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
    resp.insert(QStringLiteral("id"), id);
    resp.insert(QStringLiteral("result"), result);
    return resp;
}

QJsonObject makeError(const QJsonValue& id, int code, const QString& message)
{
    QJsonObject err;
    err.insert(QStringLiteral("code"), code);
    err.insert(QStringLiteral("message"), message);

    QJsonObject resp;
    resp.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
    resp.insert(QStringLiteral("id"), id);
    resp.insert(QStringLiteral("error"), err);
    return resp;
}

QJsonObject toolTextResult(const QString& text, bool isError = false)
{
    QJsonObject item;
    item.insert(QStringLiteral("type"), QStringLiteral("text"));
    item.insert(QStringLiteral("text"), text);

    QJsonArray content;
    content.append(item);

    QJsonObject res;
    res.insert(QStringLiteral("content"), content);
    res.insert(QStringLiteral("isError"), isError);
    return res;
}

QJsonObject makeToolSchema(const QString& name,
                           const QString& description,
                           const QJsonObject& properties,
                           const QStringList& required)
{
    QJsonObject schema;
    schema.insert(QStringLiteral("type"), QStringLiteral("object"));
    schema.insert(QStringLiteral("properties"), properties);
    QJsonArray reqArr;
    for (const QString& r : required) {
        reqArr.append(r);
    }
    schema.insert(QStringLiteral("required"), reqArr);

    QJsonObject tool;
    tool.insert(QStringLiteral("name"), name);
    tool.insert(QStringLiteral("description"), description);
    tool.insert(QStringLiteral("inputSchema"), schema);
    return tool;
}

QJsonObject strProp(const QString& desc)
{
    QJsonObject p;
    p.insert(QStringLiteral("type"), QStringLiteral("string"));
    p.insert(QStringLiteral("description"), desc);
    return p;
}

QJsonObject boolProp(const QString& desc)
{
    QJsonObject p;
    p.insert(QStringLiteral("type"), QStringLiteral("boolean"));
    p.insert(QStringLiteral("description"), desc);
    return p;
}

} // namespace

McpServer::McpServer(QObject* parent)
    : QObject(parent)
    , m_search(new FastSearchEngine(this))
{
}

McpServer::~McpServer()
{
    stopTcp();
}

bool McpServer::startTcp(quint16 port)
{
    stopTcp();
    m_tcpServer = new QTcpServer(this);
    if (!m_tcpServer->listen(QHostAddress::LocalHost, port)) {
        delete m_tcpServer;
        m_tcpServer = nullptr;
        emit statusChanged(false);
        return false;
    }
    m_port = m_tcpServer->serverPort();

    connect(m_tcpServer, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket* sock = m_tcpServer->nextPendingConnection()) {
            connect(sock, &QTcpSocket::readyRead, sock, [this, sock] {
                while (sock->canReadLine()) {
                    const QByteArray line = sock->readLine().trimmed();
                    if (line.isEmpty()) {
                        continue;
                    }
                    QJsonParseError err;
                    const QJsonDocument doc = QJsonDocument::fromJson(line, &err);
                    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
                        const QJsonObject e = makeError(QJsonValue::Null, -32700, QStringLiteral("Parse error"));
                        sock->write(QJsonDocument(e).toJson(QJsonDocument::Compact) + '\n');
                        continue;
                    }
                    const QJsonObject resp = handleRequest(doc.object());
                    if (!resp.isEmpty()) {
                        sock->write(QJsonDocument(resp).toJson(QJsonDocument::Compact) + '\n');
                    }
                }
            });
            connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        }
    });

    emit statusChanged(true);
    return true;
}

void McpServer::stopTcp()
{
    if (m_tcpServer) {
        m_tcpServer->close();
        delete m_tcpServer;
        m_tcpServer = nullptr;
        emit statusChanged(false);
    }
}

bool McpServer::isListening() const
{
    return m_tcpServer && m_tcpServer->isListening();
}

quint16 McpServer::port() const
{
    return m_port;
}

void McpServer::setReadOnly(bool readOnly)
{
    m_readOnly = readOnly;
}

bool McpServer::isReadOnly() const
{
    return m_readOnly;
}

int McpServer::runStdio()
{
    std::string line;
    while (std::getline(std::cin, line)) {
        const QByteArray raw = QByteArray::fromStdString(line).trimmed();
        if (raw.isEmpty()) {
            continue;
        }
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            const QJsonObject e = makeError(QJsonValue::Null, -32700, QStringLiteral("Parse error"));
            const QByteArray out = QJsonDocument(e).toJson(QJsonDocument::Compact);
            std::cout << out.constData() << '\n' << std::flush;
            continue;
        }
        const QJsonObject resp = handleRequest(doc.object());
        if (!resp.isEmpty()) {
            const QByteArray out = QJsonDocument(resp).toJson(QJsonDocument::Compact);
            std::cout << out.constData() << '\n' << std::flush;
        }
    }
    return 0;
}

QJsonObject McpServer::handleRequest(const QJsonObject& req)
{
    const QString method = req.value(QStringLiteral("method")).toString();
    const bool hasId = req.contains(QStringLiteral("id"));
    const QJsonValue id = req.value(QStringLiteral("id"));

    emit requestHandled(method);

    if (method == QLatin1String("notifications/initialized")) {
        return {};
    }

    if (method == QLatin1String("initialize")) {
        QJsonObject caps;
        caps.insert(QStringLiteral("tools"), QJsonObject());

        QJsonObject serverInfo;
        serverInfo.insert(QStringLiteral("name"), QStringLiteral("PandaManager"));
        serverInfo.insert(QStringLiteral("version"), QStringLiteral("1.0.0"));

        QJsonObject res;
        res.insert(QStringLiteral("protocolVersion"), QStringLiteral("2024-11-05"));
        res.insert(QStringLiteral("capabilities"), caps);
        res.insert(QStringLiteral("serverInfo"), serverInfo);
        return hasId ? makeResult(id, res) : QJsonObject();
    }

    if (method == QLatin1String("ping")) {
        return hasId ? makeResult(id, QJsonObject()) : QJsonObject();
    }

    if (method == QLatin1String("tools/list")) {
        QJsonArray tools;

        QJsonObject listProps;
        listProps.insert(QStringLiteral("path"), strProp(QStringLiteral("Directory path to list")));
        listProps.insert(QStringLiteral("includeHidden"), boolProp(QStringLiteral("Include hidden entries")));
        tools.append(makeToolSchema(
            QStringLiteral("list_directory"),
            QStringLiteral("List files and folders inside a directory"),
            listProps,
            {QStringLiteral("path")}));

        QJsonObject searchProps;
        searchProps.insert(QStringLiteral("root"), strProp(QStringLiteral("Root directory to search")));
        searchProps.insert(QStringLiteral("query"), strProp(QStringLiteral("Substring or wildcard (*, ?)")));
        searchProps.insert(QStringLiteral("recursive"), boolProp(QStringLiteral("Search subdirectories")));
        tools.append(makeToolSchema(
            QStringLiteral("search_files"),
            QStringLiteral("Fast RAM-cached file search without SSD index wear"),
            searchProps,
            {QStringLiteral("root"), QStringLiteral("query")}));

        QJsonObject readProps;
        readProps.insert(QStringLiteral("path"), strProp(QStringLiteral("UTF-8 text file path")));
        tools.append(makeToolSchema(
            QStringLiteral("read_file_text"),
            QStringLiteral("Read text file content (up to 512 KB)"),
            readProps,
            {QStringLiteral("path")}));

        QJsonObject writeProps;
        writeProps.insert(QStringLiteral("path"), strProp(QStringLiteral("Destination file path")));
        writeProps.insert(QStringLiteral("content"), strProp(QStringLiteral("UTF-8 text content")));
        tools.append(makeToolSchema(
            QStringLiteral("write_file_text"),
            QStringLiteral("Atomically write UTF-8 text file via QSaveFile (requires readOnly=false)"),
            writeProps,
            {QStringLiteral("path"), QStringLiteral("content")}));

        QJsonObject infoProps;
        infoProps.insert(QStringLiteral("path"), strProp(QStringLiteral("File or directory path")));
        tools.append(makeToolSchema(
            QStringLiteral("get_file_info"),
            QStringLiteral("Get MIME type, size, timestamps, and SHA-256 checksum"),
            infoProps,
            {QStringLiteral("path")}));

        QJsonObject mkdirProps;
        mkdirProps.insert(QStringLiteral("path"), strProp(QStringLiteral("Directory path to create")));
        tools.append(makeToolSchema(
            QStringLiteral("create_directory"),
            QStringLiteral("Create directory (requires readOnly=false)"),
            mkdirProps,
            {QStringLiteral("path")}));

        QJsonObject renameProps;
        renameProps.insert(QStringLiteral("from"), strProp(QStringLiteral("Existing path")));
        renameProps.insert(QStringLiteral("to"), strProp(QStringLiteral("New path")));
        tools.append(makeToolSchema(
            QStringLiteral("rename_item"),
            QStringLiteral("Safely move or rename file/directory (requires readOnly=false)"),
            renameProps,
            {QStringLiteral("from"), QStringLiteral("to")}));

        QJsonObject res;
        res.insert(QStringLiteral("tools"), tools);
        return hasId ? makeResult(id, res) : QJsonObject();
    }

    if (method == QLatin1String("tools/call")) {
        const QJsonObject res = handleToolsCall(req.value(QStringLiteral("params")).toObject());
        return hasId ? makeResult(id, res) : QJsonObject();
    }

    return hasId ? makeError(id, -32601, QStringLiteral("Method not found: ") + method) : QJsonObject();
}

QJsonObject McpServer::handleToolsCall(const QJsonObject& params)
{
    const QString name = params.value(QStringLiteral("name")).toString();
    const QJsonObject args = params.value(QStringLiteral("arguments")).toObject();

    if (name == QLatin1String("list_directory")) {
        const QString path = args.value(QStringLiteral("path")).toString();
        const bool hidden = args.value(QStringLiteral("includeHidden")).toBool(false);
        QDir dir(path);
        if (!dir.exists()) {
            return toolTextResult(QStringLiteral("Directory not found: ") + path, true);
        }
        auto filter = QDir::AllEntries | QDir::NoDotAndDotDot;
        if (hidden) {
            filter |= QDir::Hidden;
        }
        const auto infos = dir.entryInfoList(filter, QDir::DirsFirst | QDir::Name);
        QJsonArray arr;
        for (const QFileInfo& fi : infos) {
            QJsonObject o;
            o.insert(QStringLiteral("name"), fi.fileName());
            o.insert(QStringLiteral("path"), fi.filePath());
            o.insert(QStringLiteral("isDir"), fi.isDir());
            o.insert(QStringLiteral("size"), fi.size());
            arr.append(o);
        }
        return toolTextResult(QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Indented)));
    }

    if (name == QLatin1String("search_files")) {
        const QString root = args.value(QStringLiteral("root")).toString();
        const QString query = args.value(QStringLiteral("query")).toString();
        const bool recursive = args.value(QStringLiteral("recursive")).toBool(true);
        const QStringList found = m_search->searchSync(root, query, recursive, 250);
        return toolTextResult(found.join(QLatin1Char('\n')));
    }

    if (name == QLatin1String("read_file_text")) {
        const QString path = args.value(QStringLiteral("path")).toString();
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            return toolTextResult(QStringLiteral("Cannot open file: ") + f.errorString(), true);
        }
        constexpr qint64 kMaxRead = 512 * 1024;
        const QByteArray bytes = f.read(kMaxRead);
        return toolTextResult(QString::fromUtf8(bytes));
    }

    if (name == QLatin1String("get_file_info")) {
        const QString path = args.value(QStringLiteral("path")).toString();
        const QFileInfo fi(path);
        if (!fi.exists()) {
            return toolTextResult(QStringLiteral("Path does not exist: ") + path, true);
        }
        QMimeDatabase db;
        QJsonObject info;
        info.insert(QStringLiteral("name"), fi.fileName());
        info.insert(QStringLiteral("path"), fi.absoluteFilePath());
        info.insert(QStringLiteral("isDir"), fi.isDir());
        info.insert(QStringLiteral("size"), fi.size());
        info.insert(QStringLiteral("mime"), db.mimeTypeForFile(path).name());
        info.insert(QStringLiteral("modified"), fi.lastModified().toString(Qt::ISODate));
        if (fi.isFile() && fi.size() <= 64 * 1024 * 1024) {
            info.insert(QStringLiteral("sha256"), SafeFileOps::computeSha256(path));
        }
        return toolTextResult(QString::fromUtf8(QJsonDocument(info).toJson(QJsonDocument::Indented)));
    }

    if (m_readOnly && (name == QLatin1String("write_file_text")
                       || name == QLatin1String("create_directory")
                       || name == QLatin1String("rename_item"))) {
        return toolTextResult(QStringLiteral("Blocked: MCP server is running in Read-Only safety mode."), true);
    }

    if (name == QLatin1String("write_file_text")) {
        const QString path = args.value(QStringLiteral("path")).toString();
        const QString content = args.value(QStringLiteral("content")).toString();
        QString err;
        if (!SafeFileOps::atomicWriteFile(path, content.toUtf8(), &err)) {
            return toolTextResult(QStringLiteral("Write failed: ") + err, true);
        }
        return toolTextResult(QStringLiteral("Saved atomically: ") + path);
    }

    if (name == QLatin1String("create_directory")) {
        const QString path = args.value(QStringLiteral("path")).toString();
        if (!QDir().mkpath(path)) {
            return toolTextResult(QStringLiteral("Failed to create directory: ") + path, true);
        }
        return toolTextResult(QStringLiteral("Directory created: ") + path);
    }

    if (name == QLatin1String("rename_item")) {
        const QString from = args.value(QStringLiteral("from")).toString();
        const QString to = args.value(QStringLiteral("to")).toString();
        QString err;
        const bool ok = QFileInfo(from).isDir()
            ? SafeFileOps::safeMoveDir(from, to, &err)
            : SafeFileOps::safeMoveFile(from, to, &err);
        if (!ok) {
            return toolTextResult(QStringLiteral("Rename failed: ") + err, true);
        }
        return toolTextResult(QStringLiteral("Renamed: ") + from + QStringLiteral(" -> ") + to);
    }

    return toolTextResult(QStringLiteral("Unknown tool: ") + name, true);
}

QString McpServer::sampleClientConfigJson(const QString& binaryPath)
{
    QJsonObject entry;
    entry.insert(QStringLiteral("command"), binaryPath);
    QJsonArray args;
    args.append(QStringLiteral("--mcp-server"));
    entry.insert(QStringLiteral("args"), args);

    QJsonObject servers;
    servers.insert(QStringLiteral("pandamanager"), entry);

    QJsonObject root;
    root.insert(QStringLiteral("mcpServers"), servers);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

} // namespace PandaManager
