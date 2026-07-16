#pragma once
// JO-Radvora 引擎 - 坐标变换
// 逻辑世界 → 战场画布纹理坐标 → 物理窗口投影
// 参考 plans/引擎细化-坐标系与渲染管线.md §3/§4
//       plans/引擎细化-帧率状态机横竖屏切换.md §3

#include "../core/World.h"
#include "../core/ScreenMode.h"

namespace jo {

// 逻辑世界坐标 (X,Y 左下原点 Y向上) → 战场画布纹理坐标 (tx,ty 左上原点 Y向下)
// 此变换恒定，与屏幕模式无关
inline void LogicalToTexture(float logX, float logY, float& outTx, float& outTy) {
    outTx = logX;
    outTy = static_cast<float>(H_LOG) - logY;
}

// 战场画布到物理窗口的投影参数（letterbox 等比缩放 + 居中偏移）
struct ProjectionParams {
    float scale;    // 等比缩放因子
    float dstX;     // 物理窗口上的目标矩形左上角 x（letterbox 居中后）
    float dstY;     // 物理窗口上的目标矩形左上角 y
    float dstW;     // 目标矩形宽（已缩放）
    float dstH;     // 目标矩形高（已缩放）
};

// 计算战场画布到物理窗口的投影参数
//
// 竖屏：dstRec 直接用画布原始尺寸（wb×hb）做 letterbox fit。
// 横屏：画布逆时针旋转 90° 后呈现为 hb×wb 的横版矩形，按此尺寸做 letterbox fit，
//       dstRec 用旋转后的有效 Wide×Height。实际旋转通过 Render() 中的
//       rlgl 手动四边形 UV 重排实现（见 plans §3.4）。
inline ProjectionParams CalcProjection(ScreenMode mode, int screenW, int screenH) {
    ProjectionParams p{};
    float wb = static_cast<float>(W_LOG);  // 战场画布宽（竖屏 2160）
    float hb = static_cast<float>(H_LOG);  // 战场画布高（竖屏 3840）

    if (mode == ScreenMode::VERTICAL) {
        // 竖屏：画布不旋转，dstRec 用原始画布尺寸做 letterbox
        p.scale = (screenW / wb < screenH / hb) ? screenW / wb : screenH / hb;
        p.dstW = wb * p.scale;
        p.dstH = hb * p.scale;
    } else {
        // 横屏：画布逆时针旋转 90° 后有效尺寸为 hb×wb（3840×2160），按此做 letterbox
        float wRotated = hb;  // 旋转后有效宽 = 原高 3840
        float hRotated = wb;  // 旋转后有效高 = 原宽 2160
        p.scale = (screenW / wRotated < screenH / hRotated) ? screenW / wRotated : screenH / hRotated;
        p.dstW = wRotated * p.scale;   // 旋转后宽
        p.dstH = hRotated * p.scale;   // 旋转后高
    }
    p.dstX = (screenW - p.dstW) * 0.5f;
    p.dstY = (screenH - p.dstH) * 0.5f;
    return p;
}

// 横屏模式下实体贴图在战场画布绘制时的额外旋转偏移（度），用于机头/弹头朝向修正
inline float GetSpriteRotationOffset(ScreenMode mode) {
    return (mode == ScreenMode::HORIZONTAL) ? 90.0f : 0.0f;
}

} // namespace jo
