#include "GameState.h"
#include "../ecs/BulletPool.h"
#include "../ecs/EnemyPool.h"
#include "../ecs/ParticlePool.h"

namespace jo {

// 前向声明全局池实例（定义在 main.cpp）
extern BulletPool   g_bullets;
extern EnemyPool    g_enemies;
extern ParticlePool g_particles;

void TransitionTo(GameState newState) {
    GameState oldState = g_gameState;
    g_gameState = newState;

    switch (newState) {
        case GameState::LOADING:
            // 清池，准备按关卡数据重灌
            g_bullets.Clear();
            g_enemies.Clear();
            g_particles.Clear();
            break;

        case GameState::INGAME:
            // tick=0 由 GameLoop 在进入 INGAME 时重置
            break;

        case GameState::PAUSED:
            // 不清池，仅冻结逻辑更新
            break;

        case GameState::RESULT:
            // 不立即清池，结算画面仍渲染最终战场
            break;

        case GameState::MAIN_MENU:
            // 清池 + 释放关卡资源
            g_bullets.Clear();
            g_enemies.Clear();
            g_particles.Clear();
            break;

        default:
            break;
    }
}

} // namespace jo
