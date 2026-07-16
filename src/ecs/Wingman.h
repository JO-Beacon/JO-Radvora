#pragma once
// JO-Radvora 引擎 - 僚机系统
// 固定 2 架僚机，跟随自机移动并自动射击

#include "../core/World.h"
#include "../math/FixedPoint.h"
#include "../ecs/BulletPool.h"
#include "../ecs/PlayerState.h"
#include <cstdint>

namespace jo {

// 僚机数量固定为 2
constexpr int MAX_WINGMEN = 2;

struct Wingman {
    Fixed posX;
    Fixed posY;
    Fixed prevPosX;
    Fixed prevPosY;
    int32_t fireCooldown;
    int32_t fireRate;     // 比自机慢，8帧
    bool active;          // 被弹后短暂收回
    int32_t reviveTimer;  // 收回倒计时

    void Init(Fixed ownerX, Fixed ownerY, bool isLeft) {
        // 初始位置在自机两侧
        Fixed offX = Fixed::FromFloat(isLeft ? -120.0f : 120.0f);
        posX = ownerX + offX;
        posY = ownerY - Fixed::FromFloat(60.0f);
        prevPosX = posX;
        prevPosY = posY;
        fireCooldown = 0;
        fireRate = 8;     // 8帧射一次（比自机4帧慢一半）
        active = true;
        reviveTimer = 0;
    }

    // 每帧更新：跟随自机 + 射击
    void Update(const PlayerState& owner, BulletPool& bullets, bool isLeft) {
        if (!active) {
            // 被弹收回中，倒计时复活
            reviveTimer++;
            if (reviveTimer > 120) {
                active = true;
                reviveTimer = 0;
                posX = owner.posX;
                posY = owner.posY;
            }
            return;
        }

        // 计算目标位置（自机 + 偏移，偏移随 focused 变化）
        Fixed offX;
        Fixed offY;
        if (owner.focused) {
            // 集中模式：僚机收拢到自机两侧
            offX = Fixed::FromFloat(isLeft ? -40.0f : 40.0f);
            offY = Fixed::FromFloat(-80.0f);
        } else {
            // 非集中模式：僚机展开
            offX = Fixed::FromFloat(isLeft ? -120.0f : 120.0f);
            offY = Fixed::FromFloat(-60.0f);
        }
        Fixed targetX = owner.posX + offX;
        Fixed targetY = owner.posY + offY;

        // lerp 跟随（不是瞬移，有惯性感）
        prevPosX = posX;
        prevPosY = posY;
        Fixed lerpFactor = Fixed::FromFloat(0.15f);
        posX = posX + (targetX - posX) * lerpFactor;
        posY = posY + (targetY - posY) * lerpFactor;

        // 自动射击
        if (fireCooldown <= 0) {
            fireCooldown = fireRate;
            Angle16 straightUp = 0;
            Fixed bulletSpeed = Fixed::FromFloat(16.0f);
            Fixed bulletR = Fixed::FromFloat(3.0f);
            bullets.SpawnFixed(posX, posY + Fixed::FromFloat(15.0f),
                              straightUp, bulletSpeed, bulletR, 300, 5, 0, false);
        }
        if (fireCooldown > 0) fireCooldown--;
    }
};

} // namespace jo
