#include <QApplication>

#include "app/MainWindow.h"

int main(int argc, char *argv[])
{

    QApplication app(argc, argv);

    QApplication::setOrganizationName("NotesCode");
    QApplication::setApplicationName("NotesCode");
    QApplication::setApplicationVersion("0.1");

    MainWindow window;
    window.show();

    return app.exec();
}
