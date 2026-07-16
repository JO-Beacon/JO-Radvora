#pragma once
// JO-Radvora 引擎 - 主循环（累加器 + 帧率解耦）
// 见 plans/引擎细化-帧率状态机横竖屏切换.md §1

#include <cstdint>

namespace jo {

struct GameLoop {
    double accumulator = 0.0;
    double lastFrameTime = 0.0;
    uint64_t tick = 0;
    float alpha = 0.0f;          // 渲染插值因子 [0,1]
    int stepsThisFrame = 0;      // 本帧已执行逻辑步数

    // 初始化（在窗口创建后调用）
    void Init();

    // 每帧调用：计算 delta、驱动 FixedUpdate、计算 alpha
    // 返回 true 表示本帧应渲染，false 表示跳过渲染（慢机降帧）
    bool Tick();
};

// 逻辑步（由 GameLoop::Tick 驱动，每步固定 FIXED_DT）
void FixedUpdate();

// 渲染步（由 main 在 Tick 返回 true 后调用）
void Render(float alpha);

} // namespace jo
