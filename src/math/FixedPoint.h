#pragma once
// JO-Radvora 引擎 - 定点数库 Q16.16
// 跨平台确定性保障：所有弹道计算使用定点数，禁用浮点库函数
// 参考 plans/引擎细化-网络同步.md §2.3

#include <cstdint>

namespace jo {

// Q16.16 定点数：高16位整数，低16位小数
struct Fixed {
    int32_t raw;

    static constexpr int FRAC_BITS = 16;
    static constexpr int32_t ONE = 1 << FRAC_BITS;       // 1.0 = 65536
    static constexpr int32_t HALF = ONE >> 1;             // 0.5

    constexpr Fixed() : raw(0) {}
    constexpr explicit Fixed(int32_t rawValue) : raw(rawValue) {}

    // 从整数构造
    static constexpr Fixed FromInt(int v) { return Fixed(v << FRAC_BITS); }
    // 从浮点构造（仅用于初始化/工具，运行期禁用）
    static constexpr Fixed FromFloat(float v) { return Fixed(static_cast<int32_t>(v * ONE)); }
    static constexpr Fixed FromFloat(double v) { return Fixed(static_cast<int32_t>(v * ONE)); }

    // 转回浮点（仅用于渲染层输出）
    constexpr float ToFloat() const { return static_cast<float>(raw) / ONE; }
    constexpr int ToInt() const { return raw >> FRAC_BITS; }

    // 四则运算
    constexpr Fixed operator+(Fixed b) const { return Fixed(raw + b.raw); }
    constexpr Fixed operator-(Fixed b) const { return Fixed(raw - b.raw); }
    constexpr Fixed operator-() const { return Fixed(-raw); }

    // 乘法：用 int64 中间结果防溢出
    constexpr Fixed operator*(Fixed b) const {
        int64_t temp = static_cast<int64_t>(raw) * b.raw;
        return Fixed(static_cast<int32_t>(temp >> FRAC_BITS));
    }

    // 除法
    constexpr Fixed operator/(Fixed b) const {
        int64_t temp = static_cast<int64_t>(raw) << FRAC_BITS;
        return Fixed(static_cast<int32_t>(temp / b.raw));
    }

    // 复合赋值
    constexpr Fixed& operator+=(Fixed b) { raw += b.raw; return *this; }
    constexpr Fixed& operator-=(Fixed b) { raw -= b.raw; return *this; }
    constexpr Fixed& operator*=(Fixed b) { *this = *this * b; return *this; }
    constexpr Fixed& operator/=(Fixed b) { *this = *this / b; return *this; }

    // 比较
    constexpr bool operator==(Fixed b) const { return raw == b.raw; }
    constexpr bool operator!=(Fixed b) const { return raw != b.raw; }
    constexpr bool operator<(Fixed b) const { return raw < b.raw; }
    constexpr bool operator>(Fixed b) const { return raw > b.raw; }
    constexpr bool operator<=(Fixed b) const { return raw <= b.raw; }
    constexpr bool operator>=(Fixed b) const { return raw >= b.raw; }

    // 绝对值
    constexpr Fixed Abs() const { return Fixed(raw < 0 ? -raw : raw); }
};

// 便捷字面量
constexpr Fixed FIXED_ZERO = Fixed(0);
constexpr Fixed FIXED_ONE  = Fixed(Fixed::ONE);
constexpr Fixed FIXED_HALF = Fixed(Fixed::HALF);
constexpr Fixed FIXED_PI   = Fixed(205887);   // pi ≈ 3.14159 * 65536
constexpr Fixed FIXED_2PI  = Fixed(411775);   // 2*pi
constexpr Fixed FIXED_PI_2 = Fixed(102944);   // pi/2

} // namespace jo
