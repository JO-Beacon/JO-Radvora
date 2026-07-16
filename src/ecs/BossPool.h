#pragma once
// JO-Radvora 引擎 - Boss 专属池与状态机
// 彻底独立于 EnemyPool：单 Boss 专用，维护阶段、入场、攻击计时与 HP

#include "../core/World.h"
#include "../math/FixedPoint.h"
#include <cstdint>

namespace jo {

enum BossPhase : int32_t {
    BOSS_PHASE_NONE = -1,
    BOSS_PHASE_1 = 0,
    BOSS_PHASE_2 = 1,
    BOSS_PHASE_3 = 2,
};

enum BossFlags : uint32_t {
    BOF_ACTIVE   = 1 << 0,
    BOF_DEAD     = 1 << 1,
    BOF_ENTERING = 1 << 2,
};

struct BossPool {
    bool active = false;

    Fixed posX;
    Fixed posY;
    Fixed prevPosX;
    Fixed prevPosY;
    Fixed velX;
    Fixed velY;
    Fixed radius;

    int32_t hp = 0;
    int32_t maxHp = 0;
    BossPhase phase = BOSS_PHASE_NONE;
    int32_t phaseTimer = 0;
    int32_t attackCooldown = 0;
    int32_t phaseFlashTimer = 0;
    int32_t laserHitCooldown = 0;  // 激光受击冷却（防止每帧扣血）
    uint32_t flags = 0;

    void Clear() {
        active = false;
        posX = FIXED_ZERO;
        posY = FIXED_ZERO;
        prevPosX = FIXED_ZERO;
        prevPosY = FIXED_ZERO;
        velX = FIXED_ZERO;
        velY = FIXED_ZERO;
        radius = FIXED_ZERO;
        hp = 0;
        maxHp = 0;
        phase = BOSS_PHASE_NONE;
        phaseTimer = 0;
        attackCooldown = 0;
        phaseFlashTimer = 0;
        laserHitCooldown = 0;
        flags = 0;
    }

    void Spawn(Fixed x, Fixed y, Fixed r, int32_t bossHp) {
        active = true;
        posX = x;
        posY = y;
        prevPosX = x;
        prevPosY = y;
        velX = FIXED_ZERO;
        velY = Fixed::FromFloat(-5.0f);
        radius = r;
        hp = bossHp;
        maxHp = bossHp;
        phase = BOSS_PHASE_1;
        phaseTimer = 0;
        attackCooldown = 90;
        phaseFlashTimer = 0;
        flags = BOF_ACTIVE | BOF_ENTERING;
    }

    bool IsAlive() const {
        return active && !(flags & BOF_DEAD) && hp > 0;
    }

    void MarkDead() {
        flags |= BOF_DEAD;
        hp = 0;
    }

    void UpdateMotion() {
        if (!active) return;
        prevPosX = posX;
        prevPosY = posY;

        if (flags & BOF_ENTERING) {
            posY += velY;
            Fixed stopY = Fixed::FromInt(H_LOG - 700);
            if (posY <= stopY) {
                posY = stopY;
                velY = FIXED_ZERO;
                flags &= ~BOF_ENTERING;
            }
        }

        phaseTimer++;
        if (attackCooldown > 0) attackCooldown--;
        if (phaseFlashTimer > 0) phaseFlashTimer--;
        if (laserHitCooldown > 0) laserHitCooldown--;
    }

    bool UpdatePhaseByHp() {
        if (!IsAlive() || maxHp <= 0) return false;
        BossPhase nextPhase = phase;
        if (hp <= maxHp / 3) nextPhase = BOSS_PHASE_3;
        else if (hp <= (maxHp * 2) / 3) nextPhase = BOSS_PHASE_2;
        else nextPhase = BOSS_PHASE_1;

        if (nextPhase != phase) {
            phase = nextPhase;
            phaseTimer = 0;
            attackCooldown = 45;
            phaseFlashTimer = 24;
            return true;
        }
        return false;
    }
};

} // namespace jo
