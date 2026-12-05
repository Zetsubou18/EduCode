#include "PackageManager.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <algorithm>

namespace {
QString normalizedPackageName(QString name) {
    name = name.toLower();
    name.replace(QRegularExpression("[-_.]+"), "-");
    return name;
}
}
PackageManager::PackageManager(QObject *parent) : QObject(parent) {
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("PYTHONIOENCODING", "utf-8");
    environment.insert("PYTHONUTF8", "1");
    process.setProcessEnvironment(environment);
    catalogProcess.setProcessEnvironment(environment);
    searchProcess.setProcessEnvironment(environment);
    connect(&searchProcess, &QProcess::readyReadStandardOutput, this, &PackageManager::readSearch);
    connect(&searchProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError kind) { if (kind == QProcess::FailedToStart) { searchActive=false; emit error(searchProcess.errorString()); emit changed(); } });
    connect(&searchProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int, QProcess::ExitStatus) {
                if (!searchActive) return;
                searchActive = false;
                currentStatus = QStringLiteral("Поиск прерван. Повторите запрос.");
                emit changed();
            });
    connect(&process, &QProcess::stateChanged, this, [this] { emit changed(); });
    connect(&catalogProcess, &QProcess::stateChanged, this, [this] { emit changed(); });
    connect(&catalogProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus) {
                if (code == 0 && !busy() && pendingQuery.isEmpty())
                    currentStatus = QStringLiteral("Каталог PyPI готов");
                emit changed();
            });
    connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError kind) {
        if (kind != QProcess::FailedToStart) return;
        currentStatus = "Ошибка запуска";
        emit error("Не удалось запустить менеджер пакетов: " + process.errorString());
        emit changed();
    });
    searchTimer.setSingleShot(true);
    searchTimer.setInterval(120);
    connect(&searchTimer, &QTimer::timeout, this, &PackageManager::continuePendingSearch);
    connect(
        &process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
        [this](int code, QProcess::ExitStatus) {
            const auto finishedOperation = operation;
            const auto finishedArgument = operationArgument;
            const auto raw = process.readAllStandardOutput();
            const auto doc = QJsonDocument::fromJson(raw.trimmed());
            const auto errorText = doc.isObject() ? doc.object()["error"].toString() : QString();
            if (finishedOperation == "list" && code == 0) {
                installed.clear();
                for (const auto &entry : doc.array()) { auto item=entry.toObject().toVariantMap(); item["installed"]=true; installed.append(item); }
                if (pendingQuery.isEmpty()) packageItems=installed;
            }
            if (!queuedAction.isEmpty() && (finishedOperation == "info" || finishedOperation == "list")) {
                const QString next = queuedAction, argument = queuedArgument;
                queuedAction.clear(); queuedArgument.clear();
                start(next, argument);
                return;
            }
            if (code != 0 || !errorText.isEmpty()) {
                currentStatus = "Ошибка";
                emit error(errorText.isEmpty() ? QString::fromUtf8(process.readAllStandardError()).trimmed()
                                               : errorText);
            } else if (finishedOperation == "list") {
                currentStatus = "Установлено: " + QString::number(installed.size());
            } else if (finishedOperation == "info") {
                const auto details = doc.object().toVariantMap();
                if (detailCache.size() >= 32) detailCache.clear();
                detailCache.insert(normalizedPackageName(finishedArgument), qMakePair(QDateTime::currentMSecsSinceEpoch(), details));
                if (normalizedPackageName(finishedArgument) == normalizedPackageName(selected)) packageDetails = details;
                currentStatus = packageDetails.isEmpty() ? "Ответ PyPI не распознан" : "Информация с PyPI";
            } else {
                currentStatus = finishedOperation == "remove" ? "Библиотека удалена" : "Библиотеки установлены";
                emit packagesChanged();
                QTimer::singleShot(0, this, &PackageManager::refresh);
            }
            emit changed();
            if (finishedOperation == "list" && !pendingQuery.isEmpty())
                QTimer::singleShot(0, this, &PackageManager::continuePendingSearch);
        });
}
PackageManager::~PackageManager() {
    searchProcess.kill();
    searchProcess.waitForFinished(1000);
    if (busy()) {
        process.kill();
        process.waitForFinished(1000);
    }
    if (catalogProcess.state() != QProcess::NotRunning) {
        catalogProcess.kill();
        catalogProcess.waitForFinished(1000);
    }
}
void PackageManager::configure(const QString &p, const QString &h) {
    searchTimer.stop();
    searchProcess.kill(); searchProcess.waitForFinished(1000); searchBuffer.clear(); searchActive=false;
    queuedAction.clear(); queuedArgument.clear(); pendingQuery.clear();
    if (busy()) {
        const QSignalBlocker blocked(&process);
        process.kill();
        process.waitForFinished(1000);
    }
    python = p;
    helper = h;
    packageItems.clear();
    installed.clear();
    packageDetails.clear();
    emit changed();
    if (catalogProcess.state() != QProcess::NotRunning) {
        catalogProcess.kill();
        catalogProcess.waitForFinished(1000);
    }
    if (!p.isEmpty()) {
        refresh();
    }
}
void PackageManager::start(const QString &action, const QString &argument) {
    if (python.isEmpty())
        return;
    if ((action == "install" || action == "update" || action == "remove") &&
        !QRegularExpression("^[A-Za-z0-9][A-Za-z0-9_.\\-]*(?:==[A-Za-z0-9_.+!\\-]+)?$").match(argument).hasMatch()) {
        emit error(QStringLiteral("Некорректное название или версия библиотеки."));
        return;
    }
    if (busy()) {
        if (action == "info") {
            queuedAction = action;
            queuedArgument = argument;
            // Read-only requests are replaceable. Never make typing wait for a
            // stale network description, and never interrupt an installation.
            if (operation == "info") process.kill();
        }
        return;
    }
    operation = action;
    operationArgument = argument;
    currentStatus = action == "list"     ? "Читаю окружение…"
                                         : "Выполняю операцию…";
    emit changed();
    if (action == "info") {
        process.start(python, QStringList{helper, action, argument});
    } else {
#ifdef Q_OS_WIN
        const auto uv = QDir(QFileInfo(helper).absolutePath()).filePath("uv/uv.exe");
#else
        const auto bundledUv = QDir(QFileInfo(helper).absolutePath()).filePath("uv/uv");
        const auto uv = QFileInfo::exists(bundledUv) ? bundledUv : QStandardPaths::findExecutable("uv");
#endif
        QStringList args{"pip", action == "remove" ? "uninstall" : action == "list" ? "list" : "install", "--python", python, "--color", "never", "--no-progress", "--no-python-downloads"};
        if (action == "list") args << "--format" << "json";
        else if (action == "requirements") args << "-r" << argument;
        else { if (action == "update") args << "--upgrade"; args << argument; }
        process.start(uv, args);
    }
    emit changed();
}
void PackageManager::refresh() {
    start("list");
}
void PackageManager::warmCatalog() {
    if (!python.isEmpty() && !indexing())
        catalogProcess.start(python, QStringList{helper, "catalog"});
}
void PackageManager::search(const QString &q) {
    pendingQuery = q.trimmed();
    if (pendingQuery.isEmpty()) {
        searchActive=false;
        searchTimer.stop();
        packageItems = installed;
        currentStatus = "Установлено: " + QString::number(installed.size());
        emit changed();
    } else if (pendingQuery.size() < 2) {
        searchTimer.stop(); searchActive=false; packageItems.clear(); currentStatus="Введите хотя бы два символа"; emit changed();
    } else
        searchTimer.start();
}
void PackageManager::continuePendingSearch() {
    if (pendingQuery.size() < 2 || python.isEmpty()) return;
    if (searchProcess.state() == QProcess::NotRunning) {
        searchBuffer.clear();
        searchProcess.start(python, QStringList{helper, "serve-search"});
    }
    searchActive=true;
    searchProcess.write(QJsonDocument(QJsonObject{{"query",pendingQuery}}).toJson(QJsonDocument::Compact)+"\n");
    emit changed();
}
void PackageManager::readSearch() {
    searchBuffer += searchProcess.readAllStandardOutput();
    int newline;
    while ((newline=searchBuffer.indexOf('\n')) >= 0) {
        const auto response=QJsonDocument::fromJson(searchBuffer.left(newline)).object();
        searchBuffer.remove(0,newline+1);
        if (response["query"].toString()!=pendingQuery || pendingQuery.isEmpty()) continue;
        searchActive=false;
        if (response.contains("error")) { currentStatus="Не удалось выполнить поиск"; emit changed(); continue; }
        const auto doc=QJsonDocument(response["items"].toArray());
        packageItems.clear();
        for (const auto &present : installed)
            if (present.toMap()["name"].toString().contains(pendingQuery, Qt::CaseInsensitive))
                packageItems.append(present);
        for (const auto &entry : doc.array().toVariantList()) {
            auto candidate = entry.toMap();
            bool found = false;
            for (const auto &present : installed)
                if (present.toMap()["name"].toString().compare(candidate["name"].toString(),
                                                               Qt::CaseInsensitive) == 0)
                    found = true;
            if (!found)
                packageItems.append(candidate);
        }
        std::stable_sort(packageItems.begin(), packageItems.end(), [this](const QVariant &left, const QVariant &right) {
            const auto needle = normalizedPackageName(pendingQuery);
            const auto a = normalizedPackageName(left.toMap()["name"].toString());
            const auto b = normalizedPackageName(right.toMap()["name"].toString());
            const auto rank = [&needle](const QString &name) {
                if (name == needle) return 0;
                if (name.startsWith(needle)) return 1;
                return 2;
            };
            if (rank(a) != rank(b)) return rank(a) < rank(b);
            if (a.size() != b.size()) return a.size() < b.size();
            return a < b;
        });
        currentStatus=packageItems.isEmpty()?"Ничего не найдено":"Результаты поиска";
        emit changed();
    }
}
void PackageManager::select(const QString &name) {
    selected = name;
    const auto cached = detailCache.constFind(normalizedPackageName(name));
    if (cached != detailCache.constEnd() && QDateTime::currentMSecsSinceEpoch() - cached->first < 300000) {
        packageDetails = cached->second;
        if (queuedAction == "info") { queuedAction.clear(); queuedArgument.clear(); }
        emit changed();
        return;
    }
    packageDetails.clear();
    start("info", name);
}
void PackageManager::install(const QString &name, const QString &version) {
    const auto target = version.trimmed().isEmpty() ? name : name + "==" + version.trimmed();
    start("install", target);
}
void PackageManager::installRequirements(const QString &path) {
    if (QFileInfo(path).fileName() == "requirements.txt" && QFileInfo(path).isFile())
        start("requirements", path);
}
void PackageManager::update(const QString &name) {
    start("update", name);
}
void PackageManager::remove(const QString &name) {
    start("remove", name);
}
