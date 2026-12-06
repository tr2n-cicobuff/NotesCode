#pragma once

#include <QMainWindow>

#include "app/Settings.h"

class QAction;
class QCloseEvent;
class QLabel;
class QSplitter;
class QTabWidget;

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
    void updateVaultLabel();
    QWidget *createWelcomePage();

    Settings m_settings;

    QSplitter *m_splitter = nullptr;
    QTabWidget *m_tabs = nullptr;
    QLabel *m_vaultLabel = nullptr;
    QAction *m_darkThemeAction = nullptr;
};
