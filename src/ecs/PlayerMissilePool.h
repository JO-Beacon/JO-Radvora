#pragma once
// JO-Radvora 引擎 - 我方导弹独立池
// 完全独立于敌方导弹系统：独立数据、独立追踪、独立寿命、独立碰撞
// 导弹采用加速模型：初始速度低，每帧加速，直至达到最大速度

#include "../core/World.h"
#include "../math/FixedPoint.h"
#include "../math/SinTable.h"
#include "EnemyPool.h"
#include "BossPool.h"
#include <cstdint>

namespace jo {

constexpr int MAX_PLAYER_MISSILES = 32;

struct PlayerMissilePool {
    Fixed posX[MAX_PLAYER_MISSILES];
    Fixed posY[MAX_PLAYER_MISSILES];
    Fixed prevPosX[MAX_PLAYER_MISSILES];
    Fixed prevPosY[MAX_PLAYER_MISSILES];
    Angle16 curAngle[MAX_PLAYER_MISSILES];
    Fixed speed[MAX_PLAYER_MISSILES];       // 当前速度（动态）
    Fixed maxSpeed[MAX_PLAYER_MISSILES];    // 最大速度上限
    Fixed accel[MAX_PLAYER_MISSILES];       // 每帧加速度
    Fixed turnRate[MAX_PLAYER_MISSILES];
    Fixed radius[MAX_PLAYER_MISSILES];
    int32_t lifetime[MAX_PLAYER_MISSILES];
    int32_t age[MAX_PLAYER_MISSILES];       // 存活帧数（用于加速曲线）
    uint16_t damage[MAX_PLAYER_MISSILES];
    uint32_t flags[MAX_PLAYER_MISSILES];
    int activeCount = 0;

    enum MissileFlags : uint32_t {
        PMF_ACTIVE = 1 << 0,
        PMF_DEAD   = 1 << 1,
    };

    void Clear() {
        activeCount = 0;
    }

    // 生成导弹：startSpeed 为初始速度，maxSpd 为速度上限，acceleration 为每帧加速度
    int Spawn(Fixed x, Fixed y, Fixed startSpeed, Fixed maxSpd, Fixed acceleration,
              Angle16 initAngle, Fixed missileTurnRate, Fixed r, int32_t life, uint16_t dmg) {
        if (activeCount >= MAX_PLAYER_MISSILES) return -1;
        int i = activeCount++;
        posX[i] = x;
        posY[i] = y;
        prevPosX[i] = x;
        prevPosY[i] = y;
        curAngle[i] = initAngle;
        speed[i] = startSpeed;
        maxSpeed[i] = maxSpd;
        accel[i] = acceleration;
        turnRate[i] = missileTurnRate;
        radius[i] = r;
        lifetime[i] = life;
        age[i] = 0;
        damage[i] = dmg;
        flags[i] = PMF_ACTIVE;
        return i;
    }

    void SwapBack(int idx) {
        int last = activeCount - 1;
        if (idx != last) {
            posX[idx] = posX[last];
            posY[idx] = posY[last];
            prevPosX[idx] = prevPosX[last];
            prevPosY[idx] = prevPosY[last];
            curAngle[idx] = curAngle[last];
            speed[idx] = speed[last];
            maxSpeed[idx] = maxSpeed[last];
            accel[idx] = accel[last];
            turnRate[idx] = turnRate[last];
            radius[idx] = radius[last];
            lifetime[idx] = lifetime[last];
            age[idx] = age[last];
            damage[idx] = damage[last];
            flags[idx] = flags[last];
        }
        activeCount--;
    }

    // 追踪目标位置（优先 Boss > 最近杂兵 > 保持直线）
    void Update(const EnemyPool& enemies, const BossPool& boss) {
        for (int i = 0; i < activeCount; ) {
            if (flags[i] & PMF_DEAD) {
                SwapBack(i);
                continue;
            }

            prevPosX[i] = posX[i];
            prevPosY[i] = posY[i];
            age[i]++;

            // ── 1. 选取追踪目标 ──
            // 优先级：Boss 存活时直接锁 Boss，否则找最近杂兵
            Fixed targetX;
            Fixed targetY;
            bool hasTarget = false;

            if (boss.IsAlive()) {
                targetX = boss.posX;
                targetY = boss.posY;
                hasTarget = true;
            } else {
                int nearestIdx = -1;
                Fixed nearestDist2(0x7fffffff);
                for (int e = 0; e < enemies.activeCount; ++e) {
                    if (enemies.flags[e] & EF_DEAD) continue;
                    Fixed dx = enemies.posX[e] - posX[i];
                    Fixed dy = enemies.posY[e] - posY[i];
                    // 用 int64 计算避免定点数溢出
                    int64_t dxr = dx.raw;
                    int64_t dyr = dy.raw;
                    int64_t d2 = dxr * dxr + dyr * dyr;
                    if (nearestIdx < 0 || d2 < static_cast<int64_t>(nearestDist2.raw)) {
                        nearestIdx = e;
                        nearestDist2 = Fixed(static_cast<int32_t>(d2 > 0x7fffffff ? 0x7fffffff : d2));
                    }
                }
                if (nearestIdx >= 0) {
                    targetX = enemies.posX[nearestIdx];
                    targetY = enemies.posY[nearestIdx];
                    hasTarget = true;
                }
            }

            // ── 2. 限速转向 ──
            if (hasTarget) {
                Fixed dx = targetX - posX[i];
                Fixed dy = targetY - posY[i];
                Angle16 mathAngle = FixedAtan2(dy, dx);
                Angle16 targetAngle = static_cast<Angle16>(16384 - mathAngle);

                int delta = static_cast<int>(targetAngle) - static_cast<int>(curAngle[i]);
                if (delta > 32768) delta -= 65536;
                if (delta < -32768) delta += 65536;

                int maxTurn = turnRate[i].ToInt();
                if (delta > maxTurn) delta = maxTurn;
                else if (delta < -maxTurn) delta = -maxTurn;

                curAngle[i] = static_cast<Angle16>(static_cast<int>(curAngle[i]) + delta);
            }

            // ── 3. 加速：速度每帧 += accel，上限 maxSpeed ──
            speed[i] += accel[i];
            if (speed[i] > maxSpeed[i]) speed[i] = maxSpeed[i];

            // ── 4. 移动 ──
            posX[i] += speed[i] * FixedSin(curAngle[i]);
            posY[i] += speed[i] * FixedCos(curAngle[i]);

            lifetime[i]--;
            if (lifetime[i] <= 0) {
                flags[i] |= PMF_DEAD;
            }

            int px = posX[i].ToInt();
            int py = posY[i].ToInt();
            if (px < -100 || px > W_LOG + 100 || py < -100 || py > H_LOG + 100) {
                flags[i] |= PMF_DEAD;
            }

            i++;
        }
    }
};

} // namespace jo
