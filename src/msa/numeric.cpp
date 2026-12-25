#include "analysis_detail.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>

namespace msa {
// 使用互不重叠的部分和及末位取偶修正。每步均须舍入到 binary64，禁止快速数学优化。
double accurate_sum(const std::vector<double> &values) {
    // 每加入一个值，非重叠部分和最多增加一个。一次研究最多 3 × 3 × 10 条读数。
    std::array<double, 3 * 3 * 10> local;
    std::vector<double> large;
    if (values.size() > local.size())
        large.resize(values.size());
    double *partials = large.empty() ? local.data() : large.data();
    std::size_t n = 0;
    for (double x : values) {
        if (!std::isfinite(x))
            throw std::overflow_error("求和包含非有限中间值");
        std::size_t i = 0;
        for (std::size_t j = 0; j < n; ++j) {
            double y = partials[j];
            if (std::abs(x) < std::abs(y))
                std::swap(x, y);
            double hi = x + y, yr = hi - x, lo = y - yr;
            if (!std::isfinite(hi))
                throw std::overflow_error("准确求和超出有限数值范围");
            if (lo)
                partials[i++] = lo;
            x = hi;
        }
        n = i;
        if (x)
            partials[n++] = x;
    }
    double hi = 0, lo = 0;
    if (n) {
        hi = partials[--n];
        while (n) {
            double x = hi, y = partials[--n];
            hi = x + y;
            lo = y - (hi - x);
            if (lo)
                break;
        }
    }
    if (n && ((lo < 0 && partials[n - 1] < 0) || (lo > 0 && partials[n - 1] > 0))) {
        double y = lo * 2, x = hi + y;
        if (y == x - hi)
            hi = x;
    }
    return hi;
}
std::string fixed(double value, int dp) {
    if (!std::isfinite(value))
        throw std::invalid_argument("无法格式化非有限数字");
    std::array<char, 512> buf;
    auto r =
        std::to_chars(buf.data(), buf.data() + buf.size(), value, std::chars_format::fixed, dp);
    if (r.ec != std::errc{})
        throw std::runtime_error("数值格式化失败");
    return {buf.data(), r.ptr};
}
namespace {
const char *number_start(const std::string &text) {
    const char *start = text.data();
    if (!text.empty() && text.front() == '+') {
        if (text.size() == 1 || text[1] == '-' || text[1] == '+')
            throw ConfigError("数值符号无效：" + text);
        ++start;
    }
    return start;
}
} // namespace
std::int64_t parse_integer(const std::string &text) {
    std::int64_t value = 0;
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(number_start(text), end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end)
        throw ConfigError("必须是 int64 范围内的整数：" + text);
    return value;
}
double parse_number(const std::string &text) {
    double v = 0;
    auto r = std::from_chars(number_start(text), text.data() + text.size(), v,
                             std::chars_format::general);
    if (r.ec != std::errc{} || r.ptr != text.data() + text.size() || !std::isfinite(v))
        throw ConfigError("必须填写有限数字：" + text);
    return v;
}
double detail::round_reading(double value, int dp) {
    // 10^dp 和舍入后的整数均可精确表示。若乘法误差可能跨过半刻度，
    // 交给 fixed 的十进制取偶规则处理，保留正负零和边界值的语义。
    static constexpr double scales[] = {1., 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7,
                                        1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14};
    if (dp >= 0 && dp < int(std::size(scales)) && std::abs(value) < 0x1p52) {
        const double scale = scales[dp], scaled = value * scale;
        if (std::abs(scaled) < 0x1p52) {
            const double nearest = std::round(scaled);
            if (.5 - std::abs(scaled - nearest) >
                std::numeric_limits<double>::epsilon() * std::abs(scaled))
                return nearest / scale;
        }
    }
    return parse_number(fixed(value, dp));
}
double grid_bound(double value, int dp, bool lower) {
    // 按最短十进制表示向内取整。直接乘以刻度再向上取整可能把 0.07 推至 0.08。
    char buf[64];
    auto r = std::to_chars(buf, buf + 64, value, std::chars_format::general);
    if (r.ec != std::errc{})
        throw ConfigError("网格边界无效");
    std::string s(buf, r.ptr);
    bool neg = s[0] == '-';
    if (neg)
        s.erase(0, 1);
    int exponent = 0;
    auto ep = s.find_first_of("eE");
    if (ep != s.npos) {
        exponent = std::stoi(s.substr(ep + 1));
        s.resize(ep);
    }
    auto dot = s.find('.');
    int decimal = int(dot == s.npos ? s.size() : dot) + exponent;
    if (dot != s.npos)
        s.erase(dot, 1);
    int cut = decimal + dp;
    if (cut >= int(s.size()))
        return value;
    bool remainder = false;
    for (int i = std::max(0, cut); i < int(s.size()); ++i)
        remainder |= s[i] != '0';
    std::string integer = cut > 0 ? s.substr(0, cut) : "0";
    if (remainder && ((lower && !neg) || (!lower && neg))) {
        int i = int(integer.size()) - 1;
        while (i >= 0 && integer[i] == '9')
            integer[i--] = '0';
        if (i < 0)
            integer.insert(0, "1");
        else
            ++integer[i];
    }
    return parse_number((neg ? "-" : "") + integer + "e-" + std::to_string(dp));
}
double ev_divisor(int o, int r, int p) {
    if (o * p > 20)
        return r == 2 ? 1.12838 : 1.69257;
    switch (o * p) {
    case 10:
        return r == 2 ? 1.16014 : 1.71573;
    case 12:
        return r == 2 ? 1.15490 : 1.71189;
    case 14:
        return r == 2 ? 1.15115 : 1.70914;
    case 15:
        return r == 2 ? 1.14965 : 1.70804;
    case 16:
        return r == 2 ? 1.14833 : 1.70708;
    case 18:
        return r == 2 ? 1.14613 : 1.70547;
    case 20:
        return r == 2 ? 1.14437 : 1.70419;
    default:
        throw ConfigError("研究设计无修正常数");
    }
}
double av_divisor(int o) { return o == 2 ? 1.41421 : 1.91155; }
double pv_divisor(int p) {
    static const double d[]{2.48124, 2.67253, 2.82981, 2.96288, 3.07794, 3.17905};
    return d[p - 5];
}
namespace {
struct Deviations {
    double ev, av, grr, pv, tv;
};
Deviations xbar_range(const Matrix &matrix, int o, int r, int p, const detail::ReadingGrid &grid) {
    std::vector<double> ranges, operators, parts;
    ranges.reserve(o * p);
    operators.reserve(o);
    parts.reserve(p);
    const double base = matrix.front().front();
    const double scale = grid ? grid.scale : 1.;
    const auto span = [](const auto &v) {
        const auto bounds = std::minmax_element(v.begin(), v.end());
        return *bounds.second - *bounds.first;
    };
    // 先比较各组的和，再除以样本数。规格值很大时也能保留微小的人员差。
    const auto offset = [&](double v) {
        return grid ? double(grid.units(v) - grid.units(base)) : v - base;
    };
    std::vector<double> values;
    values.reserve(p * r);
    for (int i = 0; i < o; ++i) {
        values.clear();
        for (int j = 0; j < p; ++j) {
            double low = matrix[i * r][j], high = low;
            for (int t = 0; t < r; ++t) {
                const double v = matrix[i * r + t][j];
                low = std::min(low, v);
                high = std::max(high, v);
                values.push_back(offset(v));
            }
            ranges.push_back(grid.distance(high, low));
        }
        operators.push_back(accurate_sum(values));
    }
    for (int j = 0; j < p; ++j) {
        values.clear();
        for (const auto &row : matrix)
            values.push_back(offset(row[j]));
        parts.push_back(accurate_sum(values));
    }
    const double ev = (accurate_sum(ranges) / (o * p)) / ev_divisor(o, r, p);
    const double a = span(operators) / (scale * p * r) / av_divisor(o);
    if (!std::isfinite(ev * ev) || !std::isfinite(a * a))
        throw std::overflow_error("方差计算超出有限数值范围");
    const double av = std::sqrt(std::max(0., a * a - ev * ev / (p * r)));
    const double grr = std::hypot(ev, av), pv = span(parts) / (scale * o * r) / pv_divisor(p);
    return {ev, av, grr, pv, std::hypot(grr, pv)};
}
} // namespace

Json calculate(const Matrix &matrix, const Json &cfg) {
    return detail::evaluate(matrix, cfg, detail::Evaluation::Report);
}
Json detail::evaluate(const Matrix &matrix, const Json &cfg, Evaluation purpose) {
    int o = cfg["design"]["operators"], r = cfg["design"]["replicates"], p = cfg["design"]["parts"];
    if (o < 2 || o > 3 || r < 2 || r > 3 || p < 5 || p > 10)
        throw ConfigError("支持 2/3 人、2/3 次、5～10 件");
    if (matrix.size() != std::size_t(o * r))
        throw std::invalid_argument("矩阵行数不符");
    std::vector<double> values;
    values.reserve(o * r * p);
    for (const auto &row : matrix) {
        if (row.size() != std::size_t(p))
            throw std::invalid_argument("矩阵列数不符");
        for (double v : row) {
            if (!std::isfinite(v))
                throw std::invalid_argument("所有测量值必须是有限数字");
            values.push_back(v);
        }
    }
    const detail::ReadingGrid grid(matrix);
    Json anova;
    Deviations deviations{};
    if (cfg["analysis"]["method"] == "crossed_anova") {
        anova = detail::analyze_anova(matrix, cfg, grid, purpose);
        const auto &sd = anova["stddev"];
        deviations = {sd["EV"], sd["AV"], sd["GRR"], sd["PV"], sd["TV"]};
    } else {
        deviations = xbar_range(matrix, o, r, p, grid);
    }
    const auto [ev, av, grr, pv, tv] = deviations;
    if (!std::isfinite(ev) || !std::isfinite(av) || !std::isfinite(grr) || !std::isfinite(pv) ||
        !std::isfinite(tv))
        throw std::overflow_error("统计计算超出有限数值范围");
    const auto &s = cfg["specification"];
    const auto &g = cfg["generation"];
    Json m = {{"EV", ev}, {"AV", av}, {"GRR", grr}, {"PV", pv}, {"TV", tv}};
    if (!anova.is_null())
        m["anova"] = std::move(anova);
    // 百分比与 ndc 在选定过程变异来源后统一计算。
    m["mean"] = grid.mean(values);
    auto bounds = std::minmax_element(values.begin(), values.end());
    m["minimum"] = *bounds.first;
    m["maximum"] = *bounds.second;
    const bool hasLower = !s["lsl"].is_null(), hasUpper = !s["usl"].is_null();
    const double lower = hasLower ? s["lsl"].get<double>() : -INFINITY;
    const double upper = hasUpper ? s["usl"].get<double>() : INFINITY;
    int below = 0, above = 0;
    for (double v : values) {
        below += v < lower;
        above += v > upper;
    }
    m["below_spec"] = below;
    m["above_spec"] = above;
    m["below_amount"] =
        !hasLower ? 0 : std::max(0., detail::difference(lower, *bounds.first));
    m["above_amount"] =
        !hasUpper ? 0 : std::max(0., detail::difference(*bounds.second, upper));
    const detail::MeanReference sample{m["mean"], &grid, &values};
    m["center_error"] = g["center"].is_null()
                            ? Json(nullptr)
                            : Json(-sample.offset(g["center"]));
    detail::apply_analysis_options(m, cfg, sample, purpose);
    return m;
}
namespace {
Json check_target(const Json &m, const Json &c, const char *key) {
    const auto bounds = acceptance(c, key);
    const auto &v = m.at(key);
    if (!bounds) return nullptr;
    return !v.is_null() && bounds->first <= v.get<double>() && v.get<double>() <= bounds->second;
}
} // namespace
Json checks(const Json &m, const Json &c) {
    Json s = Json::object();
    for (auto key : metric_keys)
        s[key] = check_target(m, c, key);
    return s;
}
bool qualified(const Json &m, const Json &c) {
    for (const auto &item : m.items())
        if (item.value().is_number() && !std::isfinite(item.value().get<double>()))
            return false;
    const double sample_tv = m.at("study").at("sample_tv");
    if (!(sample_tv > 0) || !std::isfinite(sample_tv))
        return false;
    for (const auto *key : metric_keys)
        if (check_target(m, c, key) == false)
            return false;
    return c["specification"]["compliance"] != "strict" ||
           (m["below_spec"] == 0 && m["above_spec"] == 0);
}
} // namespace msa
