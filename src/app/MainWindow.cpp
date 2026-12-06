#include "MainWindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QDir>
#include <QFileInfo>
#include <QFileDialog>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QVBoxLayout>

#include "app/Theme.h"
#include "editor/EditorTabs.h"
#include "editor/FindBar.h"
#include "editor/TextEditor.h"
#include "tasks/TaskList.h"
#include "vault/FileTree.h"
#include "vault/Vault.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{

    Theme::apply(m_settings.darkTheme() ? Theme::Mode::Dark : Theme::Mode::Light);

    setWindowTitle(tr("NotesCode"));
    setupUi();
    setupMenus();
    restoreLayout();

    m_vault->setRoot(m_settings.vaultPath());
    updateVaultState();
}

void MainWindow::setupUi()
{

    m_splitter = new QSplitter(Qt::Horizontal, this);

    m_vault = new Vault(this);

    m_leftStack = new QStackedWidget(m_splitter);

    auto *leftPlaceholder = new QLabel(tr("No vault yet.\nChoose a folder to see your files."));
    leftPlaceholder->setAlignment(Qt::AlignCenter);
    leftPlaceholder->setWordWrap(true);
    leftPlaceholder->setEnabled(false);
    m_leftStack->addWidget(leftPlaceholder);

    m_fileTree = new FileTree(m_vault);
    m_leftStack->addWidget(m_fileTree);

    connect(m_fileTree, &FileTree::message, this, [this](const QString &text) {
        statusBar()->showMessage(text, 5000);
    });

    auto *rightPane = new QWidget(m_splitter);
    auto *rightLayout = new QVBoxLayout(rightPane);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);
    m_tabs = new EditorTabs(rightPane);
    m_findBar = new FindBar(rightPane);
    rightLayout->addWidget(m_tabs, 1);
    rightLayout->addWidget(m_findBar);

    connect(m_tabs, &QTabWidget::currentChanged, this, [this] {
        m_findBar->setEditor(m_tabs->currentEditor());
    });
    m_tabs->setDocumentMode(true);
    m_tabs->setWelcomePage(createWelcomePage(), tr("Welcome"));

    connect(m_fileTree, &FileTree::fileActivated, m_tabs, &EditorTabs::openFile);
    connect(m_fileTree, &FileTree::pathRenamed, m_tabs, &EditorTabs::onPathRenamed);
    connect(m_fileTree, &FileTree::pathAboutToBeTrashed, m_tabs, &EditorTabs::onPathAboutToBeTrashed);
    connect(m_fileTree, &FileTree::pathTrashed, m_tabs, &EditorTabs::onPathTrashed);
    connect(m_tabs, &EditorTabs::message, this, [this](const QString &text) {
        statusBar()->showMessage(text, 8000);
    });

    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({240, 760});

    m_splitter->setChildrenCollapsible(false);
    m_leftStack->setMinimumWidth(140);
    rightPane->setMinimumWidth(240);

    setCentralWidget(m_splitter);

    m_vaultLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_vaultLabel);
}

QWidget *MainWindow::createWelcomePage()
{
    auto *page = new QWidget;

    auto *title = new QLabel(tr("<h2>NotesCode</h2>"
                                "<p>Notes and code in one place.</p>"
                                "<p>To get started, choose a vault folder — "
                                "your notes and projects will live there.</p>"),
                             page);
    title->setAlignment(Qt::AlignCenter);
    title->setWordWrap(true);

    auto *chooseButton = new QPushButton(tr("Choose folder…"), page);

    connect(chooseButton, &QPushButton::clicked, this, &MainWindow::chooseVault);

    auto *layout = new QVBoxLayout(page);
    layout->addStretch();
    layout->addWidget(title);
    layout->addWidget(chooseButton, 0, Qt::AlignHCenter);
    layout->addStretch();

    return page;
}

void MainWindow::setupMenus()
{

    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));

    QAction *openVaultAction = fileMenu->addAction(tr("Open vault…"));
    openVaultAction->setShortcut(QKeySequence::Open);
    connect(openVaultAction, &QAction::triggered, this, &MainWindow::chooseVault);

    fileMenu->addSeparator();

    QAction *importFilesAction = fileMenu->addAction(tr("Import files…"));
    importFilesAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
    connect(importFilesAction, &QAction::triggered, m_fileTree, &FileTree::importFilesDialog);

    QAction *importFolderAction = fileMenu->addAction(tr("Import folder…"));
    connect(importFolderAction, &QAction::triggered, m_fileTree, &FileTree::importFolderDialog);
    m_vaultActions = {importFilesAction, importFolderAction};

    fileMenu->addSeparator();

    QAction *quitAction = fileMenu->addAction(tr("Quit"));
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    QMenu *editMenu = menuBar()->addMenu(tr("&Edit"));

    QAction *findAction = editMenu->addAction(tr("Find..."));
    findAction->setShortcut(QKeySequence::Find);
    connect(findAction, &QAction::triggered, this, &MainWindow::showFind);

    QAction *replaceAction = editMenu->addAction(tr("Replace..."));
    replaceAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_H));
    connect(replaceAction, &QAction::triggered, this, &MainWindow::showReplace);

    QAction *findNextAction = editMenu->addAction(tr("Find next"));
    findNextAction->setShortcut(QKeySequence(Qt::Key_F3));
    connect(findNextAction, &QAction::triggered, this, &MainWindow::findNext);

    QAction *findPreviousAction = editMenu->addAction(tr("Find previous"));
    findPreviousAction->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3));
    connect(findPreviousAction, &QAction::triggered, this, &MainWindow::findPrevious);

    editMenu->addSeparator();

    QAction *commentAction = editMenu->addAction(tr("Toggle comment"));
    commentAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Slash));
    connect(commentAction, &QAction::triggered, this, &MainWindow::toggleComment);

    QMenu *tasksMenu = menuBar()->addMenu(tr("&Tasks"));

    QAction *makeTaskAction = tasksMenu->addAction(tr("Make task from selection"));
    makeTaskAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_T));
    connect(makeTaskAction, &QAction::triggered, this, &MainWindow::makeTask);

    QAction *toggleTaskAction = tasksMenu->addAction(tr("Toggle task done"));
    toggleTaskAction->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Return),
                                    QKeySequence(Qt::CTRL | Qt::Key_Enter)});
    connect(toggleTaskAction, &QAction::triggered, this, &MainWindow::toggleTask);

    tasksMenu->addSeparator();

    QAction *openTasksAction = tasksMenu->addAction(tr("Open tasks"));
    openTasksAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T));
    connect(openTasksAction, &QAction::triggered, this, &MainWindow::openTasks);

    m_vaultActions << makeTaskAction << openTasksAction;

    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));

    m_darkThemeAction = viewMenu->addAction(tr("Dark theme"));
    m_darkThemeAction->setCheckable(true);
    m_darkThemeAction->setChecked(m_settings.darkTheme());
    connect(m_darkThemeAction, &QAction::toggled, this, &MainWindow::setDarkTheme);
}

void MainWindow::showFind()
{
    m_findBar->setEditor(m_tabs->currentEditor());
    m_findBar->open(false);
}

void MainWindow::showReplace()
{
    m_findBar->setEditor(m_tabs->currentEditor());
    m_findBar->open(true);
}

void MainWindow::findNext()
{
    m_findBar->setEditor(m_tabs->currentEditor());
    m_findBar->findNext(true);
}

void MainWindow::findPrevious()
{
    m_findBar->setEditor(m_tabs->currentEditor());
    m_findBar->findNext(false);
}

void MainWindow::toggleComment()
{
    if (TextEditor *editor = m_tabs->currentEditor()) {
        editor->toggleComment();
    }
}

void MainWindow::makeTask()
{
    if (!m_vault->isValid()) {
        return;
    }
    TextEditor *source = m_tabs->currentEditor();
    if (!source) {
        statusBar()->showMessage(tr("Open a note first, then select the text for the task."), 5000);
        return;
    }

    const QDir root(m_vault->root());
    QString noteName = root.relativeFilePath(source->filePath());
    if (noteName.startsWith(QStringLiteral(".."))) {
        noteName = QFileInfo(source->filePath()).fileName();
    }

    const QString task = TaskList::formatTask(source->taskSourceText(), noteName);
    if (task.isEmpty()) {
        statusBar()->showMessage(tr("Nothing to make a task from. Select some text or put the cursor on a line."), 5000);
        return;
    }

    const QString tasksPath = root.filePath(TaskList::fileName());

    if (TextEditor *open = m_tabs->editorForPath(tasksPath)) {
        const QString suffix = TaskList::textToAppend(open->toPlainText(), task);
        if (suffix.isEmpty()) {
            statusBar()->showMessage(tr("This task is already in %1").arg(TaskList::fileName()), 5000);
        } else {
            open->appendAtEnd(suffix);
            statusBar()->showMessage(tr("Task added to %1").arg(TaskList::fileName()), 5000);
        }
        return;
    }

    const TaskList::Outcome outcome = TaskList::addToFile(tasksPath, task);
    switch (outcome.status) {
    case TaskList::Outcome::Status::Added:
        statusBar()->showMessage(tr("Task added to %1").arg(TaskList::fileName()), 5000);
        break;
    case TaskList::Outcome::Status::Duplicate:
        statusBar()->showMessage(tr("This task is already in %1").arg(TaskList::fileName()), 5000);
        break;
    case TaskList::Outcome::Status::Failed:
        QMessageBox::warning(this, tr("Error"),
                             tr("Could not add the task to %1:\n%2").arg(TaskList::fileName(), outcome.error));
        break;
    }
}

void MainWindow::toggleTask()
{
    TextEditor *editor = m_tabs->currentEditor();
    if (!editor || !editor->toggleTaskOnCurrentLine()) {
        statusBar()->showMessage(tr("There is no checkbox on this line."), 5000);
    }
}

void MainWindow::openTasks()
{
    if (!m_vault->isValid()) {
        return;
    }
    const QString path = QDir(m_vault->root()).filePath(TaskList::fileName());
    QString error;
    if (!TaskList::ensureFile(path, &error)) {
        QMessageBox::warning(this, tr("Error"), tr("Could not create %1:\n%2").arg(TaskList::fileName(), error));
        return;
    }
    m_tabs->openFile(path);
}

void MainWindow::restoreLayout()
{

    const QByteArray geometry = m_settings.windowGeometry();
    if (geometry.isEmpty() || !restoreGeometry(geometry)) {
        resize(1000, 650);
    }

    const QByteArray splitter = m_settings.splitterState();
    if (!splitter.isEmpty()) {
        m_splitter->restoreState(splitter);
    }
}

void MainWindow::chooseVault()
{

    const QString start = m_settings.vaultPath().isEmpty() ? QDir::homePath()
                                                            : m_settings.vaultPath();

    const QString path = QFileDialog::getExistingDirectory(this, tr("Vault folder"), start);

    if (path.isEmpty()) {
        return;
    }

    if (!m_tabs->closeAllFiles()) {
        return;
    }

    m_settings.setVaultPath(path);
    m_vault->setRoot(path);
    updateVaultState();
}

void MainWindow::setDarkTheme(bool enabled)
{
    m_settings.setDarkTheme(enabled);
    Theme::apply(enabled ? Theme::Mode::Dark : Theme::Mode::Light);
}

void MainWindow::updateVaultState()
{
    const QString path = m_settings.vaultPath();

    const QString shownPath = QDir::toNativeSeparators(path);
    if (path.isEmpty()) {
        m_vaultLabel->setText(tr("No vault selected"));
    } else if (!m_vault->isValid()) {

        m_vaultLabel->setText(tr("Vault not found: %1").arg(shownPath));
    } else {
        m_vaultLabel->setText(tr("Vault: %1").arg(shownPath));
    }

    m_leftStack->setCurrentIndex(m_vault->isValid() ? 1 : 0);

    for (QAction *action : m_vaultActions) {
        action->setEnabled(m_vault->isValid());
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{

    if (!m_tabs->saveAll()) {
        const auto answer = QMessageBox::warning(
            this, tr("Unsaved changes"),
            tr("Some files could not be saved. Quit anyway and lose those changes?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }

    m_settings.setWindowGeometry(saveGeometry());
    m_settings.setSplitterState(m_splitter->saveState());

    QMainWindow::closeEvent(event);
}
