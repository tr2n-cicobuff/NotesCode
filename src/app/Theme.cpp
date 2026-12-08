#include "Theme.h"

#include <QApplication>
#include <QColor>
#include <QPalette>
#include <QStyleFactory>

#include "app/Platform.h"

namespace {

struct Colors {
    QColor window;
    QColor base;
    QColor alternate;
    QColor text;
    QColor mutedText;
    QColor accent;
    QColor accentText;
    QColor button;
};

Colors lightColors()
{
    return {
        QColor("#FAF8F2"),
        QColor("#FFFFFF"),
        QColor("#F2F0E8"),
        QColor("#2B2B2B"),
        QColor("#8A8A80"),
        QColor("#7C9A7E"),
        QColor("#FFFFFF"),
        QColor("#EEECE4"),
    };
}

Colors darkColors()
{
    return {
        QColor("#16181A"),
        QColor("#1E2124"),
        QColor("#23272A"),
        QColor("#E4E6E3"),
        QColor("#80868A"),
        QColor("#4FA36B"),
        QColor("#0F1411"),
        QColor("#2A2E31"),
    };
}

QPalette makePalette(const Colors &c)
{

    QPalette p;
    p.setColor(QPalette::Window, c.window);
    p.setColor(QPalette::WindowText, c.text);
    p.setColor(QPalette::Base, c.base);
    p.setColor(QPalette::AlternateBase, c.alternate);
    p.setColor(QPalette::Text, c.text);
    p.setColor(QPalette::PlaceholderText, c.mutedText);
    p.setColor(QPalette::Button, c.button);
    p.setColor(QPalette::ButtonText, c.text);
    p.setColor(QPalette::Highlight, c.accent);
    p.setColor(QPalette::HighlightedText, c.accentText);
    p.setColor(QPalette::ToolTipBase, c.base);
    p.setColor(QPalette::ToolTipText, c.text);
    p.setColor(QPalette::Link, c.accent);

    p.setColor(QPalette::Disabled, QPalette::Text, c.mutedText);
    p.setColor(QPalette::Disabled, QPalette::WindowText, c.mutedText);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, c.mutedText);
    return p;
}

QString makeStyleSheet(const Colors &c)
{
    return QStringLiteral(
               "QSplitter::handle { background: %1; }"

               "QTabBar { qproperty-drawBase: 0; }"
               "QTabWidget::pane { border: none; border-top: 1px solid %1; }"

               "QTabBar::tab { padding: 6px 12px; border: none; border-bottom: 2px solid transparent; }"
               "QTabBar::tab:selected { border-bottom: 2px solid %2; }"

               "QToolButton#tabCloseButton { border: none; border-radius: 4px;"
               "  padding: 0px 5px 2px 5px; color: %6; background: transparent; }"
               "QToolButton#tabCloseButton:hover { background: %1; color: %4; }"
               "QPushButton {"
               "  background: %3; color: %4;"
               "  border: 1px solid %1; border-radius: 6px;"
               "  padding: 6px 16px; }"
               "QPushButton:hover { border-color: %2; }"
               "QPushButton:pressed { background: %2; color: %5; }")
        .arg(c.alternate.name(), c.accent.name(), c.button.name(),
             c.text.name(), c.accentText.name(), c.mutedText.name());
}

QString makeCompactStyleSheet(const Colors &c)
{
    return QStringLiteral(
               "QTabBar::tab { padding: 12px 16px; }"
               "QToolButton#tabCloseButton { padding: 6px 10px 8px 10px; font-size: 18px; }"
               "QTreeView::item { padding: 10px 4px; }"
               "QToolBar { spacing: 6px; }"
               "QToolBar QToolButton { padding: 10px 14px; }"
               "QMenuBar::item { padding: 10px 12px; }"
               "QMenu::item { padding: 12px 28px; }"
               "QPushButton { padding: 10px 16px; min-height: 28px; }"
               "QLineEdit { padding: 8px; }"

               "QToolButton#extraKey { background: %1; border: 1px solid %2; border-radius: 6px;"
               "  min-width: 34px; padding: 10px 6px; font-size: 16px; }"
               "QToolButton#extraKey:pressed { background: %3; }"
               "QScrollBar:vertical { width: 14px; }")
        .arg(c.button.name(), c.alternate.name(), c.accent.name());
}

}

namespace Theme {

void apply(Mode mode)
{

    QApplication::setStyle(QStyleFactory::create("Fusion"));

    const Colors colors = (mode == Mode::Dark) ? darkColors() : lightColors();
    QApplication::setPalette(makePalette(colors));
    QString sheet = makeStyleSheet(colors);
    if (Platform::compactLayout()) {
        sheet += makeCompactStyleSheet(colors);
    }
    qApp->setStyleSheet(sheet);
}

}
