#pragma once

#include <QPointer>
#include <QTextDocument>
#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class TextEditor;

class FindBar : public QWidget
{
    Q_OBJECT

public:
    explicit FindBar(QWidget *parent = nullptr);

    void open(bool replace);

    void close();

    void setEditor(TextEditor *editor);

    bool isOpen() const { return isVisible(); }

    void findNext(bool forward);

protected:
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void onQueryChanged();
    void updateStatus();
    void onReplace();
    void onReplaceAll();

private:
    QTextDocument::FindFlags flags() const;
    void applyToEditor();
    void setReplaceVisible(bool visible);

    QPointer<TextEditor> m_editor;
    QLineEdit *m_find = nullptr;
    QLineEdit *m_replace = nullptr;
    QCheckBox *m_case = nullptr;
    QCheckBox *m_word = nullptr;
    QLabel *m_status = nullptr;
    QPushButton *m_replaceButton = nullptr;
    QPushButton *m_replaceAllButton = nullptr;
};
