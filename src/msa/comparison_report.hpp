#pragma once
#include "charts.hpp"

namespace msa {
enum class ComparisonUnit { Percent, Count, Measurement };
struct ComparisonMetric {
    const char *key, *name;
    ComparisonUnit unit;
};
inline constexpr std::array<ComparisonMetric, 10> comparison_metrics{
    {{"GRR_pct", "量具 GRR/TV", ComparisonUnit::Percent},
     {"PT_pct", "容差占比 P/T", ComparisonUnit::Percent},
     {"ndc", "可区分类别数 ndc", ComparisonUnit::Count},
     {"EV_pct", "重复性 EV/TV", ComparisonUnit::Percent},
     {"AV_pct", "再现性 AV/TV", ComparisonUnit::Percent},
     {"EV", "重复性 EV", ComparisonUnit::Measurement},
     {"AV", "再现性 AV", ComparisonUnit::Measurement},
     {"GRR", "量具标准差 GRR", ComparisonUnit::Measurement},
     {"PV", "部件标准差 PV", ComparisonUnit::Measurement},
     {"TV", "总标准差 TV", ComparisonUnit::Measurement}}};
struct MethodComparison {
    Result reference;
    Json anova;
    charts::ControlSummary controls;
    Json difference(const ComparisonMetric &metric) const;
    double scale_limit(const ComparisonMetric &metric) const;
};
MethodComparison compare_methods(const Result &study);
std::string comparison_number(const Json &value, ComparisonUnit unit = ComparisonUnit::Measurement,
                              bool difference = false);
std::string interaction_explanation(const Json &model);
std::string ndc_explanation(const MethodComparison &comparison);
std::string variation_source(const Json &study);
std::string tolerance_name(const Json &study);
bool comparison_is_pdf(const std::filesystem::path &path);
void write_comparison_report(const std::filesystem::path &path, const Result &study, StudySource source,
                             const std::string &source_name, ExistingFile policy = ExistingFile::Preserve,
                             std::optional<charts::Style> style = std::nullopt,
                             bool appendix = false);
} // namespace msa
