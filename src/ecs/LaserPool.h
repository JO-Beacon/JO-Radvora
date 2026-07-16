#pragma once
// JO-Radvora 引擎 - 激光 SoA 池
// 激光不是弹丸，是持续伤害区域（直线），双方都能用（自机+Boss）

#include "../core/World.h"
#include "../math/FixedPoint.h"
#include "../math/SinTable.h"
#include <cstdint>

namespace jo {

// ── 激光标志位 ──
enum LaserFlags : uint32_t {
    LF_ACTIVE  = 1 << 0,
    LF_ENEMY   = 1 << 1,   // 敌方激光 vs 自方激光
    LF_WARNING = 1 << 2,   // 预警激光（无伤害，仅视觉提示，细而闪烁）
};

// ── 激光 SoA 池 ──
// 激光从 origin 沿 angle 方向发射，有宽度和长度，持续 lifetime 帧，每帧造成 damage 伤害
struct LaserPool {
    Fixed    originX[MAX_LASERS];    // 发射点 X
    Fixed    originY[MAX_LASERS];    // 发射点 Y
    Angle16  angle[MAX_LASERS];      // 方向（0=Y正/上）
    Fixed    width[MAX_LASERS];      // 宽度（逻辑像素）
    Fixed    length[MAX_LASERS];     // 长度（覆盖全屏则用大值如 H_LOG）
    int32_t  lifetime[MAX_LASERS];   // 剩余帧数（每帧 -1）
    int32_t  damage[MAX_LASERS];     // 每帧持续伤害
    uint32_t flags[MAX_LASERS];      // ACTIVE / ENEMY
    int      activeCount = 0;

    void Clear() {
        activeCount = 0;
    }

    // 生成一道激光，返回索引；-1 表示池满
    int Spawn(Fixed x, Fixed y, Angle16 dir, Fixed w, Fixed len,
              int life, int dmg, bool isEnemy) {
        if (activeCount >= MAX_LASERS) return -1;
        int i = activeCount++;
        originX[i] = x;
        originY[i] = y;
        angle[i] = dir;
        width[i] = w;
        length[i] = len;
        lifetime[i] = life;
        damage[i] = dmg;
        flags[i] = LF_ACTIVE | (isEnemy ? LF_ENEMY : 0);
        return i;
    }

    // 生成预警激光（无伤害，细线条闪烁，用于 Boss 激光前摇）
    int SpawnWarning(Fixed x, Fixed y, Angle16 dir, Fixed len, int life, bool isEnemy) {
        if (activeCount >= MAX_LASERS) return -1;
        int i = activeCount++;
        originX[i] = x;
        originY[i] = y;
        angle[i] = dir;
        width[i] = Fixed::FromFloat(3.0f);  // 预警线很细
        length[i] = len;
        lifetime[i] = life;
        damage[i] = 0;  // 无伤害
        flags[i] = LF_ACTIVE | LF_WARNING | (isEnemy ? LF_ENEMY : 0);
        return i;
    }

    // 尾部交换覆灭
    void SwapBack(int deadIdx) {
        int last = activeCount - 1;
        if (deadIdx != last) {
            originX[deadIdx]  = originX[last];
            originY[deadIdx]  = originY[last];
            angle[deadIdx]    = angle[last];
            width[deadIdx]    = width[last];
            length[deadIdx]   = length[last];
            lifetime[deadIdx] = lifetime[last];
            damage[deadIdx]   = damage[last];
            flags[deadIdx]    = flags[last];
        }
        activeCount--;
    }

    // 更新：寿命递减 + 过期删除
    void Update() {
        for (int i = 0; i < activeCount; ) {
            lifetime[i]--;
            if (lifetime[i] <= 0) {
                SwapBack(i);
                continue;
            }
            i++;
        }
    }

    // ── 碰撞检测：点到激光线段的距离 < width/2 ──
    // 返回 true 表示点(px,py)在第 idx 道激光内
    bool HitTest(int idx, Fixed px, Fixed py) const {
        // 激光方向向量（angle=0 → Y正/上 → dirX=0, dirY=1）
        Fixed dirX = FixedSin(angle[idx]);
        Fixed dirY = FixedCos(angle[idx]);

        // 从 origin 到 point 的向量
        Fixed dx = px - originX[idx];
        Fixed dy = py - originY[idx];

        // 点积：投影长度（沿激光方向的距离）
        Fixed proj = dx * dirX + dy * dirY;
        // 投影 < 0 或 > length，则不在激光范围内
        if (proj < FIXED_ZERO) return false;
        if (proj > length[idx]) return false;

        // 垂直距离 = |dx*dirY - dy*dirX|（叉积的绝对值）
        Fixed perpDist = dx * dirY - dy * dirX;
        if (perpDist < FIXED_ZERO) perpDist = Fixed(0) - perpDist;  // abs

        // 距离 < 宽度/2 则命中
        Fixed halfWidth = width[idx] * Fixed::FromFloat(0.5f);
        return perpDist < halfWidth;
    }
};

} // namespace jo
