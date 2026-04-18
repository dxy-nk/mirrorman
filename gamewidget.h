#ifndef GAMEWIDGET_H
#define GAMEWIDGET_H

#include <QWidget>
#include <QTimer>
#include <QVector>
#include <QPoint>
#include <QKeyEvent>
#include <QPainter>

class GameWidget : public QWidget
{
    Q_OBJECT
public:
    explicit GameWidget(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private slots:
    void gameUpdate();
    void spawnFromMirror();
    void spawnVillagerNPC();
    void spawnArrowPack();

private:
    enum Role { Villager, MirrorPlayer };
    Role currentRole;

    QPoint playerPos;
    int playerSpeed;

    struct Arrow {
        QPoint pos;
        int dx, dy;
        int life;
    };
    QVector<Arrow> arrows;
    int arrowCount;
    int crossbowCount;

    struct Attack {
        QPoint pos;
        int timer;
    };
    QVector<Attack> attacks;

    struct ArrowPack {
        QPoint pos;
    };
    QVector<ArrowPack> packs;

    struct MirrorNPC {
        QPoint pos;
        int hp;
        int dx;
        int dy;
    };
    QVector<MirrorNPC> mirrors;

    struct VillagerNPC {
        QPoint pos;
        int dx;
        int dy;
    };
    QVector<VillagerNPC> villagers;

    struct MirrorObj {
        QPoint pos;
        int hp;
        bool alive;
    };
    QVector<MirrorObj> mirrorObjs;

    int score;
    int friendlyFireCount;

    QTimer* gameTimer;
    QTimer* spawnMirrorTimer;
    QTimer* spawnVillagerTimer;
    QTimer* spawnPackTimer;

    void showStartDialog();
    void shoot(int dx, int dy);
    void attack();
    void checkCollisions();
    void drawInfo(QPainter& p);
    void shootCrossbow(int dx, int dy);
};

#endif