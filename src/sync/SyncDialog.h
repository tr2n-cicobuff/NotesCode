#pragma once

#include <QDialog>

#include "sync/SyncEngine.h"

class QLabel;
class QLineEdit;
class QPushButton;

class SyncDialog : public QDialog
{
    Q_OBJECT

public:

    SyncDialog(SyncEngine *engine, const QString &repo, const QString &branch, const QString &token,
               QWidget *parent = nullptr);

    QString repo() const;
    QString branch() const;
    QString token() const;

private slots:
    void testConnection();

private:
    SyncEngine *m_engine;
    QLineEdit *m_repo;
    QLineEdit *m_branch;
    QLineEdit *m_token;
    QPushButton *m_testButton;
    QLabel *m_status;
};
