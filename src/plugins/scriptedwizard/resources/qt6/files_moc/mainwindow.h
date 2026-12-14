#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>

class QLabel;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

signals:
    void greetRequested();

private slots:
    void onGreetButtonClicked();
    void onGreetRequested();

private:
    QLabel *m_statusLabel;
};

#endif