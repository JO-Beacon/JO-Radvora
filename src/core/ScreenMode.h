#pragma once
// JO-Radvora 引擎 - 屏幕模式枚举与自适应切换
// 见 plans/引擎细化-帧率状态机横竖屏切换.md §3
//
// 核心原则：窗口比例决定模式，而非模式决定窗口。
// 逻辑游戏世界永远是 9:16 竖屏；渲染根据窗口宽高比自动旋转。

#include "raylib.h"

namespace jo {

enum class ScreenMode {
    VERTICAL,    // 窗口竖屏(h>w)：战场画布直投，战机由下向上飞
    HORIZONTAL   // 窗口横屏(w>h)：战场画布顺时针旋转90°投影，战机由左向右飞
};

// 全局当前屏幕模式（本地客户端设置，不上网同步）
inline ScreenMode g_screenMode = ScreenMode::VERTICAL;

// 根据窗口宽高比自动检测并更新模式。
// 仅在窗口尺寸变化时才更新（方案 B），避免拖动过程中频繁切换。
inline void UpdateScreenMode() {
    static int lastW = 0, lastH = 0;
    int w = GetScreenWidth();
    int h = GetScreenHeight();
    if (w == lastW && h == lastH) return;  // 尺寸未变，跳过
    lastW = w;
    lastH = h;

    ScreenMode newMode = (w > h) ? ScreenMode::HORIZONTAL : ScreenMode::VERTICAL;
    if (newMode != g_screenMode) {
        g_screenMode = newMode;
    }
}

} // namespace jo
