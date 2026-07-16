#pragma once
// JO-Radvora 引擎 - 逻辑世界常量定义
// 所有子系统共享的全局常量，坐标系约定见 plans/引擎细化-坐标系与渲染管线.md

namespace jo {

// ── 逻辑世界坐标系 ──
// 左下原点，X→右，Y→上（推进方向）
// 逻辑画布始终竖屏比例
constexpr int W_LOG = 2160;       // 逻辑世界宽度（逻辑像素）
constexpr int H_LOG = 3840;       // 逻辑世界高度（逻辑像素）

// ── 帧率解耦 ──
constexpr double FIXED_DT = 1.0 / 60.0;         // 逻辑步长 60Hz
constexpr double MAX_FRAME_DELTA = 0.1;          // 单帧 wall delta 上限（防爆螺旋）
constexpr int    MAX_STEPS_PER_FRAME = 5;        // Accumulator 最多补步数
constexpr int    RENDER_SKIP_THRESHOLD = 3;      // 单帧跑超此步数则跳过渲染

// ── SoA 池容量 ──
constexpr int MAX_BULLETS   = 20000;
constexpr int MAX_ENEMIES   = 256;
constexpr int MAX_PARTICLES = 4096;
constexpr int MAX_ITEMS     = 128;    // 道具池（击杀掉落）
constexpr int MAX_LASERS    = 64;     // 激光池（自机+敌机共用）

// ── 物理网格 ──
constexpr float MAX_COLLISION_RADIUS = 32.0f;    // 最大碰撞实体半径（逻辑单位）
constexpr float GRID_CELL_SIZE = MAX_COLLISION_RADIUS * 2.0f;  // 64 逻辑像素
constexpr int   GRID_COLS = (W_LOG + (int)GRID_CELL_SIZE - 1) / (int)GRID_CELL_SIZE;  // 34
constexpr int   GRID_ROWS = (H_LOG + (int)GRID_CELL_SIZE - 1) / (int)GRID_CELL_SIZE;  // 60

} // namespace jo
