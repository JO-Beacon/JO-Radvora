#pragma once
// JO-Radvora 引擎 - 玩家自机状态
// 自机非池结构（最多 1~2 人），单体结构体

#include "../math/FixedPoint.h"
#include "../core/World.h"
#include <cstdint>

namespace jo {

struct PlayerState {
    Fixed posX;           // 逻辑世界位置
    Fixed posY;
    Fixed prevPosX;       // 上一帧位置（渲染插值）
    Fixed prevPosY;
    Fixed speed;          // 移动速度（逻辑像素/帧）
    Fixed focusSpeed;     // 集中（低速）模式速度
    Fixed radius;         // 碰撞半径（判定点）
    int32_t hp;
    int32_t maxHp;
    int32_t lives;
    int32_t fireCooldown;
    int32_t fireRate;     // 射击间隔帧数
    int32_t respawnTimer; // 复活倒计时（帧数），关卡重开时归零
    int32_t powerLevel;   // 武器等级 0~4（道具拾取升级）
    int32_t bombCount;    // 炸弹数（X键释放清屏）
    bool alive;
    bool focused;         // 是否在集中模式

    void Init() {
        posX = Fixed::FromInt(W_LOG / 2);
        posY = Fixed::FromInt(400);
        prevPosX = posX;
        prevPosY = posY;
        speed = Fixed::FromFloat(8.0f);       // 正常速度
        focusSpeed = Fixed::FromFloat(3.5f);  // 集中模式慢速
        radius = Fixed::FromFloat(3.0f);      // 判定点极小（弹幕传统）
        hp = 1;
        maxHp = 1;
        lives = 3;
        fireCooldown = 0;
        fireRate = 4;  // 每4帧射一次
        respawnTimer = 0;  // 复活倒计时归零
        powerLevel = 0;    // 武器初始等级 0
        bombCount = 3;     // 初始炸弹数
        alive = true;
        focused = false;
    }

    // 获取当前速度（根据 focused 状态）
    Fixed CurrentSpeed() const {
        return focused ? focusSpeed : speed;
    }
};

} // namespace jo
