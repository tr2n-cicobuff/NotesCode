#include "editor/ExtraKeysBar.h"

#include <QHBoxLayout>
#include <QScrollArea>
#include <QScroller>
#include <QToolButton>

ExtraKeysBar::ExtraKeysBar(QWidget *parent)
    : QWidget(parent)
{

    auto *row = new QWidget;
    auto *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(4, 2, 4, 2);
    rowLayout->setSpacing(4);

    auto add = [&](const QString &label, const QString &tip, auto signalCall) {
        auto *button = qobject_cast<QToolButton *>(makeButton(label, tip));
        connect(button, &QToolButton::clicked, this, signalCall);
        rowLayout->addWidget(button);
    };

    add(QStringLiteral("Tab"), tr("Indent"), [this] { emit tabRequested(); });
    add(QStringLiteral("⇤"), tr("Unindent"), [this] { emit backtabRequested(); });
    add(QStringLiteral("↶"), tr("Undo"), [this] { emit undoRequested(); });
    add(QStringLiteral("↷"), tr("Redo"), [this] { emit redoRequested(); });

    const QStringList symbols = {
        QStringLiteral("{"), QStringLiteral("}"), QStringLiteral("("), QStringLiteral(")"),
        QStringLiteral("["), QStringLiteral("]"), QStringLiteral("<"), QStringLiteral(">"),
        QStringLiteral(";"), QStringLiteral(":"), QStringLiteral("\""), QStringLiteral("'"),
        QStringLiteral("="), QStringLiteral("+"), QStringLiteral("-"), QStringLiteral("*"),
        QStringLiteral("/"), QStringLiteral("\\"), QStringLiteral("#"), QStringLiteral("_"),
        QStringLiteral("&"), QStringLiteral("|"), QStringLiteral("!"), QStringLiteral("%"),
        QStringLiteral("$"), QStringLiteral("~"), QStringLiteral("`"), QStringLiteral("^"),
    };
    for (const QString &symbol : symbols) {
        add(symbol, QString(), [this, symbol] { emit textRequested(symbol); });
    }
    rowLayout->addStretch();

    auto *scroll = new QScrollArea(this);
    scroll->setWidget(row);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedHeight(row->sizeHint().height() + 4);

    QScroller::grabGesture(scroll->viewport(), QScroller::LeftMouseButtonGesture);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(scroll);
}

QWidget *ExtraKeysBar::makeButton(const QString &label, const QString &tip)
{
    auto *button = new QToolButton;
    button->setText(label);
    button->setToolTip(tip);
    button->setObjectName(QStringLiteral("extraKey"));

    button->setFocusPolicy(Qt::NoFocus);
    button->setAutoRepeat(false);
    return button;
}
