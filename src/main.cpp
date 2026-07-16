// JO-Radvora 引擎 - 入口 + 冒烟测试
// 窗口初始化、主循环、自机移动、固定弹幕、碰撞判定
// 图案全部程序绘制，无需外部贴图

#include "core/World.h"
#include "core/GameLoop.h"
#include "core/GameState.h"
#include "core/ScreenMode.h"
#include "math/FixedPoint.h"
#include "math/SinTable.h"
#include "math/Coord.h"
#include "ecs/BulletPool.h"
#include "ecs/EnemyPool.h"
#include "ecs/ParticlePool.h"
#include "ecs/ItemPool.h"
#include "ecs/PlayerState.h"
#include "ecs/Wingman.h"
#include "ecs/LaserPool.h"
#include "ecs/PlayerMissilePool.h"
#include "ecs/BossPool.h"
#include "physics/Collision.h"
#include "flatbuf/ScriptTimeline.h"
#include "raylib.h"
#include "rlgl.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>
#include <string>

namespace jo {

// ── 全局实例 ──
BulletPool        g_bullets;
EnemyPool         g_enemies;
ParticlePool      g_particles;
ItemPool          g_items;
PlayerState       g_player;
Wingman           g_wingmen[MAX_WINGMEN];   // 2 架僚机（左[0]、右[1]）
LaserPool         g_lasers;                  // 激光池（自机+敌机共用）
PlayerMissilePool g_playerMissiles;          // 我方独立导弹池
BossPool          g_boss;                    // Boss 专属池
GameLoop          g_loop;
CollisionGrid g_grid;

// F3 调试：显示受击碰撞框（Boss + 所有敌机 + 自机）
bool g_debugHitboxes = false;
// Boss 已触发标志（用于区分"还没 spawn"和"已击败"）
bool g_bossSpawned = false;

// 日志缓冲（用于诊断 Boss 碰撞问题）
std::vector<std::string> g_debugLogs;

// 简易确定性 PRNG（LCG，跨设备联机结果一致）
// 用法：g_rng = g_rng * 1103515245 + 12345;  uint16_t r = (g_rng >> 16) & 0xFFFF;
uint32_t g_rng = 0x12345678;
inline uint32_t NextRng() {
    g_rng = g_rng * 1103515245u + 12345u;
    return (g_rng >> 16) & 0xFFFF;
}
// 返回 0.0~1.0 的浮点随机数（确定性）
inline float RngFloat() {
    return NextRng() / 65535.0f;
}

// ── 剧本时间轴（数据驱动）──
ScriptTimeline g_timeline;
// 关卡 .bin 文件字节缓冲（运行期常驻，ScriptTimeline 零拷贝引用它）
unsigned char* g_levelBuf = nullptr;
long           g_levelLen = 0;

// ── 自机武器发射（根据 powerLevel 派发不同弹幕形态）──
// powerLevel≥3 时额外发射前方持续窄激光（通过 LaserPool）
void FirePlayerWeapon() {
    // ── 激光：powerLevel≥3 时每次射击刷新一道前方窄激光 ──
    if (g_player.powerLevel >= 3) {
        // 自机正前方窄激光（持续4帧，每帧造成2点伤害）
        Fixed laserY = g_player.posY + Fixed::FromInt(15);
        g_lasers.Spawn(g_player.posX, laserY, 0,  // angle=0=向上
                       Fixed::FromFloat(20.0f),  // 宽度20
                       Fixed::FromInt(H_LOG),     // 长度覆盖全屏
                       4,  // 持续4帧（下次射击时刷新）
                       2,  // 每帧2伤害
                       false);  // 自方激光
    }
    Fixed bulletSpeed = Fixed::FromFloat(18.0f);
    Fixed bulletR = Fixed::FromFloat(4.0f);
    int32_t life = 180;
    uint16_t dmg = 10;
    Angle16 straightUp = 0;  // 0 = Y正 = 向前
    Fixed offX = Fixed::FromFloat(10.0f);
    Fixed offY = Fixed::FromInt(20);
    Fixed px = g_player.posX;
    Fixed py = g_player.posY;

    switch (g_player.powerLevel) {
        case 0:
            // 双列直射
            g_bullets.SpawnFixed(px - offX, py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            g_bullets.SpawnFixed(px + offX, py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            break;
        case 1:
            // 三列：左+中+右
            g_bullets.SpawnFixed(px - offX, py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            g_bullets.SpawnFixed(px, py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            g_bullets.SpawnFixed(px + offX, py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            break;
        case 2:
            // 四列：两侧各一发微偏
            g_bullets.SpawnFixed(px - Fixed::FromFloat(18.0f), py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            g_bullets.SpawnFixed(px - Fixed::FromFloat(6.0f),  py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            g_bullets.SpawnFixed(px + Fixed::FromFloat(6.0f),  py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            g_bullets.SpawnFixed(px + Fixed::FromFloat(18.0f), py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            break;
        case 3:
            // 五列：两翼斜上 22.5°
            g_bullets.SpawnFixed(px - Fixed::FromFloat(24.0f), py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            g_bullets.SpawnFixed(px - Fixed::FromFloat(12.0f), py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            g_bullets.SpawnFixed(px, py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            g_bullets.SpawnFixed(px + Fixed::FromFloat(12.0f), py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            g_bullets.SpawnFixed(px + Fixed::FromFloat(24.0f), py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            // 斜射（22.5° ≈ 4096 Angle16）
            g_bullets.SpawnFixed(px - Fixed::FromFloat(24.0f), py + offY, static_cast<Angle16>(-4096), bulletSpeed, bulletR, life, dmg, 0, false);
            g_bullets.SpawnFixed(px + Fixed::FromFloat(24.0f), py + offY, static_cast<Angle16>(4096),  bulletSpeed, bulletR, life, dmg, 0, false);
            break;
        default:
            // 4级（满级）：七列 + 两发我方独立追踪导弹
            for (int i = -3; i <= 3; ++i) {
                Fixed ox = Fixed::FromFloat(i * 8.0f);
                g_bullets.SpawnFixed(px + ox, py + offY, straightUp, bulletSpeed, bulletR, life, dmg, 0, false);
            }
            // 我方独立追踪导弹（加速模型）：初始速度 4，最大速度 18，每帧加速度 0.4
            g_playerMissiles.Spawn(px - offX, py + offY,
                                   Fixed::FromFloat(4.0f),    // startSpeed
                                   Fixed::FromFloat(18.0f),   // maxSpeed
                                   Fixed::FromFloat(0.4f),    // accel
                                   static_cast<Angle16>(-4096),
                                   Fixed::FromInt(2000), Fixed::FromFloat(8.0f), 300, 15);
            g_playerMissiles.Spawn(px + offX, py + offY,
                                   Fixed::FromFloat(4.0f),
                                   Fixed::FromFloat(18.0f),
                                   Fixed::FromFloat(0.4f),
                                   static_cast<Angle16>(4096),
                                   Fixed::FromInt(2000), Fixed::FromFloat(8.0f), 300, 15);
            break;
    }
}

// ── 炸弹（清屏敌弹 + AOE 伤害 + 全屏白闪特效）──
static int32_t g_bombFlashTimer = 0;  // 炸弹白闪持续帧数
void TriggerBomb() {
    // 清屏所有敌弹（标记 DEAD，下一帧 SwapBack 回收）
    for (int i = 0; i < g_bullets.activeCount; ++i) {
        if (g_bullets.flags[i] & BF_ENEMY_BULLET) {
            g_bullets.flags[i] |= BF_DEAD;
        }
    }
    // 对全屏敌机造成大量伤害
    for (int i = 0; i < g_enemies.activeCount; ++i) {
        g_enemies.hp[i] -= 50;
        if (g_enemies.hp[i] <= 0) {
            g_enemies.flags[i] |= EF_DEAD;
        }
    }
    // 全屏白闪特效（30帧）
    g_bombFlashTimer = 30;
    // 爆发粒子（自机位置 360° 扩散）
    float bpx = g_player.posX.ToFloat();
    float bpy = g_player.posY.ToFloat();
    for (int p = 0; p < 32; ++p) {
        float angle = p * (6.2832f / 32.0f);
        g_particles.Spawn(bpx, bpy, 5.0f * cosf(angle), 5.0f * sinf(angle),
                          5.0f, 50, 255, 255, 255);
    }
    std::printf("[bomb] released! %d bombs left\n", g_player.bombCount);
}

// ── 输入处理 ──
void ProcessInput() {
    if (!g_player.alive) return;

    // 集中模式（Shift）
    g_player.focused = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    Fixed spd = g_player.CurrentSpeed();

    // 读取物理方向输入
    Fixed moveX = FIXED_ZERO;
    Fixed moveY = FIXED_ZERO;

    bool up    = IsKeyDown(KEY_UP) || IsKeyDown(KEY_W);
    bool down  = IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S);
    bool left  = IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A);
    bool right = IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D);

    // 输入重映射：物理方向 → 逻辑世界速度（根据屏幕模式）
    // 累加式赋值：对向按键同时按住时自然抵消归零（先按左再按右 → 停住）
    if (g_screenMode == ScreenMode::VERTICAL) {
        if (up)    moveY = moveY + spd;
        if (down)  moveY = moveY - spd;
        if (left)  moveX = moveX - spd;
        if (right) moveX = moveX + spd;
    } else {
        // HORIZONTAL: 物理上→逻辑X-, 物理下→逻辑X+, 物理左→逻辑Y-, 物理右→逻辑Y+
        if (up)    moveX = moveX - spd;
        if (down)  moveX = moveX + spd;
        if (left)  moveY = moveY - spd;
        if (right) moveY = moveY + spd;
    }

    // 斜方向归一化（简化：不做真归一化，限速即可）
    g_player.prevPosX = g_player.posX;
    g_player.prevPosY = g_player.posY;
    g_player.posX += moveX;
    g_player.posY += moveY;

    // 边界限制
    Fixed minX = g_player.radius;
    Fixed maxX = Fixed::FromInt(W_LOG) - g_player.radius;
    Fixed minY = g_player.radius;
    Fixed maxY = Fixed::FromInt(H_LOG) - g_player.radius;
    if (g_player.posX < minX) g_player.posX = minX;
    if (g_player.posX > maxX) g_player.posX = maxX;
    if (g_player.posY < minY) g_player.posY = minY;
    if (g_player.posY > maxY) g_player.posY = maxY;

    // 射击
    if (IsKeyDown(KEY_Z) || IsKeyDown(KEY_SPACE)) {
        if (g_player.fireCooldown <= 0) {
            g_player.fireCooldown = g_player.fireRate;
            FirePlayerWeapon();
        }
    }
    if (g_player.fireCooldown > 0) g_player.fireCooldown--;

    // 炸弹（X键）
    if (IsKeyPressed(KEY_X) && g_player.bombCount > 0 && g_player.alive) {
        g_player.bombCount--;
        TriggerBomb();
    }

    // 横竖屏切换已改为自动检测窗口比例（见 UpdateScreenMode），不再手动切换
}

// ── 敌机 AI / 射击 ──
void UpdateEnemies() {
    for (int i = 0; i < g_enemies.activeCount; ) {
        if (g_enemies.flags[i] & EF_DEAD) {
            // 爆炸粒子
            float ex = g_enemies.posX[i].ToFloat();
            float ey = g_enemies.posY[i].ToFloat();
            for (int p = 0; p < 8; ++p) {
                float angle = p * 0.7854f; // 45° increments
                float pvx = 2.0f * cosf(angle);
                float pvy = 2.0f * sinf(angle);
                g_particles.Spawn(ex, ey, pvx, pvy, 3.0f, 30, 255, 200, 50);
            }
            // 击杀掉落道具（掷骰）
            float dropRoll = RngFloat();
            ItemType dropType = ITEM_SCORE;
            if      (dropRoll < 0.01f) dropType = ITEM_LIFE;   // 1% 生命
            else if (dropRoll < 0.06f) dropType = ITEM_BOMB;   // 5% 炸弹
            else if (dropRoll < 0.21f) dropType = ITEM_POWER;  // 15% 火力
            else if (dropRoll < 0.31f) dropType = ITEM_SCORE;  // 10% 分数
            // 剩余 69% 不掉落
            if (dropRoll < 0.31f) {
                g_items.Spawn(g_enemies.posX[i], g_enemies.posY[i], dropType);
            }
            g_enemies.SwapBack(i);
            continue;
        }

        // 移动
        g_enemies.prevPosX[i] = g_enemies.posX[i];
        g_enemies.prevPosY[i] = g_enemies.posY[i];
        g_enemies.posX[i] += g_enemies.velX[i];
        g_enemies.posY[i] += g_enemies.velY[i];

        // 出界检测（下方出界视为离场，删除）
        if (g_enemies.posY[i] < Fixed::FromInt(-100)) {
            g_enemies.SwapBack(i);
            continue;
        }

        // 射击
        g_enemies.fireCooldown[i]--;
        if (g_enemies.fireCooldown[i] <= 0) {
            g_enemies.fireCooldown[i] = g_enemies.fireRate[i];

            Fixed bulletSpeed = Fixed::FromFloat(4.0f);
            Fixed bulletR = Fixed::FromFloat(6.0f);

            switch (g_enemies.type[i]) {
                case ENEMY_GRUNT: {
                    // 散射3发
                    for (int b = -1; b <= 1; ++b) {
                        Angle16 a = static_cast<Angle16>(32768 + b * 2000); // 向下 + 偏移
                        g_bullets.SpawnFixed(g_enemies.posX[i], g_enemies.posY[i],
                                            a, bulletSpeed, bulletR, 300, 1, 1, true);
                    }
                    break;
                }
                case ENEMY_SPINNER: {
                    // 8方向环形弹
                    for (int b = 0; b < 8; ++b) {
                        Angle16 a = static_cast<Angle16>(b * 8192); // 每45°
                        g_bullets.SpawnFixed(g_enemies.posX[i], g_enemies.posY[i],
                                            a, bulletSpeed, bulletR, 300, 1, 2, true);
                    }
                    break;
                }
                case ENEMY_SNIPER: {
                    // 自机狙：计算朝向玩家的角度
                    Fixed dx = g_player.posX - g_enemies.posX[i];
                    Fixed dy = g_player.posY - g_enemies.posY[i];
                    Angle16 mathAngle = FixedAtan2(dy, dx);
                    // FixedAtan2 返回数学角（0=右，16384=上，逆时针）
                    // 引擎 angle 约定 0=上，16384=右（顺时针），需转换：STG = 16384 - Math
                    Angle16 a = static_cast<Angle16>(16384 - mathAngle);
                    g_bullets.SpawnFixed(g_enemies.posX[i], g_enemies.posY[i],
                                        a, Fixed::FromFloat(5.0f), bulletR, 300, 1, 3, true);
                    break;
                }
                default:
                    break;
            }
        }
        i++;
    }
}

// ── 子弹更新 ──
void UpdateBullets() {
    for (int i = 0; i < g_bullets.activeCount; ) {
        if (g_bullets.flags[i] & BF_DEAD) {
            g_bullets.SwapBack(i);
            continue;
        }

        // 保存上帧位置
        g_bullets.prevPosX[i] = g_bullets.posX[i];
        g_bullets.prevPosY[i] = g_bullets.posY[i];

        // 固定弹直线推演 / 追踪弹（导弹）实时追踪
        if (!(g_bullets.flags[i] & BF_TRACKING)) {
            // 固定弹：直线推演
            g_bullets.posX[i] += g_bullets.velX[i];
            g_bullets.posY[i] += g_bullets.velY[i];
        } else {
            // ── 追踪弹逻辑（见 plans/引擎细化-网络同步.md §0.1 追踪特殊层）──
            // 单机约定: target_id == 0 → 朝玩家。多玩家时按 trackTargetId 查 PlayerState[]。
            Fixed targetX = g_player.posX;
            Fixed targetY = g_player.posY;

            // 1) 算朝向目标的方向角（约定 0=Y正/上）
            Fixed dx = targetX - g_bullets.posX[i];
            Fixed dy = targetY - g_bullets.posY[i];
            Angle16 mathAngle = FixedAtan2(dy, dx);
            // FixedAtan2 返回数学角（0=右），需转换到 STG 角（0=上）
            Angle16 targetAngle = static_cast<Angle16>(16384 - mathAngle);

            // 2) 当前朝向 → 取最短转向差值（Angle16 为 uint16 环绕处理）
            Angle16 curAngle = g_bullets.trackCurAngle[i];
            int delta = static_cast<int>(targetAngle) - static_cast<int>(curAngle);
            if (delta >  32768) delta -= 65536;
            if (delta < -32768) delta += 65536;

            // 3) 限速逼近：每帧最多转 trackTurnRate（Angle16 单位）
            int turnPerFrame = g_bullets.trackTurnRate[i].ToInt();
            if      (delta >  turnPerFrame) delta =  turnPerFrame;
            else if (delta < -turnPerFrame) delta = -turnPerFrame;
            curAngle = static_cast<Angle16>(static_cast<int>(curAngle) + delta);
            g_bullets.trackCurAngle[i] = curAngle;
            g_bullets.spriteAngle[i]  = curAngle;   // 同步给绘制旋转

            // 4) 速度大小恒定（trackSpeed 保存原始速度），方向随 curAngle 重算
            Fixed speed = g_bullets.trackSpeed[i];
            g_bullets.velX[i] = speed * FixedSin(curAngle);
            g_bullets.velY[i] = speed * FixedCos(curAngle);
            g_bullets.posX[i] += g_bullets.velX[i];
            g_bullets.posY[i] += g_bullets.velY[i];
        }

        // 寿命
        g_bullets.lifetime[i]--;
        if (g_bullets.lifetime[i] <= 0) {
            g_bullets.flags[i] |= BF_DEAD;
        }

        // 出界检测
        int px = g_bullets.posX[i].ToInt();
        int py = g_bullets.posY[i].ToInt();
        if (px < -100 || px > W_LOG + 100 || py < -100 || py > H_LOG + 100) {
            g_bullets.flags[i] |= BF_DEAD;
        }

        i++;
    }
}

// Boss 激光预警计时器（在预警期间显示细线，结束后发射致命激光）
static int32_t g_bossLaserWarnTimer = 0;
static int32_t g_bossLaserWarnDuration = 0;  // 预警持续帧数（0=无预警中）

// ── Boss 更新（独立于 EnemyPool）──
void UpdateBoss() {
    if (!g_boss.active) return;
    
    // 入场结束日志：在 UpdateMotion 前后检查状态变化
    static bool prevEntering = false;
    bool beforeEntering = (g_boss.flags & BOF_ENTERING) != 0;
    
    g_boss.UpdateMotion();
    
    bool afterEntering = (g_boss.flags & BOF_ENTERING) != 0;
    if (beforeEntering && !afterEntering) {
        g_debugLogs.push_back("[boss] ENTERING END at tick " + std::to_string(g_loop.tick) + " HP=" + std::to_string(g_boss.hp));
    }
    prevEntering = afterEntering;

    // 预警计时器递减
    if (g_bossLaserWarnTimer > 0) {
        g_bossLaserWarnTimer--;
        // 每帧生成预警线（渲染时闪烁效果）
        g_lasers.SpawnWarning(g_boss.posX, g_boss.posY,
                              static_cast<Angle16>(32768),  // 向下
                              Fixed::FromInt(H_LOG), 2, true);
        // 预警结束 → 发射致命激光
        if (g_bossLaserWarnTimer == 0) {
            g_lasers.Spawn(g_boss.posX, g_boss.posY, static_cast<Angle16>(32768),
                           Fixed::FromFloat(30.0f), Fixed::FromInt(H_LOG), 20, 4, true);
        }
        return;  // 预警期间不执行其他攻击
    }

    if (g_boss.flags & BOF_ENTERING) return;
    g_boss.UpdatePhaseByHp();

    if (g_boss.attackCooldown > 0) return;
    g_boss.attackCooldown = 80;
    Fixed bx = g_boss.posX;
    Fixed by = g_boss.posY;

    switch (g_boss.phase) {
        case BOSS_PHASE_1:
            for (int i = 0; i < 8; ++i) {
                Angle16 a = static_cast<Angle16>(i * 8192);
                g_bullets.SpawnFixed(bx, by, a, Fixed::FromFloat(4.0f), Fixed::FromFloat(6.0f), 300, 2, 4, true);
            }
            break;
        case BOSS_PHASE_2:
            // 先预警 45 帧再发射致命激光
            g_bossLaserWarnTimer = 45;
            break;
        case BOSS_PHASE_3:
            for (int i = 0; i < 12; ++i) {
                Angle16 a = static_cast<Angle16>(i * 5461);
                g_bullets.SpawnFixed(bx, by, a, Fixed::FromFloat(5.0f), Fixed::FromFloat(5.0f), 280, 2, 5, true);
            }
            if (g_boss.phaseTimer % 120 == 0) {
                g_bossLaserWarnTimer = 30;  // 狂暴阶段预警更短
            }
            break;
        default:
            break;
    }
}

// ── 粒子更新 ──
void UpdateParticles() {
    for (int i = 0; i < g_particles.activeCount; ) {
        g_particles.lifetime[i]--;
        if (g_particles.lifetime[i] <= 0) {
            g_particles.SwapBack(i);
            continue;
        }
        g_particles.posX[i] += g_particles.velX[i];
        g_particles.posY[i] += g_particles.velY[i];
        g_particles.alpha[i] = static_cast<float>(g_particles.lifetime[i]) / 30.0f;
        i++;
    }
}

// ── 集中重置关卡：清池 + 玩家复位 + 剧本归零 + 进游戏 ──
// 首次进游戏 和 结算后按R重开 都走这里，保证重置项不遗漏
void StartLevel() {
    g_bullets.Clear();
    g_enemies.Clear();
    g_particles.Clear();
    g_items.Clear();                 // 清理场上道具
    g_lasers.Clear();                // 清理激光
    g_playerMissiles.Clear();        // 清理我方导弹
    g_boss.Clear();                  // 清理 Boss
    g_bossSpawned = false;           // 重置 Boss 已触发标志
    g_player.Init();                 // 复位生命/位置/速度/复活计时器
    // 初始化僚机到自机两侧
    g_wingmen[0].Init(g_player.posX, g_player.posY, true);   // 左僚机
    g_wingmen[1].Init(g_player.posX, g_player.posY, false);  // 右僚机
    g_timeline.Reset();              // 剧本 cursor/tick 归零
    g_loop.tick = 0;                 // 全局 tick 归零
    g_rng = 0x12345678;              // PRNG 重置（确定性）
    g_bombFlashTimer = 0;            // 炸弹白闪归零
    TransitionTo(GameState::INGAME);
}

// ── 状态切换输入（每帧调用一次，不受 PAUSED 冻结）──
// 必须用 IsKeyPressed（按下边沿触发），否则一帧多逻辑步会重复切状态
void UpdateGameStateInput() {
    // F3：切换受击碰撞框调试显示
    if (IsKeyPressed(KEY_F3)) {
        g_debugHitboxes = !g_debugHitboxes;
        std::printf("[debug] hitboxes: %s\n", g_debugHitboxes ? "ON" : "OFF");
    }
    // F4：手动导出日志到文件
    if (IsKeyPressed(KEY_F4)) {
        std::ofstream logFile("game.log");
        for (const auto& line : g_debugLogs) {
            logFile << line << "\n";
        }
        logFile.close();
        std::printf("[debug] log exported to game.log (%zu entries)\n", g_debugLogs.size());
    }
    switch (g_gameState) {
        case GameState::INGAME:
            if (IsKeyPressed(KEY_P)) TransitionTo(GameState::PAUSED);
            break;
        case GameState::PAUSED:
            if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE))
                TransitionTo(GameState::INGAME);
            break;
        case GameState::RESULT:
            if (IsKeyPressed(KEY_R)) {
                // 重开：先清场再进 LOADING（LOADING 会清池，这里直接 StartLevel）
                StartLevel();
            }
            break;
        default:
            break;
    }
}

// Boss 入场 tick：杂兵波次（末波 tick=1080）打完后触发 Boss
constexpr int BOSS_SPAWN_TICK = 1300;

// ── FixedUpdate 实现 ──
void FixedUpdate() {
    ProcessInput();
    // 剧本驱动：按帧号从 FlatBuffers 关卡数据触发生成事件（替代旧 SpawnWave 硬编码）
    g_timeline.Tick(g_enemies, g_bullets);
    UpdateEnemies();
    UpdateBullets();
    g_playerMissiles.Update(g_enemies, g_boss);

    // Boss 入场触发：剧本播完且到指定 tick 时生成 Boss（仅触发一次）
    if (g_timeline.IsFinished() && g_loop.tick >= BOSS_SPAWN_TICK &&
        !g_bossSpawned && g_enemies.activeCount == 0) {
        g_boss.Spawn(Fixed::FromInt(W_LOG / 2), Fixed::FromInt(H_LOG + 300),
                     Fixed::FromInt(80), 2000);
        g_bossSpawned = true;  // 标记 Boss 已触发，防止重复 spawn
        g_debugLogs.push_back("[boss] SPAWN at tick " + std::to_string(g_loop.tick) + " HP=2000");
    }

    UpdateBoss();
    UpdateParticles();
    
    // ── 道具更新（下落）──
    for (int i = 0; i < g_items.activeCount; ) {
        g_items.posY[i] += g_items.velY[i];
        // 出界检测（下方出界删除）
        if (g_items.posY[i] < Fixed::FromInt(-50)) {
            g_items.SwapBack(i);
            continue;
        }
        i++;
    }
    
    // ── 道具拾取检测（自机-道具圆碰撞）──
    if (g_player.alive) {
        Fixed pickRadius = Fixed::FromFloat(20.0f);  // 拾取判定半径
        for (int i = 0; i < g_items.activeCount; ) {
            Fixed dx = g_player.posX - g_items.posX[i];
            Fixed dy = g_player.posY - g_items.posY[i];
            Fixed dist2 = dx*dx + dy*dy;
            if (dist2 < pickRadius*pickRadius) {
                // 拾取！播放小型粒子特效
                float px = g_items.posX[i].ToFloat();
                float py = g_items.posY[i].ToFloat();
                for (int p = 0; p < 6; ++p) {
                    float angle = p * 1.047f;  // 60°
                    g_particles.Spawn(px, py, 2.5f * cosf(angle), 2.5f * sinf(angle),
                                      3.0f, 20, 255, 255, 255);
                }
                // 道具效果
                switch (g_items.type[i]) {
                    case ITEM_POWER:
                        if (g_player.powerLevel < 4) {
                            g_player.powerLevel++;
                            std::printf("[item] POWER! level=%d\n", g_player.powerLevel);
                        } else {
                            std::printf("[item] POWER (max) -> score bonus\n");
                        }
                        break;
                    case ITEM_BOMB:
                        g_player.bombCount++;
                        std::printf("[item] BOMB! count=%d\n", g_player.bombCount);
                        break;
                    case ITEM_LIFE:
                        g_player.lives++;
                        std::printf("[item] LIFE! lives=%d\n", g_player.lives);
                        break;
                    case ITEM_SCORE:
                        std::printf("[item] SCORE!\n");
                        break;
                }
                g_items.SwapBack(i);
                continue;
            }
            i++;
        }
    }

    // ── 僚机更新（跟随自机 + 自动射击）──
    for (int w = 0; w < MAX_WINGMEN; ++w) {
        g_wingmen[w].Update(g_player, g_bullets, w == 0);
    }

    // ── 我方独立导弹碰撞 ──
    for (int i = 0; i < g_playerMissiles.activeCount; ++i) {
        if (g_playerMissiles.flags[i] & PlayerMissilePool::PMF_DEAD) continue;
        for (int e = 0; e < g_enemies.activeCount; ++e) {
            if (g_enemies.flags[e] & EF_DEAD) continue;
            if (CheckCollision(g_enemies.posX[e], g_enemies.posY[e], g_enemies.radius[e],
                               g_playerMissiles.posX[i], g_playerMissiles.posY[i], g_playerMissiles.radius[i])) {
                g_enemies.hp[e] -= g_playerMissiles.damage[i];
                g_playerMissiles.flags[i] |= PlayerMissilePool::PMF_DEAD;
                if (g_enemies.hp[e] <= 0) {
                    g_enemies.flags[e] |= EF_DEAD;
                }
                break;
            }
        }
    }

    // ── 激光更新（寿命递减）──
    g_lasers.Update();

    // ── 激光碰撞检测 ──
    // 敌方激光命中自机
    if (g_player.alive) {
        for (int i = 0; i < g_lasers.activeCount; ++i) {
            if (!(g_lasers.flags[i] & LF_ENEMY)) continue;
            if (g_lasers.HitTest(i, g_player.posX, g_player.posY)) {
                // 假设每帧命中造成 damage 伤害（简化：直接标记被弹）
                g_player.alive = false;
                g_player.lives--;
                // 爆炸粒子
                float px = g_player.posX.ToFloat();
                float py = g_player.posY.ToFloat();
                for (int p = 0; p < 16; ++p) {
                    float angle = p * 0.3927f;
                    g_particles.Spawn(px, py, 3.0f * cosf(angle), 3.0f * sinf(angle),
                                      4.0f, 40, 100, 200, 255);
                }
                // 收回僚机
                for (int w = 0; w < MAX_WINGMEN; ++w) {
                    g_wingmen[w].active = false;
                    g_wingmen[w].reviveTimer = 0;
                }
                break;  // 一帧最多被弹一次
            }
        }
    }
    // 自方激光命中敌机
    for (int i = 0; i < g_lasers.activeCount; ++i) {
        if (g_lasers.flags[i] & LF_ENEMY) continue;  // 只处理自方激光
        for (int e = 0; e < g_enemies.activeCount; ++e) {
            if (g_enemies.flags[e] & EF_DEAD) continue;
            if (g_lasers.HitTest(i, g_enemies.posX[e], g_enemies.posY[e])) {
                g_enemies.hp[e] -= g_lasers.damage[i];
                if (g_enemies.hp[e] <= 0) {
                    g_enemies.flags[e] |= EF_DEAD;
                }
            }
        }
    }

    // 碰撞检测
    CollisionResult cr = RunCollision(g_bullets, g_enemies, g_player, g_grid);
    if (cr.playerHitCount > 0 && g_player.alive) {
        g_player.alive = false;
        g_player.lives--;
        // 自机被弹：收回僚机
        for (int w = 0; w < MAX_WINGMEN; ++w) {
            g_wingmen[w].active = false;
            g_wingmen[w].reviveTimer = 0;
        }
        // 爆炸粒子
        float px = g_player.posX.ToFloat();
        float py = g_player.posY.ToFloat();
        for (int p = 0; p < 16; ++p) {
            float angle = p * 0.3927f;
            g_particles.Spawn(px, py, 3.0f * cosf(angle), 3.0f * sinf(angle),
                              4.0f, 40, 100, 200, 255);
        }
    }

    // 复活逻辑：还有命才复活，生命耗尽则留给终局检测触发败北结算
    if (!g_player.alive && g_player.lives > 0) {
        g_player.respawnTimer++;
        if (g_player.respawnTimer > 120) {
            g_player.alive = true;
            g_player.posX = Fixed::FromInt(W_LOG / 2);
            g_player.posY = Fixed::FromInt(400);
            g_player.respawnTimer = 0;
        }
    }

    // ── Boss 碰撞（玩家子弹 / 玩家激光 / 玩家导弹）──
    // 入场期间无敌，不进行碰撞检测
    if (g_boss.IsAlive() && !(g_boss.flags & BOF_ENTERING)) {
        for (int i = 0; i < g_bullets.activeCount; ++i) {
            if (g_bullets.flags[i] & BF_ENEMY_BULLET) continue;
            if (g_bullets.flags[i] & BF_DEAD) continue;
            if (CheckCollision(g_boss.posX, g_boss.posY, g_boss.radius,
                               g_bullets.posX[i], g_bullets.posY[i], g_bullets.radius[i])) {
                // 诊断：记录到日志缓冲
                char buf[256];
                std::snprintf(buf, sizeof(buf),
                              "[boss-hit] dmg=%d bullet=(%d,%d) boss=(%d,%d) tick=%llu",
                              g_bullets.damage[i],
                              g_bullets.posX[i].ToInt(), g_bullets.posY[i].ToInt(),
                              g_boss.posX.ToInt(), g_boss.posY.ToInt(),
                              (unsigned long long)g_loop.tick);
                g_debugLogs.push_back(std::string(buf));
                g_boss.hp -= g_bullets.damage[i];
                g_bullets.flags[i] |= BF_DEAD;
            }
        }
        for (int i = 0; i < g_lasers.activeCount; ++i) {
            if (g_lasers.flags[i] & LF_ENEMY) continue;
            if (g_boss.laserHitCooldown > 0) continue;  // 冷却期内不扣血
            if (g_lasers.HitTest(i, g_boss.posX, g_boss.posY)) {
                g_boss.hp -= g_lasers.damage[i];
                g_boss.laserHitCooldown = 6;  // 6 帧冷却（约每秒 10 次伤害）
            }
        }
        for (int i = 0; i < g_playerMissiles.activeCount; ++i) {
            if (g_playerMissiles.flags[i] & PlayerMissilePool::PMF_DEAD) continue;
            if (CheckCollision(g_boss.posX, g_boss.posY, g_boss.radius,
                               g_playerMissiles.posX[i], g_playerMissiles.posY[i], g_playerMissiles.radius[i])) {
                g_boss.hp -= g_playerMissiles.damage[i];
                g_playerMissiles.flags[i] |= PlayerMissilePool::PMF_DEAD;
            }
        }
        if (g_boss.hp <= 0) {
            g_boss.MarkDead();
            for (int p = 0; p < 40; ++p) {
                float angle = p * (6.2832f / 40.0f);
                g_particles.Spawn(g_boss.posX.ToFloat(), g_boss.posY.ToFloat(),
                                  6.0f * cosf(angle), 6.0f * sinf(angle), 6.0f, 70, 255, 80, 80);
            }
        }
    }

    // ── 终局检测（仅 INGAME 期间）──
    if (g_gameState == GameState::INGAME) {
        // 败北：生命耗尽且未在复活中
        if (!g_player.alive && g_player.lives <= 0) {
            g_resultType = ResultType::GAME_OVER;
            TransitionTo(GameState::RESULT);
        }
        // 通关：剧本事件全部播完 且 场上敌机清空 且 Boss 已击败
        else if (g_timeline.IsFinished() && g_enemies.activeCount == 0 &&
                 g_bossSpawned && (g_boss.flags & BOF_DEAD)) {
            g_resultType = ResultType::CLEARED;
            TransitionTo(GameState::RESULT);
        }
    }

    // 炸弹白闪计时器递减
    if (g_bombFlashTimer > 0) g_bombFlashTimer--;
}

// ── 程序绘制图案 ──
// 绘制到战场画布纹理坐标系（左上原点，Y向下）

void DrawPlayer(float tx, float ty, float rotOffset) {
    // 战斗机形状：细长三角形 + 两翼
    Vector2 points[5];
    float size = 16.0f;
    // 机头
    points[0] = {tx, ty - size};
    // 右翼
    points[1] = {tx + size * 0.7f, ty + size * 0.5f};
    // 右内
    points[2] = {tx + size * 0.15f, ty + size * 0.2f};
    // 左内
    points[3] = {tx - size * 0.15f, ty + size * 0.2f};
    // 左翼
    points[4] = {tx - size * 0.7f, ty + size * 0.5f};

    Color playerColor = {100, 200, 255, 255};
    DrawTriangle(points[0], points[1], points[2], playerColor);
    DrawTriangle(points[0], points[2], points[3], playerColor);
    DrawTriangle(points[0], points[3], points[4], playerColor);
    // 引擎尾焰
    Color flameColor = {255, 150, 50, 200};
    DrawCircle((int)tx, (int)(ty + size * 0.6f), 4.0f, flameColor);

    // 集中模式判定点
    if (g_player.focused) {
        DrawCircleLines((int)tx, (int)ty, g_player.radius.ToFloat() * 3.0f, RED);
    }
}

void DrawEnemyShape(float tx, float ty, EnemyType type) {
    switch (type) {
        case ENEMY_GRUNT: {
            // 倒三角形
            DrawTriangle({tx, ty + 20}, {tx + 18, ty - 12}, {tx - 18, ty - 12}, RED);
            DrawCircle((int)tx, (int)ty, 5, MAROON);
            break;
        }
        case ENEMY_SPINNER: {
            // 菱形
            DrawPoly({tx, ty}, 4, 22, 45.0f, PURPLE);
            DrawPoly({tx, ty}, 4, 14, 0.0f, DARKPURPLE);
            break;
        }
        case ENEMY_SNIPER: {
            // 十字准星
            DrawRectangle((int)(tx - 2), (int)(ty - 20), 4, 40, ORANGE);
            DrawRectangle((int)(tx - 20), (int)(ty - 2), 40, 4, ORANGE);
            DrawCircleLines((int)tx, (int)ty, 15, ORANGE);
            break;
        }
        case ENEMY_CARRIER: {
            // 大六边形
            DrawPoly({tx, ty}, 6, 30, 0.0f, DARKGREEN);
            DrawPoly({tx, ty}, 6, 20, 30.0f, GREEN);
            break;
        }
        default: break;
    }
}

void DrawBossShape(float tx, float ty, int phase, int flashTimer) {
    float r = 80.0f;
    Color coreColor = {255, 60, 60, 255};
    Color outerColor = {180, 40, 40, 245};
    if (flashTimer > 0 && (flashTimer % 4) < 2) {
        coreColor = {255, 255, 255, 255};
        outerColor = {255, 255, 255, 245};
    }
    DrawPoly({tx, ty}, 6, r, 0.0f, outerColor);
    DrawPoly({tx, ty}, 6, r * 0.6f, 15.0f, coreColor);
    DrawPoly({tx, ty}, 6, r * 0.3f, 30.0f, Color{255, 180, 80, 255});
    if (phase >= 2) {
        DrawCircle((int)tx, (int)ty, 15, Color{255, 255, 100, 200});
    }
}

void DrawPlayerMissileShape(float tx, float ty, Angle16 spriteAngle) {
    float rotDeg = static_cast<float>(static_cast<int>(spriteAngle) - 16384) * 360.0f / 65536.0f;
    float rad = rotDeg * 0.01745329f;
    float fwdX  = cosf(rad), fwdY  = sinf(rad);
    float perpX = cosf(rad + 1.5708f), perpY = sinf(rad + 1.5708f);

    Vector2 head = {tx + fwdX * 14.0f, ty + fwdY * 14.0f};
    Vector2 left = {tx - fwdX * 6.0f + perpX * 7.0f, ty - fwdY * 6.0f + perpY * 7.0f};
    Vector2 right = {tx - fwdX * 6.0f - perpX * 7.0f, ty - fwdY * 6.0f - perpY * 7.0f};
    Vector2 tail = {tx - fwdX * 18.0f, ty - fwdY * 18.0f};
    Vector2 flameTip = {tx - fwdX * 30.0f, ty - fwdY * 30.0f};
    Vector2 flameL = {tx - fwdX * 16.0f + perpX * 5.0f, ty - fwdY * 16.0f + perpY * 5.0f};
    Vector2 flameR = {tx - fwdX * 16.0f - perpX * 5.0f, ty - fwdY * 16.0f - perpY * 5.0f};

    Color flame = {120, 220, 255, 220};
    Color outer = {80, 140, 255, 245};
    Color inner = {235, 245, 255, 255};
    DrawTriangle(flameTip, flameR, flameL, flame);
    DrawTriangle(head, right, left, outer);
    DrawTriangle(tail, left, right, outer);

    Vector2 headIn = {tx + fwdX * 8.0f, ty + fwdY * 8.0f};
    Vector2 leftIn = {tx - fwdX * 2.5f + perpX * 4.5f, ty - fwdY * 2.5f + perpY * 4.5f};
    Vector2 rightIn = {tx - fwdX * 2.5f - perpX * 4.5f, ty - fwdY * 2.5f - perpY * 4.5f};
    Vector2 tailIn = {tx - fwdX * 10.5f, ty - fwdY * 10.5f};
    DrawTriangle(headIn, rightIn, leftIn, inner);
    DrawTriangle(tailIn, leftIn, rightIn, inner);
}

void DrawBulletShape(float tx, float ty, uint16_t spriteId, bool isEnemy,
                     bool isMissile = false, Angle16 spriteAngle = 0) {
    // ── 导弹分支：旋转筝形（尖头朝前、套色尾翼） + 火焰尾 ──
    // 画在 2160×3840 画布上，尺寸需足够才能投影后可见
    if (isMissile) {
        // Angle16 约定 0=Y正/上；raylib DrawPoly rotation 0=X正/右
        // 转换：rotation_deg = (spriteAngle - 16384) * 360 / 65536
        float rotDeg = static_cast<float>(static_cast<int>(spriteAngle) - 16384) * 360.0f / 65536.0f;
        float rad = rotDeg * 0.01745329f;
        // 单位方向向量 (前/侧/后) 在 raylib 屏幕坐标里（屏幕Y下为正）
        float fwdX  = cosf(rad),        fwdY  = sinf(rad);
        float perpX = cosf(rad + 1.5708f), perpY = sinf(rad + 1.5708f);
        // 经典风筝(kite)几何，明显上下不对称：尖头略短、长尾拉长、最宽点偏前1/3
        //   头尖 c + 16·fwd（前短）
        //   左侧宽点 c + 6·fwd + 14·perp（偏前、最宽）
        //   右侧宽点 c + 6·fwd - 14·perp
        //   长尾尖 c - 26·fwd（后长，约头长 1.6 倍 → 风筝轮廓）
        // raylib DrawTriangle 顶点须逆时针(CCW)才正面可见
        Vector2 head = {tx + fwdX * 16.0f, ty + fwdY * 16.0f};
        Vector2 left = {tx + fwdX * 6.0f + perpX * 14.0f, ty + fwdY * 6.0f + perpY * 14.0f};
        Vector2 right= {tx + fwdX * 6.0f - perpX * 14.0f, ty + fwdY * 6.0f - perpY * 14.0f};
        Vector2 tail = {tx - fwdX * 26.0f, ty - fwdY * 26.0f};

        // 尾焰：长尾尖之后的拖曳三角（拉长，离开弹体形成拖尾感）
        Vector2 flameTip = {tx - fwdX * 50.0f, ty - fwdY * 50.0f};  // 火焰尖端后延
        Vector2 flameL = {tx - fwdX * 30.0f + perpX * 8.0f, ty - fwdY * 30.0f + perpY * 8.0f};  // 火焰底边退后 + 加宽
        Vector2 flameR = {tx - fwdX * 30.0f - perpX * 8.0f, ty - fwdY * 30.0f - perpY * 8.0f};
        Color flame = {255, 160, 40, 220};
        DrawTriangle(flameTip, flameR, flameL, flame);

        // 外层暗红风筝：上三角 head-right-left + 下三角 tail-left-right（共享 left-right 对角线 → 完整四边形）
        Color outer = {180, 40, 40, 245};
        DrawTriangle(head, right, left, outer);
        DrawTriangle(tail, left, right, outer);
        // 内层亮黄风筝（同形缩放 ~60%）
        Vector2 headIn = {tx + fwdX * 9.6f, ty + fwdY * 9.6f};
        Vector2 leftIn = {tx + fwdX * 3.6f + perpX * 8.4f, ty + fwdY * 3.6f + perpY * 8.4f};
        Vector2 rightIn= {tx + fwdX * 3.6f - perpX * 8.4f, ty + fwdY * 3.6f - perpY * 8.4f};
        Vector2 tailIn = {tx - fwdX * 15.6f, ty - fwdY * 15.6f};
        Color inner = {255, 230, 100, 255};
        DrawTriangle(headIn, rightIn, leftIn, inner);
        DrawTriangle(tailIn, leftIn, rightIn, inner);
        return;
    }
    if (isEnemy) {
        switch (spriteId) {
            case 1: { // Grunt 弹：红色圆
                Color c1 = {255, 80, 80, 230};
                DrawCircle((int)tx, (int)ty, 5, c1);
                break;
            }
            case 2: { // Spinner 弹：紫色圆
                Color c2 = {200, 80, 255, 230};
                DrawCircle((int)tx, (int)ty, 5, c2);
                break;
            }
            case 3: // Sniper 弹：橙色长条
                DrawRectangle((int)(tx - 2), (int)(ty - 6), 4, 12, ORANGE);
                break;
            default:
                DrawCircle((int)tx, (int)ty, 5, YELLOW);
                break;
        }
    } else {
        // 自机弹：蓝白小菱形
        Color bulletColor = {180, 220, 255, 255};
        DrawPoly({tx, ty}, 4, 4, 0.0f, bulletColor);
    }
}

// ── 战场画布（离屏 RenderTexture），跨帧复用 ──
static RenderTexture2D g_battleCanvas = {0};
static bool g_canvasInit = false;

// 绘制战场内容到离屏画布（粒子/子弹/敌机/自机）。INGAME/PAUSED/RESULT 共用。
static void DrawBattleScene(float alpha) {
    if (!g_canvasInit) {
        g_battleCanvas = LoadRenderTexture(W_LOG, H_LOG);
        g_canvasInit = true;
    }
    BeginTextureMode(g_battleCanvas);
    Color bgColor = {10, 10, 30, 255};
    ClearBackground(bgColor);

    // 绘制粒子
    for (int i = 0; i < g_particles.activeCount; ++i) {
        float tx = g_particles.posX[i];
        float ty = static_cast<float>(H_LOG) - g_particles.posY[i]; // Y翻转
        uint8_t a = static_cast<uint8_t>(g_particles.alpha[i] * 255);
        Color pColor = {g_particles.colorR[i], g_particles.colorG[i],
                        g_particles.colorB[i], a};
        DrawCircle((int)tx, (int)ty, g_particles.scale[i], pColor);
    }

    // 绘制子弹
    for (int i = 0; i < g_bullets.activeCount; ++i) {
        float lx = g_bullets.prevPosX[i].ToFloat() + (g_bullets.posX[i].ToFloat() - g_bullets.prevPosX[i].ToFloat()) * alpha;
        float ly = g_bullets.prevPosY[i].ToFloat() + (g_bullets.posY[i].ToFloat() - g_bullets.prevPosY[i].ToFloat()) * alpha;
        float tx = lx;
        float ty = static_cast<float>(H_LOG) - ly; // Y翻转
        bool isEnemy   = (g_bullets.flags[i] & BF_ENEMY_BULLET) != 0;
        bool isMissile = (g_bullets.flags[i] & BF_TRACKING) != 0;
        DrawBulletShape(tx, ty, g_bullets.spriteId[i], isEnemy,
                        isMissile, g_bullets.spriteAngle[i]);
        // 调试：子弹碰撞框（敌弹黄、自弹蓝）
        if (g_debugHitboxes && !isMissile) {
            float r = g_bullets.radius[i].ToFloat();
            Color c = isEnemy ? Color{255, 255, 80, 150} : Color{80, 255, 255, 150};
            DrawCircleLines((int)tx, (int)ty, r, c);
        }
    }

    // 绘制我方独立导弹
    for (int i = 0; i < g_playerMissiles.activeCount; ++i) {
        float lx = g_playerMissiles.prevPosX[i].ToFloat() +
                   (g_playerMissiles.posX[i].ToFloat() - g_playerMissiles.prevPosX[i].ToFloat()) * alpha;
        float ly = g_playerMissiles.prevPosY[i].ToFloat() +
                   (g_playerMissiles.posY[i].ToFloat() - g_playerMissiles.prevPosY[i].ToFloat()) * alpha;
        float tx = lx;
        float ty = static_cast<float>(H_LOG) - ly;
        DrawPlayerMissileShape(tx, ty, g_playerMissiles.curAngle[i]);
    }

    // 绘制激光（半透明矩形）
    for (int i = 0; i < g_lasers.activeCount; ++i) {
        float ox = g_lasers.originX[i].ToFloat();
        float oy = g_lasers.originY[i].ToFloat();
        float ty = static_cast<float>(H_LOG) - oy;  // Y翻转

        // 激光方向
        float angleRad = g_lasers.angle[i] * (3.14159265f / 32768.0f);  // Angle16 → 弧度
        float len = g_lasers.length[i].ToFloat();
        float w   = g_lasers.width[i].ToFloat();

        // 终点
        float ex = ox + len * sinf(angleRad);
        float ey = oy + len * cosf(angleRad);
        float ety = static_cast<float>(H_LOG) - ey;

        // 预警激光：细黄/橙色闪烁线
        if (g_lasers.flags[i] & LF_WARNING) {
            // 闪烁：每 4 帧闪一次（lifetime 奇偶决定可见）
            bool flicker = (g_lasers.lifetime[i] & 4) != 0;
            if (flicker) {
                Color warnColor = Color{255, 200, 50, 200};  // 亮黄橙色
                DrawLineEx({ox, ty}, {ex, ety}, w, warnColor);
            }
            continue;  // 预警激光不画端点光晕
        }

        // 颜色：敌方红色，自方蓝绿色
        Color laserColor = (g_lasers.flags[i] & LF_ENEMY)
                          ? Color{255, 100, 100, 180}
                          : Color{100, 255, 200, 180};

        // 绘制激光线段（简化：用 DrawLineEx 宽线）
        DrawLineEx({ox, ty}, {ex, ety}, w, laserColor);

        // 端点光晕
        DrawCircle((int)ox, (int)ty, w * 0.6f, laserColor);
    }

    // 绘制敌机
    for (int i = 0; i < g_enemies.activeCount; ++i) {
        float lx = g_enemies.prevPosX[i].ToFloat() + (g_enemies.posX[i].ToFloat() - g_enemies.prevPosX[i].ToFloat()) * alpha;
        float ly = g_enemies.prevPosY[i].ToFloat() + (g_enemies.posY[i].ToFloat() - g_enemies.prevPosY[i].ToFloat()) * alpha;
        float tx = lx;
        float ty = static_cast<float>(H_LOG) - ly;
        DrawEnemyShape(tx, ty, g_enemies.type[i]);
        // 调试：受击碰撞框（红色圆）
        if (g_debugHitboxes) {
            float r = g_enemies.radius[i].ToFloat();
            DrawCircleLines((int)tx, (int)ty, r, Color{255, 50, 50, 200});
        }
    }

    // 绘制 Boss
    if (g_boss.IsAlive()) {
        float lx = g_boss.prevPosX.ToFloat() + (g_boss.posX.ToFloat() - g_boss.prevPosX.ToFloat()) * alpha;
        float ly = g_boss.prevPosY.ToFloat() + (g_boss.posY.ToFloat() - g_boss.prevPosY.ToFloat()) * alpha;
        float tx = lx;
        float ty = static_cast<float>(H_LOG) - ly;
        DrawBossShape(tx, ty, static_cast<int>(g_boss.phase), g_boss.phaseFlashTimer);
        // 调试：Boss 受击碰撞框（亮红色圆）
        if (g_debugHitboxes) {
            float r = g_boss.radius.ToFloat();
            DrawCircleLines((int)tx, (int)ty, r, Color{255, 80, 80, 230});
            DrawCircleLines((int)tx, (int)ty, r * 0.5f, Color{255, 255, 0, 200});
        }
    }

    // 绘制道具
    for (int i = 0; i < g_items.activeCount; ++i) {
        float lx = g_items.posX[i].ToFloat();
        float ly = g_items.posY[i].ToFloat();
        float tx = lx;
        float ty = static_cast<float>(H_LOG) - ly; // Y翻转

        // 不同道具不同颜色
        Color itemColor;
        switch (g_items.type[i]) {
            case ITEM_POWER:  itemColor = {255,  80,  80, 255}; break; // 红P
            case ITEM_BOMB:   itemColor = { 80, 120, 255, 255}; break; // 蓝B
            case ITEM_LIFE:   itemColor = { 80, 255, 100, 255}; break; // 绿L
            case ITEM_SCORE:  itemColor = {255, 255,  80, 255}; break; // 黄S
            default:          itemColor = {255, 255, 255, 255}; break;
        }

        // 道具：外框正方形 + 内核小圆
        float size = 14.0f;
        DrawRectangleLines((int)(tx - size), (int)(ty - size),
                           (int)(size * 2), (int)(size * 2), itemColor);
        DrawCircle((int)tx, (int)ty, size * 0.5f, itemColor);
    }

    // 绘制自机
    if (g_player.alive) {
        float lx = g_player.prevPosX.ToFloat() + (g_player.posX.ToFloat() - g_player.prevPosX.ToFloat()) * alpha;
        float ly = g_player.prevPosY.ToFloat() + (g_player.posY.ToFloat() - g_player.prevPosY.ToFloat()) * alpha;
        float tx = lx;
        float ty = static_cast<float>(H_LOG) - ly;
        DrawPlayer(tx, ty, GetSpriteRotationOffset(g_screenMode));
        // 调试：自机受击碰撞框（绿色圆）
        if (g_debugHitboxes) {
            float r = g_player.radius.ToFloat();
            DrawCircleLines((int)tx, (int)ty, r, Color{80, 255, 80, 200});
        }
    }

    // 绘制僚机（小三角形，绿色）
    for (int w = 0; w < MAX_WINGMEN; ++w) {
        if (!g_wingmen[w].active) continue;
        float lx = g_wingmen[w].prevPosX.ToFloat() + (g_wingmen[w].posX.ToFloat() - g_wingmen[w].prevPosX.ToFloat()) * alpha;
        float ly = g_wingmen[w].prevPosY.ToFloat() + (g_wingmen[w].posY.ToFloat() - g_wingmen[w].prevPosY.ToFloat()) * alpha;
        float tx = lx;
        float ty = static_cast<float>(H_LOG) - ly;
        // 僚机形状：小三角（比自机小）
        Vector2 triTop    = {tx,       ty - 12.0f};
        Vector2 triLeft   = {tx - 8.0f, ty + 8.0f};
        Vector2 triRight  = {tx + 8.0f, ty + 8.0f};
        Color wingColor   = {100, 255, 150, 220};
        DrawTriangle(triTop, triRight, triLeft, wingColor);
    }

    EndTextureMode();
}

// 战场画布投影到物理窗口（竖屏 DrawTexturePro / 横屏 rlgl 手动四边形）
static void DrawBattleProjection() {
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    ProjectionParams proj = CalcProjection(g_screenMode, sw, sh);

    if (g_screenMode == ScreenMode::VERTICAL) {
        // 竖屏：DrawTexturePro 直投（负 srcRec.height 修正 FBO Y 翻转）
        Rectangle srcRec = {0, 0, static_cast<float>(W_LOG), -static_cast<float>(H_LOG)};
        Rectangle dstRec = {proj.dstX, proj.dstY, proj.dstW, proj.dstH};
        Vector2 origin = {0, 0};
        DrawTexturePro(g_battleCanvas.texture, srcRec, dstRec, origin, 0.0f, WHITE);
    } else {
        // 横屏：用 rlgl 手动四边形精确控制旋转 + UV，绕开 DrawTexturePro
        // 负 srcRec.height 与 rotation 组合的 bug。
        // 逆时针90°：画布"上"(Y正/推进方向)→物理右，自机由左向右飞。
        float dx = proj.dstX, dy = proj.dstY, dw = proj.dstW, dh = proj.dstH;
        rlSetTexture(g_battleCanvas.texture.id);
        rlBegin(RL_QUADS);
        rlColor4ub(255, 255, 255, 255);
        rlTexCoord2f(0.0f, 0.0f); rlVertex2f(dx, dy);             // 左上 ↔ 纹理左下(画布底)
        rlTexCoord2f(1.0f, 0.0f); rlVertex2f(dx, dy + dh);        // 左下 ↔ 纹理右下
        rlTexCoord2f(1.0f, 1.0f); rlVertex2f(dx + dw, dy + dh);  // 右下 ↔ 纹理右上(画布顶)
        rlTexCoord2f(0.0f, 1.0f); rlVertex2f(dx + dw, dy);        // 右上 ↔ 纹理左上(画布顶)
        rlEnd();
        rlSetTexture(0);
    }
}

// 调试 HUD（仅 INGAME/PAUSED 显示，直面物理屏幕）
static void DrawHUD() {
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    DrawText(TextFormat("Lives: %d", g_player.lives), 10, 10, 20, WHITE);
    DrawText(TextFormat("Power: %d", g_player.powerLevel), 10, 35, 18, YELLOW);
    DrawText(TextFormat("Bombs: %d", g_player.bombCount), 10, 58, 18, SKYBLUE);
    DrawText(TextFormat("Bullets: %d", g_bullets.activeCount), 10, 82, 16, GRAY);
    DrawText(TextFormat("Enemies: %d", g_enemies.activeCount), 10, 102, 16, GRAY);
    DrawText(TextFormat("Tick: %llu", (unsigned long long)g_loop.tick), 10, 122, 16, GRAY);
    DrawText(g_screenMode == ScreenMode::VERTICAL ? "Vertical (w<h)" : "Horizontal (w>h)",
             10, sh - 25, 16, DARKGRAY);
    DrawText("Resize window to switch mode", 10, sh - 45, 14, DARKGRAY);
    DrawFPS(sw - 90, 10);

    // Boss 血条（仅在 Boss 存活时显示）
    if (g_boss.IsAlive()) {
        int barW = sw - 200;
        int barH = 24;
        int barX = 100;
        int barY = sh - 35;
        float pct = static_cast<float>(g_boss.hp) / static_cast<float>(g_boss.maxHp);
        DrawRectangle(barX, barY, barW, barH, Color{30, 30, 30, 200});
        DrawRectangle(barX, barY, static_cast<int>(barW * pct), barH, Color{200, 60, 60, 255});
        DrawRectangleLines(barX, barY, barW, barH, WHITE);
        DrawText("BOSS", barX + barW / 2 - 30, barY + 4, 18, WHITE);
    }
}

// 暂停覆盖层：半透明遮罩 + 文字提示
static void DrawPauseOverlay() {
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    DrawRectangle(0, 0, sw, sh, Color{0, 0, 0, 140});   // 半透明黑
    DrawText("PAUSED", sw / 2 - 80, sh / 2 - 30, 50, WHITE);
    DrawText("[P] / [ESC] Resume", sw / 2 - 110, sh / 2 + 30, 22, LIGHTGRAY);
}

// 结算覆盖层：GAME OVER / STAGE CLEAR + 重开提示
static void DrawResultOverlay() {
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    DrawRectangle(0, 0, sw, sh, Color{0, 0, 0, 160});
    bool cleared = (g_resultType == ResultType::CLEARED);
    const char* title = cleared ? "STAGE CLEAR" : "GAME OVER";
    Color titleColor = cleared ? Color{120, 230, 120, 255} : Color{240, 80, 80, 255};
    DrawText(title, sw / 2 - 120, sh / 2 - 40, 50, titleColor);
    DrawText("[R] Restart    [ESC] Quit", sw / 2 - 140, sh / 2 + 30, 24, LIGHTGRAY);
}

// ── 渲染入口（按状态分发）──
void Render(float alpha) {
    BeginDrawing();

    if (g_gameState == GameState::BOOT || g_gameState == GameState::LOADING) {
        // 启动/加载：黑屏，避免闪现空白战场
        ClearBackground(BLACK);
        EndDrawing();
        return;
    }

    // INGAME / PAUSED / RESULT：先画战场内容到画布，再投影
    DrawBattleScene(alpha);
    ClearBackground(BLACK);
    DrawBattleProjection();

    // 状态覆盖层（HUD 仅战斗/暂停；结算/暂停各加专属覆盖层）
    if (g_gameState == GameState::INGAME) {
        DrawHUD();
    } else if (g_gameState == GameState::PAUSED) {
        DrawHUD();
        DrawPauseOverlay();
    } else if (g_gameState == GameState::RESULT) {
        DrawResultOverlay();
    }

    // 炸弹白闪特效（全屏半透明白色覆盖，渐淡）
    if (g_bombFlashTimer > 0) {
        int sw = GetScreenWidth();
        int sh = GetScreenHeight();
        uint8_t flashAlpha = static_cast<uint8_t>(g_bombFlashTimer * 8);  // 30帧→240→渐淡
        if (flashAlpha > 200) flashAlpha = 200;
        Color flashColor = {255, 255, 255, flashAlpha};
        DrawRectangle(0, 0, sw, sh, flashColor);
    }

    EndDrawing();
}

} // namespace jo

// ── main ──

int main() {
    // 先随便建一个小窗口，然后调用 raylib 的 MaximizeWindow() 最大化
    // MaximizeWindow() 用系统原生最大化行为，天然排除任务栏，无需 Win32 API
    InitWindow(540, 960, "JO-Radvora Engine - Smoke Test");
    SetTargetFPS(144);
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    MaximizeWindow();
    // 禁用 raylib 默认 ESC 退出窗口行为，让 ESC 完全由状态机逻辑控制
    // （PAUSED 下 ESC=继续游戏，RESULT 下 ESC=退出）
    SetExitKey(0);

    // ── BOOT 阶段：引擎初始化 ──
    jo::g_loop.Init();

    // ── LOADING 阶段：加载关卡数据 ──
    // 尝试多个候选相对路径：直接运行(exe在build/Release/)与从根目录运行都覆盖
    const char* candidates[] = {
        "levels/level1.bin",                // 从项目根运行
        "../../levels/level1.bin",           // 从 build/Release/ 运行
        "../levels/level1.bin"               // 从 build/ 运行
    };
    FILE* fp = nullptr;
    for (const char* path : candidates) {
        fp = std::fopen(path, "rb");
        if (fp) { std::printf("[level] 尝试路径: %s 命中\n", path); break; }
    }
    if (!fp) {
        SetWindowTitle("JO-Radvora - !!! 关卡加载失败 (level1.bin not found)");
        std::printf("[ERROR] 无法加载 level1.bin（尝试过 3 个候选路径）\n");
        // 加载失败：留在 BOOT（渲染黑屏），不进游戏
    } else {
        std::fseek(fp, 0, SEEK_END);
        jo::g_levelLen = std::ftell(fp);
        std::fseek(fp, 0, SEEK_SET);
        jo::g_levelBuf = (unsigned char*)std::malloc(jo::g_levelLen);
        std::fread(jo::g_levelBuf, 1, jo::g_levelLen, fp);
        std::fclose(fp);
        jo::g_timeline.Bind(jo::g_levelBuf, &jo::g_player);
        const char* status = jo::g_timeline.Ready() ? "ready" : "FAILED";
        SetWindowTitle("JO-Radvora - Smoke Test (level loaded)");
        std::printf("[OK] 关卡加载: %ld bytes, timeline=%s\n",
                    jo::g_levelLen, status);
        // 加载成功 → 首次进游戏（StartLevel 内含玩家Init+剧本Reset+清池+TransitionTo(INGAME)）
        jo::StartLevel();
    }

    // ── 主循环 ──
    while (!WindowShouldClose()) {
        bool shouldRender = jo::g_loop.Tick();
        // 状态切换输入：每帧轮询一次，不受 PAUSED 冻结（否则暂停时按 P 无响应）
        jo::UpdateGameStateInput();
        if (shouldRender) {
            // 根据窗口宽高比自动检测屏幕模式
            jo::UpdateScreenMode();
            jo::Render(jo::g_loop.alpha);
        }
    }

    if (jo::g_levelBuf) std::free(jo::g_levelBuf);
    CloseWindow();
    return 0;
}
