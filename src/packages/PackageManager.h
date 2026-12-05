#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantList>
#include <QHash>
class PackageManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    Q_PROPERTY(QVariantList installedItems READ installedItems NOTIFY changed)
    Q_PROPERTY(QVariantMap details READ details NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool searching READ searching NOTIFY changed)
    Q_PROPERTY(bool indexing READ indexing NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
  public:
    explicit PackageManager(QObject *parent = nullptr);
    ~PackageManager() override;
    QVariantList items() const {
        return packageItems;
    }
    QVariantList installedItems() const { return installed; }
    QVariantMap details() const {
        return packageDetails;
    }
    bool busy() const {
        return process.state() != QProcess::NotRunning;
    }
    bool searching() const { return searchActive; }
    bool indexing() const { return catalogProcess.state() != QProcess::NotRunning; }
    QString status() const {
        return currentStatus;
    }
    void configure(const QString &python, const QString &helper);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void warmCatalog();
    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void select(const QString &name);
    Q_INVOKABLE void install(const QString &name, const QString &version);
    Q_INVOKABLE void installRequirements(const QString &path);
    Q_INVOKABLE void update(const QString &name);
    Q_INVOKABLE void remove(const QString &name);
  signals:
    void changed();
    void error(const QString &message);
    void packagesChanged();

  private:
    QString python, helper, operation, operationArgument, selected, currentStatus;
    QVariantList packageItems, installed;
    QVariantMap packageDetails;
    QHash<QString, QPair<qint64, QVariantMap>> detailCache;
    QProcess process, catalogProcess, searchProcess;
    QByteArray searchBuffer;
    bool searchActive = false;
    void readSearch();
    QTimer searchTimer;
    QString pendingQuery;
    QString queuedAction, queuedArgument;
    void start(const QString &action, const QString &argument = QString());
    void continuePendingSearch();
};
