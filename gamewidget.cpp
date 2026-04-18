#include "gamewidget.h"
#include <QMessageBox>
#include <QRandomGenerator>
#include <algorithm>

GameWidget::GameWidget(QWidget *parent)
    : QWidget(parent)
{
    currentRole = Villager;
    playerPos = {400, 300};
    playerSpeed = 6;

    arrowCount = 0;  // 初始弓箭为0，只能靠捡
    score = 0;
    friendlyFireCount = 0;

    setFocusPolicy(Qt::StrongFocus);

    mirrorObjs = {
        {{20, 20}, 3, true},
        {{780, 20}, 3, true},
        {{20, 580}, 3, true},
        {{780, 580}, 3, true}
    };

    showStartDialog();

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
}

void GameWidget::showStartDialog()
{
    QString s = R"(
【游戏规则】
初始身份：普通镇民

【镇民】
WASD移动
方向键 → 发射弓箭
初始没有弓箭，拾取箭包一次获得3支
被镜像人碰到 → 直接死亡
触碰到镜子 → 变为镜像人

【镜像人】
空格攻击（范围扩大两倍）
击杀镇民 +3分，破坏弓箭 +1分
攻击命中同类 = 误杀
误杀3次 → 净化变回镇民
NPC直线来回移动
)";
    QMessageBox::information(this, "游戏告示", s);
}

void GameWidget::spawnFromMirror()
{
    if (mirrors.size() >= 6) return;

    QVector<MirrorObj> alive;
    for (auto& m : mirrorObjs)
        if (m.alive) alive.append(m);
    if (alive.isEmpty()) return;

    int idx = QRandomGenerator::global()->bounded(alive.size());
    int dx = QRandomGenerator::global()->bounded(2) ? 1 : -1;
    int dy = QRandomGenerator::global()->bounded(2) ? 1 : -1;

    mirrors.append(MirrorNPC{alive[idx].pos, 3, dx, dy});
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

    checkCollisions();
    update();
}

void GameWidget::checkCollisions()
{
    auto dist = [](QPoint a, QPoint b){ return (a-b).manhattanLength(); };

    // 捡箭包：一次 +3 弓箭
    if (currentRole == Villager) {
        for (int i = packs.size()-1; i >= 0; --i) {
            if (dist(playerPos, packs[i].pos) < 25) {
                packs.removeAt(i);
                arrowCount += 3;
            }
        }
    }

    // 碰到镜子 → 变镜像人
    if (currentRole == Villager) {
        for (auto& m : mirrorObjs) {
            if (m.alive && dist(playerPos, m.pos) < 30) {
                currentRole = MirrorPlayer;
                QMessageBox::information(this, "转化", "你触碰到镜子，成为镜像人！");
                return;
            }
        }
    }

    // 被镜像人碰到 → 直接死亡
    if (currentRole == Villager) {
        for (int mi = mirrors.size()-1; mi >=0; --mi) {
            if (dist(playerPos, mirrors[mi].pos) < 24) {
                QMessageBox::information(this, "提示", "已死亡");
                playerPos = {400, 300};
                return;
            }
        }
    }

    // 弓箭击中逻辑
    if (currentRole == Villager) {
        for (int ai = arrows.size()-1; ai >=0; --ai) {
            auto& a = arrows[ai];
            bool hit = false;

            for (auto& m : mirrorObjs) {
                if (m.alive && dist(a.pos, m.pos) < 25) {
                    m.hp--;
                    if (m.hp <=0) { m.alive = false; score +=10; }
                    arrows.removeAt(ai); hit = true; break;
                }
            }
            if (hit) continue;

            for (int mi = mirrors.size()-1; mi >=0; --mi) {
                if (dist(a.pos, mirrors[mi].pos) < 22) {
                    mirrors[mi].hp--;
                    if (mirrors[mi].hp <=0) { mirrors.removeAt(mi); score +=3; }
                    arrows.removeAt(ai); hit = true; break;
                }
            }
        }
    }

    // 镜像人攻击
    if (currentRole == MirrorPlayer) {
        for (int ai = attacks.size()-1; ai >=0; --ai) {
            auto& atk = attacks[ai];
            for (int vi = villagers.size()-1; vi >=0; --vi) {
                if (dist(atk.pos, villagers[vi].pos) < 50) {
                    villagers.removeAt(vi); score +=3;
                }
            }
            for (int mi = mirrors.size()-1; mi >=0; --mi) {
                if (dist(atk.pos, mirrors[mi].pos) < 50) {
                    mirrors.removeAt(mi); friendlyFireCount++; score -=3;
                }
            }
        }

        // 镜像人吃箭包
        for (int pi = packs.size()-1; pi >=0; --pi) {
            if (dist(playerPos, packs[pi].pos) < 25) {
                packs.removeAt(pi); score +=1;
            }
        }

        // 误杀3次净化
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
    p.fillRect(rect(), QColor(245,245,245));

    p.setBrush(Qt::yellow);
    for (auto& pack : packs) p.drawEllipse(pack.pos,6,6);

    p.setPen(Qt::black);
    for (auto& a : arrows) p.drawLine(a.pos, a.pos + QPoint(a.dx,a.dy)*2);

    p.setPen(QPen(Qt::darkRed,2));
    p.setBrush(Qt::NoBrush);
    for (auto& a : attacks) p.drawEllipse(a.pos,50,50);

    p.setBrush(Qt::cyan);
    for (auto& m : mirrorObjs)
        if (m.alive) p.drawRect(m.pos.x()-12,m.pos.y()-12,24,24);

    p.setBrush(Qt::red);
    for (auto& m : mirrors) p.drawEllipse(m.pos,10,10);

    p.setBrush(Qt::green);
    for (auto& v : villagers) p.drawEllipse(v.pos,10,10);

    p.setBrush(currentRole == Villager ? Qt::blue : Qt::darkRed);
    p.drawEllipse(playerPos,12,12);

    drawInfo(p);
}