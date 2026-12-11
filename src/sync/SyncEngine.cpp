#include "sync/SyncEngine.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimer>

#include "vault/Vault.h"

using namespace SyncPlan;

namespace {

const char *const kStateDir = ".sync";
const char *const kStateFile = "state.json";

bool writeFile(const QString &absolutePath, const QByteArray &data, QString *error)
{
    QDir().mkpath(QFileInfo(absolutePath).absolutePath());
    QSaveFile file(absolutePath);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        *error = file.errorString();
        return false;
    }
    return true;
}

}

struct SyncEngine::Job {
    Mode mode = Mode::Pull;
    QString root;
    Config config;
    QString owner;
    QString name;
    QString branch;
    QString defaultBranch;

    bool emptyRepo = false;
    bool bootstrapped = false;
    QString headSha;
    QString treeSha;

    ShaMap local;
    ShaMap remote;
    ShaMap state;
    QStringList skippedRemote;

    QList<Item> queue;
    int index = 0;

    QList<QPair<QString, QString>> blobs;
    QStringList deletions;
    QStringList uploadPaths;

    Result result;
};

SyncEngine::SyncEngine(QObject *parent)
    : QObject(parent)
{
}

SyncEngine::~SyncEngine() = default;

bool SyncEngine::parseRepo(const QString &repo, QString *owner, QString *name)
{
    static const QRegularExpression re(QStringLiteral("^([A-Za-z0-9_.-]+)/([A-Za-z0-9_.-]+)$"));
    const QRegularExpressionMatch match = re.match(repo.trimmed());
    if (!match.hasMatch()) {
        return false;
    }
    if (owner) {
        *owner = match.captured(1);
    }
    if (name) {
        *name = match.captured(2);
    }
    return true;
}

QString SyncEngine::repoPath() const
{
    return QStringLiteral("/repos/%1/%2").arg(m_job->owner, m_job->name);
}

QString SyncEngine::absolutePath(const QString &relative) const
{
    return QDir(m_job->root).filePath(relative);
}

void SyncEngine::pull(const QString &root, const Config &config)
{
    start(Mode::Pull, root, config);
}

void SyncEngine::push(const QString &root, const Config &config)
{
    start(Mode::Push, root, config);
}

void SyncEngine::checkConnection(const Config &config)
{
    if (m_job) {
        emit connectionChecked(false, tr("A sync is running. Try again when it finishes."));
        return;
    }
    QString owner;
    QString name;
    if (!parseRepo(config.repo, &owner, &name)) {
        emit connectionChecked(false, tr("Write the repository as owner/name, for example anna/notes."));
        return;
    }
    if (config.token.trimmed().isEmpty()) {
        emit connectionChecked(false, tr("The token is empty."));
        return;
    }
    m_client.configure(config.baseUrl, config.token.trimmed());
    m_client.get(QStringLiteral("/repos/%1/%2").arg(owner, name), [this](const GitHubClient::Response &response) {
        if (!response.ok()) {
            emit connectionChecked(false, response.error);
            return;
        }
        const QJsonObject repo = response.json.object();
        const bool canPush = repo.value(QStringLiteral("permissions")).toObject().value(QStringLiteral("push")).toBool();
        const QString text = tr("Connected to %1 (%2). Default branch: %3. %4")
                                 .arg(repo.value(QStringLiteral("full_name")).toString(),
                                      repo.value(QStringLiteral("private")).toBool() ? tr("private") : tr("public"),
                                      repo.value(QStringLiteral("default_branch")).toString(),
                                      canPush ? tr("The token can write.") : tr("The token can only read: Push will not work."));
        emit connectionChecked(true, text);
    });
}

void SyncEngine::start(Mode mode, const QString &root, const Config &config)
{
    if (m_job) {
        return;
    }
    m_job = std::make_unique<Job>();
    m_job->mode = mode;
    m_job->root = root;
    m_job->config = config;
    m_job->config.token = config.token.trimmed();

    if (!parseRepo(config.repo, &m_job->owner, &m_job->name)) {
        QTimer::singleShot(0, this, [this] { fail(tr("Write the repository as owner/name, for example anna/notes.")); });
        return;
    }
    if (m_job->config.token.isEmpty()) {
        QTimer::singleShot(0, this, [this] { fail(tr("The token is empty. Open Sync > GitHub settings.")); });
        return;
    }
    if (!QFileInfo(root).isDir()) {
        QTimer::singleShot(0, this, [this] { fail(tr("The vault folder does not exist.")); });
        return;
    }
    m_client.configure(config.baseUrl, m_job->config.token);
    loadState();
    fetchRemote();
}

void SyncEngine::fail(const QString &error)
{
    if (!m_job) {
        return;
    }
    m_job->result.ok = false;
    m_job->result.error = error;
    finish();
}

void SyncEngine::finish()
{
    const Result result = m_job->result;
    m_job.reset();
    emit finished(result);
}

void SyncEngine::loadState()
{
    m_job->state.clear();
    QFile file(QDir(m_job->root).filePath(QString::fromLatin1(kStateDir) + QLatin1Char('/') + QString::fromLatin1(kStateFile)));
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();

    if (object.value(QStringLiteral("repo")).toString().compare(m_job->config.repo.trimmed(), Qt::CaseInsensitive) != 0) {
        return;
    }
    m_job->state.clear();
    const QJsonObject files = object.value(QStringLiteral("files")).toObject();
    for (auto it = files.begin(); it != files.end(); ++it) {
        m_job->state.insert(it.key(), it.value().toString());
    }

    m_job->branch = object.value(QStringLiteral("branch")).toString();
}

void SyncEngine::saveState()
{
    QJsonObject files;
    for (auto it = m_job->state.cbegin(); it != m_job->state.cend(); ++it) {
        files.insert(it.key(), it.value());
    }
    QJsonObject object;
    object.insert(QStringLiteral("repo"), m_job->config.repo.trimmed());
    object.insert(QStringLiteral("branch"), m_job->branch);
    object.insert(QStringLiteral("files"), files);

    QString error;
    const QString path = absolutePath(QString::fromLatin1(kStateDir) + QLatin1Char('/') + QString::fromLatin1(kStateFile));
    if (!writeFile(path, QJsonDocument(object).toJson(QJsonDocument::Indented), &error)) {
        m_job->result.failed << tr("sync state: %1").arg(error);
    }
}

void SyncEngine::fetchRemote()
{
    emit progress(tr("Connecting to GitHub..."));
    m_client.get(repoPath(), [this](const GitHubClient::Response &response) {
        if (!response.ok()) {
            fail(response.error);
            return;
        }
        const QJsonObject repo = response.json.object();
        m_job->defaultBranch = repo.value(QStringLiteral("default_branch")).toString(QStringLiteral("main"));
        const QString wanted = m_job->config.branch.trimmed();
        const QString previous = m_job->branch;
        m_job->branch = wanted.isEmpty() ? m_job->defaultBranch : wanted;

        if (!previous.isEmpty() && previous != m_job->branch) {
            m_job->state.clear();
        }
        if (m_job->mode == Mode::Push
            && !repo.value(QStringLiteral("permissions")).toObject().value(QStringLiteral("push")).toBool()) {
            fail(tr("The token can read this repository but cannot write to it."));
            return;
        }
        fetchRef();
    });
}

void SyncEngine::fetchRef()
{
    m_client.get(repoPath() + QStringLiteral("/git/ref/heads/") + GitHubClient::encodePath(m_job->branch),
                 [this](const GitHubClient::Response &response) {
                     if (response.status == 409) {

                         m_job->emptyRepo = true;
                         m_job->headSha.clear();
                         m_job->treeSha.clear();
                         m_job->remote.clear();
                         afterRemote();
                         return;
                     }
                     if (response.status == 404) {
                         fail(tr("Branch \"%1\" was not found in the repository.").arg(m_job->branch));
                         return;
                     }
                     if (!response.ok()) {
                         fail(response.error);
                         return;
                     }
                     m_job->emptyRepo = false;
                     m_job->headSha = response.json.object().value(QStringLiteral("object")).toObject()
                                          .value(QStringLiteral("sha")).toString();
                     fetchCommit();
                 });
}

void SyncEngine::fetchCommit()
{
    m_client.get(repoPath() + QStringLiteral("/git/commits/") + m_job->headSha, [this](const GitHubClient::Response &response) {
        if (!response.ok()) {
            fail(response.error);
            return;
        }
        m_job->treeSha = response.json.object().value(QStringLiteral("tree")).toObject().value(QStringLiteral("sha")).toString();
        fetchTree();
    });
}

void SyncEngine::fetchTree()
{
    emit progress(tr("Reading the file list..."));
    m_client.get(repoPath() + QStringLiteral("/git/trees/") + m_job->treeSha + QStringLiteral("?recursive=1"),
                 [this](const GitHubClient::Response &response) {
                     if (!response.ok()) {
                         fail(response.error);
                         return;
                     }
                     const QJsonObject tree = response.json.object();
                     if (tree.value(QStringLiteral("truncated")).toBool()) {
                         fail(tr("The repository has too many files for this version of NotesCode."));
                         return;
                     }
                     m_job->remote.clear();
                     m_job->skippedRemote.clear();
                     const QJsonArray entries = tree.value(QStringLiteral("tree")).toArray();
                     for (const QJsonValue &value : entries) {
                         const QJsonObject entry = value.toObject();
                         if (entry.value(QStringLiteral("type")).toString() != QLatin1String("blob")) {
                             continue;
                         }
                         const QString path = entry.value(QStringLiteral("path")).toString();
                         if (!isSyncablePath(path)) {
                             continue;
                         }
                         if (entry.value(QStringLiteral("size")).toVariant().toLongLong() > kMaxFileSize) {
                             m_job->skippedRemote << path;
                             continue;
                         }
                         m_job->remote.insert(path, entry.value(QStringLiteral("sha")).toString());
                     }
                     afterRemote();
                 });
}

void SyncEngine::afterRemote()
{
    emit progress(tr("Comparing files..."));
    QStringList skippedLocal;
    m_job->local = scanLocal(m_job->root, &skippedLocal);
    m_job->result.skipped = skippedLocal + m_job->skippedRemote;

    const QList<Item> items = SyncPlan::make(m_job->local, m_job->remote, m_job->state);

    m_job->queue.clear();
    m_job->index = 0;
    for (const Item &item : items) {
        if (item.action == Action::Record) {
            m_job->state.insert(item.path, m_job->remote.value(item.path));
        } else if (item.action == Action::Forget) {
            m_job->state.remove(item.path);
        } else {
            m_job->queue.append(item);
        }
    }

    if (m_job->mode == Mode::Pull) {
        runPull();
    } else {
        runPush();
    }
}

void SyncEngine::runPull()
{
    processPull();
}

void SyncEngine::processPull()
{

    while (m_job->index < m_job->queue.size()) {
        const Item item = m_job->queue.at(m_job->index++);
        switch (item.action) {
        case Action::DeleteLocal: {
            const QString absolute = absolutePath(item.path);
            emit progress(tr("Removing %1").arg(item.path));
            const bool removed = m_trasher ? m_trasher(absolute) : QFile::remove(absolute);
            if (removed) {

                Vault::removeEmptyParents(absolute, m_job->root);
                m_job->state.remove(item.path);
                m_job->result.deletedLocal << item.path;
                m_job->result.changedPaths << absolute;
            } else {
                m_job->result.failed << tr("%1: could not remove the file").arg(item.path);
            }
            break;
        }
        case Action::Download:
        case Action::Conflict:
            downloadBlob(item);
            return;
        default:
            break;
        }
    }

    saveState();
    m_job->result.ok = true;
    finish();
}

void SyncEngine::downloadBlob(const SyncPlan::Item &item)
{
    const QString sha = m_job->remote.value(item.path);
    emit progress(tr("Downloading %1").arg(item.path));
    m_client.get(repoPath() + QStringLiteral("/git/blobs/") + sha, [this, item, sha](const GitHubClient::Response &response) {
        if (!response.ok()) {
            m_job->result.failed << tr("%1: %2").arg(item.path, response.error);
            processPull();
            return;
        }

        const QByteArray data = QByteArray::fromBase64(response.json.object().value(QStringLiteral("content")).toString().toLatin1());
        if (gitBlobSha(data) != sha) {
            m_job->result.failed << tr("%1: the downloaded data is damaged").arg(item.path);
            processPull();
            return;
        }

        QString targetRelative = item.path;
        if (item.action == Action::Conflict) {

            int number = 1;
            targetRelative = conflictName(item.path, number);
            while (QFileInfo::exists(absolutePath(targetRelative))) {
                targetRelative = conflictName(item.path, ++number);
            }
        }

        QString error;
        if (!writeFile(absolutePath(targetRelative), data, &error)) {
            m_job->result.failed << tr("%1: %2").arg(item.path, error);
            processPull();
            return;
        }
        m_job->result.changedPaths << absolutePath(targetRelative);
        m_job->state.insert(item.path, sha);
        if (item.action == Action::Conflict) {
            m_job->result.conflicts << tr("%1 (GitHub version saved as %2)").arg(item.path, targetRelative);
        } else {
            m_job->result.downloaded << item.path;
        }
        processPull();
    });
}

void SyncEngine::runPush()
{
    m_job->blobs.clear();
    m_job->deletions.clear();
    m_job->uploadPaths.clear();
    m_job->index = 0;

    for (const Item &item : std::as_const(m_job->queue)) {
        if (item.action == Action::Upload) {
            m_job->uploadPaths << item.path;
        } else if (item.action == Action::DeleteRemote) {
            m_job->deletions << item.path;
        } else if (item.action == Action::Conflict) {

            m_job->result.conflicts << item.path;
        }

    }

    if (m_job->uploadPaths.isEmpty() && m_job->deletions.isEmpty()) {
        saveState();
        m_job->result.ok = true;
        finish();
        return;
    }

    if (m_job->emptyRepo) {
        bootstrapEmptyRepo();
        return;
    }
    uploadNextBlob();
}

void SyncEngine::bootstrapEmptyRepo()
{

    if (m_job->bootstrapped || m_job->uploadPaths.isEmpty()) {
        fail(tr("The repository is empty and the first file could not be uploaded."));
        return;
    }
    const QString path = m_job->uploadPaths.takeFirst();
    QFile file(absolutePath(path));
    if (!file.open(QIODevice::ReadOnly)) {
        fail(tr("Could not read %1: %2").arg(path, file.errorString()));
        return;
    }
    emit progress(tr("Creating the first commit with %1").arg(path));

    QJsonObject body;
    body.insert(QStringLiteral("message"), QStringLiteral("Sync from NotesCode"));
    body.insert(QStringLiteral("content"), QString::fromLatin1(file.readAll().toBase64()));
    if (m_job->branch != m_job->defaultBranch) {
        body.insert(QStringLiteral("branch"), m_job->branch);
    }
    m_client.put(repoPath() + QStringLiteral("/contents/") + GitHubClient::encodePath(path), body,
                 [this, path](const GitHubClient::Response &response) {
                     if (!response.ok()) {
                         fail(response.error);
                         return;
                     }
                     const QString sha = response.json.object().value(QStringLiteral("content")).toObject()
                                             .value(QStringLiteral("sha")).toString();
                     m_job->state.insert(path, sha);
                     m_job->result.uploaded << path;
                     m_job->bootstrapped = true;
                     saveState();

                     if (m_job->uploadPaths.isEmpty() && m_job->deletions.isEmpty()) {
                         m_job->result.ok = true;
                         finish();
                         return;
                     }
                     fetchRemote();
                 });
}

void SyncEngine::uploadNextBlob()
{
    if (m_job->index >= m_job->uploadPaths.size()) {
        createTreeAndCommit();
        return;
    }
    const QString path = m_job->uploadPaths.at(m_job->index++);
    QFile file(absolutePath(path));
    if (!file.open(QIODevice::ReadOnly)) {
        m_job->result.failed << tr("%1: %2").arg(path, file.errorString());
        uploadNextBlob();
        return;
    }
    emit progress(tr("Uploading %1").arg(path));

    QJsonObject body;
    body.insert(QStringLiteral("content"), QString::fromLatin1(file.readAll().toBase64()));
    body.insert(QStringLiteral("encoding"), QStringLiteral("base64"));
    m_client.post(repoPath() + QStringLiteral("/git/blobs"), body, [this, path](const GitHubClient::Response &response) {
        if (!response.ok()) {
            m_job->result.failed << tr("%1: %2").arg(path, response.error);
        } else {
            m_job->blobs.append({path, response.json.object().value(QStringLiteral("sha")).toString()});
        }
        uploadNextBlob();
    });
}

void SyncEngine::createTreeAndCommit()
{
    if (m_job->blobs.isEmpty() && m_job->deletions.isEmpty()) {
        saveState();
        m_job->result.ok = false;
        m_job->result.error = tr("Nothing could be uploaded.");
        finish();
        return;
    }
    emit progress(tr("Creating the commit..."));

    QJsonArray entries;
    for (const auto &blob : std::as_const(m_job->blobs)) {
        QJsonObject entry;
        entry.insert(QStringLiteral("path"), blob.first);
        entry.insert(QStringLiteral("mode"), QStringLiteral("100644"));
        entry.insert(QStringLiteral("type"), QStringLiteral("blob"));
        entry.insert(QStringLiteral("sha"), blob.second);
        entries.append(entry);
    }
    for (const QString &path : std::as_const(m_job->deletions)) {
        QJsonObject entry;
        entry.insert(QStringLiteral("path"), path);
        entry.insert(QStringLiteral("mode"), QStringLiteral("100644"));
        entry.insert(QStringLiteral("type"), QStringLiteral("blob"));
        entry.insert(QStringLiteral("sha"), QJsonValue::Null);
        entries.append(entry);
    }

    QJsonObject treeBody;
    treeBody.insert(QStringLiteral("base_tree"), m_job->treeSha);
    treeBody.insert(QStringLiteral("tree"), entries);
    m_client.post(repoPath() + QStringLiteral("/git/trees"), treeBody, [this](const GitHubClient::Response &treeResponse) {
        if (!treeResponse.ok()) {
            fail(treeResponse.error);
            return;
        }
        QJsonObject commitBody;
        commitBody.insert(QStringLiteral("message"), tr("Sync from NotesCode"));
        commitBody.insert(QStringLiteral("tree"), treeResponse.json.object().value(QStringLiteral("sha")).toString());
        commitBody.insert(QStringLiteral("parents"), QJsonArray{m_job->headSha});
        m_client.post(repoPath() + QStringLiteral("/git/commits"), commitBody, [this](const GitHubClient::Response &commitResponse) {
            if (!commitResponse.ok()) {
                fail(commitResponse.error);
                return;
            }
            QJsonObject refBody;
            refBody.insert(QStringLiteral("sha"), commitResponse.json.object().value(QStringLiteral("sha")).toString());
            refBody.insert(QStringLiteral("force"), false);
            m_client.patch(repoPath() + QStringLiteral("/git/refs/heads/") + GitHubClient::encodePath(m_job->branch), refBody,
                           [this](const GitHubClient::Response &refResponse) {
                               if (!refResponse.ok()) {
                                   if (refResponse.status == 422) {
                                       fail(tr("GitHub changed while sending. Run Pull and try Push again."));
                                   } else {
                                       fail(refResponse.error);
                                   }
                                   return;
                               }
                               for (const auto &blob : std::as_const(m_job->blobs)) {
                                   m_job->state.insert(blob.first, blob.second);
                                   m_job->result.uploaded << blob.first;
                               }
                               for (const QString &path : std::as_const(m_job->deletions)) {
                                   m_job->state.remove(path);
                                   m_job->result.deletedRemote << path;
                               }
                               saveState();
                               m_job->result.ok = true;
                               finish();
                           });
        });
    });
}
