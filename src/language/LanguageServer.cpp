#include "LanguageServer.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
LanguageServer::LanguageServer(QObject *p) : QObject(p) {
    connect(&process, &QProcess::readyReadStandardOutput, this, &LanguageServer::read);
    connect(&process, &QProcess::started, this, [this] {
        send(QJsonObject{
            {"jsonrpc", "2.0"},
            {"id", -1},
            {"method", "initialize"},
            {"params",
             QJsonObject{
                 {"processId", QJsonValue::Null},
                {"rootUri", QUrl::fromLocalFile(analysisRoot).toString()},
                 {"workspaceFolders", QJsonArray{QJsonObject{
                     {"uri", QUrl::fromLocalFile(analysisRoot).toString()},
                     {"name", QFileInfo(root).fileName()}}}},
                 {"capabilities",
                  QJsonObject{
                      {"textDocument",
                       QJsonObject{
                           {"completion", QJsonObject{{"completionItem",
                                                       QJsonObject{{"snippetSupport", true},
                                                                   {"documentationFormat",
                                                                    QJsonArray{"markdown", "plaintext"}}}}}},
                           {"hover", QJsonObject{{"contentFormat", QJsonArray{"markdown", "plaintext"}}}},
                           {"signatureHelp",
                            QJsonObject{
                                {"signatureInformation",
                                 QJsonObject{{"documentationFormat", QJsonArray{"markdown", "plaintext"}}}}}},
                           {"publishDiagnostics", QJsonObject{{"versionSupport", true}}}}},
                      {"workspace", QJsonObject{{"configuration", true}}}}},
                 {"initializationOptions", QJsonObject{}}}}});
    });
    connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            emit error("Pyright: " + process.errorString());
    });
    connect(&process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus) {
                bool was = ready;
                ready = false;
                if (was && code != 0)
                    emit error("Сервер Python завершился: " +
                               QString::fromUtf8(process.readAllStandardError()).left(1000));
            });
}
LanguageServer::~LanguageServer() {
    stop();
}
void LanguageServer::stop() {
    ready = false;
    process.kill();
    process.waitForFinished(1000);
    buffer.clear();
}
void LanguageServer::start(const QString &n, const QString &s, const QString &r, const QString &py) {
    stop();
    root = r;
    python = py;
    const QString publicConfig = QDir(root).filePath("pyrightconfig.json");
    if (QFileInfo::exists(publicConfig)) {
        QFile old(publicConfig);
        if (old.open(QIODevice::ReadOnly)) {
            const auto object = QJsonDocument::fromJson(old.readAll()).object();
            const QSet<QString> legacyKeys{"typeCheckingMode", "strictListInference",
                                           "strictDictionaryInference", "strictSetInference"};
            QSet<QString> actual;
            for (auto it = object.begin(); it != object.end(); ++it) actual.insert(it.key());
            if (actual == legacyKeys && object.value("typeCheckingMode") == "basic" &&
                object.value("strictListInference") == true &&
                object.value("strictDictionaryInference") == true &&
                object.value("strictSetInference") == true) {
                old.close();
                QFile::remove(publicConfig);
            }
        }
    }
    // Pyright only accepts strict container inference in a project config. Keep EduCode's
    // private defaults outside the student's project tree and never replace user settings.
    const QString configDir = QDir(root).filePath(".educode");
    const QString configPath = QDir(configDir).filePath("pyrightconfig.json");
    if (!QFileInfo::exists(publicConfig) &&
        !QFileInfo::exists(QDir(root).filePath("pyproject.toml"))) {
        QDir().mkpath(configDir);
        QSaveFile config(configPath);
        const auto bytes = QJsonDocument(QJsonObject{
            {"include", QJsonArray{"../**/*.py"}}, {"typeCheckingMode", "basic"},
            {"strictListInference", true},
            {"strictDictionaryInference", true}, {"strictSetInference", true}}).toJson();
        if (config.open(QIODevice::WriteOnly) && config.write(bytes) == bytes.size()) config.commit();
    } else {
        QFile::remove(configPath);
    }
    analysisRoot = QFileInfo::exists(publicConfig) || QFileInfo::exists(QDir(root).filePath("pyproject.toml"))
                       ? root : configDir;
    process.setWorkingDirectory(root);
    process.start(n, {s, "--stdio"});
}
void LanguageServer::send(const QJsonObject &obj) {
    QByteArray bytes = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    process.write("Content-Length: " + QByteArray::number(bytes.size()) + "\r\n\r\n" + bytes);
}
void LanguageServer::relay(const QString &msg) {
    auto d = QJsonDocument::fromJson(msg.toUtf8());
    if (d.isObject() && ready)
        send(d.object());
}
void LanguageServer::read() {
    buffer += process.readAllStandardOutput();
    for (;;) {
        int sep = buffer.indexOf("\r\n\r\n");
        if (sep < 0)
            return;
        int size = -1;
        for (const auto &line : buffer.left(sep).split('\n'))
            if (line.toLower().startsWith("content-length:"))
                size = line.mid(15).trimmed().toInt();
        if (size < 0 || size > 32 * 1024 * 1024) {
            buffer.clear();
            emit error("Некорректный пакет LSP.");
            return;
        }
        if (buffer.size() < sep + 4 + size)
            return;
        auto obj = QJsonDocument::fromJson(buffer.mid(sep + 4, size)).object();
        buffer.remove(0, sep + 4 + size);
        handle(obj);
    }
}
void LanguageServer::handle(const QJsonObject &obj) {
    if (obj["id"].toInt() == -1 && !obj.contains("method")) {
        ready = true;
        send({{"jsonrpc", "2.0"}, {"method", "initialized"}, {"params", QJsonObject{}}});
        QJsonObject analysis{{"diagnosticMode", "openFilesOnly"},
                             // EduCode's default inspection profile follows a run-first teaching IDE:
                             // report syntax/name errors, but do not present optional values and
                             // third-party stub incompatibilities as broken, runnable programs.
                             {"typeCheckingMode", "basic"},
                             {"strictListInference", true},
                             {"strictDictionaryInference", true},
                             {"strictSetInference", true},
                             {"autoSearchPaths", true},
                             {"useLibraryCodeForTypes", true},
                             {"diagnosticSeverityOverrides",
                              QJsonObject{{"reportWildcardImportFromLibrary", "none"}}},
                             {"extraPaths", QJsonArray::fromStringList(QStringList{root} + extraPaths)}};
        QJsonObject settings{{"python", QJsonObject{{"pythonPath", python}, {"analysis", analysis}}}};
        send({{"jsonrpc", "2.0"},
              {"method", "workspace/didChangeConfiguration"},
              {"params", QJsonObject{{"settings", settings}}}});
        emit initialized();
        return;
    }
    QString method = obj["method"].toString();
    if (obj.contains("id") && !method.isEmpty()) {
        QJsonValue result = QJsonValue::Null;
        if (method == "workspace/configuration") {
            QJsonArray arr;
            for (const auto &item : obj["params"].toObject()["items"].toArray()) {
                QString section = item.toObject()["section"].toString();
                if (section == "python")
                    arr.append(QJsonObject{{"pythonPath", python}});
                else if (section == "python.analysis")
                    arr.append(QJsonObject{{"diagnosticMode", "openFilesOnly"},
                                           {"typeCheckingMode", "basic"},
                                           {"strictListInference", true},
                                           {"strictDictionaryInference", true},
                                           {"strictSetInference", true},
                                           {"autoSearchPaths", true},
                                           {"useLibraryCodeForTypes", true},
                                           {"diagnosticSeverityOverrides",
                                            QJsonObject{{"reportWildcardImportFromLibrary", "none"}}},
                                           {"extraPaths", QJsonArray::fromStringList(QStringList{root} + extraPaths)}});
                else
                    arr.append(QJsonObject{});
            }
            result = arr;
        } else if (method == "workspace/workspaceFolders")
            result = QJsonArray{
                QJsonObject{{"uri", QUrl::fromLocalFile(root).toString()}, {"name", root.section('/', -1)}}};
        send({{"jsonrpc", "2.0"}, {"id", obj["id"]}, {"result", result}});
        return;
    }
    emit message(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
}

void LanguageServer::configure(const QStringList &paths) {
    if (extraPaths == paths) return;
    extraPaths = paths;
    if (ready)
        send({{"jsonrpc", "2.0"},
              {"method", "workspace/didChangeConfiguration"},
              {"params",
               QJsonObject{
                   {"settings",
                    QJsonObject{{"python", QJsonObject{{"pythonPath", python},
                                                       {"analysis",
                                                        QJsonObject{{"diagnosticMode", "openFilesOnly"},
                                                                    {"typeCheckingMode", "basic"},
                                                                    {"strictListInference", true},
                                                                    {"strictDictionaryInference", true},
                                                                    {"strictSetInference", true},
                                                                    {"autoSearchPaths", true},
                                                                    {"useLibraryCodeForTypes", true},
                                                                    {"diagnosticSeverityOverrides",
                                                                     QJsonObject{{"reportWildcardImportFromLibrary", "none"}}},
                                                                    {"extraPaths", QJsonArray::fromStringList(
                                                                                       QStringList{root} + extraPaths)}}}}}}}}}});
}

void LanguageServer::fileChanged(const QString &path) {
    if (ready) send({{"jsonrpc", "2.0"}, {"method", "workspace/didChangeWatchedFiles"},
        {"params", QJsonObject{{"changes", QJsonArray{QJsonObject{{"uri", QUrl::fromLocalFile(path).toString()}, {"type", 2}}}}}}});
}
