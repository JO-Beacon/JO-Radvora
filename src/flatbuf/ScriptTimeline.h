#pragma once
// JO-Radvora 剧本时间轴播放器
// 按帧号 tick 扫描 FlatBuffers 关卡 events，触发对应事件。
// 见 plans/引擎细化-网络同步.md §0.1: 固定剧本层双端读同一剧本各自推演。
//
// 设计：事件按 tick 升序排列。播放器维护 cursor（已消费到第几个事件），
// 每次 Tick() 向前推进，触发所有 event.tick == currentTick 的事件。
// 简化假设：剧本内事件已按 tick 升序排好（编辑器/序列化脚本负责）。

#include "../core/World.h"
#include "../ecs/BulletPool.h"
#include "../ecs/EnemyPool.h"
#include "../ecs/PlayerState.h"
#include "level_schema_generated.h"
#include "../render/PatternLibrary.h"

namespace jo {

struct ScriptTimeline {
    const jo::Level* level = nullptr;    // FlatBuffers 零拷贝根
    const PlayerState* player = nullptr;  // 自机引用（自机狙需要位置）
    int  cursor = 0;                      // 下一个待触发事件索引
    int  currentTick = 0;                  // 自关卡开始的帧号

    // 绑定关卡数据（buf 是加载进内存的 .bin 文件字节）
    void Bind(const void* buf, const PlayerState* p) {
        level = GetLevel(buf);
        player = p;
        cursor = 0;
        currentTick = 0;
    }

    bool Ready() const { return level != nullptr && player != nullptr; }

    // 剧本是否已全部播完（通关检测依据之一，还需叠加敌机清空）
    bool IsFinished() const {
        if (!Ready()) return false;
        auto events = level->events();
        if (!events) return true;  // 无事件视为已播完
        return cursor >= static_cast<int>(events->size());
    }

    // 每逻辑帧调用：推进 tick，触发所有到期事件
    void Tick(EnemyPool& enemies, BulletPool& bullets) {
        if (!Ready()) return;
        auto events = level->events();
        if (!events) { currentTick++; return; }
        int n = static_cast<int>(events->size());
        while (cursor < n && events->Get(cursor)->tick() <= currentTick) {
            const jo::TimelineEvent* ev = events->Get(cursor);
            DispatchEvent(ev, enemies, bullets);
            cursor++;
        }
        currentTick++;
    }

    // 重置（关卡重新开始时）
    void Reset() {
        cursor = 0;
        currentTick = 0;
    }

private:
    void DispatchEvent(const jo::TimelineEvent* ev,
                       EnemyPool& enemies, BulletPool& bullets) {
        switch (ev->event_type()) {
            case EventType_SpawnEnemy: {
                const jo::EnemySpawn* e = ev->enemy();
                if (!e) break;
                EnemyType t = static_cast<EnemyType>(e->enemy_type());
                Fixed x  = Fixed(e->pos_x());
                Fixed y  = Fixed(e->pos_y());
                Fixed vx = Fixed(e->vel_x());
                Fixed vy = Fixed(e->vel_y());
                Fixed r  = Fixed(e->radius());
                int   hp = e->hp();
                int   rate = e->fire_rate();
                enemies.Spawn(t, x, y, vx, vy, r, hp, rate);
                break;
            }
            case EventType_FirePattern: {
                const jo::BulletPattern* bp = ev->pattern();
                PatternParams p = PatternParams::FromFB(bp);
                Fixed fx = Fixed(ev->fire_x());
                Fixed fy = Fixed(ev->fire_y());
                DispatchPattern(bullets, fx, fy, p,
                                player->posX, player->posY);
                break;
            }
            default: break;
        }
    }
};

} // namespace jo