#include <QApplication>
#include <QPushButton>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QPushButton quit(QObject::tr("Quit"));
    QObject::connect(&quit, &QPushButton::clicked, &app, &QApplication::quit);
    quit.resize(200, 80);
    quit.show();
    return app.exec();
}