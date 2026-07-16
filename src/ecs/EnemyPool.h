#pragma once
// JO-Radvora 引擎 - 敌机 SoA 池

#include "../core/World.h"
#include "../math/FixedPoint.h"
#include <cstdint>

namespace jo {

enum EnemyFlags : uint32_t {
    EF_ACTIVE = 1 << 0,
    EF_DEAD   = 1 << 1,
};

// 敌机种类（程序绘制图案）
enum EnemyType : uint8_t {
    ENEMY_GRUNT = 0,    // 杂兵：小三角形，直线前进，定时散射
    ENEMY_SPINNER,      // 旋风：旋转的菱形，环形弹幕
    ENEMY_SNIPER,       // 狙击手：十字准星状，自机狙
    ENEMY_CARRIER,      // 母舰：大六边形，释放导弹
    ENEMY_TYPE_COUNT
};

struct EnemyPool {
    Fixed    posX[MAX_ENEMIES];
    Fixed    posY[MAX_ENEMIES];
    Fixed    prevPosX[MAX_ENEMIES];
    Fixed    prevPosY[MAX_ENEMIES];
    Fixed    velX[MAX_ENEMIES];
    Fixed    velY[MAX_ENEMIES];
    Fixed    radius[MAX_ENEMIES];
    uint32_t flags[MAX_ENEMIES];
    int32_t  hp[MAX_ENEMIES];
    int32_t  maxHp[MAX_ENEMIES];
    EnemyType type[MAX_ENEMIES];
    // 射击冷却（帧数倒计时）
    int32_t  fireCooldown[MAX_ENEMIES];
    int32_t  fireRate[MAX_ENEMIES];  // 射击间隔帧数

    int activeCount = 0;

    void Clear() { activeCount = 0; }

    int Spawn(EnemyType t, Fixed x, Fixed y, Fixed vx, Fixed vy,
              Fixed r, int32_t health, int32_t rate) {
        if (activeCount >= MAX_ENEMIES) return -1;
        int i = activeCount++;
        posX[i] = x;
        posY[i] = y;
        prevPosX[i] = x;
        prevPosY[i] = y;
        velX[i] = vx;
        velY[i] = vy;
        radius[i] = r;
        flags[i] = EF_ACTIVE;
        hp[i] = health;
        maxHp[i] = health;
        type[i] = t;
        fireCooldown[i] = rate;
        fireRate[i] = rate;
        return i;
    }

    void SwapBack(int idx) {
        int last = activeCount - 1;
        if (idx != last) {
            posX[idx] = posX[last];
            posY[idx] = posY[last];
            prevPosX[idx] = prevPosX[last];
            prevPosY[idx] = prevPosY[last];
            velX[idx] = velX[last];
            velY[idx] = velY[last];
            radius[idx] = radius[last];
            flags[idx] = flags[last];
            hp[idx] = hp[last];
            maxHp[idx] = maxHp[last];
            type[idx] = type[last];
            fireCooldown[idx] = fireCooldown[last];
            fireRate[idx] = fireRate[last];
        }
        activeCount--;
    }
};

} // namespace jo
