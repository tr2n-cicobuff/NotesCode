#pragma once

#include <QTabWidget>

class TextEditor;

class EditorTabs : public QTabWidget
{
    Q_OBJECT

public:
    explicit EditorTabs(QWidget *parent = nullptr);

    void setWelcomePage(QWidget *page, const QString &title);

    TextEditor *currentEditor() const;

    TextEditor *editorForPath(const QString &path) const;

    bool saveAll();

    bool closeAllFiles();

public slots:

    void openFile(const QString &path);

    void onPathRenamed(const QString &oldPath, const QString &newPath);

    void onPathAboutToBeTrashed(const QString &path);

    void onPathTrashed(const QString &path);

signals:

    void message(const QString &text);

private slots:
    void closeTab(int index);

private:
    int indexOfPath(const QString &path) const;
    QString pathOfTab(int index) const;
    void applyPath(int index, const QString &path);
    void addCloseButton(QWidget *page);
    void updateTabText(int index);
    QWidget *createFallbackPage(const QString &path, const QString &description);

    QWidget *m_welcomePage = nullptr;
};
