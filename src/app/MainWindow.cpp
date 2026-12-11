#include "MainWindow.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QKeyEvent>
#include <QFileInfo>
#include <QFileDialog>
#include <QLabel>
#include <QMenuBar>
#include <QToolBar>
#include <QStandardPaths>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolButton>
#include <QTimer>
#include <QVBoxLayout>

#include "app/Platform.h"
#include "app/Theme.h"
#include "editor/EditorTabs.h"
#include "editor/ExtraKeysBar.h"
#include "editor/FindBar.h"
#include "run/Tools.h"
#include "run/RemoteRunner.h"
#include "run/Runner.h"
#include "run/TermuxDialog.h"
#include "run/RunPlan.h"
#include "run/OutputPanel.h"
#include "editor/TextEditor.h"
#include "sync/SyncDialog.h"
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

#ifdef Q_OS_ANDROID

    if (m_settings.vaultPath().isEmpty()) {
        const QString notes = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/Notes");
        QDir().mkpath(notes);
        QFile welcome(notes + QStringLiteral("/Welcome.md"));
        if (QDir(notes).isEmpty() && welcome.open(QIODevice::WriteOnly)) {
            welcome.write("# Welcome\n\nThis is your notes folder.\n\n"
                          "- Tap **Files** to open a note, or File > New file to create one.\n"
                          "- Sync > GitHub settings, then Pull and Push, move your notes to and from GitHub.\n");
        }
        m_settings.setVaultPath(notes);
    }
#endif
    m_vault->setRoot(m_settings.vaultPath());
    updateVaultState();

    const bool restored = restoreSession();
    if (restored) {

        QTimer::singleShot(400, this, [this] {
            if (EditorTabs *pane = activeTabs()) {
                m_fileTree->revealPath(pane->pathAt(pane->currentIndex()));
            }
        });
    }
    showFilesPage(m_vault->isValid() && !restored);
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

    m_rightPane = new QWidget(m_splitter);
    auto *rightLayout = new QVBoxLayout(m_rightPane);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);

    m_paneSplitter = new QSplitter(Qt::Horizontal, m_rightPane);
    m_paneSplitter->setChildrenCollapsible(false);
    m_tabs = new EditorTabs(m_paneSplitter);
    m_tabs2 = new EditorTabs(m_paneSplitter);
    m_findBar = new FindBar(m_rightPane);

    m_rightSplitter = new QSplitter(Qt::Vertical, m_rightPane);
    m_rightSplitter->setChildrenCollapsible(false);
    m_output = new OutputPanel(m_rightSplitter);
    m_output->setMinimumHeight(110);
    m_output->hide();
    m_rightSplitter->addWidget(m_paneSplitter);
    m_rightSplitter->addWidget(m_output);
    m_rightSplitter->setStretchFactor(0, 3);
    m_rightSplitter->setStretchFactor(1, 1);
    rightLayout->addWidget(m_rightSplitter, 1);
    rightLayout->addWidget(m_findBar);
    if (Platform::compactLayout()) {

        m_extraKeys = new ExtraKeysBar(m_rightPane);
        rightLayout->addWidget(m_extraKeys);

        auto sendKey = [this](int key, Qt::KeyboardModifiers modifiers) {
            if (TextEditor *editor = activeTabs()->currentEditor()) {
                QKeyEvent press(QEvent::KeyPress, key, modifiers);
                QApplication::sendEvent(editor, &press);
                QKeyEvent release(QEvent::KeyRelease, key, modifiers);
                QApplication::sendEvent(editor, &release);
            }
        };
        connect(m_extraKeys, &ExtraKeysBar::tabRequested, this, [sendKey] { sendKey(Qt::Key_Tab, Qt::NoModifier); });
        connect(m_extraKeys, &ExtraKeysBar::backtabRequested, this,
                [sendKey] { sendKey(Qt::Key_Backtab, Qt::ShiftModifier); });
        connect(m_extraKeys, &ExtraKeysBar::undoRequested, this, [this] {
            if (TextEditor *editor = activeTabs()->currentEditor()) {
                editor->undo();
            }
        });
        connect(m_extraKeys, &ExtraKeysBar::redoRequested, this, [this] {
            if (TextEditor *editor = activeTabs()->currentEditor()) {
                editor->redo();
            }
        });
        connect(m_extraKeys, &ExtraKeysBar::textRequested, this, [this](const QString &text) {
            if (TextEditor *editor = activeTabs()->currentEditor()) {
                editor->insertPlainText(text);
            }
        });
    }

    m_runner = new Runner(this);
    m_remote = new RemoteRunner(this);

    for (RunnerBase *backend : {static_cast<RunnerBase *>(m_runner), static_cast<RunnerBase *>(m_remote)}) {
        connect(backend, &RunnerBase::output, m_output, &OutputPanel::appendOutput);
        connect(backend, &RunnerBase::info, m_output, &OutputPanel::appendInfo);
        connect(backend, &RunnerBase::runningChanged, this, [this](bool running) {
            m_output->setRunning(running);
            m_stopAction->setEnabled(running);
            m_runAction->setEnabled(!running && m_vault->isValid());
        });
    }
    connect(m_output, &OutputPanel::stopRequested, this, &MainWindow::stopRun);
    connect(m_output, &OutputPanel::closeRequested, this, [this] {
        stopRun();
        m_output->hide();
    });
    connect(m_output, &OutputPanel::inputSubmitted, this, [this](const QString &line) { runner()->sendInput(line); });
    connect(m_output, &OutputPanel::endOfInputRequested, this, [this] { runner()->closeInput(); });

    m_tabs->setDocumentMode(true);
    m_tabs->setWelcomePage(createWelcomePage(), tr("Welcome"));
    m_tabs2->setDocumentMode(true);

    auto *emptyHint = new QLabel(tr("This pane is empty.\nOpen a file, or right-click a tab and\nchoose \"Move to other pane\"."));
    emptyHint->setAlignment(Qt::AlignCenter);
    emptyHint->setEnabled(false);
    m_tabs2->setWelcomePage(emptyHint, tr("Pane 2"), false);
    m_tabs->setMinimumWidth(240);
    m_tabs2->setMinimumWidth(240);

    auto *closePane = new QToolButton;
    closePane->setObjectName(QStringLiteral("tabCloseButton"));
    closePane->setText(QStringLiteral("×"));
    closePane->setToolTip(tr("Close this pane (its tabs move to the first pane)"));
    closePane->setAutoRaise(true);
    connect(closePane, &QToolButton::clicked, this, [this] { m_splitAction->setChecked(false); });
    m_tabs2->setCornerWidget(closePane, Qt::TopRightCorner);
    m_tabs2->hide();
    m_activePane = m_tabs;

    m_sync = new SyncEngine(this);
    m_sync->setTrasher([this](const QString &path) {
        for (EditorTabs *pane : {m_tabs, m_tabs2}) {
            pane->onPathAboutToBeTrashed(path);
        }
        const Vault::Result result = m_vault->moveToTrash(path);
        if (result.ok) {
            for (EditorTabs *pane : {m_tabs, m_tabs2}) {
                pane->onPathTrashed(path);
            }
        }
        return result.ok;
    });
    connect(m_sync, &SyncEngine::progress, this, [this](const QString &text) {
        statusBar()->showMessage(text);
    });
    connect(m_sync, &SyncEngine::finished, this, &MainWindow::onSyncFinished);

    m_diskTimer = new QTimer(this);
    m_diskTimer->setInterval(1500);
    connect(m_diskTimer, &QTimer::timeout, this, &MainWindow::checkExternalChanges);
    m_diskTimer->start();
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            checkExternalChanges();
        } else if (Platform::compactLayout()) {

            for (EditorTabs *pane : {m_tabs, m_tabs2}) {
                for (TextEditor *editor : pane->editors()) {
                    if (editor->diskState() != TextEditor::DiskState::Changed) {
                        editor->saveIfModified();
                    }
                }
            }
            saveSession();
        }
    });

    for (EditorTabs *pane : {m_tabs, m_tabs2}) {

        connect(pane, &QTabWidget::currentChanged, this, [this, pane] {
            if (pane == activeTabs()) {
                m_findBar->setEditor(pane->currentEditor());
            }
            if (pane->isVisible()) {
                m_fileTree->revealPath(pane->pathAt(pane->currentIndex()));
            }
        });

        connect(pane, &QTabWidget::tabBarClicked, this, [this, pane](int index) {
            m_fileTree->revealPath(pane->pathAt(index));
        });
        connect(pane, &EditorTabs::moveToOtherPaneRequested, this, &MainWindow::movePageToOtherPane);
        connect(pane, &EditorTabs::message, this, [this](const QString &text) {
            statusBar()->showMessage(text, 8000);
        });

        connect(m_fileTree, &FileTree::pathRenamed, pane, &EditorTabs::onPathRenamed);
        connect(m_fileTree, &FileTree::pathAboutToBeTrashed, pane, &EditorTabs::onPathAboutToBeTrashed);
        connect(m_fileTree, &FileTree::pathTrashed, pane, &EditorTabs::onPathTrashed);
    }

    connect(m_fileTree, &FileTree::fileActivated, this, &MainWindow::openFile);

    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) { onFocusChanged(now); });

    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({240, 760});

    m_splitter->setChildrenCollapsible(false);

    m_leftStack->setMinimumWidth(Platform::compactLayout() ? 0 : 140);
    m_rightPane->setMinimumWidth(Platform::compactLayout() ? 0 : 240);

    setCentralWidget(m_splitter);

    m_vaultLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_vaultLabel);

    m_vaultLabel->setVisible(!Platform::compactLayout());
}

QWidget *MainWindow::createWelcomePage()
{
    auto *page = new QWidget;

    const QString intro = Platform::isAndroid()
        ? tr("<h2>NotesCode</h2>"
             "<p>Notes and code in one place.</p>"
             "<p>Tap <b>Files</b> to open a note.</p>")
        : tr("<h2>NotesCode</h2>"
             "<p>Notes and code in one place.</p>"
             "<p>To get started, choose a vault folder — "
             "your notes and projects will live there.</p>");
    auto *title = new QLabel(intro, page);
    title->setAlignment(Qt::AlignCenter);
    title->setWordWrap(true);

    auto *chooseButton = new QPushButton(tr("Choose folder…"), page);
    chooseButton->setVisible(!Platform::isAndroid());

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

    if (!Platform::isAndroid()) {
        QAction *openVaultAction = fileMenu->addAction(tr("Open vault…"));
        openVaultAction->setShortcut(QKeySequence::Open);
        connect(openVaultAction, &QAction::triggered, this, &MainWindow::chooseVault);

        fileMenu->addSeparator();
    }

    QAction *newFileAction = fileMenu->addAction(tr("New file…"));
    newFileAction->setShortcut(QKeySequence::New);
    connect(newFileAction, &QAction::triggered, m_fileTree, &FileTree::newFile);

    QAction *newFolderAction = fileMenu->addAction(tr("New folder…"));
    newFolderAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));
    connect(newFolderAction, &QAction::triggered, m_fileTree, &FileTree::newFolder);

    QAction *renameAction = fileMenu->addAction(tr("Rename selected…"));
    connect(renameAction, &QAction::triggered, m_fileTree, &FileTree::renameCurrent);

    QAction *trashAction = fileMenu->addAction(tr("Move selected to trash…"));
    connect(trashAction, &QAction::triggered, m_fileTree, &FileTree::deleteCurrent);

    fileMenu->addSeparator();

    QAction *importFilesAction = fileMenu->addAction(tr("Import files…"));
    importFilesAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
    connect(importFilesAction, &QAction::triggered, m_fileTree, &FileTree::importFilesDialog);

    QAction *importFolderAction = fileMenu->addAction(tr("Import folder…"));
    connect(importFolderAction, &QAction::triggered, m_fileTree, &FileTree::importFolderDialog);
    m_vaultActions = {newFileAction, newFolderAction, renameAction, trashAction, importFilesAction, importFolderAction};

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

    m_runAction = new QAction(tr("Run file"), this);
    m_runAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F5));
    connect(m_runAction, &QAction::triggered, this, &MainWindow::runCurrentFile);

    m_stopAction = new QAction(tr("Stop"), this);
    m_stopAction->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F5));
    m_stopAction->setEnabled(false);
    connect(m_stopAction, &QAction::triggered, this, &MainWindow::stopRun);

    m_vaultActions << m_runAction;

    QToolBar *runBar = addToolBar(tr("Run"));
    runBar->setMovable(false);
    if (Platform::compactLayout()) {
        m_filesAction = new QAction(tr("Files"), this);
        m_filesAction->setCheckable(true);
        connect(m_filesAction, &QAction::toggled, this, &MainWindow::showFilesPage);
        runBar->addAction(m_filesAction);
        runBar->addSeparator();
    }
    QMenu *runMenu = menuBar()->addMenu(tr("&Run"));
    runMenu->addAction(m_runAction);
    runMenu->addAction(m_stopAction);
    runBar->addAction(m_runAction);
    runBar->addAction(m_stopAction);
    runBar->addSeparator();
    if (Platform::remoteRun()) {

        runMenu->addSeparator();
        runMenu->addAction(tr("Set up Termux…"), this, [this] { TermuxDialog(m_settings.termuxToken(), this).exec(); });
    }

    QMenu *syncMenu = menuBar()->addMenu(tr("&Sync"));

    QAction *syncSettingsAction = syncMenu->addAction(tr("GitHub settings…"));
    connect(syncSettingsAction, &QAction::triggered, this, &MainWindow::configureSync);

    syncMenu->addSeparator();

    m_pullAction = syncMenu->addAction(tr("Pull from GitHub"));
    m_pullAction->setToolTip(tr("Download what changed on GitHub"));
    connect(m_pullAction, &QAction::triggered, this, &MainWindow::pullFromGitHub);

    m_pushAction = syncMenu->addAction(tr("Push to GitHub"));
    m_pushAction->setToolTip(tr("Send what changed here to GitHub"));
    connect(m_pushAction, &QAction::triggered, this, &MainWindow::pushToGitHub);

    m_vaultActions << m_pullAction << m_pushAction;

    runBar->addAction(m_pullAction);
    runBar->addAction(m_pushAction);

    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));

    m_splitAction = new QAction(tr("Split editor"), this);
    m_splitAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Backslash));
    m_splitAction->setCheckable(true);
    connect(m_splitAction, &QAction::toggled, this, &MainWindow::setSplitEditor);

    QAction *moveAction = new QAction(tr("Move tab to other pane"), this);
    moveAction->setShortcuts({QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Right),
                              QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Left)});
    connect(moveAction, &QAction::triggered, this, &MainWindow::moveCurrentTabToOtherPane);

    if (!Platform::compactLayout()) {
        viewMenu->addAction(m_splitAction);
        viewMenu->addAction(moveAction);
        viewMenu->addSeparator();
    }

    m_darkThemeAction = viewMenu->addAction(tr("Dark theme"));
    m_darkThemeAction->setCheckable(true);
    m_darkThemeAction->setChecked(m_settings.darkTheme());
    connect(m_darkThemeAction, &QAction::toggled, this, &MainWindow::setDarkTheme);
}

void MainWindow::showFind()
{
    m_findBar->setEditor(activeTabs()->currentEditor());
    m_findBar->open(false);
}

void MainWindow::showReplace()
{
    m_findBar->setEditor(activeTabs()->currentEditor());
    m_findBar->open(true);
}

void MainWindow::findNext()
{
    m_findBar->setEditor(activeTabs()->currentEditor());
    m_findBar->findNext(true);
}

void MainWindow::findPrevious()
{
    m_findBar->setEditor(activeTabs()->currentEditor());
    m_findBar->findNext(false);
}

void MainWindow::toggleComment()
{
    if (TextEditor *editor = activeTabs()->currentEditor()) {
        editor->toggleComment();
    }
}

void MainWindow::runCurrentFile()
{
    TextEditor *editor = activeTabs()->currentEditor();
    if (!editor || editor->filePath().isEmpty()) {
        statusBar()->showMessage(tr("Open a code file first."), 5000);
        return;
    }
    if (runner()->isRunning()) {
        statusBar()->showMessage(tr("Something is already running. Stop it first (Shift+F5)."), 5000);
        return;
    }

    if (!editor->saveIfModified()) {
        statusBar()->showMessage(tr("Could not save the file, not running."), 5000);
        return;
    }
    if (Platform::remoteRun()) {
        startRemoteRun(editor->filePath());
    } else {
        startRun(editor->filePath(), true);
    }
}

void MainWindow::startRemoteRun(const QString &path)
{
    m_output->setTitle(tr("Output: %1").arg(QFileInfo(path).fileName()));
    m_output->clear();
    if (!m_output->isVisible()) {
        m_output->show();
        m_rightSplitter->setSizes({300, 200});
    }
    m_remote->start(path, m_settings.termuxToken());
}

RunnerBase *MainWindow::runner() const
{
    return Platform::remoteRun() ? static_cast<RunnerBase *>(m_remote) : static_cast<RunnerBase *>(m_runner);
}

void MainWindow::startRun(const QString &path, bool askForMissingTool)
{

    const auto find = [this](const QString &tool) {
        QString found = Tools::find(tool, m_settings.toolPath(tool));

        const QString sibling = tool == QLatin1String("java") ? QStringLiteral("javac")
                                : tool == QLatin1String("javac") ? QStringLiteral("java") : QString();
        if (found.isEmpty() && !sibling.isEmpty()) {
            const QString other = m_settings.toolPath(sibling);
            if (!other.isEmpty()) {
                found = QStandardPaths::findExecutable(tool, {QFileInfo(other).absolutePath()});
            }
        }
        return found;
    };

    const RunPlan::Plan plan = RunPlan::make(path, m_runner->newBuildDir(), find);

    if (!plan.ok()) {

        if (askForMissingTool && !plan.missingTool.isEmpty()) {
            QMessageBox box(QMessageBox::Question, tr("Program not found"), plan.error, QMessageBox::NoButton, this);
            QPushButton *locate = box.addButton(tr("Locate..."), QMessageBox::AcceptRole);
            box.addButton(QMessageBox::Cancel);
            box.exec();
            if (box.clickedButton() == locate) {
#ifdef Q_OS_WIN
                const QString filter = tr("Programs (*.exe);;All files (*)");
#else
                const QString filter = tr("All files (*)");
#endif
                const QString chosen = QFileDialog::getOpenFileName(
                    this, tr("Locate %1").arg(plan.missingTool), QString(), filter);
                if (!chosen.isEmpty()) {
                    m_settings.setToolPath(plan.missingTool, chosen);
                    startRun(path, false);
                }
            }
            return;
        }
        m_output->show();
        m_output->clear();
        m_output->appendInfo(plan.error);
        return;
    }

    m_output->setTitle(tr("Output: %1").arg(QFileInfo(path).fileName()));
    m_output->clear();
    if (!m_output->isVisible()) {
        m_output->show();
        m_rightSplitter->setSizes({300, 200});
    }
    m_runner->start(plan, QFileInfo(path).absolutePath());
}

void MainWindow::stopRun()
{
    runner()->stop();
}

EditorTabs *MainWindow::activeTabs() const
{

    return (m_activePane == m_tabs2 && m_tabs2->isVisible()) ? m_tabs2 : m_tabs;
}

EditorTabs *MainWindow::otherPane(EditorTabs *pane) const
{
    return pane == m_tabs ? m_tabs2 : m_tabs;
}

EditorTabs *MainWindow::paneOf(QWidget *page) const
{
    for (EditorTabs *pane : {m_tabs, m_tabs2}) {
        if (pane->indexOf(page) >= 0) {
            return pane;
        }
    }
    return nullptr;
}

TextEditor *MainWindow::editorForPath(const QString &path) const
{
    for (EditorTabs *pane : {m_tabs, m_tabs2}) {
        if (TextEditor *editor = pane->editorForPath(path)) {
            return editor;
        }
    }
    return nullptr;
}

void MainWindow::onFocusChanged(QWidget *now)
{

    for (QWidget *w = now; w; w = w->parentWidget()) {
        if (w == m_tabs || w == m_tabs2) {
            m_activePane = static_cast<EditorTabs *>(w);
            m_findBar->setEditor(m_activePane->currentEditor());
            return;
        }
    }
}

void MainWindow::openFile(const QString &path)
{

    showFilesPage(false);

    for (EditorTabs *pane : {m_tabs, m_tabs2}) {
        if (pane->hasFile(path)) {
            m_activePane = pane;
            pane->openFile(path);
            return;
        }
    }
    activeTabs()->openFile(path);
}

void MainWindow::showFilesPage(bool show)
{
    if (!Platform::compactLayout()) {
        return;
    }

    const bool showList = show && m_vault->isValid();
    m_leftStack->setVisible(showList);
    m_rightPane->setVisible(!showList);
    if (m_filesAction) {
        const QSignalBlocker blocker(m_filesAction);
        m_filesAction->setChecked(showList);
    }
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{

    if (event->key() == Qt::Key_Back && Platform::compactLayout() && !m_leftStack->isVisible()) {
        showFilesPage(true);
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

void MainWindow::setSplitEditor(bool enabled)
{
    if (enabled) {
        m_tabs2->show();
        if (m_paneSplitter->sizes().value(1) < 10) {
            m_paneSplitter->setSizes({1, 1});
        }
        return;
    }

    const QList<QWidget *> pages = m_tabs2->filePages();
    for (QWidget *page : pages) {
        const int index = m_tabs2->indexOf(page);
        if (QWidget *taken = m_tabs2->takePage(index)) {
            m_tabs->adoptPage(taken);
        }
    }
    m_tabs2->hide();
    m_activePane = m_tabs;
    m_findBar->setEditor(m_tabs->currentEditor());
}

void MainWindow::moveCurrentTabToOtherPane()
{
    EditorTabs *pane = activeTabs();
    if (QWidget *page = pane->currentWidget()) {
        movePageToOtherPane(page);
    }
}

void MainWindow::movePageToOtherPane(QWidget *page)
{
    EditorTabs *from = paneOf(page);
    if (!from) {
        return;
    }

    if (!m_splitAction->isChecked()) {
        m_splitAction->setChecked(true);
    }
    EditorTabs *to = otherPane(from);
    if (QWidget *taken = from->takePage(from->indexOf(page))) {
        to->adoptPage(taken);
        m_activePane = to;
        m_findBar->setEditor(to->currentEditor());
    }
}

void MainWindow::makeTask()
{
    if (!m_vault->isValid()) {
        return;
    }
    TextEditor *source = activeTabs()->currentEditor();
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

    if (TextEditor *open = editorForPath(tasksPath)) {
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
    TextEditor *editor = activeTabs()->currentEditor();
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
    openFile(path);
}

void MainWindow::restoreLayout()
{

    if (Platform::compactLayout()) {
        if (!Platform::isAndroid()) {
            resize(400, 800);
        }
        return;
    }

    const QByteArray geometry = m_settings.windowGeometry();
    if (geometry.isEmpty() || !restoreGeometry(geometry)) {
        resize(1000, 650);
    }

    const QByteArray splitter = m_settings.splitterState();
    if (!splitter.isEmpty()) {
        m_splitter->restoreState(splitter);
    }

    if (m_settings.splitEditor()) {
        m_splitAction->setChecked(true);
        const QByteArray panes = m_settings.paneSplitterState();
        if (!panes.isEmpty()) {
            m_paneSplitter->restoreState(panes);
        }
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

    if (!m_tabs->closeAllFiles() || !m_tabs2->closeAllFiles()) {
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

SyncEngine::Config MainWindow::syncConfig() const
{
    SyncEngine::Config config;
    config.repo = m_settings.githubRepo();
    config.branch = m_settings.githubBranch();
    config.token = m_settings.githubToken();

    const QString apiUrl = qEnvironmentVariable("NOTESCODE_GITHUB_API");
    if (!apiUrl.isEmpty()) {
        config.baseUrl = apiUrl;
    }
    return config;
}

void MainWindow::configureSync()
{
    SyncDialog dialog(m_sync, m_settings.githubRepo(), m_settings.githubBranch(), m_settings.githubToken(), this);
    if (dialog.exec() == QDialog::Accepted) {
        m_settings.setGithubRepo(dialog.repo());
        m_settings.setGithubBranch(dialog.branch());
        m_settings.setGithubToken(dialog.token());
    }
}

bool MainWindow::prepareSync()
{
    if (!m_vault->isValid() || m_sync->isBusy()) {
        return false;
    }

    if (m_settings.githubRepo().isEmpty() || m_settings.githubToken().isEmpty()) {
        configureSync();
        if (m_settings.githubRepo().isEmpty() || m_settings.githubToken().isEmpty()) {
            return false;
        }
    }

    checkExternalChanges();
    const bool savedFirst = m_tabs->saveAll();
    const bool savedSecond = m_tabs2->saveAll();
    if (!savedFirst || !savedSecond) {
        QMessageBox::warning(this, tr("Sync"), tr("Some files could not be saved. Fix that first and try again."));
        return false;
    }
    return true;
}

void MainWindow::startSync(bool push)
{
    if (!prepareSync()) {
        return;
    }
    m_syncTitle = push ? tr("Push to GitHub") : tr("Pull from GitHub");
    m_pullAction->setEnabled(false);
    m_pushAction->setEnabled(false);
    statusBar()->showMessage(tr("%1...").arg(m_syncTitle));
    if (push) {
        m_sync->push(m_vault->root(), syncConfig());
    } else {
        m_sync->pull(m_vault->root(), syncConfig());
    }
}

void MainWindow::pullFromGitHub()
{
    startSync(false);
}

void MainWindow::pushToGitHub()
{
    startSync(true);
}

void MainWindow::onSyncFinished(const SyncEngine::Result &result)
{
    m_pullAction->setEnabled(m_vault->isValid());
    m_pushAction->setEnabled(m_vault->isValid());
    statusBar()->clearMessage();
    checkExternalChanges();

    if (!result.ok) {
        QMessageBox box(QMessageBox::Warning, m_syncTitle, result.error, QMessageBox::Ok, this);
        if (!result.failed.isEmpty()) {
            box.setDetailedText(result.failed.join(QLatin1Char('\n')));
        }
        box.exec();
        return;
    }

    QStringList summary;
    if (!result.downloaded.isEmpty()) {
        summary << tr("Downloaded: %1").arg(result.downloaded.size());
    }
    if (!result.deletedLocal.isEmpty()) {
        summary << tr("Moved to trash (deleted on GitHub): %1").arg(result.deletedLocal.size());
    }
    if (!result.uploaded.isEmpty()) {
        summary << tr("Uploaded: %1").arg(result.uploaded.size());
    }
    if (!result.deletedRemote.isEmpty()) {
        summary << tr("Deleted on GitHub: %1").arg(result.deletedRemote.size());
    }

    const bool needsAttention = !result.conflicts.isEmpty() || !result.failed.isEmpty() || !result.skipped.isEmpty();
    if (!needsAttention) {
        const QString text = summary.isEmpty() ? tr("Everything is up to date.") : summary.join(QLatin1Char('\n'));
        QMessageBox::information(this, m_syncTitle, text);
        statusBar()->showMessage(QString(text).replace(QLatin1Char('\n'), QStringLiteral(", ")), 8000);
        return;
    }

    QStringList text = summary;
    QStringList details;
    if (!result.conflicts.isEmpty()) {
        if (m_syncTitle == tr("Push to GitHub")) {
            text << tr("Not sent, changed here and on GitHub: %1. Run Pull first: your version stays, "
                       "and the GitHub version is saved next to it.").arg(result.conflicts.size());
        } else {
            text << tr("Conflicts: %1. Your version stayed, the GitHub version is saved next to it. "
                       "Compare them, then run Push.").arg(result.conflicts.size());
        }
        details << result.conflicts;
    }
    if (!result.failed.isEmpty()) {
        text << tr("Failed: %1").arg(result.failed.size());
        details << result.failed;
    }
    if (!result.skipped.isEmpty()) {
        text << tr("Skipped, larger than 5 MB: %1").arg(result.skipped.size());
        details << result.skipped;
    }
    QMessageBox box(QMessageBox::Warning, m_syncTitle, text.join(QStringLiteral("\n")), QMessageBox::Ok, this);
    box.setDetailedText(details.join(QLatin1Char('\n')));
    box.exec();
}

void MainWindow::checkExternalChanges()
{

    if (m_checkingDisk || (m_sync && m_sync->isBusy())) {
        return;
    }
    m_checkingDisk = true;

    QList<QPointer<TextEditor>> editors;
    for (EditorTabs *pane : {m_tabs, m_tabs2}) {
        for (TextEditor *editor : pane->editors()) {
            editors.append(editor);
        }
    }

    for (const QPointer<TextEditor> &editor : std::as_const(editors)) {

        if (!editor || editor->diskState() != TextEditor::DiskState::Changed) {
            continue;
        }
        const QString path = editor->filePath();
        const QString name = QFileInfo(path).fileName();

        if (!editor->document()->isModified()) {

            editor->reloadFromDisk();
            statusBar()->showMessage(tr("%1 was changed on disk and reloaded.").arg(name), 5000);
            continue;
        }

        QMessageBox box(QMessageBox::Question, tr("File changed on disk"),
                        tr("\"%1\" was changed outside NotesCode, and you also have unsaved edits.").arg(name),
                        QMessageBox::NoButton, this);
        QPushButton *keepMine = box.addButton(tr("Keep my version"), QMessageBox::AcceptRole);
        QPushButton *useDisk = box.addButton(tr("Load the version from disk"), QMessageBox::DestructiveRole);
        box.setInformativeText(tr("If you load the disk version, your edits are saved next to the file as a copy."));
        box.exec();

        if (!editor) {
            continue;
        }
        if (box.clickedButton() == useDisk) {

            const QFileInfo info(path);
            const QString base = info.completeBaseName();
            const QString suffix = info.suffix().isEmpty() ? QString() : QStringLiteral(".") + info.suffix();
            QString copy = info.absoluteDir().filePath(base + tr(" (unsaved copy)") + suffix);
            for (int number = 2; QFileInfo::exists(copy); ++number) {
                copy = info.absoluteDir().filePath(base + tr(" (unsaved copy %1)").arg(number) + suffix);
            }
            if (editor->saveCopy(copy)) {
                editor->reloadFromDisk();
                statusBar()->showMessage(tr("Your edits are saved as %1.").arg(QFileInfo(copy).fileName()), 8000);
            } else {
                QMessageBox::warning(this, tr("Error"), tr("Could not save a copy of your edits: %1").arg(editor->errorString()));
            }
        } else if (box.clickedButton() == keepMine) {
            editor->save();
        }
    }
    m_checkingDisk = false;
}

void MainWindow::saveSession()
{
    if (!m_vault->isValid()) {
        return;
    }
    int pane = 0;
    for (EditorTabs *tabs : {m_tabs, m_tabs2}) {
        QStringList files;
        int current = -1;
        for (int i = 0; i < tabs->count(); ++i) {
            const QString path = tabs->pathAt(i);
            if (path.isEmpty()) {
                continue;
            }
            if (i == tabs->currentIndex()) {
                current = static_cast<int>(files.size());
            }
            files << path;
        }
        m_settings.setSession(m_vault->root(), pane++, files, current);
    }
}

bool MainWindow::restoreSession()
{

    if (!m_vault->isValid() || m_settings.sessionVault() != m_vault->root()) {
        return false;
    }
    const QString prefix = QDir::cleanPath(m_vault->root()) + QLatin1Char('/');
    bool opened = false;
    int pane = 0;
    for (EditorTabs *tabs : {m_tabs, m_tabs2}) {

        EditorTabs *target = (tabs == m_tabs2 && !m_splitAction->isChecked()) ? m_tabs : tabs;
        const QStringList files = m_settings.sessionFiles(pane);
        const int current = m_settings.sessionCurrent(pane);
        for (const QString &path : files) {

            if (QDir::cleanPath(path).startsWith(prefix, Vault::pathCase()) && QFileInfo(path).isFile()) {
                target->openFile(path);
                opened = true;
            }
        }

        if (target == tabs && current >= 0 && current < files.size() && QFileInfo(files.at(current)).isFile()) {
            tabs->openFile(files.at(current));
        }
        ++pane;
    }
    return opened;
}

void MainWindow::closeEvent(QCloseEvent *event)
{

    const bool saved = m_tabs->saveAll();
    if (!m_tabs2->saveAll() || !saved) {
        const auto answer = QMessageBox::warning(
            this, tr("Unsaved changes"),
            tr("Some files could not be saved. Quit anyway and lose those changes?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }

    saveSession();

    if (!Platform::compactLayout()) {
        m_settings.setWindowGeometry(saveGeometry());
        m_settings.setSplitterState(m_splitter->saveState());
        m_settings.setSplitEditor(m_splitAction->isChecked());
        m_settings.setPaneSplitterState(m_paneSplitter->saveState());
    }

    QMainWindow::closeEvent(event);
}
