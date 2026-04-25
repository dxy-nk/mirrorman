#include "gamewidget.h"
#include <QMessageBox>
#include <QRandomGenerator>
#include <algorithm>
#include <QKeyEvent>
#include <QPainter>
#include <QPen>

GameWidget::GameWidget(QWidget *parent)
    : QWidget(parent)
{
    currentRole = Villager;
    playerPos = {400, 300};
    playerSpeed = 6;

    arrowCount = 0;
    score = 0;
    friendlyFireCount = 0;

    setFocusPolicy(Qt::StrongFocus);

    gameTimer = new QTimer(this);
    spawnMirrorTimer = new QTimer(this);
    spawnVillagerTimer = new QTimer(this);
    spawnPackTimer = new QTimer(this);

    connect(gameTimer, &QTimer::timeout, this, &GameWidget::gameUpdate);
    connect(spawnMirrorTimer, &QTimer::timeout, this, &GameWidget::spawnFromMirror);
    connect(spawnVillagerTimer, &QTimer::timeout, this, &GameWidget::spawnVillagerNPC);
    connect(spawnPackTimer, &QTimer::timeout, this, &GameWidget::spawnArrowPack);

    gameTimer->start(30);
    spawnMirrorTimer->start(6000);
    spawnVillagerTimer->start(6000);
    spawnPackTimer->start(5000);
    // 图片加载
    img_bg.load(":/img/bg.png");
    img_villager_player.load(":/img/villager_player.png");
    img_mirror_player.load(":/img/mirror_player.png");
    img_mirror_npc.load(":/img/mirror_npc.png");
    img_villager_npc.load(":/img/villager_npc.png");
    img_arrow.load(":/img/arrow.png");

    // 背景、弓箭：允许拉伸
    img_bg = img_bg.scaled(800, 600, Qt::IgnoreAspectRatio);
    img_arrow = img_arrow.scaled(20, 10, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    img_villager_player = img_villager_player.scaled(40, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    img_mirror_player   = img_mirror_player.scaled(40, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    img_mirror_npc      = img_mirror_npc.scaled(40, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    img_villager_npc    = img_villager_npc.scaled(40, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

void GameWidget::resetGame()
{
    currentRole = Villager;
    playerPos = {400, 300};
    arrowCount = 0;
    score = 0;
    friendlyFireCount = 0;
    arrows.clear();
    attacks.clear();
    packs.clear();
    mirrors.clear();
    villagers.clear();
}

void GameWidget::spawnFromMirror()
{
    if (mirrors.size() >= 6) return;

    int dx = QRandomGenerator::global()->bounded(2) ? 1 : -1;
    int dy = QRandomGenerator::global()->bounded(2) ? 1 : -1;
    QPoint spawnPos;
    int rand = QRandomGenerator::global()->bounded(4);
    switch(rand){
    case 0: spawnPos = {20,20}; break;
    case 1: spawnPos = {780,20}; break;
    case 2: spawnPos = {20,580}; break;
    case 3: spawnPos = {780,580}; break;
    default: spawnPos = {400,300}; break;
    }
    mirrors.append(MirrorNPC{spawnPos, 3, dx, dy});
}

void GameWidget::spawnVillagerNPC()
{
    if (villagers.size() >= 10) return;

    int dx = QRandomGenerator::global()->bounded(2) ? 1 : -1;
    int dy = QRandomGenerator::global()->bounded(2) ? 1 : -1;
    villagers.append(VillagerNPC{{
                                     QRandomGenerator::global()->bounded(700)+50,
                                     QRandomGenerator::global()->bounded(500)+50
                                 }, dx, dy});
}

void GameWidget::spawnArrowPack()
{
    packs.append(ArrowPack{{
        QRandomGenerator::global()->bounded(700)+50,
        QRandomGenerator::global()->bounded(500)+50
    }});
}

void GameWidget::shoot(int dx, int dy)
{
    if (currentRole != Villager || arrowCount <= 0) return;
    arrowCount--;
    arrows.append(Arrow{playerPos, dx*8, dy*8, 100});
}

void GameWidget::attack()
{
    if (currentRole != MirrorPlayer) return;
    attacks.append(Attack{playerPos, 12});
}

void GameWidget::checkCornerTransform()
{
    if(currentRole != Villager) return;

    int x = playerPos.x();
    int y = playerPos.y();
    const int detectRange = 80;

    bool topLeft = (x < detectRange && y < detectRange);
    bool topRight = (x > 800-detectRange && y < detectRange);
    bool bottomLeft = (x < detectRange && y > 600-detectRange);
    bool bottomRight = (x > 800-detectRange && y > 600-detectRange);

    if(topLeft || topRight || bottomLeft || bottomRight){
        currentRole = MirrorPlayer;
        QMessageBox::information(this, "转化", "考生进入镜子，变成镜像人");
    }
}

void GameWidget::gameUpdate()
{
    for (auto& a : arrows) {
        a.pos += {a.dx, a.dy};
        a.life--;
    }
    arrows.erase(std::remove_if(arrows.begin(), arrows.end(),
                                [](const Arrow& a){ return a.life <= 0; }), arrows.end());

    for (auto& a : attacks) a.timer--;
    attacks.erase(std::remove_if(attacks.begin(), attacks.end(),
                                 [](const Attack& a){ return a.timer <= 0; }), attacks.end());

    for (auto& m : mirrors) {
        if (currentRole == Villager) {
            int dx = playerPos.x() - m.pos.x();
            int dy = playerPos.y() - m.pos.y();
            if (dx != 0) dx /= abs(dx);
            if (dy != 0) dy /= abs(dy);
            if (QRandomGenerator::global()->bounded(2) == 0)
                m.pos += {dx, dy};
        } else {
            m.pos += {m.dx, m.dy};
            if (m.pos.x() < 0 || m.pos.x() > 800) m.dx *= -1;
            if (m.pos.y() < 0 || m.pos.y() > 600) m.dy *= -1;
        }
    }

    for (auto& v : villagers) {
        v.pos += {v.dx, v.dy};
        if (v.pos.x() < 0 || v.pos.x() > 800) v.dx *= -1;
        if (v.pos.y() < 0 || v.pos.y() > 600) v.dy *= -1;
    }

    checkCornerTransform();
    checkCollisions();
    update();
}

void GameWidget::checkCollisions()
{
    auto dist = [](QPoint a, QPoint b){ return (a-b).manhattanLength(); };

    if (currentRole == Villager) {
        for (int i = packs.size()-1; i >= 0; --i) {
            if (dist(playerPos, packs[i].pos) < 25) {
                packs.removeAt(i);
                arrowCount += 3;
            }
        }
    }

    if (currentRole == Villager) {
        for (int mi = mirrors.size()-1; mi >=0; --mi) {
            if (dist(playerPos, mirrors[mi].pos) < 24) {
                QString text = QString("考生遭遇一名饥饿的镜像人，宣告死亡。\n本局得分：%1\n再来一局？").arg(score);
                auto btn = QMessageBox::question(this, "死亡", text, QMessageBox::Yes|QMessageBox::No);
                if(btn == QMessageBox::Yes){
                    resetGame();
                }else{
                    close();
                }
                return;
            }
        }
    }

    if (currentRole == Villager) {
        for (int ai = arrows.size()-1; ai >=0; --ai) {
            auto& a = arrows[ai];
            for (int mi = mirrors.size()-1; mi >=0; --mi) {
                if (dist(a.pos, mirrors[mi].pos) < 22) {
                    mirrors[mi].hp--;
                    if (mirrors[mi].hp <=0) { mirrors.removeAt(mi); score +=3; }
                    arrows.removeAt(ai);
                    break;
                }
            }
        }
    }

    if (currentRole == MirrorPlayer) {
        for (int ai = attacks.size()-1; ai >=0; --ai) {
            auto& atk = attacks[ai];
            for (int vi = villagers.size()-1; vi >=0; --vi) {
                if (dist(atk.pos, villagers[vi].pos) < 80) {
                    villagers.removeAt(vi); score +=3;
                }
            }
            for (int mi = mirrors.size()-1; mi >=0; --mi) {
                if (dist(atk.pos, mirrors[mi].pos) < 50) {
                    mirrors.removeAt(mi); friendlyFireCount++; score -=3;
                }
            }
        }

        if (friendlyFireCount >= 3) {
            currentRole = Villager;
            QMessageBox::information(this, "净化", "你已净化，恢复为镇民！");
            friendlyFireCount = 0;
            arrowCount += 3;
        }
    }
}

void GameWidget::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_W) playerPos.ry() -= playerSpeed;
    if (e->key() == Qt::Key_S) playerPos.ry() += playerSpeed;
    if (e->key() == Qt::Key_A) playerPos.rx() -= playerSpeed;
    if (e->key() == Qt::Key_D) playerPos.rx() += playerSpeed;

    if (e->key() == Qt::Key_Up)    shoot(0,-1);
    if (e->key() == Qt::Key_Down)  shoot(0,1);
    if (e->key() == Qt::Key_Left)  shoot(-1,0);
    if (e->key() == Qt::Key_Right) shoot(1,0);

    if (e->key() == Qt::Key_Space) attack();

    playerPos.rx() = qBound(0, playerPos.x(), 800);
    playerPos.ry() = qBound(0, playerPos.y(), 600);
}

void GameWidget::drawInfo(QPainter& p)
{
    QString role = currentRole == Villager ? "镇民" : "镜像人";
    p.drawText(10, 20, QString("身份：%1 | 分数：%2").arg(role).arg(score));

    if (currentRole == Villager) {
        p.drawText(10, 40, QString("弓箭：%1").arg(arrowCount));
    } else {
        p.drawText(10, 40, QString("误杀：%1/3").arg(friendlyFireCount));
    }
}

void GameWidget::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e);
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    // 背景图
    p.drawPixmap(0, 0, img_bg);

    // 箭包：保留黄色小圆 不变
    if(currentRole == Villager){
        p.setBrush(Qt::yellow);
        for (auto& pack : packs)
            p.drawEllipse(pack.pos,6,6);
    }

    // 【移除原有弓箭线段】只用弓箭图片 + 方向旋转
    for (auto& a : arrows)
    {
        p.save();
        p.translate(a.pos);
        // 根据飞行方向旋转箭头
        if(a.dx > 0)      p.rotate(0);
        else if(a.dx < 0) p.rotate(180);
        else if(a.dy < 0) p.rotate(270);
        else if(a.dy > 0) p.rotate(90);

        // 居中绘制弓箭图片
        p.drawPixmap(-10, -5, img_arrow);
        p.restore();
    }

    // 攻击红圈 保留原版
    p.setPen(QPen(Qt::darkRed,2));
    p.setBrush(Qt::NoBrush);
    for (auto& atk : attacks)
        p.drawEllipse(atk.pos,60,60);

    // 镜像NPC
    for (auto& m : mirrors)
    {
        QRect npcRect(m.pos.x()-20, m.pos.y()-40, 40, 80);
        p.drawPixmap(npcRect, img_mirror_npc);
    }

    // 村民NPC
    if(currentRole == MirrorPlayer){
        for (auto& v : villagers)
        {
            QRect npcRect(v.pos.x()-20, v.pos.y()-40, 40, 80);
            p.drawPixmap(npcRect, img_villager_npc);
        }
    }

    // 玩家
    if(currentRole == Villager)
    {
        QRect playerRect(playerPos.x()-20, playerPos.y()-40, 40, 80);
        p.drawPixmap(playerRect, img_villager_player);
    }
    else
    {
        QRect playerRect(playerPos.x()-20, playerPos.y()-40, 40, 80);
        p.drawPixmap(playerRect, img_mirror_player);
    }

    // 界面文字
    drawInfo(p);
}