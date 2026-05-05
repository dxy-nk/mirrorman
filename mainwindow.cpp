#include "mainwindow.h"
#include "gamewidget.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("全球高考-镜像人");
    gameWidget = new GameWidget(this);
    setCentralWidget(gameWidget);
    setFixedSize(800, 600);
}

MainWindow::~MainWindow()
{
}