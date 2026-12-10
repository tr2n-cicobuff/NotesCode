#pragma once

#include <QDialog>

class QLabel;

class TermuxDialog : public QDialog
{
    Q_OBJECT

public:
    TermuxDialog(const QString &token, QWidget *parent = nullptr);

    static QString setupCommand();

    static QString startCommand(const QString &token);

private:
    void testConnection();

    QString m_token;
    QLabel *m_status = nullptr;
};
