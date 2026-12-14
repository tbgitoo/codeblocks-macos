#include "mainwindow.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
    , m_statusLabel(nullptr)
{
    auto *layout = new QVBoxLayout(this);

    m_statusLabel = new QLabel(tr("Press the button."), this);
    m_statusLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_statusLabel);

    auto *greetButton = new QPushButton(tr("Greet"), this);
    layout->addWidget(greetButton);

    connect(greetButton, &QPushButton::clicked, this, &MainWindow::onGreetButtonClicked);
    connect(this, &MainWindow::greetRequested, this, &MainWindow::onGreetRequested);

    setWindowTitle(tr("Qt6 (MOC)"));
    resize(360, 140);
}

void MainWindow::onGreetButtonClicked()
{
    emit greetRequested();
}

void MainWindow::onGreetRequested()
{
    m_statusLabel->setText(tr("Hello from a custom MOC slot."));
    setWindowTitle(tr("Qt6 — MOC signal/slot worked"));
}