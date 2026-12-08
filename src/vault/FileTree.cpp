#include "FileTree.h"

#include <QAction>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QMimeData>
#include <QUrl>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QInputDialog>
#include <QKeySequence>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QSortFilterProxyModel>
#include <QStringList>

#include "app/Platform.h"

namespace {

class VaultFilterProxy : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override
    {
        const auto *fs = qobject_cast<QFileSystemModel *>(sourceModel());
        if (!fs) {
            return true;
        }

        static const QStringList hidden = {".trash", ".git", ".sync", ".obsidian"};
        const QString name = fs->fileName(fs->index(sourceRow, 0, sourceParent));
        return !hidden.contains(name);
    }

    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override
    {
        const auto *fs = qobject_cast<QFileSystemModel *>(sourceModel());
        if (!fs) {
            return QSortFilterProxyModel::lessThan(left, right);
        }
        const bool leftIsDir = fs->isDir(left);
        const bool rightIsDir = fs->isDir(right);
        if (leftIsDir != rightIsDir) {
            return leftIsDir;
        }
        return QString::localeAwareCompare(fs->fileName(left), fs->fileName(right)) < 0;
    }
};

}

FileTree::FileTree(Vault *vault, QWidget *parent)
    : QTreeView(parent)
    , m_vault(vault)
{

    createActions();

    m_model = new QFileSystemModel(this);

    m_model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
    m_model->setReadOnly(true);

    m_proxy = new VaultFilterProxy(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->setDynamicSortFilter(true);
    setModel(m_proxy);
    setAcceptDrops(true);
    m_proxy->sort(0, Qt::AscendingOrder);

    for (int column = 1; column < m_model->columnCount(); ++column) {
        hideColumn(column);
    }
    setHeaderHidden(true);
    setFrameShape(QFrame::NoFrame);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setUniformRowHeights(true);
    setIndentation(16);

    setContextMenuPolicy(Qt::CustomContextMenu);

    connect(m_vault, &Vault::rootChanged, this, &FileTree::onRootChanged);
    if (Platform::compactLayout()) {

        setExpandsOnDoubleClick(false);
        connect(this, &QTreeView::clicked, this, [this](const QModelIndex &index) {
            if (m_model->isDir(m_proxy->mapToSource(index))) {
                setExpanded(index, !isExpanded(index));
            } else {
                onActivated(index);
            }
        });
    } else {

        connect(this, &QTreeView::activated, this, &FileTree::onActivated);
    }
    connect(this, &QWidget::customContextMenuRequested, this, &FileTree::showContextMenu);

    onRootChanged(m_vault->root());
}

void FileTree::createActions()
{

    m_newFileAction = new QAction(tr("New file…"), this);
    connect(m_newFileAction, &QAction::triggered, this, &FileTree::newFile);

    m_newFolderAction = new QAction(tr("New folder…"), this);
    connect(m_newFolderAction, &QAction::triggered, this, &FileTree::newFolder);

    m_importFilesAction = new QAction(tr("Import files…"), this);
    connect(m_importFilesAction, &QAction::triggered, this, &FileTree::importFilesDialog);

    m_importFolderAction = new QAction(tr("Import folder…"), this);
    connect(m_importFolderAction, &QAction::triggered, this, &FileTree::importFolderDialog);

    m_renameAction = new QAction(tr("Rename…"), this);
    m_renameAction->setShortcut(Qt::Key_F2);
    connect(m_renameAction, &QAction::triggered, this, &FileTree::renameCurrent);

    m_deleteAction = new QAction(tr("Delete"), this);
    m_deleteAction->setShortcut(QKeySequence::Delete);
    connect(m_deleteAction, &QAction::triggered, this, &FileTree::deleteCurrent);

    for (QAction *action : {m_renameAction, m_deleteAction}) {
        action->setShortcutContext(Qt::WidgetShortcut);
        action->setEnabled(false);
        addAction(action);
    }
}

void FileTree::currentChanged(const QModelIndex &current, const QModelIndex &previous)
{
    QTreeView::currentChanged(current, previous);

    const bool hasItem = current.isValid();
    m_renameAction->setEnabled(hasItem);
    m_deleteAction->setEnabled(hasItem);
}

void FileTree::onRootChanged(const QString &root)
{
    if (root.isEmpty() || !m_vault->isValid()) {

        setRootIndex(QModelIndex());
        return;
    }

    const QModelIndex sourceRoot = m_model->setRootPath(root);
    setRootIndex(m_proxy->mapFromSource(sourceRoot));
}

void FileTree::onActivated(const QModelIndex &proxyIndex)
{
    const QModelIndex sourceIndex = m_proxy->mapToSource(proxyIndex);
    if (m_model->isDir(sourceIndex)) {
        return;
    }
    emit fileActivated(m_model->filePath(sourceIndex));
}

void FileTree::revealPath(const QString &path)
{
    if (path.isEmpty() || !m_vault->isValid()) {
        return;
    }

    const QModelIndex index = m_proxy->mapFromSource(m_model->index(path));
    if (!index.isValid()) {
        return;
    }

    for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent()) {
        expand(parent);
    }
    setCurrentIndex(index);
    scrollTo(index);
}

QString FileTree::currentPath() const
{
    const QModelIndex current = currentIndex();
    if (!current.isValid()) {
        return QString();
    }
    return m_model->filePath(m_proxy->mapToSource(current));
}

QString FileTree::targetDir() const
{
    const QString path = currentPath();
    if (path.isEmpty()) {
        return m_vault->root();
    }
    const QFileInfo info(path);
    return info.isDir() ? path : info.absolutePath();
}

void FileTree::showContextMenu(const QPoint &pos)
{

    const QModelIndex index = indexAt(pos);
    if (index.isValid()) {
        setCurrentIndex(index);
    } else {
        clearSelection();
        setCurrentIndex(QModelIndex());
    }

    QMenu menu(this);
    menu.addAction(m_newFileAction);
    menu.addAction(m_newFolderAction);
    menu.addSeparator();
    menu.addAction(m_importFilesAction);
    menu.addAction(m_importFolderAction);
    menu.addSeparator();
    menu.addAction(m_renameAction);
    menu.addAction(m_deleteAction);

    menu.exec(viewport()->mapToGlobal(pos));
}

void FileTree::handleResult(const Vault::Result &result, const QString &successMessage,
                            const QString &expandDir)
{
    if (!result.ok) {
        QMessageBox::warning(this, tr("Error"), result.error);
        return;
    }

    if (!expandDir.isEmpty()) {
        const QModelIndex dirIndex = m_proxy->mapFromSource(m_model->index(expandDir));
        if (dirIndex.isValid()) {
            expand(dirIndex);
        }
    }
    emit message(successMessage);
}

void FileTree::newFile()
{
    bool accepted = false;
    const QString name = QInputDialog::getText(this, tr("New file"),
                                               tr("Name (for example main.py, Main.java, main.cpp).\n"
                                                  "Without an extension a Markdown note (.md) is created:"),
                                               QLineEdit::Normal, QString(), &accepted);
    if (!accepted) {
        return;
    }

    const QString dir = targetDir();
    const Vault::Result result = m_vault->createNote(dir, name);
    handleResult(result, tr("Created %1").arg(QFileInfo(result.path).fileName()), dir);

    if (result.ok) {
        emit fileActivated(result.path);
    }
}

void FileTree::newFolder()
{
    bool accepted = false;
    const QString name = QInputDialog::getText(this, tr("New folder"), tr("Name:"),
                                               QLineEdit::Normal, QString(), &accepted);
    if (!accepted) {
        return;
    }

    const QString dir = targetDir();
    const Vault::Result result = m_vault->createFolder(dir, name);
    handleResult(result, tr("Created folder %1").arg(QFileInfo(result.path).fileName()), dir);
}

void FileTree::renameCurrent()
{
    const QString path = currentPath();
    if (path.isEmpty()) {
        return;
    }

    const QString oldName = QFileInfo(path).fileName();
    bool accepted = false;
    const QString newName = QInputDialog::getText(this, tr("Rename"), tr("New name:"),
                                                  QLineEdit::Normal, oldName, &accepted);
    if (!accepted || newName.trimmed() == oldName) {
        return;
    }

    const Vault::Result result = m_vault->rename(path, newName);
    handleResult(result, tr("Renamed to %1").arg(QFileInfo(result.path).fileName()));

    if (result.ok && result.path != path) {
        emit pathRenamed(path, result.path);
    }
}

void FileTree::deleteCurrent()
{
    const QString path = currentPath();
    if (path.isEmpty()) {
        return;
    }

    const QString name = QFileInfo(path).fileName();

    emit pathAboutToBeTrashed(path);
    const Vault::Result result = m_vault->moveToTrash(path);
    handleResult(result, tr("Moved \"%1\" to the trash").arg(name));

    if (result.ok) {
        emit pathTrashed(path);
    }
}

void FileTree::importFilesDialog()
{
    if (!m_vault->isValid()) {
        return;
    }
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("Import files"));
    importPaths(files, targetDir());
}

void FileTree::importFolderDialog()
{
    if (!m_vault->isValid()) {
        return;
    }
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Import folder"));
    if (!folder.isEmpty()) {
        importPaths({folder}, targetDir());
    }
}

void FileTree::importPaths(const QStringList &paths, const QString &dir)
{
    if (paths.isEmpty() || !m_vault->isValid()) {
        return;
    }

    int imported = 0;
    QStringList errors;
    QString lastPath;
    for (const QString &path : paths) {
        const Vault::Result result = m_vault->importPath(path, dir);
        if (result.ok) {
            ++imported;
            lastPath = result.path;
        } else {
            errors << result.error;
        }
    }

    if (imported > 0) {
        const QModelIndex dirIndex = m_proxy->mapFromSource(m_model->index(dir));
        if (dirIndex.isValid()) {
            expand(dirIndex);
        }
        emit message(imported == 1 ? tr("Imported %1").arg(QFileInfo(lastPath).fileName())
                                   : tr("Imported %1 items").arg(imported));
    }
    if (!errors.isEmpty()) {
        QMessageBox::warning(this, tr("Error"), errors.join(QLatin1Char('\n')));
    }
}

QString FileTree::dropTargetDir(const QPoint &pos) const
{
    const QModelIndex index = indexAt(pos);
    if (!index.isValid()) {
        return m_vault->root();
    }
    const QFileInfo info(m_model->filePath(m_proxy->mapToSource(index)));
    return info.isDir() ? info.absoluteFilePath() : info.absolutePath();
}

void FileTree::dragEnterEvent(QDragEnterEvent *event)
{

    if (m_vault->isValid() && event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void FileTree::dragMoveEvent(QDragMoveEvent *event)
{

    if (m_vault->isValid() && event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void FileTree::dropEvent(QDropEvent *event)
{
    if (!m_vault->isValid() || !event->mimeData()->hasUrls()) {
        return;
    }
    QStringList paths;
    for (const QUrl &url : event->mimeData()->urls()) {
        if (url.isLocalFile()) {
            paths << url.toLocalFile();
        }
    }
    event->acceptProposedAction();
    importPaths(paths, dropTargetDir(event->position().toPoint()));
}
