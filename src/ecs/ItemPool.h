#pragma once
// JO-Radvora 引擎 - 道具 SoA 池
// 击杀敌机随机掉落道具，自机接触拾取

#include "../core/World.h"
#include "../math/FixedPoint.h"
#include <cstdint>

namespace jo {

// ── 道具类型 ──
enum ItemType : uint8_t {
    ITEM_POWER = 0,   // 红P：武器升级（满级变分数）
    ITEM_BOMB = 1,    // 蓝B：炸弹+1
    ITEM_LIFE = 2,    // 绿L：生命+1（稀有）
    ITEM_SCORE = 3,   // 黄S：加分
    ITEM_TYPE_COUNT
};

// ── 道具标志位 ──
enum ItemFlags : uint32_t {
    IF_ACTIVE = 1 << 0,
    IF_DEAD   = 1 << 1,
};

// ── 道具 SoA 池 ──
struct ItemPool {
    Fixed posX[MAX_ITEMS];
    Fixed posY[MAX_ITEMS];
    Fixed velY[MAX_ITEMS];      // 下落速度（缓慢）
    ItemType type[MAX_ITEMS];
    uint32_t flags[MAX_ITEMS];
    int activeCount = 0;

    void Clear() {
        activeCount = 0;
    }

    // 生成一个道具，返回索引；-1 表示池满
    int Spawn(Fixed x, Fixed y, ItemType t) {
        if (activeCount >= MAX_ITEMS) return -1;
        int i = activeCount++;
        posX[i] = x;
        posY[i] = y;
        velY[i] = Fixed::FromFloat(-0.8f);  // 缓慢下落
        type[i] = t;
        flags[i] = IF_ACTIVE;
        return i;
    }

    // 尾部交换覆灭
    void SwapBack(int deadIdx) {
        int last = activeCount - 1;
        if (deadIdx != last) {
            posX[deadIdx] = posX[last];
            posY[deadIdx] = posY[last];
            velY[deadIdx] = velY[last];
            type[deadIdx] = type[last];
            flags[deadIdx] = flags[last];
        }
        activeCount--;
    }
};

} // namespace jo
