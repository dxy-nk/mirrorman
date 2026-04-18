#include "mainwindow.h"
#include "gamewidget.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("布兰登镇镜像危机");
    gameWidget = new GameWidget(this);
    setCentralWidget(gameWidget);
    setFixedSize(800, 600);
}

MainWindow::~MainWindow()
{
}