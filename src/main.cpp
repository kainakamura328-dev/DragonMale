#include <QApplication>
#include "ui/MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("DragonMale Translate");
    QApplication::setOrganizationName("DragonMale");

    MainWindow window;
    window.show();
    return app.exec();
}
