#include "comparison_report.hpp"
#include "study.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>

namespace msa {
MethodComparison compare_methods(const Result &study) {
    MethodComparison comparison{};
    auto &reference = comparison.reference;
    reference.matrix = study.matrix;
    reference.source = study.source;
    reference.seed = study.seed;
    reference.parent_study_id = study_id(study);
    auto cfg = study.config;
    // 两列都使用同一批读数和分析口径。对比仅计算点估计，保持原研究的推断设置不变。
    auto &analysis = cfg.at("analysis");
    analysis["confidence"]["enabled"] = false;
    analysis["misclassification"] = false;
    analysis["method"] = "crossed_xbarr";
    reference.config = normalize_config(cfg);
    reference.metrics = calculate(reference.matrix, reference.config);
    analysis["method"] = "crossed_anova";
    comparison.anova = calculate(reference.matrix, normalize_config(cfg));
    comparison.controls = charts::control_summary(reference);
    return comparison;
}

Json MethodComparison::difference(const ComparisonMetric &metric) const {
    const auto &left = reference.metrics.at(metric.key), &right = anova.at(metric.key);
    if (!left.is_number() || !right.is_number())
        return nullptr;
    // ndc 为正整数，直接相减可避免大整数转为 double 时丢失末位。
    if (metric.unit == ComparisonUnit::Count && left.is_number_integer() && right.is_number_integer())
        return right.get<std::int64_t>() - left.get<std::int64_t>();
    const double delta = right.get<double>() - left.get<double>();
    return std::isfinite(delta) ? Json(delta) : Json(nullptr);
}

double MethodComparison::scale_limit(const ComparisonMetric &metric) const {
    const auto &x = reference.metrics.at(metric.key), &a = anova.at(metric.key);
    return std::max({metric.unit == ComparisonUnit::Percent ? 100. : 1.,
                     x.is_number() ? x.get<double>() : 0., a.is_number() ? a.get<double>() : 0.});
}

std::string comparison_number(const Json &value, ComparisonUnit unit, bool difference) {
    if (!value.is_number())
        return "—";
    const double v = value.get<double>();
    if (!std::isfinite(v))
        return "—";
    const auto prefix = difference && v > 0 ? "+" : "";
    if (value.is_number_integer() && unit != ComparisonUnit::Percent)
        return prefix + value.dump();
    const bool percent = unit == ComparisonUnit::Percent;
    const double magnitude = std::abs(v);
    // 极小的差距不能在两位小数下变成零，极大的读数也不应撑开表格。
    const bool decimal = percent && (v == 0 || (magnitude >= .01 && magnitude < 1e5));
    char digits[96]{};
    const auto converted = std::to_chars(digits, digits + sizeof(digits), v == 0 ? 0. : v,
                                         decimal ? std::chars_format::fixed : std::chars_format::general,
                                         decimal   ? 2
                                         : percent ? 4
                                                   : 7);
    if (converted.ec != std::errc{})
        return "—";
    return prefix + std::string(digits, converted.ptr) +
           (percent ? (difference ? " 个百分点" : "%") : "");
}

std::string ndc_explanation(const MethodComparison &comparison) {
    const auto before_rounding = [](const Json &metrics) {
        const auto &value = metrics.at("study").at("ndc_unrounded");
        if (!value.is_number())
            return std::string("不可计算");
        // 显示精度不能把紧靠整数下方的值抬过取整边界。
        const auto text = comparison_number(value);
        return std::floor(parse_number(text)) == std::floor(value.get<double>()) ? text : value.dump();
    };
    return "ndc 按 1.41 × PV / GRR 向下取整，最小为 1。取整前 Xbar-R 为 " +
           before_rounding(comparison.reference.metrics) + "，ANOVA 为 " +
           before_rounding(comparison.anova) + "。";
}

std::string interaction_explanation(const Json &model) {
    const auto &mode = model.at("interaction_mode");
    const auto &p = model.at("interaction_p");
    const auto &alpha = model.at("interaction_alpha");
    const bool included = model.at("interaction_included").get<bool>();
    const auto result = included ? "保留部件与操作员的交互项。" : "将交互项合并入误差。";
    if (mode != "auto")
        return std::string("按指定策略") + result;
    if (p.is_null())
        return std::string("完整模型的交互 P 值无法计算，自动选择时") + result;
    return std::string("自动选择依据未舍入的 P 值。P ") +
           (p.get<double>() < alpha.get<double>() ? "<" : "≥") + " α，" + result;
}

std::string variation_source(const Json &study) {
    if (study.at("historical_applied").get<bool>())
        return "历史标准差";
    if (study.at("process_variation") == "historical" && !study.at("historical_sd").is_null())
        return "研究数据（历史标准差小于 GRR）";
    return "研究数据";
}

std::string tolerance_name(const Json &study) {
    const auto &source = study.at("tolerance_source");
    if (source == "interval")
        return "独立分析容差";
    if (source == "two_sided")
        return "双侧规格宽度";
    if (source == "lower_only")
        return "参考均值到下限距离的两倍";
    if (source == "upper_only")
        return "参考均值到上限距离的两倍";
    return "未定义";
}
} // namespace msa
