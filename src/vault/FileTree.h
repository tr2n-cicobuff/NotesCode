#pragma once

#include <QTreeView>

#include "vault/Vault.h"

class QAction;
class QFileSystemModel;
class QSortFilterProxyModel;

class FileTree : public QTreeView
{
    Q_OBJECT

public:
    explicit FileTree(Vault *vault, QWidget *parent = nullptr);

    void importFilesDialog();
    void importFolderDialog();

    void importPaths(const QStringList &paths, const QString &dir);

    void newFile();
    void newFolder();

    void revealPath(const QString &path);

signals:

    void fileActivated(const QString &path);

    void message(const QString &text);

    void pathRenamed(const QString &oldPath, const QString &newPath);

    void pathAboutToBeTrashed(const QString &path);
    void pathTrashed(const QString &path);

protected:

    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

    void currentChanged(const QModelIndex &current, const QModelIndex &previous) override;

private slots:
    void onRootChanged(const QString &root);
    void onActivated(const QModelIndex &proxyIndex);
    void showContextMenu(const QPoint &pos);

    void renameCurrent();
    void deleteCurrent();

private:
    void createActions();

    QString currentPath() const;

    QString targetDir() const;

    QString dropTargetDir(const QPoint &pos) const;

    void handleResult(const Vault::Result &result, const QString &successMessage,
                      const QString &expandDir = QString());

    Vault *m_vault;
    QFileSystemModel *m_model;
    QSortFilterProxyModel *m_proxy;

    QAction *m_newFileAction = nullptr;
    QAction *m_newFolderAction = nullptr;
    QAction *m_importFilesAction = nullptr;
    QAction *m_importFolderAction = nullptr;
    QAction *m_renameAction = nullptr;
    QAction *m_deleteAction = nullptr;
};
