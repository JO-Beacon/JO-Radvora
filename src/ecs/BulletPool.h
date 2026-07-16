#pragma once
// JO-Radvora 引擎 - 子弹 SoA 池
// 见 plans/引擎细化-SoA与物理网格.md §2

#include "../core/World.h"
#include "../math/FixedPoint.h"
#include "../math/SinTable.h"
#include <cstdint>

namespace jo {

// ── 子弹标志位 ──
enum BulletFlags : uint32_t {
    BF_ACTIVE          = 1 << 0,
    BF_DEAD            = 1 << 1,
    BF_TRACKING        = 1 << 2,   // 追踪弹
    BF_ENEMY_BULLET    = 1 << 3,   // 敌弹（vs 自机弹）
};

// ── 主 SoA 结构（所有子弹共有热字段）──
struct BulletPool {
    // 位置（定点数，逻辑世界坐标）
    Fixed posX[MAX_BULLETS];
    Fixed posY[MAX_BULLETS];
    // 上一帧位置（渲染插值用）
    Fixed prevPosX[MAX_BULLETS];
    Fixed prevPosY[MAX_BULLETS];
    // 速度
    Fixed velX[MAX_BULLETS];
    Fixed velY[MAX_BULLETS];
    // 碰撞半径
    Fixed radius[MAX_BULLETS];
    // 逻辑朝向 Angle16 (0=Y正/前进方向)
    Angle16 spriteAngle[MAX_BULLETS];
    // 标志位
    uint32_t flags[MAX_BULLETS];
    // 剩余存活帧数（整型，每逻辑帧 -1，≤0 标记 DEAD）
    int32_t lifetime[MAX_BULLETS];
    // 伤害
    uint16_t damage[MAX_BULLETS];
    // 贴图 ID
    uint16_t spriteId[MAX_BULLETS];

    // ── 追踪弹旁路数组（仅 TRACKING 子弹访问）──
    uint32_t trackTargetId[MAX_BULLETS];
    Fixed    trackTurnRate[MAX_BULLETS];  // Angle16 per frame
    Angle16  trackCurAngle[MAX_BULLETS];
    Fixed    trackSpeed[MAX_BULLETS];     // 原始速度大小（每帧重算 velX/velY 用）

    // 活跃计数
    int activeCount = 0;

    // ── 方法 ──
    void Clear() {
        activeCount = 0;
    }

    // 生成一颗固定弹，返回索引；-1 表示池满
    int SpawnFixed(Fixed x, Fixed y, Angle16 angle, Fixed speed,
                   Fixed r, int life, uint16_t dmg, uint16_t sprite, bool isEnemy) {
        if (activeCount >= MAX_BULLETS) return -1;
        int i = activeCount++;
        posX[i] = x;
        posY[i] = y;
        prevPosX[i] = x;
        prevPosY[i] = y;
        velX[i] = speed * FixedSin(angle);  // angle=0 → sin=0, cos=1 → velY=speed (向上)
        velY[i] = speed * FixedCos(angle);  // cos(0)=1 → 向 Y 正方向
        radius[i] = r;
        spriteAngle[i] = angle;
        flags[i] = BF_ACTIVE | (isEnemy ? BF_ENEMY_BULLET : 0);
        lifetime[i] = life;
        damage[i] = dmg;
        spriteId[i] = sprite;
        trackTargetId[i] = 0;
        trackTurnRate[i] = FIXED_ZERO;
        trackCurAngle[i] = 0;
        trackSpeed[i] = FIXED_ZERO;       // 固定弹不追踪，置零
        return i;
    }

    // 生成一颗追踪弹
    int SpawnTracking(Fixed x, Fixed y, Fixed speed, Angle16 initAngle,
                      Fixed turnRate, uint32_t targetId,
                      Fixed r, int life, uint16_t dmg, uint16_t sprite, bool isEnemy) {
        if (activeCount >= MAX_BULLETS) return -1;
        int i = activeCount++;
        posX[i] = x;
        posY[i] = y;
        prevPosX[i] = x;
        prevPosY[i] = y;
        velX[i] = speed * FixedSin(initAngle);
        velY[i] = speed * FixedCos(initAngle);
        radius[i] = r;
        spriteAngle[i] = initAngle;
        flags[i] = BF_ACTIVE | BF_TRACKING | (isEnemy ? BF_ENEMY_BULLET : 0);
        lifetime[i] = life;
        damage[i] = dmg;
        spriteId[i] = sprite;
        trackTargetId[i] = targetId;
        trackTurnRate[i] = turnRate;
        trackCurAngle[i] = initAngle;
        trackSpeed[i] = speed;             // 存原始速度大小，每帧重算 velX/velY
        return i;
    }

    // 尾部交换覆灭：将 deadIdx 处用末尾活跃项覆盖
    void SwapBack(int deadIdx) {
        int last = activeCount - 1;
        if (deadIdx != last) {
            posX[deadIdx] = posX[last];
            posY[deadIdx] = posY[last];
            prevPosX[deadIdx] = prevPosX[last];
            prevPosY[deadIdx] = prevPosY[last];
            velX[deadIdx] = velX[last];
            velY[deadIdx] = velY[last];
            radius[deadIdx] = radius[last];
            spriteAngle[deadIdx] = spriteAngle[last];
            flags[deadIdx] = flags[last];
            lifetime[deadIdx] = lifetime[last];
            damage[deadIdx] = damage[last];
            spriteId[deadIdx] = spriteId[last];
            trackTargetId[deadIdx] = trackTargetId[last];
            trackTurnRate[deadIdx] = trackTurnRate[last];
            trackCurAngle[deadIdx] = trackCurAngle[last];
            trackSpeed[deadIdx] = trackSpeed[last];
        }
        activeCount--;
    }
};

} // namespace jo
