#include "MainWindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QDir>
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

    m_tabs = new EditorTabs(m_splitter);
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
    m_tabs->setMinimumWidth(240);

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

    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));

    m_darkThemeAction = viewMenu->addAction(tr("Dark theme"));
    m_darkThemeAction->setCheckable(true);
    m_darkThemeAction->setChecked(m_settings.darkTheme());
    connect(m_darkThemeAction, &QAction::toggled, this, &MainWindow::setDarkTheme);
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
