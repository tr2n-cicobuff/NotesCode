#pragma once

#include <QList>
#include <QMainWindow>

#include "app/Settings.h"

class EditorTabs;
class FileTree;
class FindBar;
class OutputPanel;
class Runner;
class QToolBar;
class QAction;
class QCloseEvent;
class QLabel;
class QSplitter;
class QStackedWidget;
class TextEditor;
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

    void runCurrentFile();
    void startRun(const QString &path, bool askForMissingTool);
    void stopRun();

    void setSplitEditor(bool enabled);
    void moveCurrentTabToOtherPane();
    void movePageToOtherPane(QWidget *page);
    void openFile(const QString &path);
    void onFocusChanged(QWidget *now);

private:
    void setupUi();
    void setupMenus();
    void restoreLayout();

    void updateVaultState();
    QWidget *createWelcomePage();

    EditorTabs *activeTabs() const;
    EditorTabs *otherPane(EditorTabs *pane) const;
    EditorTabs *paneOf(QWidget *page) const;

    TextEditor *editorForPath(const QString &path) const;

    Settings m_settings;

    Vault *m_vault = nullptr;
    FileTree *m_fileTree = nullptr;
    QStackedWidget *m_leftStack = nullptr;
    QSplitter *m_splitter = nullptr;
    EditorTabs *m_tabs = nullptr;
    EditorTabs *m_tabs2 = nullptr;
    QSplitter *m_paneSplitter = nullptr;
    EditorTabs *m_activePane = nullptr;
    QAction *m_splitAction = nullptr;
    QSplitter *m_rightSplitter = nullptr;
    OutputPanel *m_output = nullptr;
    Runner *m_runner = nullptr;
    QAction *m_runAction = nullptr;
    QAction *m_stopAction = nullptr;
    FindBar *m_findBar = nullptr;
    QLabel *m_vaultLabel = nullptr;
    QAction *m_darkThemeAction = nullptr;
    QList<QAction *> m_vaultActions;
};
