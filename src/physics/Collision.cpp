#include "Collision.h"

namespace jo {

CollisionResult RunCollision(BulletPool& bullets, EnemyPool& enemies,
                             PlayerState& player, CollisionGrid& grid) {
    CollisionResult result{0, 0};

    // 1. 重建网格
    grid.Clear();
    grid.InsertBullets(bullets);
    grid.InsertEnemies(enemies);

    // 2. 敌弹 vs 自机（自机被弹判定）
    if (player.alive) {
        int pcx = player.posX.ToInt() / static_cast<int>(GRID_CELL_SIZE);
        int pcy = player.posY.ToInt() / static_cast<int>(GRID_CELL_SIZE);

        // 检查 3x3 邻域
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int cx = pcx + dx;
                int cy = pcy + dy;
                if (cx < 0 || cx >= GRID_COLS || cy < 0 || cy >= GRID_ROWS) continue;
                int ci = cy * GRID_COLS + cx;

                for (uint16_t bi : grid.cells[ci].enemyBullets) {
                    if (bullets.flags[bi] & BF_DEAD) continue;
                    if (CheckCollision(player.posX, player.posY, player.radius,
                                       bullets.posX[bi], bullets.posY[bi], bullets.radius[bi])) {
                        bullets.flags[bi] |= BF_DEAD;
                        result.playerHitCount++;
                    }
                }
            }
        }
    }

    // 3. 自机弹 vs 敌机
    for (int ei = 0; ei < enemies.activeCount; ++ei) {
        if (enemies.flags[ei] & EF_DEAD) continue;

        int ecx = enemies.posX[ei].ToInt() / static_cast<int>(GRID_CELL_SIZE);
        int ecy = enemies.posY[ei].ToInt() / static_cast<int>(GRID_CELL_SIZE);

        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int cx = ecx + dx;
                int cy = ecy + dy;
                if (cx < 0 || cx >= GRID_COLS || cy < 0 || cy >= GRID_ROWS) continue;
                int ci = cy * GRID_COLS + cx;

                for (uint16_t bi : grid.cells[ci].playerBullets) {
                    if (bullets.flags[bi] & BF_DEAD) continue;
                    if (enemies.flags[ei] & EF_DEAD) break;  // 敌机已死跳出

                    if (CheckCollision(enemies.posX[ei], enemies.posY[ei], enemies.radius[ei],
                                       bullets.posX[bi], bullets.posY[bi], bullets.radius[bi])) {
                        bullets.flags[bi] |= BF_DEAD;
                        enemies.hp[ei] -= bullets.damage[bi];
                        if (enemies.hp[ei] <= 0) {
                            enemies.flags[ei] |= EF_DEAD;
                            result.enemiesKilled++;
                        }
                    }
                }
            }
        }
    }

    return result;
}

} // namespace jo
