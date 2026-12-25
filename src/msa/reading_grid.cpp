#include "analysis_detail.hpp"
#include <algorithm>
#include <charconv>
#include <limits>

namespace msa::detail {
// 大读数直接乘刻度会丢掉低位。用能往返同一 double 的最短十进制表示
// 拆出小数部分，在减去公共整数后才放大，不假设原文件有更多有效数字。
std::optional<std::int64_t> ReadingGrid::local_units(double value, double base, double factor) {
    if (!std::isfinite(value) || std::abs(value) > 0x1p52)
        return std::nullopt;
    const double integral = std::trunc(value) - base;
    if (std::abs(integral) * factor > 0x1p52 + factor)
        return std::nullopt;
    char buffer[40];
    const auto end = std::to_chars(buffer, buffer + sizeof(buffer), std::abs(value),
                                   std::chars_format::fixed);
    if (end.ec != std::errc{})
        return std::nullopt;
    const char *p = buffer;
    while (p != end.ptr && *p != '.')
        ++p;
    std::int64_t fraction = 0, places = 1;
    if (p != end.ptr)
        for (++p; p != end.ptr; ++p) {
            if (places >= factor)
                return std::nullopt;
            fraction = fraction * 10 + (*p - '0');
            places *= 10;
        }
    const auto integer_scale = static_cast<std::int64_t>(factor);
    const auto scaled = static_cast<std::int64_t>(integral) * integer_scale +
                        (value < 0 ? -fraction : fraction) * (integer_scale / places);
    if (std::abs(scaled) > (std::int64_t{1} << 52))
        return std::nullopt;
    return scaled;
}

void ReadingGrid::find_local_grid(const Matrix &matrix, double factor) {
    const double base = std::round(matrix.front().front());
    if (!base || !std::isfinite(base))
        return;
    for (; factor <= 1e15; factor *= 10) {
        bool fits = true;
        for (const auto &row : matrix) {
            for (double value : row)
                if (!local_units(value, base, factor)) {
                    fits = false;
                    break;
                }
            if (!fits)
                break;
        }
        if (fits) {
            anchor = base;
            scale = factor;
            return;
        }
    }
}

ReadingGrid::ReadingGrid(const Matrix &matrix) {
    if (matrix.empty() || matrix.front().empty())
        return;
    double factor = 1;
    for (int dp = 0; dp <= 15; ++dp, factor *= 10) {
        bool exact = true;
        for (const auto &row : matrix) {
            for (double value : row) {
                const double scaled = std::round(value * factor);
                if (std::abs(scaled) > 0x1p52) {
                    find_local_grid(matrix, factor);
                    return;
                }
                if (scaled / factor != value) {
                    exact = false;
                    break;
                }
            }
            if (!exact)
                break;
        }
        if (exact) {
            scale = factor;
            return;
        }
    }
}

// 限值、参考均值可能与样本使用不同的小数位，不能直接套用样本刻度。
double difference(double a, double b) {
    if (a == b || a == 0 || b == 0)
        return a - b;
    for (double factor = 1; factor <= 1e15; factor *= 10) {
        const double x = std::round(a * factor), y = std::round(b * factor);
        if (std::abs(x) > 0x1p52 || std::abs(y) > 0x1p52) {
            const ReadingGrid grid(Matrix{{a, b}});
            // 单独给出的过程参数没有样本刻度。当相邻十进制值已经无法
            // 逐一表示时，保留两个 double 的实际距离，不推断额外小数位。
            const double larger = std::max(std::abs(a), std::abs(b));
            const double ulp = std::nextafter(larger, std::numeric_limits<double>::infinity()) - larger;
            return grid && ulp * grid.scale < 1 ? grid.distance(a, b) : a - b;
        }
        if (x / factor == a && y / factor == b)
            return (x - y) / factor;
    }
    return a - b;
}

double MeanReference::offset(double limit) const {
    if (grid && *grid) {
        if (grid->contains(limit))
            return -grid->mean(*values, limit);
        // 规格限比测量值多一位小数时，直接从原始读数计算均值差。
        // 先舍入大基准上的均值会使单侧 P/T 分母误变为零。
        const ReadingGrid joint(Matrix{*values, {limit}});
        if (joint)
            return -joint.mean(*values, limit);
    }
    return difference(limit, value);
}
} // namespace msa::detail
