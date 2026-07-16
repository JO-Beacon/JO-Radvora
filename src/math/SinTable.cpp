#include "SinTable.h"
#include <cstdlib>

namespace jo {

// atan2 近似实现
// 使用 CORDIC 风格的查表+象限判定
// 输入：定点 y, x；输出：Angle16 (0~65535)
Angle16 FixedAtan2(Fixed y, Fixed x) {
    // 处理零向量
    if (x.raw == 0 && y.raw == 0) return 0;

    // 确定象限
    // Angle16: 0=0°(右), 16384=90°(上), 32768=180°(左), 49152=270°(下)
    bool negX = x.raw < 0;
    bool negY = y.raw < 0;
    int32_t absX = x.Abs().raw;
    int32_t absY = y.Abs().raw;

    // 用 atan(y/x) 的多项式近似，限定在第一象限
    // atan(t) ≈ t * (π/4) * (1 - 0.2447t + ...) 简化为线性分段
    // 这里用经典的 atan2 整数近似算法
    int32_t minVal = absX < absY ? absX : absY;
    int32_t maxVal = absX > absY ? absX : absY;

    if (maxVal == 0) return 0;

    // atan(min/max) 在 [0, π/4]，映射到 [0, 8192] (45° = 8192 Angle16 单位)
    // 使用 atan(t) ≈ t * 8192 / (1 + 0.28125 * t^2) 的简化
    // 但为简单起见，先用线性近似: atan(t) ≈ t * 8192 当 t 小
    // 改进：使用经典公式 atan(a/b) ≈ a*8192 / (b + a*0.28125*a/b)
    int64_t ratio = (static_cast<int64_t>(minVal) << 16) / maxVal; // Q16.16
    // atan ≈ ratio * (8192/65536) = ratio / 8 ... 不够精确

    // 使用更好的近似: atan(t) in [0,1] ≈ t * π/4 - t*(t-1)*(0.2447+0.0663*t)
    // 简化为: angle = ratio * 8192 >> 16 (线性，误差 ~5°在边界)
    // 对于弹幕游戏这个精度可接受，后续可换更精确的多项式
    int32_t baseAngle = static_cast<int32_t>((ratio * 8192) >> 16);

    // 根据 absX vs absY 确定是否翻转（octant）
    Angle16 result;
    if (absX >= absY) {
        // 第一八分区：角度直接是 baseAngle
        result = static_cast<Angle16>(baseAngle);
    } else {
        // 第二八分区：角度 = 90° - baseAngle = 16384 - baseAngle
        result = static_cast<Angle16>(16384 - baseAngle);
    }

    // 应用象限
    if (negX && !negY) {
        // 第二象限: 180° - angle
        result = static_cast<Angle16>(32768 - result);
    } else if (negX && negY) {
        // 第三象限: 180° + angle
        result = static_cast<Angle16>(32768 + result);
    } else if (!negX && negY) {
        // 第四象限: 360° - angle
        result = static_cast<Angle16>(65536 - result);  // wraps to 0~65535
    }
    // 第一象限: 直接返回

    return result;
}

} // namespace jo
