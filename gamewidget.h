#ifndef GAMEWIDGET_H
#define GAMEWIDGET_H

#include <QWidget>
#include <QTimer>
#include <QVector>
#include <QPoint>
#include <QKeyEvent>
#include <QPainter>
#include <QPixmap>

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
        int life; // 修复：确保life成员存在
    };
    QVector<Arrow> arrows;
    int arrowCount;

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

    int score;
    int friendlyFireCount;

    QTimer* gameTimer;
    QTimer* spawnMirrorTimer;
    QTimer* spawnVillagerTimer;
    QTimer* spawnPackTimer;

    void resetGame();
    void shoot(int dx, int dy);
    void attack();
    void checkCollisions();
    void drawInfo(QPainter& p);
    void checkCornerTransform();
    // 自定义图片
    QPixmap img_villager_player;
    QPixmap img_mirror_player;
    QPixmap img_mirror_npc;
    QPixmap img_villager_npc;
    QPixmap img_arrow;
    QPixmap img_bg;
};

#endif