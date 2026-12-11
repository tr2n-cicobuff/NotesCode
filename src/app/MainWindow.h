#pragma once

#include <QList>
#include <QMainWindow>

#include "app/Settings.h"
#include "sync/SyncEngine.h"

class EditorTabs;
class ExtraKeysBar;
class FileTree;
class FindBar;
class OutputPanel;
class Runner;
class RemoteRunner;
class RunnerBase;
class QTimer;
class QToolBar;
class QAction;
class QCloseEvent;
class QKeyEvent;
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

    void keyPressEvent(QKeyEvent *event) override;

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

    void startRemoteRun(const QString &path);

    void saveSession();

    bool restoreSession();
    void stopRun();

    void setSplitEditor(bool enabled);
    void moveCurrentTabToOtherPane();
    void movePageToOtherPane(QWidget *page);
    void openFile(const QString &path);
    void onFocusChanged(QWidget *now);

    void configureSync();
    void pullFromGitHub();
    void pushToGitHub();
    void onSyncFinished(const SyncEngine::Result &result);

    void checkExternalChanges();

private:
    void setupUi();
    void setupMenus();
    void restoreLayout();

    void showFilesPage(bool show);

    void updateVaultState();
    QWidget *createWelcomePage();

    EditorTabs *activeTabs() const;
    EditorTabs *otherPane(EditorTabs *pane) const;
    EditorTabs *paneOf(QWidget *page) const;

    TextEditor *editorForPath(const QString &path) const;

    bool prepareSync();
    SyncEngine::Config syncConfig() const;
    void startSync(bool push);

    Settings m_settings;

    Vault *m_vault = nullptr;
    FileTree *m_fileTree = nullptr;
    QStackedWidget *m_leftStack = nullptr;
    QSplitter *m_splitter = nullptr;
    QWidget *m_rightPane = nullptr;
    ExtraKeysBar *m_extraKeys = nullptr;
    QAction *m_filesAction = nullptr;
    EditorTabs *m_tabs = nullptr;
    EditorTabs *m_tabs2 = nullptr;
    QSplitter *m_paneSplitter = nullptr;
    EditorTabs *m_activePane = nullptr;
    QAction *m_splitAction = nullptr;
    QSplitter *m_rightSplitter = nullptr;
    OutputPanel *m_output = nullptr;
    Runner *m_runner = nullptr;
    RemoteRunner *m_remote = nullptr;

    RunnerBase *runner() const;
    QAction *m_runAction = nullptr;
    QAction *m_stopAction = nullptr;
    FindBar *m_findBar = nullptr;
    QLabel *m_vaultLabel = nullptr;
    QAction *m_darkThemeAction = nullptr;
    SyncEngine *m_sync = nullptr;
    QAction *m_pullAction = nullptr;
    QAction *m_pushAction = nullptr;
    QString m_syncTitle;
    QTimer *m_diskTimer = nullptr;
    bool m_checkingDisk = false;
    QList<QAction *> m_vaultActions;
};
