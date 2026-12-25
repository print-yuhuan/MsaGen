#pragma once

#include "core.hpp"
#include <cmath>

namespace msa::detail {
// 仅研究变异分量有此恒等关系。不能对 P/T、过程占比或显著性检验统一截断。
inline Json study_percent(double sd, double tv) {
    if (!(tv > 0)) return nullptr;
    return sd == tv ? 100.0 : 100 * sd / tv;
}
// 按读数确定刻度，不依赖当前界面设置的小数位。只有每个数都能原样往返时
// 才使用整数运算。90 条记录的总和与四项交互对比仍在 int64 范围内。
struct ReadingGrid {
    double scale = 0;
    double anchor = 0;

    explicit ReadingGrid(const Matrix &matrix);
    explicit operator bool() const { return scale > 0; }
    bool contains(double value) const {
        if (!scale)
            return false;
        if (anchor)
            return local_units(value, anchor, scale).has_value();
        const double rounded = std::round(value * scale);
        return std::abs(rounded) <= 0x1p52 && rounded / scale == value;
    }
    std::int64_t units(double value) const {
        if (anchor)
            return local_units(value, anchor, scale).value();
        return static_cast<std::int64_t>(std::round(value * scale));
    }
    double distance(double high, double low) const {
        return scale ? double(units(high) - units(low)) / scale : high - low;
    }
    std::int64_t sum_units(const std::vector<double> &values, double origin) const {
        std::int64_t sum = 0;
        const auto base = units(origin);
        for (double v : values)
            sum += units(v) - base;
        return sum;
    }
    double mean(const std::vector<double> &values, double origin = 0) const {
        if (anchor && origin == 0)
            return anchor + double(sum_units(values, anchor)) / (scale * values.size());
        if (contains(origin))
            return double(sum_units(values, origin)) / (scale * values.size());
        if (origin == 0)
            return accurate_sum(values) / values.size();
        std::vector<double> offsets;
        offsets.reserve(values.size());
        for (double value : values)
            offsets.push_back(value - origin);
        return accurate_sum(offsets) / values.size();
    }

  private:
    static std::optional<std::int64_t> local_units(double value, double base, double factor);
    void find_local_grid(const Matrix &matrix, double factor);
};

double difference(double a, double b);
double round_reading(double value, int dp);
// Share matrix diagnostics between generation and read-only verification.
void summarize_search(Json &diagnostics, const Matrix *best, const Json &config);

struct MeanReference {
    double value;
    const ReadingGrid *grid = nullptr;
    const std::vector<double> *values = nullptr;
    double offset(double limit) const;
};
// 筛选与完整报告使用同一估计方法与模型选择规则。
// 搜索只使用点估计、规格判定及中心偏差。
enum class Evaluation { Screen, Report };
Json evaluate(const Matrix &matrix, const Json &cfg, Evaluation purpose);
void apply_analysis_options(Json &metrics, const Json &cfg, const MeanReference &sample, Evaluation purpose);
Json analyze_anova(const Matrix &matrix, const Json &cfg, const ReadingGrid &grid, Evaluation purpose);

struct Tolerance {
    double width;
    const char *source;
};

inline Tolerance effective_tolerance(const Json &analysis, const Json &specification,
                                     std::optional<MeanReference> reference = std::nullopt) {
    const auto &explicit_tolerance = analysis.at("tolerance");
    if (!explicit_tolerance.is_null())
        return {explicit_tolerance.get<double>(), "interval"};

    const auto &lsl = specification["lsl"], &usl = specification["usl"];
    if (!lsl.is_null() && !usl.is_null())
        return {difference(usl.get<double>(), lsl.get<double>()), "two_sided"};
    if (reference && !lsl.is_null())
        return {2 * std::abs(reference->offset(lsl.get<double>())), "lower_only"};
    if (reference && !usl.is_null())
        return {2 * std::abs(reference->offset(usl.get<double>())), "upper_only"};
    return {0, "none"};
}
} // namespace msa::detail
