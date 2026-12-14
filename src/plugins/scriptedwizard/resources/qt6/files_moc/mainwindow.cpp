#include "mainwindow.h"

#include <QApplication>
#include <QPushButton>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    auto *quit = new QPushButton(tr("Quit"), this);
    layout->addWidget(quit);
    connect(quit, &QPushButton::clicked, qApp, &QApplication::quit);
    setWindowTitle(tr("Qt6"));
    resize(320, 120);
}