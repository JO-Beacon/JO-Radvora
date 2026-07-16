#pragma once
// JO-Radvora 引擎 - 碰撞检测
// 均匀网格空间分割 + 圆心距平方判定
// 参考 plans/引擎细化-SoA与物理网格.md §4

#include "../core/World.h"
#include "../math/FixedPoint.h"
#include "../ecs/BulletPool.h"
#include "../ecs/EnemyPool.h"
#include "../ecs/PlayerState.h"
#include <cstdint>
#include <vector>

namespace jo {

// 均匀网格：每帧重建
struct CollisionGrid {
    // 每个 cell 存储实体索引列表
    // 分层：敌弹 vs 自机弹分开存
    struct Cell {
        std::vector<uint16_t> enemyBullets;   // 敌弹索引
        std::vector<uint16_t> playerBullets;  // 自机弹索引
        std::vector<uint16_t> enemies;        // 敌机索引
    };

    Cell cells[GRID_COLS * GRID_ROWS];

    void Clear() {
        for (int i = 0; i < GRID_COLS * GRID_ROWS; ++i) {
            cells[i].enemyBullets.clear();
            cells[i].playerBullets.clear();
            cells[i].enemies.clear();
        }
    }

    // 获取实体所在 cell 索引（clamp 到网格范围）
    static int GetCellIndex(Fixed px, Fixed py) {
        int cx = px.ToInt() / static_cast<int>(GRID_CELL_SIZE);
        int cy = py.ToInt() / static_cast<int>(GRID_CELL_SIZE);
        if (cx < 0) cx = 0;
        if (cx >= GRID_COLS) cx = GRID_COLS - 1;
        if (cy < 0) cy = 0;
        if (cy >= GRID_ROWS) cy = GRID_ROWS - 1;
        return cy * GRID_COLS + cx;
    }

    // 插入子弹到网格
    void InsertBullets(const BulletPool& pool) {
        for (int i = 0; i < pool.activeCount; ++i) {
            int ci = GetCellIndex(pool.posX[i], pool.posY[i]);
            if (pool.flags[i] & BF_ENEMY_BULLET) {
                cells[ci].enemyBullets.push_back(static_cast<uint16_t>(i));
            } else {
                cells[ci].playerBullets.push_back(static_cast<uint16_t>(i));
            }
        }
    }

    // 插入敌机到网格
    void InsertEnemies(const EnemyPool& pool) {
        for (int i = 0; i < pool.activeCount; ++i) {
            int ci = GetCellIndex(pool.posX[i], pool.posY[i]);
            cells[ci].enemies.push_back(static_cast<uint16_t>(i));
        }
    }
};

// 圆心距平方碰撞判定（杜绝开方）
// 注意：用 int64 计算避免 Q16.16 定点数乘法溢出
inline bool CheckCollision(Fixed ax, Fixed ay, Fixed ar, Fixed bx, Fixed by, Fixed br) {
    // 转换到原始 Q16.16 整数值，用 int64 计算距离平方
    int64_t dx = static_cast<int64_t>(ax.raw) - static_cast<int64_t>(bx.raw);
    int64_t dy = static_cast<int64_t>(ay.raw) - static_cast<int64_t>(by.raw);
    int64_t dist2_raw = dx * dx + dy * dy;  // raw 单位的平方（Q32.32）
    int64_t radSum_raw = static_cast<int64_t>(ar.raw) + static_cast<int64_t>(br.raw);
    int64_t radSum2_raw = radSum_raw * radSum_raw;  // raw 单位的平方
    return dist2_raw <= radSum2_raw;
}

// 碰撞检测主函数
struct CollisionResult {
    int playerHitCount;       // 本帧自机被命中次数
    int enemiesKilled;        // 本帧被击杀敌机数
};

CollisionResult RunCollision(BulletPool& bullets, EnemyPool& enemies,
                             PlayerState& player, CollisionGrid& grid);

} // namespace jo
