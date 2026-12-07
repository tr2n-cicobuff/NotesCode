#pragma once

#include <QPointer>
#include <QTabWidget>

class TextEditor;

class EditorTabs : public QTabWidget
{
    Q_OBJECT

public:
    explicit EditorTabs(QWidget *parent = nullptr);

    void setWelcomePage(QWidget *page, const QString &title, bool alwaysVisible = true);

    bool hasFile(const QString &path) const { return indexOfPath(path) >= 0; }

    int fileCount() const;

    QWidget *takePage(int index);
    void adoptPage(QWidget *page);

    QList<QWidget *> filePages() const;

    QList<TextEditor *> editors() const;

    QString pathAt(int index) const { return (index >= 0 && index < count()) ? pathOfTab(index) : QString(); }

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

    void moveToOtherPaneRequested(QWidget *page);

protected:

    void tabInserted(int index) override;
    void tabRemoved(int index) override;

private slots:
    void closeTab(int index);

private:
    int indexOfPath(const QString &path) const;
    void connectEditor(TextEditor *editor);
    void syncPlaceholder();
    void showTabMenu(const QPoint &position);
    QString pathOfTab(int index) const;
    void applyPath(int index, const QString &path);
    void addCloseButton(QWidget *page);
    void updateTabText(int index);
    QWidget *createFallbackPage(const QString &path, const QString &description);

    QWidget *m_welcomePage = nullptr;
    bool m_alwaysVisible = true;
    bool m_syncing = false;
};
