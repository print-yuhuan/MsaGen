#include "analysis_detail.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace msa {
namespace {
// 连分数计算正则不完全 Beta 函数。直接计算 F 分布上尾，避免 1 - CDF 的消减误差。
double beta_fraction(double a, double b, double x) {
    constexpr double tiny = 1e-300;
    const auto guard = [tiny](double value) {
        return std::abs(value) < tiny ? std::copysign(tiny, value) : value;
    };
    double c = 1, d = 1 / guard(1 - (a + b) * x / (a + 1)), h = d;
    for (int m = 1; m <= 10000; ++m) {
        const double k = 2. * m;
        double aa = m * (b - m) * x / ((a + k - 1) * (a + k));
        d = 1 / guard(1 + aa * d);
        c = guard(1 + aa / c);
        h *= d * c;
        aa = -(a + m) * (a + b + m) * x / ((a + k) * (a + k + 1));
        d = 1 / guard(1 + aa * d);
        c = guard(1 + aa / c);
        const double delta = d * c;
        h *= delta;
        if (std::abs(delta - 1) <= 4 * std::numeric_limits<double>::epsilon())
            return h;
    }
    throw std::runtime_error("F 分布概率计算未收敛");
}
double regularized_beta(double x, double a, double b) {
    if (x <= 0)
        return 0;
    if (x >= 1)
        return 1;
    const double factor = std::exp(std::lgamma(a + b) - std::lgamma(a) - std::lgamma(b) +
                                   a * std::log(x) + b * std::log1p(-x));
    const double value = x < (a + 1) / (a + b + 2) ? factor * beta_fraction(a, b, x) / a
                                                   : 1 - factor * beta_fraction(b, a, 1 - x) / b;
    return std::clamp(value, 0., 1.);
}
double centered_mean(const std::vector<double> &values) {
    const double origin = values.front();
    std::vector<double> offsets;
    for (double v : values)
        offsets.push_back(v - origin);
    return origin + accurate_sum(offsets) / values.size();
}
Json anova_row(const char *source, int df, double ss, double denominator = -1,
               int denominator_df = 0) {
    Json row{{"source", source}, {"df", df},     {"ss", ss},
             {"ms", ss / df},    {"f", nullptr}, {"p", nullptr}};
    if (denominator < 0)
        return row;
    const double ms = ss / df;
    // 0/0不可计算；正数/0的F为无穷，上尾概率为0。JSON不序列化无穷。
    if (denominator == 0) {
        if (ms > 0)
            row["p"] = 0.;
    } else {
        const double statistic = ms / denominator;
        row["f"] = std::isfinite(statistic) ? Json(statistic) : Json(nullptr);
        row["p"] = f_survival(statistic, df, denominator_df);
    }
    return row;
}
} // namespace

double f_survival(double f, int numerator_df, int denominator_df) {
    if (numerator_df <= 0 || denominator_df <= 0 || std::isnan(f) || f < 0)
        throw std::invalid_argument("F 分布参数无效");
    if (std::isinf(f))
        return 0;
    if (f == 0)
        return 1;
    const double ratio = f * (double(numerator_df) / denominator_df);
    // 在左尾先算 F 的下侧概率。极小的 F 会让 1 / (1 + ratio) 直接舍入为 1。
    if (f < 1)
        return 1 - regularized_beta(ratio / (1 + ratio), numerator_df / 2., denominator_df / 2.);
    return regularized_beta(1 / (1 + ratio), denominator_df / 2., numerator_df / 2.);
}

namespace {
struct SumSquares {
    double part, op, interaction, error;
};

// 以 N 倍的均值偏差做正交对比。先用整数消去共同偏移和主效应，
// 再归一化平方和，避免把十进制加法模型的舍入尾差用作 F 分母。
SumSquares grid_squares(const Matrix &x, int o, int r, int p, const detail::ReadingGrid &grid) {
    const int n = o * r * p;
    std::int64_t grand = 0;
    std::array<std::int64_t, 3> op{};
    std::array<std::int64_t, 10> part{};
    std::array<std::array<std::int64_t, 10>, 3> cell{};
    for (int i = 0; i < o; ++i)
        for (int j = 0; j < p; ++j)
            for (int t = 0; t < r; ++t) {
                const auto v = grid.units(x[i * r + t][j]);
                cell[i][j] += v;
                op[i] += v;
                part[j] += v;
                grand += v;
            }

    const auto square = [](std::int64_t v) { return double(v) * double(v); };
    std::vector<double> parts, operators, interactions, errors;
    parts.reserve(p);
    operators.reserve(o);
    interactions.reserve(o * p);
    errors.reserve(n);
    for (int j = 0; j < p; ++j)
        parts.push_back(square(p * part[j] - grand));
    for (int i = 0; i < o; ++i) {
        operators.push_back(square(o * op[i] - grand));
        for (int j = 0; j < p; ++j) {
            interactions.push_back(square(o * p * cell[i][j] - o * op[i] - p * part[j] + grand));
            for (int t = 0; t < r; ++t)
                errors.push_back(square(r * grid.units(x[i * r + t][j]) - cell[i][j]));
        }
    }
    const double scale2 = grid.scale * grid.scale;
    return {accurate_sum(parts) / (p * n * scale2), accurate_sum(operators) / (o * n * scale2),
            accurate_sum(interactions) / (o * p * n * scale2), accurate_sum(errors) / (r * r * scale2)};
}

SumSquares centered_squares(const Matrix &matrix, int o, int r, int p) {
    Matrix x = matrix;
    const double base = matrix.front().front();
    for (auto &row : x)
        for (double &v : row)
            v -= base;
    Matrix cells(o, std::vector<double>(p));
    std::vector<double> operators(o), parts(p), terms;
    for (int i = 0; i < o; ++i)
        for (int j = 0; j < p; ++j) {
            terms.clear();
            for (int k = 0; k < r; ++k)
                terms.push_back(x[i * r + k][j]);
            cells[i][j] = centered_mean(terms);
        }
    for (int i = 0; i < o; ++i)
        operators[i] = centered_mean(cells[i]);
    for (int j = 0; j < p; ++j) {
        terms.clear();
        for (int i = 0; i < o; ++i)
            terms.push_back(cells[i][j]);
        parts[j] = centered_mean(terms);
    }
    const auto squares = [](const std::vector<double> &values) {
        std::vector<double> offsets;
        for (double v : values)
            offsets.push_back(v - values.front());
        const double center = centered_mean(offsets);
        std::vector<double> squared;
        for (double v : offsets)
            squared.push_back((v - center) * (v - center));
        return accurate_sum(squared);
    };
    const double ssp = o * r * squares(parts), sso = p * r * squares(operators);
    // 先去掉共同的部件轮廓，再双中心化。完全相同的人员记录产生严格零交互，
    // 避免把均值舍入误差当成交互，不使用可能掩盖真实微小变异的绝对阈值。
    Matrix contrasts = cells;
    std::vector<double> row_means(o), column_means(p);
    for (int i = 0; i < o; ++i) {
        for (int j = 0; j < p; ++j)
            contrasts[i][j] -= cells[0][j];
        row_means[i] = centered_mean(contrasts[i]);
    }
    for (int j = 0; j < p; ++j) {
        terms.clear();
        for (int i = 0; i < o; ++i)
            terms.push_back(contrasts[i][j]);
        column_means[j] = centered_mean(terms);
    }
    const double grand_contrast = centered_mean(row_means);
    std::vector<double> interactions, errors;
    for (int i = 0; i < o; ++i)
        for (int j = 0; j < p; ++j) {
            const double v = (contrasts[i][j] - row_means[i]) - (column_means[j] - grand_contrast);
            interactions.push_back(r * v * v);
            for (int k = 0; k < r; ++k)
                errors.push_back(std::pow(x[i * r + k][j] - cells[i][j], 2));
        }
    return {ssp, sso, accurate_sum(interactions), accurate_sum(errors)};
}
} // namespace

Json detail::analyze_anova(const Matrix &matrix, const Json &cfg, const ReadingGrid &grid, Evaluation purpose) {
    const int o = cfg["design"]["operators"], r = cfg["design"]["replicates"],
              p = cfg["design"]["parts"];
    const auto [ssp, sso, ssi, sse] = grid ? grid_squares(matrix, o, r, p, grid)
                                          : centered_squares(matrix, o, r, p);
    const int dfp = p - 1, dfo = o - 1, dfi = dfp * dfo, dfe = o * p * (r - 1);
    const double msp = ssp / dfp, mso = sso / dfo, msi = ssi / dfi, mse = sse / dfe;
    auto interaction = anova_row("Part*Operator", dfi, ssi, mse, dfe);
    const auto interaction_p = interaction.at("p");
    const auto &settings = cfg["analysis"];
    const std::string mode = settings.at("interaction");
    const double alpha = settings.at("interaction_alpha");
    const bool included = mode == "include" || (mode == "auto" && !interaction_p.is_null() &&
                                                interaction_p.get<double>() < alpha);
    const int residual_df = included ? dfe : dfe + dfi;
    const double residual = included ? mse : (sse + ssi) / residual_df;
    const double denominator = included ? msi : residual;
    const double op = std::max(0., (mso - denominator) / (p * r)),
                 inter = included ? std::max(0., (msi - mse) / r) : 0.,
                 part = std::max(0., (msp - denominator) / (o * r));
    Json components{{"EV", residual},
                    {"Operator", op},
                    {"OperatorPart", inter},
                    {"AV", op + inter},
                    {"GRR", residual + op + inter},
                    {"PV", part},
                    {"TV", residual + op + inter + part}};
    for (const auto &v : components)
        if (!std::isfinite(v.get<double>()))
            throw std::overflow_error("ANOVA 方差分量超出有限数值范围");
    const bool report = purpose == Evaluation::Report;
    Json contribution = Json::object(), sd = Json::object(), sv = Json::object(),
         percent = Json::object(), tolerance = Json::object();
    const double tv = std::sqrt(components["TV"].get<double>()),
                 multiplier = settings["study_multiplier"];
    const double width = detail::effective_tolerance(settings, cfg["specification"]).width;
    for (const auto &entry : components.items()) {
        const double value = entry.value(), sigma = std::sqrt(value);
        const double study = multiplier * sigma;
        const double pt = width > 0 ? 100 * study / width : 0;
        if (!std::isfinite(study) || !std::isfinite(pt))
            throw std::overflow_error("ANOVA 研究变异或 P/T 超出有限数值范围");
        sd[entry.key()] = sigma;
        if (!report) continue;
        sv[entry.key()] = study;
        contribution[entry.key()] =
            tv ? Json(100 * (value / components["TV"].get<double>())) : Json(nullptr);
        percent[entry.key()] = study_percent(sigma, tv);
        tolerance[entry.key()] = width > 0 ? Json(pt) : Json(nullptr);
    }
    Json result;
    result["stddev"] = std::move(sd);
    if (!report) return result;

    auto full = Json::array();
    full.push_back(anova_row("Part", dfp, ssp, msi, dfi));
    full.push_back(anova_row("Operator", dfo, sso, msi, dfi));
    full.push_back(std::move(interaction));
    full.push_back(anova_row("Repeatability", dfe, sse));
    full.push_back(Json{{"source", "Total"}, {"df", o * r * p - 1},
                        {"ss", accurate_sum({ssp, sso, ssi, sse})},
                        {"ms", nullptr}, {"f", nullptr}, {"p", nullptr}});
    if (included) {
        result["table"] = full;
    } else {
        auto &table = result["table"] = Json::array();
        table.push_back(anova_row("Part", dfp, ssp, residual, residual_df));
        table.push_back(anova_row("Operator", dfo, sso, residual, residual_df));
        table.push_back(anova_row("Repeatability", residual_df, sse + ssi));
        table.push_back(full[4]);
    }
    result["interaction_mode"] = mode;
    result["interaction_alpha"] = alpha;
    result["interaction_p"] = interaction_p;
    result["interaction_included"] = included;
    result["full_table"] = std::move(full);
    result["variance_components"] = std::move(components);
    result["study_variation"] = std::move(sv);
    result["contribution_pct"] = std::move(contribution);
    result["study_variation_pct"] = std::move(percent);
    result["tolerance_pct"] = std::move(tolerance);
    return result;
}
} // namespace msa
