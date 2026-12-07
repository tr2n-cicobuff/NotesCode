#include "EditorTabs.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QTabBar>
#include <QTextDocument>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include "editor/TextEditor.h"
#include "vault/Vault.h"

namespace {

bool samePath(const QString &a, const QString &b)
{
    return a.compare(b, Vault::pathCase()) == 0;
}

bool isInside(const QString &path, const QString &folder)
{
    return path.startsWith(folder + QLatin1Char('/'), Vault::pathCase());
}

}

EditorTabs::EditorTabs(QWidget *parent)
    : QTabWidget(parent)
{

    tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tabBar(), &QWidget::customContextMenuRequested, this, &EditorTabs::showTabMenu);
}

void EditorTabs::showTabMenu(const QPoint &position)
{
    const int index = tabBar()->tabAt(position);
    if (index < 0 || widget(index) == m_welcomePage) {
        return;
    }
    QWidget *page = widget(index);
    QMenu menu(this);
    QAction *move = menu.addAction(tr("Move to other pane"));
    if (menu.exec(tabBar()->mapToGlobal(position)) == move) {
        emit moveToOtherPaneRequested(page);
    }
}

int EditorTabs::fileCount() const
{
    return count() - (m_welcomePage && indexOf(m_welcomePage) >= 0 ? 1 : 0);
}

QList<QWidget *> EditorTabs::filePages() const
{
    QList<QWidget *> pages;
    for (int i = 0; i < count(); ++i) {
        if (widget(i) != m_welcomePage) {
            pages.append(widget(i));
        }
    }
    return pages;
}

QList<TextEditor *> EditorTabs::editors() const
{
    QList<TextEditor *> result;
    for (QWidget *page : filePages()) {
        if (auto *editor = qobject_cast<TextEditor *>(page)) {
            result.append(editor);
        }
    }
    return result;
}

void EditorTabs::tabInserted(int index)
{
    QTabWidget::tabInserted(index);
    syncPlaceholder();
}

void EditorTabs::tabRemoved(int index)
{
    QTabWidget::tabRemoved(index);
    syncPlaceholder();
}

void EditorTabs::syncPlaceholder()
{
    if (m_alwaysVisible || !m_welcomePage || m_syncing) {
        return;
    }
    m_syncing = true;
    const bool shown = indexOf(m_welcomePage) >= 0;
    if (!shown && count() == 0) {
        insertTab(0, m_welcomePage, m_welcomePage->windowTitle());
    } else if (shown && count() > 1) {
        removeTab(indexOf(m_welcomePage));
        m_welcomePage->hide();
    }
    m_syncing = false;
}

QWidget *EditorTabs::takePage(int index)
{
    QWidget *page = widget(index);
    if (!page || page == m_welcomePage) {
        return nullptr;
    }

    disconnect(page, nullptr, this, nullptr);
    if (auto *editor = qobject_cast<TextEditor *>(page)) {
        disconnect(editor->document(), nullptr, this, nullptr);
    }
    removeTab(index);
    return page;
}

void EditorTabs::adoptPage(QWidget *page)
{
    if (auto *editor = qobject_cast<TextEditor *>(page)) {
        connectEditor(editor);
    }
    addTab(page, QString());
    const int index = indexOf(page);
    applyPath(index, pathOfTab(index));
    addCloseButton(page);
    setCurrentIndex(index);
    page->setFocus();
}

void EditorTabs::connectEditor(TextEditor *editor)
{

    connect(editor, &TextEditor::saveFailed, this, [this](const QString &failedPath, const QString &error) {
        emit message(tr("Could not save %1: %2").arg(QDir::toNativeSeparators(failedPath), error));
    });

    connect(editor->document(), &QTextDocument::modificationChanged, this, [this, editor] {
        const int index = indexOf(editor);
        if (index >= 0) {
            updateTabText(index);
        }
    });
}

void EditorTabs::setWelcomePage(QWidget *page, const QString &title, bool alwaysVisible)
{

    m_welcomePage = page;
    m_alwaysVisible = alwaysVisible;
    page->setWindowTitle(title);
    insertTab(0, page, title);
}

void EditorTabs::addCloseButton(QWidget *page)
{
    auto *button = new QToolButton;
    button->setObjectName(QStringLiteral("tabCloseButton"));
    button->setText(QStringLiteral("×"));
    button->setToolTip(tr("Close"));
    button->setAutoRaise(true);
    connect(button, &QToolButton::clicked, this, [this, page] {

        const int index = indexOf(page);
        if (index >= 0) {
            closeTab(index);
        }
    });
    tabBar()->setTabButton(indexOf(page), QTabBar::RightSide, button);
}

QString EditorTabs::pathOfTab(int index) const
{
    QWidget *page = widget(index);
    if (auto *editor = qobject_cast<TextEditor *>(page)) {
        return editor->filePath();
    }

    return page->property("path").toString();
}

int EditorTabs::indexOfPath(const QString &path) const
{
    for (int i = 0; i < count(); ++i) {
        const QString tabPath = pathOfTab(i);
        if (!tabPath.isEmpty() && samePath(tabPath, path)) {
            return i;
        }
    }
    return -1;
}

void EditorTabs::openFile(const QString &path)
{
    const int existing = indexOfPath(path);
    if (existing >= 0) {
        setCurrentIndex(existing);
        widget(existing)->setFocus();
        return;
    }

    auto *editor = new TextEditor;
    const TextEditor::LoadResult result = editor->load(path);

    if (result == TextEditor::LoadResult::Ok) {
        connectEditor(editor);

        addTab(editor, QString());
        const int index = indexOf(editor);
        applyPath(index, path);
        addCloseButton(editor);
        setCurrentIndex(index);
        editor->setFocus();
        return;
    }

    QString description;
    switch (result) {
    case TextEditor::LoadResult::Binary:
        description = tr("This is not a text file, so it cannot be shown here.");
        break;
    case TextEditor::LoadResult::NotUtf8:
        description = tr("This file is not UTF-8 text (it may use an old encoding). "
                         "Opening it here could damage it.");
        break;
    case TextEditor::LoadResult::TooLarge:
        description = tr("This file is larger than %1 MB, which is too large to edit here.")
                          .arg(TextEditor::maxFileSize / (1024 * 1024));
        break;
    default:
        description = tr("Could not read the file: %1").arg(editor->errorString());
        break;
    }
    delete editor;

    QWidget *page = createFallbackPage(path, description);
    addTab(page, QString());
    const int index = indexOf(page);
    applyPath(index, path);
    addCloseButton(page);
    setCurrentIndex(index);
}

QWidget *EditorTabs::createFallbackPage(const QString &path, const QString &description)
{
    auto *page = new QWidget;

    auto *label = new QLabel(tr("<h3>%1</h3><p>%2</p>")
                                 .arg(QFileInfo(path).fileName().toHtmlEscaped(), description.toHtmlEscaped()),
                             page);
    label->setAlignment(Qt::AlignCenter);
    label->setWordWrap(true);

    auto *button = new QPushButton(tr("Open with default app"), page);

    connect(button, &QPushButton::clicked, this, [this, path] {
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
            emit message(tr("No application could open %1.").arg(QDir::toNativeSeparators(path)));
        }
    });

    auto *layout = new QVBoxLayout(page);
    layout->addStretch();
    layout->addWidget(label);
    layout->addWidget(button, 0, Qt::AlignHCenter);
    layout->addStretch();
    return page;
}

void EditorTabs::applyPath(int index, const QString &path)
{
    QWidget *page = widget(index);
    if (auto *editor = qobject_cast<TextEditor *>(page)) {
        editor->setFilePath(path);
    } else {
        page->setProperty("path", path);
    }
    setTabToolTip(index, QDir::toNativeSeparators(path));
    updateTabText(index);
}

void EditorTabs::updateTabText(int index)
{
    QString name = QFileInfo(pathOfTab(index)).fileName();
    name.replace(QLatin1Char('&'), QLatin1String("&&"));

    const auto *editor = qobject_cast<TextEditor *>(widget(index));
    if (editor && editor->document()->isModified()) {
        name += QStringLiteral(" •");
    }
    setTabText(index, name);
}

void EditorTabs::closeTab(int index)
{
    QWidget *page = widget(index);
    if (page == m_welcomePage) {
        return;
    }

    if (auto *editor = qobject_cast<TextEditor *>(page)) {
        if (!editor->saveIfModified()) {
            const QString name = QFileInfo(editor->filePath()).fileName();
            const auto answer = QMessageBox::warning(
                this, tr("Could not save"),
                tr("\"%1\" could not be saved:\n%2\n\nClose it anyway and lose the latest changes?")
                    .arg(name, editor->errorString()),
                QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
            if (answer != QMessageBox::Discard) {
                return;
            }
        }

        editor->detach();
    }

    removeTab(index);
    page->deleteLater();
}

bool EditorTabs::saveAll()
{
    bool allSaved = true;
    for (int i = 0; i < count(); ++i) {
        if (auto *editor = qobject_cast<TextEditor *>(widget(i))) {
            if (!editor->saveIfModified()) {
                allSaved = false;
            }
        }
    }
    return allSaved;
}

bool EditorTabs::closeAllFiles()
{

    for (int i = count() - 1; i >= 0; --i) {
        if (widget(i) == m_welcomePage) {
            continue;
        }
        QPointer<QWidget> page = widget(i);
        closeTab(i);
        if (page && indexOf(page) >= 0) {
            return false;
        }
    }
    return true;
}

TextEditor *EditorTabs::currentEditor() const
{
    return qobject_cast<TextEditor *>(currentWidget());
}

TextEditor *EditorTabs::editorForPath(const QString &path) const
{
    const int index = indexOfPath(path);
    return index >= 0 ? qobject_cast<TextEditor *>(widget(index)) : nullptr;
}

void EditorTabs::onPathRenamed(const QString &oldPath, const QString &newPath)
{
    for (int i = 0; i < count(); ++i) {
        const QString current = pathOfTab(i);
        if (current.isEmpty()) {
            continue;
        }

        if (samePath(current, oldPath)) {
            applyPath(i, newPath);
        } else if (isInside(current, oldPath)) {

            applyPath(i, newPath + current.mid(oldPath.size()));
        }
    }
}

void EditorTabs::onPathAboutToBeTrashed(const QString &path)
{
    for (int i = 0; i < count(); ++i) {
        const QString current = pathOfTab(i);
        if (current.isEmpty() || (!samePath(current, path) && !isInside(current, path))) {
            continue;
        }
        if (auto *editor = qobject_cast<TextEditor *>(widget(i))) {
            editor->saveIfModified();
        }
    }
}

void EditorTabs::onPathTrashed(const QString &path)
{
    for (int i = count() - 1; i >= 0; --i) {
        const QString current = pathOfTab(i);
        if (current.isEmpty()) {
            continue;
        }
        if (!samePath(current, path) && !isInside(current, path)) {
            continue;
        }

        QWidget *page = widget(i);
        if (auto *editor = qobject_cast<TextEditor *>(page)) {
            editor->detach();
        }
        removeTab(i);
        page->deleteLater();
    }
}
