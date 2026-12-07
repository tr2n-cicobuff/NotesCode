#pragma once

#include <QObject>
#include <QStringList>

#include <functional>
#include <memory>

#include "sync/GitHubClient.h"
#include "sync/SyncPlan.h"

class SyncEngine : public QObject
{
    Q_OBJECT

public:
    struct Config {
        QString baseUrl = QStringLiteral("https://api.github.com");
        QString token;
        QString repo;
        QString branch;
    };

    struct Result {
        bool ok = false;
        QString error;
        QStringList downloaded;
        QStringList uploaded;
        QStringList deletedLocal;
        QStringList deletedRemote;
        QStringList conflicts;
        QStringList failed;
        QStringList skipped;
        QStringList changedPaths;
    };

    using Trasher = std::function<bool(const QString &absolutePath)>;

    explicit SyncEngine(QObject *parent = nullptr);
    ~SyncEngine() override;

    void setTrasher(Trasher trasher) { m_trasher = std::move(trasher); }
    bool isBusy() const { return m_job != nullptr; }

    void pull(const QString &root, const Config &config);
    void push(const QString &root, const Config &config);

    void checkConnection(const Config &config);

    static bool parseRepo(const QString &repo, QString *owner = nullptr, QString *name = nullptr);

signals:
    void progress(const QString &text);
    void finished(const SyncEngine::Result &result);
    void connectionChecked(bool ok, const QString &text);

private:
    enum class Mode { Pull, Push };
    struct Job;

    void start(Mode mode, const QString &root, const Config &config);
    void fail(const QString &error);
    void finish();

    void fetchRemote();
    void fetchRef();
    void fetchCommit();
    void fetchTree();
    void afterRemote();

    void runPull();
    void processPull();
    void downloadBlob(const SyncPlan::Item &item);

    void runPush();
    void bootstrapEmptyRepo();
    void uploadNextBlob();
    void createTreeAndCommit();

    QString repoPath() const;
    QString absolutePath(const QString &relative) const;
    void loadState();
    void saveState();

    GitHubClient m_client;
    Trasher m_trasher;
    std::unique_ptr<Job> m_job;
};
