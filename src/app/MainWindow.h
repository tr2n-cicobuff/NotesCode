#pragma once

#include <QList>
#include <QMainWindow>

#include "app/Settings.h"

class EditorTabs;
class FileTree;
class FindBar;
class QAction;
class QCloseEvent;
class QLabel;
class QSplitter;
class QStackedWidget;
class Vault;

class MainWindow : public QMainWindow
{

    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:

    void closeEvent(QCloseEvent *event) override;

private slots:

    void makeTask();
    void toggleTask();
    void openTasks();

    void chooseVault();
    void setDarkTheme(bool enabled);

    void showFind();
    void showReplace();
    void findNext();
    void findPrevious();
    void toggleComment();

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
    EditorTabs *m_tabs = nullptr;
    FindBar *m_findBar = nullptr;
    QLabel *m_vaultLabel = nullptr;
    QAction *m_darkThemeAction = nullptr;
    QList<QAction *> m_vaultActions;
};
