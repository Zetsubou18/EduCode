#include "InlineCompletion.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>
#ifdef Q_OS_WIN
#include <windows.h>
#elif defined(Q_OS_LINUX)
#include <sys/resource.h>
#endif

namespace {
const char kModelName[] = "qwen2.5-coder-0.5b-q8_0.gguf";
const char kModelUrl[] = "https://huggingface.co/ggml-org/Qwen2.5-Coder-0.5B-Q8_0-GGUF/resolve/main/qwen2.5-coder-0.5b-q8_0.gguf?download=true";
const char kSha256[] = "d0f8cd6c49bab52a0abdbE47948518b1f4d9b1a8a2a6825099cea31cea10ac56";
}

InlineCompletion::InlineCompletion(QObject *parent) : QObject(parent) {
    model = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                .filePath(QStringLiteral("models/") + kModelName);
    idleTimer.setSingleShot(true);
    idleTimer.setInterval(60000);
    connect(&idleTimer, &QTimer::timeout, this, &InlineCompletion::stop);
    connect(&process, &QProcess::readyReadStandardOutput, this, &InlineCompletion::readOutput);
    connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError processError) {
        if (processError != QProcess::Crashed)
            emit error(QStringLiteral("AI Inline Completion не запустился: ") + process.errorString());
    });
    connect(&process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus status) {
                const auto details = QString::fromUtf8(process.readAllStandardError()).trimmed();
                const bool expectedStop = stopRequested;
                stopRequested = false;
                if (isEnabled && !expectedStop && (status == QProcess::CrashExit || code != 0)) {
                    const auto reason = details.isEmpty()
                        ? QStringLiteral("сбой локального компонента (код %1)").arg(code)
                        : details.right(500);
                    emit error(QStringLiteral("AI Inline Completion остановлен: ") + reason);
                }
                emit changed();
            });
}
InlineCompletion::~InlineCompletion() { stop(); }
void InlineCompletion::configure(const QString &helperPath, bool enabled) {
    helper = helperPath;
    if (isEnabled == enabled) return;
    isEnabled = enabled;
    if (!isEnabled) stop();
    emit changed();
}
bool InlineCompletion::installed() const { return QFileInfo(model).size() > 500000000; }
QString InlineCompletion::status() const {
    if (downloading()) return QStringLiteral("Скачиваю модель… %1%").arg(downloadProgress);
    if (!installed()) return QStringLiteral("Модель не установлена");
    if (running()) return QStringLiteral("Модель готова");
    return QStringLiteral("Установлена · загружается только при вводе");
}
void InlineCompletion::stop() {
    idleTimer.stop();
    pendingOutput.clear();
    if (process.state() == QProcess::NotRunning) return;
    stopRequested = true;
    process.closeWriteChannel();
    process.terminate();
    if (!process.waitForFinished(700)) { process.kill(); process.waitForFinished(1000); }
    emit changed();
}
bool InlineCompletion::ensureStarted() {
    if (!isEnabled || !installed()) return false;
    if (process.state() != QProcess::NotRunning) return true;
    if (!QFileInfo::exists(helper)) { emit error(QStringLiteral("Компонент AI Inline Completion не найден.")); return false; }
    process.setProgram(helper);
    stopRequested = false;
    process.setArguments({model});
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start();
    if (!process.waitForStarted(1000)) { emit error(QStringLiteral("Не удалось запустить AI Inline Completion.")); return false; }
#ifdef Q_OS_WIN
    if (HANDLE handle = OpenProcess(PROCESS_SET_INFORMATION, FALSE, DWORD(process.processId()))) {
        SetPriorityClass(handle, BELOW_NORMAL_PRIORITY_CLASS);
        CloseHandle(handle);
    }
#elif defined(Q_OS_LINUX)
    setpriority(PRIO_PROCESS, static_cast<id_t>(process.processId()), 10);
#endif
    emit changed();
    return true;
}
void InlineCompletion::warmup() {
    if (ensureStarted()) idleTimer.start();
}
void InlineCompletion::request(int id, const QString &prefix, const QString &suffix) {
    if (!ensureStarted()) return;
    idleTimer.stop();
    const QByteArray line = QByteArray::number(id) + '\t' + prefix.toUtf8().toBase64() + '\t' +
                            suffix.toUtf8().toBase64() + '\n';
    process.write(line);
}
void InlineCompletion::readOutput() {
    pendingOutput += QString::fromLatin1(process.readAllStandardOutput());
    for (;;) {
        const int newline = pendingOutput.indexOf('\n');
        if (newline < 0) break;
        const QString line = pendingOutput.left(newline).trimmed();
        pendingOutput.remove(0, newline + 1);
        const auto parts = line.split('\t');
        if (parts.size() < 2) continue;
        bool ok = false; const int id = parts[0].toInt(&ok); if (!ok) continue;
        const auto text = parts.size() > 2 ? QString::fromUtf8(QByteArray::fromBase64(parts[2].toLatin1())) : QString();
        if (parts[1] == "C") emit completionChunk(id, text, false);
        else if (parts[1] == "D") { emit completionChunk(id, QString(), true); idleTimer.start(); }
        else { if (!text.isEmpty()) emit error(QStringLiteral("AI Inline Completion: ") + text); idleTimer.start(); }
    }
}
void InlineCompletion::install() {
    if (installed() || reply) return;
    QDir().mkpath(QFileInfo(model).absolutePath());
    downloadFile.setFileName(model + ".part");
    if (!downloadFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) { emit error(QStringLiteral("Не удалось создать файл модели.")); return; }
    downloadHash.reset(); downloadProgress = 0;
    QNetworkRequest request{QUrl(QString::fromLatin1(kModelUrl))};
    request.setRawHeader("User-Agent", "EduCode/" + QCoreApplication::applicationVersion().toUtf8());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    reply = network.get(request); emit changed();
    connect(reply, &QNetworkReply::readyRead, this, [this] { const auto data=reply->readAll(); downloadFile.write(data); downloadHash.addData(data); });
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) { const int next=total>0?int(received*100/total):0; if(next!=downloadProgress){downloadProgress=next;emit changed();} });
    connect(reply, &QNetworkReply::finished, this, [this] {
        const auto networkError=reply->error(); const auto message=reply->errorString(); const auto tail=reply->readAll(); downloadFile.write(tail); downloadHash.addData(tail); downloadFile.close(); reply->deleteLater(); reply=nullptr;
        const auto actual=downloadHash.result().toHex().toLower();
        if(networkError!=QNetworkReply::NoError||actual!=QByteArray(kSha256).toLower()) { QFile::remove(model+".part"); downloadProgress=0; emit changed(); emit error(networkError!=QNetworkReply::NoError?QStringLiteral("Модель не скачана: ")+message:QStringLiteral("Проверка модели не пройдена.")); return; }
        QFile::remove(model);
        if(!QFile::rename(model+".part",model)) {
            QFile::remove(model+".part"); downloadProgress=0; emit changed();
            emit error(QStringLiteral("Не удалось установить модель.")); return;
        }
        downloadProgress=100; emit changed(); emit installationFinished();
    });
}
void InlineCompletion::remove() {
    if (reply) { reply->abort(); return; }
    stop();
    QFile::remove(model + ".part");
    if (QFileInfo::exists(model) && !QFile::remove(model)) emit error(QStringLiteral("Не удалось удалить модель."));
    downloadProgress = 0; emit changed();
}
