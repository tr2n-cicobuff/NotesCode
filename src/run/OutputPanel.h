#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

class OutputPanel : public QWidget
{
    Q_OBJECT

public:
    explicit OutputPanel(QWidget *parent = nullptr);

    void appendOutput(const QString &text, bool isError);

    void appendInfo(const QString &text);
    void clear();

    void setRunning(bool running);

    void setTitle(const QString &title);

signals:
    void stopRequested();
    void closeRequested();
    void inputSubmitted(const QString &line);
    void endOfInputRequested();

private:
    void appendText(const QString &text, const QColor &color, bool italic);
    bool isDark() const;

    QLabel *m_title = nullptr;
    QPushButton *m_stop = nullptr;
    QPlainTextEdit *m_view = nullptr;
    QLineEdit *m_input = nullptr;
    QPushButton *m_eof = nullptr;
};
