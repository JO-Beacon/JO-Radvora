#pragma once
// JO-Radvora 弹幕发射器库
// 把 main.cpp UpdateEnemies() 三个 case 的发射逻辑抽成可复用函数，
// 供 ScriptTimeline 按剧本事件调用。字段对齐 BulletPool::SpawnFixed()。
//
// 见 plans/引擎细化-网络同步.md §0.1: 固定剧本层的弹幕由发射事件驱动，
// 本库实现扇形/环形/自机狙三类基础发射器。

#include "../core/World.h"
#include "../math/FixedPoint.h"
#include "../math/SinTable.h"
#include "../ecs/BulletPool.h"
#include "../ecs/PlayerState.h"
#include "level_schema_generated.h"

namespace jo {

// ── 通用发射参数（从 BulletPattern Schema 表映射）──
struct PatternParams {
    PatternType type = PatternType_Fan;   // 注意: flatc 生成名带 `PatternType_` 前缀
    int        count = 1;
    Angle16    baseAngle = 0;      // 0 = Y正 / 向上
    Angle16    spread = 0;         // 每发间隔角（扇形）/ 总周角均分（环形）
    Fixed      speed = Fixed::FromFloat(4.0f);
    Fixed      radius = Fixed::FromFloat(6.0f);
    int        lifetime = 300;
    uint16_t   damage = 1;
    uint16_t   spriteId = 1;
    bool       isEnemy = true;
    // ── 导弹专属（type == Missile 时有效）──
    uint32_t   targetId = 0;    // 追踪目标 ID（0=玩家）
    Fixed      turnRate = Fixed::FromInt(2000);  // Angle16/帧 转向上限

    // 从 FlatBuffers BulletPattern 表填充参数
    static PatternParams FromFB(const jo::BulletPattern* p) {
        PatternParams o;
        if (!p) return o;
        o.type      = p->pattern_type();
        o.count     = p->count();
        o.baseAngle = static_cast<Angle16>(p->base_angle());
        o.spread    = static_cast<Angle16>(p->spread());
        // Schema 速度/半径用 int32 存 Q16.16 原始值，Fixed 构造函数接受 raw 值
        o.speed     = Fixed(p->speed());
        o.radius    = Fixed(p->radius());
        o.lifetime  = p->lifetime();
        o.damage    = p->damage();
        o.spriteId  = p->sprite_id();
        o.isEnemy   = p->is_enemy();
        o.targetId  = static_cast<uint32_t>(p->target_id());
        o.turnRate  = Fixed::FromInt(p->turn_rate());   // turn_rate 是 Angle16/帧整数，用 FromInt 存
        return o;
    }
};

// ── 扇形散射（对应冒烟测试 GRUNT：3发向下 ±偏移）──
inline void FireFan(BulletPool& pool, Fixed x, Fixed y, const PatternParams& p) {
    int n = p.count > 0 ? p.count : 1;
    int half = (n - 1) / 2;
    for (int i = 0; i < n; ++i) {
        Angle16 a = p.baseAngle + static_cast<Angle16>((i - half) * p.spread);
        pool.SpawnFixed(x, y, a, p.speed, p.radius,
                        p.lifetime, p.damage, p.spriteId, p.isEnemy);
    }
}

// ── 环形弹（对应 SPINNER：8方向 45°间隔）──
inline void FireRing(BulletPool& pool, Fixed x, Fixed y, const PatternParams& p) {
    int n = p.count > 0 ? p.count : 1;
    Angle16 step = (n > 0) ? static_cast<Angle16>(65536 / n) : 0;
    for (int i = 0; i < n; ++i) {
        Angle16 a = p.baseAngle + static_cast<Angle16>(i * step);
        pool.SpawnFixed(x, y, a, p.speed, p.radius,
                        p.lifetime, p.damage, p.spriteId, p.isEnemy);
    }
}

// ── 自机狙（对应 SNIPER：朝玩家方向）──
// dx/dy 取自传入的玩家位置；不用 spread 字段。
inline void FireAimed(BulletPool& pool, Fixed x, Fixed y,
                      Fixed targetX, Fixed targetY, const PatternParams& p) {
    Fixed dx = targetX - x;
    Fixed dy = targetY - y;
    Angle16 a = FixedAtan2(dy, dx);
    pool.SpawnFixed(x, y, a, p.speed, p.radius,
                    p.lifetime, p.damage, p.spriteId, p.isEnemy);
}

// ── 螺旋弹（角度随 tick 递增，形成螺旋图案）──
// 由 ScriptTimeline 的 FirePattern 事件持续触发（每 tick 调一次）。
// base_angle 作起始角，spread 作每 tick 角度增量。
inline void FireSpiral(BulletPool& pool, Fixed x, Fixed y,
                       const PatternParams& p, int32_t tick) {
    int n = p.count > 0 ? p.count : 1;
    for (int i = 0; i < n; ++i) {
        Angle16 a = p.baseAngle + static_cast<Angle16>(tick * p.spread) +
                    static_cast<Angle16>(i * (65536 / (n > 0 ? n : 1)));
        pool.SpawnFixed(x, y, a, p.speed, p.radius,
                        p.lifetime, p.damage, p.spriteId, p.isEnemy);
    }
}

// ── 导弹（追踪层：实时追踪目标，每帧限速转向）──
// base_angle 作初始方向，turn_rate 作每帧最大转向角（Angle16）。
// 当前 target_id=0 约定为玩家；多玩家/联机时由 UpdateBullets 按此 ID 查实体。
inline void FireMissile(BulletPool& pool, Fixed x, Fixed y, const PatternParams& p) {
    // turnRate 存为 Fixed（Q16.16），SpawnTracking 直接接受 Fixed 形式
    pool.SpawnTracking(x, y, p.speed, p.baseAngle,
                      p.turnRate,
                      p.targetId,
                      p.radius, p.lifetime, p.damage, p.spriteId, p.isEnemy);
}

// ── 根据 PatternType 派发到对应发射器 ──
// ScriptTimeline 调此统一入口，aimed 需玩家位置。
inline void DispatchPattern(BulletPool& pool, Fixed x, Fixed y,
                            const PatternParams& p,
                            Fixed playerX, Fixed playerY,
                            int32_t tick = 0) {
    switch (p.type) {
        case PatternType_Fan:     FireFan(pool, x, y, p);                      break;
        case PatternType_Ring:    FireRing(pool, x, y, p);                     break;
        case PatternType_Aimed:   FireAimed(pool, x, y, playerX, playerY, p);  break;
        case PatternType_Missile: FireMissile(pool, x, y, p);                  break;
        case PatternType_Spiral:  FireSpiral(pool, x, y, p, tick);             break;
        default:                                                               break;
    }
}

} // namespace jo