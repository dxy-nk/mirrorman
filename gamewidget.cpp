#include "gamewidget.h"
#include <QMessageBox>
#include <QRandomGenerator>
#include <algorithm>
#include <QKeyEvent>
#include <QPainter>
#include <QPen>
#include <QLabel>
#include <QPixmap>
#include <QDialog>
#include <QVBoxLayout>
#include <QPushButton>
#include <QInputDialog>
#include <QMouseEvent>

// 构造函数：初始化游戏窗口、玩家属性、定时器、图片资源
GameWidget::GameWidget(QWidget *parent)
    : QWidget(parent)
{
    // 设置窗口大小与标题
    this->setFixedSize(800, 600);
    this->setWindowTitle("镜像人");

    // 玩家初始状态：镇民、出生位置、移动速度
    currentRole = Villager;
    playerPos = {400, 300};
    playerSpeed = 6;

    // 游戏数值初始化
    arrowCount = 0;            // 初始弓箭数量
    score = 0;                 // 分数
    friendlyFireCount = 0;     // 误杀镜像人次数
    villagerKilledCount = 0;   // 杀死镇民计数
    spawnedMirrorCount = 0;    // 已生成的镜像人总数（全局最多5个）

    // 让窗口能捕获键盘事件
    setFocusPolicy(Qt::StrongFocus);

    // 创建游戏主循环与各类定时器
    gameTimer = new QTimer(this);
    spawnMirrorTimer = new QTimer(this);
    spawnVillagerTimer = new QTimer(this);
    spawnPackTimer = new QTimer(this);

    // 绑定定时器信号与槽函数
    connect(gameTimer, &QTimer::timeout, this, &GameWidget::gameUpdate);
    connect(spawnMirrorTimer, &QTimer::timeout, this, &GameWidget::spawnFromMirror);
    connect(spawnVillagerTimer, &QTimer::timeout, this, &GameWidget::spawnVillagerNPC);
    connect(spawnPackTimer, &QTimer::timeout, this, &GameWidget::spawnArrowPack);

    // 启动定时器：生成镜像人、村民、弓箭包
    spawnMirrorTimer->start(6000);
    spawnVillagerTimer->start(6000);
    spawnPackTimer->start(5000);

    // 加载图片资源
    img_bg.load(":/img/bg.png");
    img_villager_player.load(":/img/villager_player.png");
    img_mirror_player.load(":/img/mirror_player.png");
    img_mirror_npc.load(":/img/mirror_npc.png");
    img_villager_npc.load(":/img/villager_npc.png");
    img_arrow.load(":/img/arrow.png");

    // 图片缩放
    img_bg = img_bg.scaled(800, 600, Qt::IgnoreAspectRatio);
    img_arrow = img_arrow.scaled(20, 10, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    img_villager_player = img_villager_player.scaled(40, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    img_mirror_player   = img_mirror_player.scaled(40, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    img_mirror_npc      = img_mirror_npc.scaled(40, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    img_villager_npc    = img_villager_npc.scaled(40, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    // 六张背景图
    picNum = 1;
    guideImg = new QLabel(this);
    guideImg->setGeometry(0, 0, this->width(), this->height());
    guideImg->setScaledContents(true);
    guideImg->setStyleSheet("background-color:black;");
    guideImg->raise();
    guideImg->setPixmap(QPixmap(QString(":/img/%1.png").arg(picNum)));
    guideImg->show();

    this->setFocusPolicy(Qt::StrongFocus);
}

// 再来一局
void GameWidget::resetGame()
{
    currentRole = Villager;
    playerPos = {400, 300};
    arrowCount = 0;
    score = 0;
    friendlyFireCount = 0;
    villagerKilledCount = 0;
    spawnedMirrorCount = 0;

    // 清空所有实体
    arrows.clear();
    attacks.clear();
    packs.clear();
    mirrors.clear();
    villagers.clear();
}

// 生成镜像人NPC：全局只生成5个
void GameWidget::spawnFromMirror()
{
    if (spawnedMirrorCount >= 5) return;
    spawnedMirrorCount++;

    // 随机移动方向
    int dx = QRandomGenerator::global()->bounded(2) ? 1 : -1;
    int dy = QRandomGenerator::global()->bounded(2) ? 1 : -1;

    // 随机从四个角落之一出生
    QPoint spawnPos;
    int rand = QRandomGenerator::global()->bounded(4);
    switch(rand){
    case 0: spawnPos = {20,20}; break;
    case 1: spawnPos = {780,20}; break;
    case 2: spawnPos = {20,580}; break;
    case 3: spawnPos = {780,580}; break;
    default: spawnPos = {400,300}; break;
    }

    // 添加到镜像人列表
    mirrors.append(MirrorNPC{spawnPos, 3, dx, dy});
}

// 生成普通村民NPC
void GameWidget::spawnVillagerNPC()
{
    if (villagers.size() >= 10) return;  // 最多10个

    int dx = QRandomGenerator::global()->bounded(2) ? 1 : -1;
    int dy = QRandomGenerator::global()->bounded(2) ? 1 : -1;

    // 随机位置生成
    villagers.append(VillagerNPC{{
                                     QRandomGenerator::global()->bounded(700)+50,
                                     QRandomGenerator::global()->bounded(500)+50
                                 }, dx, dy});
}

// 生成弓箭补给包
void GameWidget::spawnArrowPack()
{
    packs.append(ArrowPack{{
        QRandomGenerator::global()->bounded(700)+50,
        QRandomGenerator::global()->bounded(500)+50
    }});
}

// 玩家射箭
void GameWidget::shoot(int dx, int dy)
{
    if (currentRole != Villager || arrowCount <= 0) return;

    arrowCount--;
    arrows.append(Arrow{playerPos, dx*8, dy*8, 100});
}

// 玩家攻击
void GameWidget::attack()
{
    if (currentRole != MirrorPlayer) return;
    attacks.append(Attack{playerPos, 12});
}

// 检测玩家是否进入镜子变身镜像人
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

        // 变身提示弹窗
        QDialog dlg(this);
        dlg.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        dlg.setStyleSheet("background-color:#2c2c2c; border-radius:12px;");
        dlg.setFixedSize(360,180);

        QVBoxLayout *layout = new QVBoxLayout(&dlg);
        layout->setSpacing(20);
        layout->setContentsMargins(30,30,30,30);

        QLabel *label = new QLabel("考生进入镜子，变成镜像人");
        label->setStyleSheet("color:white; font-size:16px;");
        label->setAlignment(Qt::AlignCenter);

        QPushButton *btn = new QPushButton("确认");
        btn->setStyleSheet("background-color:#4CAF50; color:white; border:none; padding:10px 20px; border-radius:6px;");
        connect(btn, &QPushButton::clicked, &dlg, &QDialog::accept);

        layout->addWidget(label);
        layout->addWidget(btn, 0, Qt::AlignCenter);
        dlg.exec();
    }
}

// 游戏主循环：每帧更新实体位置、状态
void GameWidget::gameUpdate()
{
    // 更新弓箭飞行与生命周期
    for (auto& a : arrows) {
        a.pos += {a.dx, a.dy};
        a.life--;
    }
    arrows.erase(std::remove_if(arrows.begin(), arrows.end(),
                                [](const Arrow& a){ return a.life <= 0; }), arrows.end());

    // 更新攻击圈持续时间
    for (auto& a : attacks) a.timer--;
    attacks.erase(std::remove_if(attacks.begin(), attacks.end(),
                                 [](const Attack& a){ return a.timer <= 0; }), attacks.end());

    // 更新镜像人NPC：村民模式下追击玩家，镜像模式下自由反弹移动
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

    // 更新村民NPC移动（反弹）
    for (auto& v : villagers) {
        v.pos += {v.dx, v.dy};
        if (v.pos.x() < 0 || v.pos.x() > 800) v.dx *= -1;
        if (v.pos.y() < 0 || v.pos.y() > 600) v.dy *= -1;
    }

    // 检测角落变身
    checkCornerTransform();

    // 检测所有碰撞
    checkCollisions();

    // 刷新画面
    update();
}

// 碰撞检测：吃补给、攻击命中、死亡、通关、结局
void GameWidget::checkCollisions()
{
    // 计算距离（用于碰撞判断）
    auto dist = [](QPoint a, QPoint b){ return (a-b).manhattanLength(); };
    // 拾取弓箭包
    if (currentRole == Villager) {
        for (int i = packs.size()-1; i >= 0; --i) {
            if (dist(playerPos, packs[i].pos) < 25) {
                packs.removeAt(i);
                arrowCount += 3;
            }
        }
    }

    // 镇民模式：碰到镜像人 → 死亡
    if (currentRole == Villager) {
        for (int mi = mirrors.size()-1; mi >=0; --mi) {
            if (dist(playerPos, mirrors[mi].pos) < 24) {

                // 弹窗
                QDialog dlg(this);
                dlg.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
                dlg.setStyleSheet("background-color:#2c2c2c; border-radius:12px;");
                dlg.setFixedSize(400,220);

                QVBoxLayout *layout = new QVBoxLayout(&dlg);
                layout->setSpacing(16);
                layout->setContentsMargins(30,30,30,30);

                QLabel *label = new QLabel(QString("考生遭遇一名饥饿的镜像人，宣告死亡。\n得分：%1").arg(score));
                label->setStyleSheet("color:white; font-size:16px;");
                label->setAlignment(Qt::AlignCenter);

                QPushButton *btnRestart = new QPushButton("再来一局");
                QPushButton *btnExit = new QPushButton("退出游戏");
                btnRestart->setStyleSheet("background-color:#4CAF50; color:white; padding:10px 20px; border-radius:6px;");
                btnExit->setStyleSheet("background-color:#f44336; color:white; padding:10px 20px; border-radius:6px;");

                connect(btnRestart, &QPushButton::clicked, &dlg, [&](){ dlg.done(1); });
                connect(btnExit, &QPushButton::clicked, &dlg, [&](){ dlg.done(0); });

                layout->addWidget(label);
                layout->addWidget(btnRestart);
                layout->addWidget(btnExit);
                int res = dlg.exec();

                if(res == 1) { resetGame(); }
                else { close(); }
                return;
            }
        }
    }

    // 镇民模式：弓箭击中镜像人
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

        // 已生成5个镜像人 + 全部击杀 → 通关胜利
        if (spawnedMirrorCount == 5 && mirrors.isEmpty()) {

            // 通关弹窗
            QDialog dlg(this);
            dlg.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
            dlg.setStyleSheet("background-color:#2c2c2c; border-radius:12px;");
            dlg.setFixedSize(400,220);

            QVBoxLayout *layout = new QVBoxLayout(&dlg);
            layout->setSpacing(16);
            layout->setContentsMargins(30,30,30,30);

            QLabel *label = new QLabel(QString("考生击杀5名镜像人，通过考试\n得分：%1").arg(score));
            label->setStyleSheet("color:white; font-size:16px;");
            label->setAlignment(Qt::AlignCenter);

            QPushButton *btnRestart = new QPushButton("再来一局");
            QPushButton *btnExit = new QPushButton("退出游戏");
            btnRestart->setStyleSheet("background-color:#4CAF50; color:white; padding:10px 20px; border-radius:6px;");
            btnExit->setStyleSheet("background-color:#f44336; color:white; padding:10px 20px; border-radius:6px;");

            connect(btnRestart, &QPushButton::clicked, &dlg, [&](){ dlg.done(1); });
            connect(btnExit, &QPushButton::clicked, &dlg, [&](){ dlg.done(0); });

            layout->addWidget(label);
            layout->addWidget(btnRestart);
            layout->addWidget(btnExit);
            int res = dlg.exec();

            if(res == 1) { resetGame(); }
            else { close(); }
            return;
        }
    }

    // 镜像人模式：攻击村民与镜像人
    if (currentRole == MirrorPlayer) {
        for (int ai = attacks.size()-1; ai >=0; --ai) {
            auto& atk = attacks[ai];

            // 击杀村民
            for (int vi = villagers.size()-1; vi >=0; --vi) {
                if (dist(atk.pos, villagers[vi].pos) < 100) {
                    villagers.removeAt(vi);
                    score +=3;
                    villagerKilledCount++;

                    // 杀死10 → 诅咒结局
                    if (villagerKilledCount >= 10) {
                        QDialog dlg(this);
                        dlg.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
                        dlg.setStyleSheet("background-color:#2c2c2c; border-radius:12px;");
                        dlg.setFixedSize(420,240);

                        QVBoxLayout *layout = new QVBoxLayout(&dlg);
                        layout->setSpacing(16);
                        layout->setContentsMargins(30,30,30,30);

                        QLabel *label = new QLabel("镜像诅咒：你已杀死10名镇民，沦为永远徘徊的杀戮倒影。");
                        label->setStyleSheet("color:white; font-size:15px;");
                        label->setWordWrap(true);
                        label->setAlignment(Qt::AlignCenter);

                        QPushButton *btnRestart = new QPushButton("再来一局");
                        QPushButton *btnExit = new QPushButton("退出游戏");
                        btnRestart->setStyleSheet("background-color:#4CAF50; color:white; padding:10px 20px; border-radius:6px;");
                        btnExit->setStyleSheet("background-color:#f44336; color:white; padding:10px 20px; border-radius:6px;");

                        connect(btnRestart, &QPushButton::clicked, &dlg, [&](){ dlg.done(1); });
                        connect(btnExit, &QPushButton::clicked, &dlg, [&](){ dlg.done(0); });

                        layout->addWidget(label);
                        layout->addWidget(btnRestart);
                        layout->addWidget(btnExit);
                        int res = dlg.exec();

                        if(res == 1) { resetGame(); }
                        else { close(); }
                        return;
                    }
                }
            }

            // 误杀同类
            for (int mi = mirrors.size()-1; mi >=0; --mi) {
                if (dist(atk.pos, mirrors[mi].pos) < 100) {
                    mirrors.removeAt(mi); friendlyFireCount++; score -=3;
                }
            }
        }

        // 误杀3次同类 净化变回镇民
        if (friendlyFireCount >= 3) {
            currentRole = Villager;

            // 弹窗
            QDialog dlg(this);
            dlg.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
            dlg.setStyleSheet("background-color:#2c2c2c; border-radius:12px;");
            dlg.setFixedSize(360,180);

            QVBoxLayout *layout = new QVBoxLayout(&dlg);
            layout->setSpacing(20);
            layout->setContentsMargins(30,30,30,30);

            QLabel *label = new QLabel("你误杀三个同类\n意识净化，重新回归镇民身份");
            label->setStyleSheet("color:white; font-size:16px;");
            label->setAlignment(Qt::AlignCenter);

            QPushButton *btn = new QPushButton("确认");
            btn->setStyleSheet("background-color:#4CAF50; color:white; padding:10px 20px; border-radius:6px;");
            connect(btn, &QPushButton::clicked, &dlg, &QDialog::accept);

            layout->addWidget(label);
            layout->addWidget(btn, 0, Qt::AlignCenter);
            dlg.exec();

            friendlyFireCount = 0;
            arrowCount += 3;
        }
    }
}

// 键盘：引导图、移动、射箭、攻击
void GameWidget::keyPressEvent(QKeyEvent *e)
{
    // 翻页
    if (picNum <= 6) {
        picNum++;
        if (picNum <= 6) {
            guideImg->setPixmap(QPixmap(QString(":/img/%1.png").arg(picNum)));
        } else {
            guideImg->hide();
            gameTimer->start(30); // 启动游戏主循环
        }
        return;
    }

    // WASD 移动玩家
    if (e->key() == Qt::Key_W) playerPos.ry() -= playerSpeed;
    if (e->key() == Qt::Key_S) playerPos.ry() += playerSpeed;
    if (e->key() == Qt::Key_A) playerPos.rx() -= playerSpeed;
    if (e->key() == Qt::Key_D) playerPos.rx() += playerSpeed;

    // 方向键射箭
    if (e->key() == Qt::Key_Up)    shoot(0,-1);
    if (e->key() == Qt::Key_Down)  shoot(0,1);
    if (e->key() == Qt::Key_Left)  shoot(-1,0);
    if (e->key() == Qt::Key_Right) shoot(1,0);

    // 空格攻击
    if (e->key() == Qt::Key_Space) attack();

    // 限制玩家在窗口内
    playerPos.rx() = qBound(0, playerPos.x(), 800);
    playerPos.ry() = qBound(0, playerPos.y(), 600);
}

// 绘制左上角UI信息：身份、分数、弓箭/误杀计数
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

// 画面绘制：背景、玩家、NPC、弓箭、攻击圈
void GameWidget::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e);
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    // 绘制背景
    p.drawPixmap(0, 0, img_bg);

    // 绘制弓箭包
    if(currentRole == Villager){
        p.setBrush(Qt::yellow);
        for (auto& pack : packs)
            p.drawEllipse(pack.pos,6,6);
    }

    // 绘制弓箭（带方向旋转）
    for (auto& a : arrows)
    {
        p.save();
        p.translate(a.pos);
        if(a.dx > 0)      p.rotate(0);
        else if(a.dx < 0) p.rotate(180);
        else if(a.dy < 0) p.rotate(270);
        else if(a.dy > 0) p.rotate(90);
        p.drawPixmap(-10, -5, img_arrow);
        p.restore();
    }

    // 绘制镜像人攻击范围圈
    p.setPen(QPen(Qt::darkRed,2));
    p.setBrush(Qt::NoBrush);
    for (auto& atk : attacks)
        p.drawEllipse(atk.pos,60,60);

    // 绘制镜像人NPC
    for (auto& m : mirrors)
    {
        QRect npcRect(m.pos.x()-20, m.pos.y()-40, 40, 80);
        p.drawPixmap(npcRect, img_mirror_npc);
    }

    // 绘制村民NPC
    if(currentRole == MirrorPlayer){
        for (auto& v : villagers)
        {
            QRect npcRect(v.pos.x()-20, v.pos.y()-40, 40, 80);
            p.drawPixmap(npcRect, img_villager_npc);
        }
    }

    // 绘制玩家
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

    // 绘制UI文字
    drawInfo(p);
}
//彩蛋
void GameWidget::mousePressEvent(QMouseEvent *e)
{
    // 暂停所有游戏定时器
    bool gameWasRunning = gameTimer->isActive();
    if (gameWasRunning) {
        gameTimer->stop();
        spawnMirrorTimer->stop();
        spawnVillagerTimer->stop();
        spawnPackTimer->stop();
    }

    QInputDialog dlgInput(this);
    dlgInput.setWindowTitle("【恭喜你发现彩蛋】");
    dlgInput.setLabelText("耳钉密钥里藏着被系统抹除的记忆\n只有那个【被考官A藏在潜意识里的称呼】\n才能唤醒这枚耳钉里的秘密");
    dlgInput.setFixedSize(300, 200);

    if (dlgInput.exec() == QDialog::Accepted) {
        QString input = dlgInput.textValue().trimmed();
        if (input == "Gi") {
            triggerSecretWin();
        }
    }

    // 恢复游戏
    if (gameWasRunning) {
        gameTimer->start(30);
        spawnMirrorTimer->start(6000);
        spawnVillagerTimer->start(6000);
        spawnPackTimer->start(5000);
    }

    QWidget::mousePressEvent(e);
}


void GameWidget::triggerSecretWin()
{
    QDialog dlg(this);
    dlg.setWindowTitle("【权限核验通过】");
    dlg.setFixedSize(300, 200);

    QVBoxLayout *layout = new QVBoxLayout(&dlg);
    QLabel *label = new QLabel("密钥生效\n被系统抹去的记忆在此刻苏醒\n耳钉里流淌着考官001的过往、信念\n还有他藏在考官A耳边的爱意\n\n【愿我们在硝烟尽散的世界里重逢】");
    label->setStyleSheet("font-size:16px;");
    label->setAlignment(Qt::AlignCenter);
    label->setWordWrap(true);

    layout->addWidget(label);
    dlg.exec();
}