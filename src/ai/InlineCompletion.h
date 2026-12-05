#pragma once
#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <QTimer>

class InlineCompletion : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool installed READ installed NOTIFY changed)
    Q_PROPERTY(bool downloading READ downloading NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(int progress READ progress NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
  public:
    explicit InlineCompletion(QObject *parent = nullptr);
    ~InlineCompletion() override;
    void configure(const QString &helperPath, bool enabled);
    bool installed() const;
    bool downloading() const { return reply != nullptr; }
    bool running() const { return process.state() != QProcess::NotRunning; }
    int progress() const { return downloadProgress; }
    QString status() const;
    Q_INVOKABLE void install();
    Q_INVOKABLE void remove();
    Q_INVOKABLE void warmup();
    Q_INVOKABLE void request(int id, const QString &prefix, const QString &suffix);
  signals:
    void changed();
    void completionChunk(int id, const QString &text, bool done);
    void installationFinished();
    void error(const QString &message);
  private:
    QProcess process;
    QNetworkAccessManager network;
    QNetworkReply *reply = nullptr;
    QFile downloadFile;
    QCryptographicHash downloadHash{QCryptographicHash::Sha256};
    QTimer idleTimer;
    QString helper, model, pendingOutput;
    bool isEnabled = false;
    bool stopRequested = false;
    int downloadProgress = 0;
    void stop();
    bool ensureStarted();
    void readOutput();
};
