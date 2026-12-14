#include <QApplication>
#include <QPushButton>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QPushButton quit(QObject::tr("Quit"));
    quit.setWindowTitle(QObject::tr("Qt6"));
    quit.resize(200, 80);
    QObject::connect(&quit, &QPushButton::clicked, &app, &QApplication::quit);
    quit.show();

    return app.exec();
}