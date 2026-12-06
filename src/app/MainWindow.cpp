#include "MainWindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QLabel>
#include <QMenuBar>
#include <QPushButton>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QVBoxLayout>

#include "app/Theme.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{

    Theme::apply(m_settings.darkTheme() ? Theme::Mode::Dark : Theme::Mode::Light);

    setWindowTitle(tr("NotesCode"));
    setupUi();
    setupMenus();
    restoreLayout();
    updateVaultLabel();
}

void MainWindow::setupUi()
{

    m_splitter = new QSplitter(Qt::Horizontal, this);

    auto *leftPlaceholder = new QLabel(tr("File tree goes here\n(stage 2)"), m_splitter);
    leftPlaceholder->setAlignment(Qt::AlignCenter);
    leftPlaceholder->setEnabled(false);

    m_tabs = new QTabWidget(m_splitter);
    m_tabs->setDocumentMode(true);
    m_tabs->addTab(createWelcomePage(), tr("Welcome"));

    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({240, 760});

    setCentralWidget(m_splitter);

    m_vaultLabel = new QLabel(this);
    statusBar()->addWidget(m_vaultLabel);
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

    m_settings.setVaultPath(path);
    updateVaultLabel();

}

void MainWindow::setDarkTheme(bool enabled)
{
    m_settings.setDarkTheme(enabled);
    Theme::apply(enabled ? Theme::Mode::Dark : Theme::Mode::Light);
}

void MainWindow::updateVaultLabel()
{
    const QString path = m_settings.vaultPath();

    m_vaultLabel->setText(path.isEmpty()
                              ? tr("No vault selected")
                              : tr("Vault: %1").arg(QDir::toNativeSeparators(path)));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_settings.setWindowGeometry(saveGeometry());
    m_settings.setSplitterState(m_splitter->saveState());

    QMainWindow::closeEvent(event);
}
