#include "GameLoop.h"
#include "World.h"
#include "GameState.h"
#include "raylib.h"

namespace jo {

void GameLoop::Init() {
    lastFrameTime = GetTime();
    accumulator = 0.0;
    tick = 0;
    alpha = 0.0f;
    stepsThisFrame = 0;
}

bool GameLoop::Tick() {
    double now = GetTime();
    double frameDelta = now - lastFrameTime;
    lastFrameTime = now;

    // 防爆螺旋
    if (frameDelta > MAX_FRAME_DELTA) {
        frameDelta = MAX_FRAME_DELTA;
    }

    accumulator += frameDelta;

    // 截断 accumulator 上限
    double maxAccum = MAX_STEPS_PER_FRAME * FIXED_DT;
    if (accumulator > maxAccum) {
        accumulator = maxAccum;
    }

    // 逻辑步
    stepsThisFrame = 0;
    while (accumulator >= FIXED_DT) {
        if (g_gameState == GameState::INGAME) {
            FixedUpdate();
        }
        accumulator -= FIXED_DT;
        tick++;
        stepsThisFrame++;
    }

    // 计算渲染插值因子
    alpha = static_cast<float>(accumulator / FIXED_DT);

    // 慢机降帧：本帧跑了过多逻辑步则跳过渲染
    return (stepsThisFrame < RENDER_SKIP_THRESHOLD);
}

} // namespace jo
