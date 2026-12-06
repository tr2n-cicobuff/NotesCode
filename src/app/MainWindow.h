#pragma once

#include <QMainWindow>

#include "app/Settings.h"

class FileTree;
class QAction;
class QCloseEvent;
class QLabel;
class QSplitter;
class QStackedWidget;
class QTabWidget;
class Vault;

class MainWindow : public QMainWindow
{

    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:

    void closeEvent(QCloseEvent *event) override;

private slots:

    void chooseVault();
    void setDarkTheme(bool enabled);

private:
    void setupUi();
    void setupMenus();
    void restoreLayout();

    void updateVaultState();
    QWidget *createWelcomePage();

    Settings m_settings;

    Vault *m_vault = nullptr;
    FileTree *m_fileTree = nullptr;
    QStackedWidget *m_leftStack = nullptr;
    QSplitter *m_splitter = nullptr;
    QTabWidget *m_tabs = nullptr;
    QLabel *m_vaultLabel = nullptr;
    QAction *m_darkThemeAction = nullptr;
};
