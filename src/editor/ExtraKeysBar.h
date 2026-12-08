#pragma once

#include <QWidget>

class ExtraKeysBar : public QWidget
{
    Q_OBJECT

public:
    explicit ExtraKeysBar(QWidget *parent = nullptr);

signals:
    void tabRequested();
    void backtabRequested();
    void undoRequested();
    void redoRequested();
    void textRequested(const QString &text);

private:
    QWidget *makeButton(const QString &label, const QString &tip);
};
