#pragma once
// JO-Radvora 引擎 - 查表三角函数
// 65536 项正弦表，输入为 0~65535 映射到 0~2π
// 确保跨平台位级一致（纯整数查表，无浮点 sin/cos 调用）
// 参考 plans/引擎细化-网络同步.md §2.3 / §11

#include "FixedPoint.h"
#include <cstdint>
#include <cmath>  // 仅用于编译期生成表

namespace jo {

// 正弦表大小：2^16 = 65536 项
constexpr int SIN_TABLE_SIZE = 65536;
// 角度用 uint16_t 表示，0=0°, 65536=360°（实际 65535 ≈ 360°）
using Angle16 = uint16_t;

// 编译期生成正弦表
// 返回 Q16.16 定点数的 raw 值
namespace detail {
    // 运行期初始化生成（仅启动时执行一次）
    struct SinTableData {
        int32_t table[SIN_TABLE_SIZE];

        SinTableData() {
            for (int i = 0; i < SIN_TABLE_SIZE; ++i) {
                double angle = static_cast<double>(i) / SIN_TABLE_SIZE * 2.0 * 3.14159265358979323846;
                double s = std::sin(angle);
                table[i] = static_cast<int32_t>(s * Fixed::ONE + (s >= 0 ? 0.5 : -0.5));
            }
        }
    };
} // namespace detail

// 全局正弦表（程序启动时初始化一次）
inline const detail::SinTableData& GetSinTable() {
    static const detail::SinTableData instance;
    return instance;
}

// 正弦查表：输入 Angle16 (0~65535 = 0°~360°)，返回 Fixed Q16.16
inline Fixed FixedSin(Angle16 angle) {
    return Fixed(GetSinTable().table[angle]);
}

// 余弦 = sin(angle + 90°) = sin(angle + 16384)
inline Fixed FixedCos(Angle16 angle) {
    return Fixed(GetSinTable().table[static_cast<uint16_t>(angle + 16384)]);
}

// 角度转换工具
// 从度数(0~360)转 Angle16
constexpr Angle16 DegreesToAngle16(float degrees) {
    return static_cast<Angle16>(degrees / 360.0f * 65536.0f);
}

// 从弧度转 Angle16
constexpr Angle16 RadiansToAngle16(float radians) {
    return static_cast<Angle16>(radians / (2.0f * 3.14159265f) * 65536.0f);
}

// atan2 近似（用于追踪弹计算目标方向）
// 返回 Angle16
Angle16 FixedAtan2(Fixed y, Fixed x);

} // namespace jo
