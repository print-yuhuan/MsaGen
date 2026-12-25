#include "study.hpp"
#include "display.hpp"
#include "comparison_report.hpp"
#include "chart_svg.hpp"
#include "msa/brand.hpp"
#include "report_layout.hpp"
#include "report_pdf.hpp"
#include <locale>
#include <sstream>

namespace msa {
namespace {
using charts::xml_text;
using Unit = ComparisonUnit;

std::string setting(const Json &value) {
    if (!value.is_number())
        return "—";
    auto raw = value.dump();
    if (raw.size() >= 2 && raw.compare(raw.size() - 2, 2, ".0") == 0)
        raw.resize(raw.size() - 2);
    return raw;
}

void numeric_cell(std::ostream &out, const Json &value, Unit unit = Unit::Measurement,
                  const char *style = "", bool delta = false, const std::string *display = nullptr) {
    out << "<td class=\"" << style << "\" data-value=\"" << value.dump() << "\"";
    if (value.is_number())
        out << " title=\"" << value.dump() << "\"";
    out << ">" << (display ? xml_text(*display) : comparison_number(value, unit, delta)) << "</td>";
}

void fact(std::ostream &out, const std::string &key, const std::string &value) {
    out << "<div><dt>" << xml_text(key) << "</dt><dd>" << xml_text(value) << "</dd></div>";
}

void heading(std::ostream &out, const char *title) {
    out << "<h3 class=\"ribbon\">" << title << "</h3>\n";
}

void end_sheet(std::ostream &out, const char *number, const Result &study) {
    out << "<footer class=\"sheetfoot\"><span>MsaGen " << xml_text(version)
        << "　·　" << xml_text(study_label(study)) << "</span><a href=\"#overview\">返回总览 ↑</a>"
           "<span>方法对比报告　/　"
        << number << "</span></footer></section>\n";
}

void begin_sheet(std::ostream &out, const char *id, const char *number, const char *title,
                 const std::string &note) {
    out << "<section class=\"sheet\" id=\"" << id
        << "\"><header class=\"sheethead\"><div>"
           "<span class=\"chapter\">"
        << number << "　/　交叉量具 R&amp;R</span><h2>" << title << "</h2><p class=\"sub\">"
        << xml_text(note) << "</p></div></header>\n";
}

void metric_card(std::ostream &out, const MethodComparison &data, const ComparisonMetric &metric) {
    const auto &x = data.reference.metrics.at(metric.key), &a = data.anova.at(metric.key);
    const double top = data.scale_limit(metric);
    out << "<div class=\"card\"><h3>" << metric.name << "</h3>";
    const auto pair = [&](const char *name, const char *style, const Json &value) {
        out << "<div class=\"pair " << style << "\"><small>" << name << "</small><b>"
            << comparison_number(value, metric.unit)
            << "</b></div><div aria-hidden=\"true\" "
               "class=\"track "
            << style << "\">";
        if (value.is_number())
            out << "<i style=\"width:" << value.get<double>() / top * 100 << "%\"></i>";
        out << "</div>";
    };
    pair("Xbar-R", "x", x);
    pair("ANOVA", "a", a);
    out << "<div class=\"diff\"><span class=\"eyebrow\">差值</span><b>"
        << comparison_number(data.difference(metric), metric.unit, true) << "</b></div></div>\n";
}

void overview(std::ostream &out, const MethodComparison &data, const Result &study, StudySource source,
              const std::string &name, bool appendix) {
    const auto &ref = data.reference;
    const auto &design = ref.config.at("design");
    const auto &spec = ref.config.at("specification");
    const auto &analysis = ref.config.at("analysis");
    const auto &xstudy = ref.metrics.at("study"), &astudy = data.anova.at("study");
    const auto operators = design.at("operators").get<int>();
    const auto parts = design.at("parts").get<int>();
    const auto repeats = design.at("replicates").get<int>();
    const auto names = operator_names(design);
    const bool generated = source == StudySource::Generated;
    out << "<nav aria-label=\"报告章节\"><div><span class=\"brand\">" << app_icon_svg
        << "MsaGen</span><a href=\"#overview\">结果总览</a><a href=\"#model\">模型依据</a>"
           "<a href=\"#controls\">控制图</a><a href=\"#groups\">子组明细</a>"
        << (appendix ? "<a href=\"#inference\">统计附录</a>" : "")
        << "</div></nav><main>\n<section class=\"sheet\" id=\"overview\">"
           "<header><div class=\"stamp\"><span>MsaGen　/　研究报告　01</span>"
        << (generated ? "<span class=\"tag sim\">模拟生成</span>" : "<span class=\"tag\">文件导入</span>")
        << "</div><h1>交叉量具 R&amp;R 方法对比报告</h1><p class=\"source\">";
    if (!name.empty())
        out << xml_text(name) << "　·　";
    if (!generated && study.source.contains("sheet") && name.find(" / ") == name.npos)
        out << "工作表 " << xml_text(study.source.at("sheet").get<std::string>()) << "　·　";
    if (!generated) {
        if (study.source.value("visibility", "visible") != "visible") out << "隐藏工作表　·　";
        if (study.source.value("cached_formulas", 0) > 0) out << "含公式缓存　·　";
        if (study.source.contains("layout"))
            out << (study.source.at("layout") == "long" ? "长表" : "宽表") << " / "
                << xml_text(study.source.value("encoding", "")) << "　·　";
    }
    if (generated)
        out << "生成种子 " << study.seed << "　·　";
    out << "研究方法 "
        << (study.config.at("analysis").at("method") == "crossed_anova" ? "ANOVA" : "Xbar-R")
        << "　·　操作员 ";
    for (int i = 0; i < operators; ++i)
        out << (i ? "、" : "") << xml_text(names[i]);
    out << "</p></header><dl class=\"facts\">";
    fact(out, "交叉设计",
         std::to_string(operators) + " 人 × " + std::to_string(parts) + " 件 × " +
             std::to_string(repeats) + " 次");
    fact(out, "测量记录", std::to_string(operators * parts * repeats) + " 个读数");
    fact(out, "规格下限 LSL", setting(spec.at("lsl")));
    fact(out, "规格上限 USL", setting(spec.at("usl")));
    out << "</dl><div class=\"cards\">";
    for (int i = 0; i < 3; ++i)
        metric_card(out, data, comparison_metrics[i]);
    out << "</div><p class=\"note\">各指标的两条色带共用零起点。百分比量程至少为 100%，"
           "ndc 量程取两者的较大值。差值按 ANOVA 减 Xbar-R 计算，使用未舍入的数值。</p>";
    heading(out, "同一组读数的点估计");
    out << "<div class=\"tablebox\"><table aria-label=\"方法对比指标\"><thead>"
           "<tr><th scope=\"col\">指标</th><th scope=\"col\" class=\"x\"><span "
           "class=\"dot\"></span>Xbar-R</th>"
           "<th scope=\"col\" class=\"a\"><span class=\"dot\"></span>ANOVA</th><th "
           "scope=\"col\">差值</th>"
           "</tr></thead><tbody>\n";
    for (const auto &metric : comparison_metrics) {
        const bool group = &metric == &comparison_metrics[5];
        out << "<tr data-metric=\"" << metric.key << "\" class=\""
            << (group                               ? "group"
                : &metric == &comparison_metrics[0] ? "key"
                                                    : "")
            << "\"><th scope=\"row\">" << metric.name << "</th>";
        numeric_cell(out, ref.metrics.at(metric.key), metric.unit, "x");
        numeric_cell(out, data.anova.at(metric.key), metric.unit, "a");
        numeric_cell(out, data.difference(metric), metric.unit, "delta", true);
        out << "</tr>\n";
    }
    out << "<tr class=\"group\"><th scope=\"row\">TV 来源</th><td>"
        << (xstudy.at("historical_applied").get<bool>() ? "历史标准差" : "研究数据") << "</td><td>"
        << (astudy.at("historical_applied").get<bool>() ? "历史标准差" : "研究数据")
        << "</td><td>—</td></tr></tbody></table></div>"
           "<p class=\"note\">EV、AV、GRR、PV 和 TV 的标准差与测量值同单位。"
           "「—」表示未设置、不适用或无法计算。两种方法均按同一研究变异倍数 "
        << setting(analysis.at("study_multiplier")) << " 计算。</p>"
        << "<p class=\"note\">" << xml_text(ndc_explanation(data)) << "</p>";
    if (xstudy.at("historical_applied") != astudy.at("historical_applied"))
        out << "<p class=\"callout\">两列 TV 的来源不同，比较百分比前请核对下一节的分母说明。</p>";
    if (generated)
        out << "<p class=\"note\">模拟数据用于教学和方法比较。评价实际测量系统时请使用实测记录。</p>";
    end_sheet(out, "01", data.reference);
}

std::string chart_id(charts::Kind kind) {
    return "chart-" + std::to_string(static_cast<int>(kind));
}

void chart(std::ostream &out, const Result &result, charts::Kind kind, charts::Style style,
           const std::string &note, const std::string &badge = {}, bool linkGroups = false) {
    const auto scene = charts::make_scene(result, kind, charts::default_editor(kind, style), 760,
                                          kind == charts::Kind::Interaction ? 384.f : 365.f);
    out << "<figure><div class=\"plot\"><svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 "
        << scene.width << ' ' << scene.height << "\" role=\"" << (linkGroups ? "group" : "img")
        << "\"><title>" << xml_text(scene.title) << "</title><desc>" << xml_text(scene.summary)
        << "</desc>\n";
    charts::write_svg_items(out, scene, chart_id(kind), linkGroups);
    out << "</svg></div><figcaption><span>" << xml_text(note) << "</span>";
    if (!badge.empty())
        out << "<span class=\"count\">" << xml_text(badge) << "</span>";
    out << "</figcaption></figure>\n";
}

const char *source_label(const Json &name) {
    if (name == "Part")
        return "部件";
    if (name == "Operator")
        return "操作员";
    if (name == "Part*Operator")
        return "部件 × 操作员";
    if (name == "Repeatability")
        return "重复性（误差）";
    return "总计";
}

void anova_table(std::ostream &out, const Json &rows, const char *caption,
                 const charts::InteractionLabels &levels) {
    out << "<div class=\"tablebox\"><table class=\"anova\" aria-label=\"" << caption
        << "\">"
           "<thead><tr><th>变异来源</th><th>DF</th><th>平方和 SS</th><th>均方 MS</th>"
           "<th>F</th><th>P 值</th></tr></thead><tbody>";
    bool undefined = false, infinite = false;
    for (const auto &row : rows) {
        out << "<tr><th scope=\"row\">" << source_label(row.at("source")) << "</th>";
        for (const auto *key : {"df", "ss", "ms", "f"})
            numeric_cell(out, row.at(key));
        const auto &source = row.at("source");
        numeric_cell(out, row.at("p"), Unit::Measurement, "", false,
                     source == "Part*Operator" ? &levels.p : nullptr);
        if (source != "Repeatability" && source != "Total" && row.at("f").is_null()) {
            undefined |= row.at("p").is_null();
            infinite |= row.at("p") == 0;
        }
        out << "</tr>";
    }
    out << "</tbody></table></div>";
    if (undefined || infinite) {
        out << "<p class=\"note\">";
        if (infinite)
            out << "F 超出有限范围时以「—」表示，右尾概率按 0 计。";
        if (undefined)
            out << "分子和分母均为 0 时，F 与 P 均不可计算。";
        out << "</p>";
    }
}

void model_details(std::ostream &out, const MethodComparison &data, const Result &study,
                   StudySource source, charts::Style style, bool interactive) {
    const auto &xstudy = data.reference.metrics.at("study");
    const auto &astudy = data.anova.at("study");
    const auto &model = data.anova.at("anova");
    const auto levels = charts::interaction_labels(model);
    const auto &mode = model.at("interaction_mode");
    const bool included = model.at("interaction_included").get<bool>();
    begin_sheet(out, "model", "02", "分析口径与模型依据",
                "Xbar-R 从极差估计变异。ANOVA 按最终模型拆分部件、操作员和重复测量的变异。");
    out << "<div class=\"split\"><div class=\"box\"><h3>有效容差与 P/T</h3>"
           "<p>分母取"
        << tolerance_name(xstudy) << "，有效容差 <strong>"
        << comparison_number(xstudy.at("effective_tolerance")) << "</strong>，参考均值 "
        << setting(xstudy.at("reference_mean")) << "。</p><p>"
        << (xstudy.at("effective_tolerance").is_null() ? "没有正的有效容差，P/T 无法计算。"
                                                       : "P/T = 研究变异倍数 × GRR ÷ 有效容差 × 100%。")
        << "</p></div><div class=\"box\"><h3>总变异 TV</h3><p>Xbar-R 采用" << variation_source(xstudy)
        << "，ANOVA 采用" << variation_source(astudy) << "。</p>"
        << "<p>历史过程标准差 " << comparison_number(xstudy.at("historical_sd")) << "。</p></div></div>";
    out << "<div class=\"callout\"><strong>" << (included ? "保留交互项" : "交互项并入误差")
        << "</strong>　"
        << (mode == "auto"      ? "自动选择"
            : mode == "include" ? "强制保留"
                                : "强制合并")
        << "　·　完整模型 P = " << levels.p
        << "　·　α = " << levels.alpha << "<p>"
        << xml_text(interaction_explanation(model)) << "</p></div>";
    heading(out, "ANOVA 最终模型");
    anova_table(out, model.at("table"), "最终方差分析表", levels);
    out << "<p class=\"note\">再现性方差由操作员方差 "
        << comparison_number(model.at("variance_components").at("Operator"));
    if (included)
        out << " 与交互项方差 " << comparison_number(model.at("variance_components").at("OperatorPart"))
            << " 相加得到。";
    else
        out << " 给出。误差行已包含交互项。";
    if (source == StudySource::Generated && study.config.at("analysis").at("method") == "crossed_anova")
        out << " 生成时的子组波动模式为"
            << (study.config.at("generation").at("residual_model") == "varied" ? "子组波动不等" : "标准")
            << "。";
    out << "</p>";
    if (!included && interactive) {
        out << "<details class=\"screen-only\"><summary>展开合并前的完整模型</summary>";
        anova_table(out, model.at("full_table"), "完整模型方差分析表", levels);
        out << "</details>";
    }
    Result interaction = data.reference;
    interaction.config["analysis"]["method"] = "crossed_anova";
    interaction.metrics = data.anova;
    chart(out, interaction, charts::Kind::Interaction, style,
          "沿同一部件比较操作员均值。曲线的相交或分离可辅助定位差异，交互项取舍见完整模型检验。");
    end_sheet(out, "02", data.reference);
}

void control_plots(std::ostream &out, const MethodComparison &data, charts::Style style,
                   bool interactive) {
    const auto &c = data.controls;
    begin_sheet(out, "controls", "03", "重复测量的子组控制图",
                "两种方法共用同一批读数。按操作员分面，全部子组共用均值极差法的中心线和控制限。");
    out << "<p class=\"note "
           "screen-only\">点击图中数据点可跳到对应子组。点击明细表中的读数可返回图中定位。</p>";
    const auto count = [&](int outside) {
        return std::to_string(outside) + " / " + std::to_string(c.groups.size()) + " 组在界外";
    };
    chart(out, data.reference, charts::Kind::RangeChart, style,
          c.range_count ? "先在子组明细中找到极差越界的位置，再核对相应的重复测量记录。"
                        : "本批子组极差均在控制限内。可继续对照均值图查看部件间差异。",
          count(c.range_count), interactive);
    chart(out, data.reference, charts::Kind::MeanChart, style,
          "均值越界可能与部件间差异有关。请结合极差、部件取样及研究目的解读。", count(c.mean_count),
          interactive);
    out << "<p class=\"note\">空心外圈标出界外点。等于上限或下限的点计入界内。"
           "控制限描述子组统计量，产品规格限用于比较单次读数。</p>";
    end_sheet(out, "03", data.reference);
}

void group_cell(std::ostream &out, double value, double raw, charts::LimitSide side,
                charts::Kind kind, int index, bool interactive) {
    const bool outside = side != charts::LimitSide::Within;
    const bool below = side == charts::LimitSide::Below;
    const auto id = chart_id(kind) + "-g" + std::to_string(index);
    out << "<td id=\"cell-" << id << "\"" << (outside ? " class=\"hot\"" : "")
        << " data-value=\"" << Json(raw).dump() << "\" data-coordinate=\"" << Json(value).dump()
        << "\" title=\"" << (outside ? below ? "低于 LCL　" : "高于 UCL　" : "")
        << Json(raw).dump()
        << "\">";
    if (interactive)
        out << "<a href=\"#" << id << "\">";
    out << (outside ? below ? "↓ " : "↑ " : "") << comparison_number(value)
        << (interactive ? "</a></td>" : "</td>");
}

void group_details(std::ostream &out, const MethodComparison &data, charts::Style style,
                   bool interactive) {
    const auto &ref = data.reference;
    const auto &c = data.controls;
    const auto &design = ref.config.at("design");
    const int ops = design.at("operators"), parts = design.at("parts");
    const auto names = operator_names(design);
    const auto guide = c.mean_origin
                           ? "均值偏差 = 子组均值 − (" + setting(c.mean_origin) + ")。与均值控制图共用基准。"
                           : std::string("按行查看同一部件，按列追踪同一操作员。");
    begin_sheet(out, "groups", "04", "子组明细与测量分布",
                guide + "↑ 表示高于 UCL，↓ 表示低于 LCL。");
    out << "<div class=\"tablebox\"><table class=\"groups\" aria-label=\"各部件的极差和均值\">"
           "<thead><tr><th rowspan=\"2\" scope=\"col\">部件</th>";
    for (int op = 0; op < ops; ++op)
        out << "<th class=\"operator\" scope=\"colgroup\" colspan=\"2\">" << xml_text(names[op])
            << "</th>";
    out << "</tr><tr>";
    for (int op = 0; op < ops; ++op)
        out << "<th scope=\"col\">极差 R</th><th scope=\"col\">"
            << (c.mean_origin ? "均值偏差" : "均值") << "</th>";
    out << "</tr></thead><tbody>";
    for (int part = 0; part < parts; ++part) {
        out << "<tr><th scope=\"row\">" << part + 1 << "</th>";
        for (int op = 0; op < ops; ++op) {
            const auto index = op * parts + part;
            const auto &group = c.groups.at(index);
            group_cell(out, group.range, group.range, group.range_side, charts::Kind::RangeChart, index, interactive);
            group_cell(out, group.mean_coordinate, group.average, group.mean_side, charts::Kind::MeanChart,
                       index, interactive);
        }
        out << "</tr>";
    }
    out << "</tbody></table></div><p class=\"note\">标记按未舍入的子组值判断。"
           "<span class=\"screen-only\">悬停可查看完整读数，点击可定位到控制图。</span></p>"
           "<dl class=\"facts\">";
    fact(out, "最小读数", setting(ref.metrics.at("minimum")));
    fact(out, "最大读数", setting(ref.metrics.at("maximum")));
    fact(out, "低于规格下限",
         ref.config.at("specification").at("lsl").is_null()
             ? "—"
             : ref.metrics.at("below_spec").dump() + " 条");
    fact(out, "高于规格上限",
         ref.config.at("specification").at("usl").is_null()
             ? "—"
             : ref.metrics.at("above_spec").dump() + " 条");
    out << "</dl>";
    chart(out, ref, charts::Kind::Histogram, style,
          "按样本范围等宽分箱。每箱包含左端点，最后一箱也包含右端点。频数未做分布拟合。");
    end_sheet(out, "04", data.reference);
}

void inference(std::ostream &out, const Result &study) {
    const auto &m = study.metrics;
    const auto &a = study.config.at("analysis");
    begin_sheet(out, "inference", "05", "ANOVA 统计附录",
                "以下推断使用本次研究的原始读数与模型选择。均值极差法仅列点估计。");
    const auto &analysis = m.at("anova");
    const bool history = m.at("study").at("historical_applied");
    out << "<dl class=\"facts\">";
    fact(out, "交互项", analysis.at("interaction_included").get<bool>() ? "保留" : "合并到误差");
    fact(out, "TV 来源", history ? "过程参考标准差" : "研究数据");
    fact(out, "研究变异倍数", setting(a.at("study_multiplier")));
    fact(out, "分析容差", setting(m.at("study").at("effective_tolerance")));
    out << "</dl>";
    heading(out, "方差分量与标准差区间");
    if (!m.contains("confidence")) {
        out << "<p class=\"note\">本次研究未启用置信区间。</p>";
    } else {
        const auto &ci = m.at("confidence");
        const auto &bound = ci.at("bound");
        out << "<p class=\"note\">置信水平 " << setting(ci.at("level")) << "%　·　"
            << (bound == "both" ? "双侧区间" : bound == "upper" ? "单侧上限" : "单侧下限")
            << "　·　" << (a.at("confidence").at("method") == "mls" ? "MLS" : "Satterthwaite")
            << "。区间按未舍入的均方计算，方差的单位为测量单位的平方。</p>"
               "<div class=\"tablebox\"><table aria-label=\"ANOVA 区间\"><thead><tr>"
               "<th>分量</th><th>方差下限</th><th>方差上限</th><th>标准差下限</th><th>标准差上限</th>"
               "</tr></thead><tbody>";
        for (const auto *key : {"EV","Operator","OperatorPart","AV","GRR","PV","TV"}) {
            const std::string label(key);
            out << "<tr><th scope=\"row\">"
                << (label == "OperatorPart" ? "交互项" : label == "Operator" ? "操作员" : key) << "</th>";
            for (const auto *section : {"variance_components", "stddev"})
                for (const auto *side : {"lower", "upper"})
                    numeric_cell(out, ci.at(section).at(key).at(side));
            out << "</tr>";
        }
        out << "</tbody></table></div><p class=\"note\">"
            << (bound == "both" ? "— 表示该端点无法计算。" :
                bound == "lower" ? "只报告下限，未请求的上限以 — 表示。" : "只报告上限，未请求的下限以 — 表示。")
            << "若交互项合并，则其分量为零。";
        if (history) out << "TV 使用固定过程参考值，PV 区间由 TV 方差减去 GRR 方差的反向端点得到。";
        out << "</p>";
    }
    heading(out, "误分类概率");
    if (!m.contains("misclassification")) {
        out << "<p class=\"note\">"
            << (a.at("misclassification") == true ? "缺少规格限，未计算误分类概率。" :
                "本次研究未启用误分类概率。") << "</p>";
    } else {
        const auto &risk = m.at("misclassification");
        out << "<p class=\"note\">假设部件与量具误差独立且服从正态分布。参考均值 "
            << setting(risk.at("mean")) << "，部件标准差 " << setting(risk.at("part_sd"))
            << "，量具标准差 " << setting(risk.at("gage_sd")) << "。</p><dl class=\"facts\">";
        for (const auto &[key, label] : std::array<std::pair<const char *,const char *>,4>{{
                {"bad_accepted", "不合格且接收"}, {"good_rejected","合格且拒收"},
                {"accept_given_bad","不合格时接收"}, {"reject_given_good","合格时拒收"}}}) {
            const auto &v = risk.at(key);
            fact(out, label, v.is_number() ? display::probability(v) : "— 分母为零");
        }
        out << "</dl><p class=\"note\">前两项为联合概率，后两项为条件概率。"
               "条件事件的概率为零时，条件概率无法计算。</p>";
    }
    end_sheet(out, "05", study);
}
} // namespace

bool comparison_is_pdf(const std::filesystem::path &path) {
    auto ext = path.extension().u8string();
    for (char &c : ext)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 'a' - 'A');
    if (ext == ".pdf") return true;
    if (ext == ".html" || ext == ".htm") return false;
    throw ConfigError("方法对比报告仅支持 .pdf、.html 或 .htm，请核对文件扩展名。");
}

void write_comparison_report(const std::filesystem::path &path, const Result &study, StudySource source,
                             const std::string &source_name, ExistingFile policy,
                             std::optional<charts::Style> style, bool appendix) {
    appendix = appendix && study.metrics.contains("anova") &&
        (study.metrics.contains("confidence") || study.metrics.contains("misclassification"));
    const bool interactive = !comparison_is_pdf(path);
    const auto comparison = compare_methods(study);
    const auto reportStyle =
        style.value_or(comparison.reference.config.at("output").at("charts").at("style") == "origin"
                           ? charts::Style::Origin
                           : charts::Style::Default);
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << detail::comparison_page;
    overview(out, comparison, study, source, source_name, appendix);
    model_details(out, comparison, study, source, reportStyle, interactive);
    control_plots(out, comparison, reportStyle, interactive);
    group_details(out, comparison, reportStyle, interactive);
    if (appendix) inference(out, study);
    out << "</main></body></html>\n";
    auto content = out.str();
    if (!interactive)
        content = print_report_pdf(content);
    atomic_text(path, content, policy);
}
} // namespace msa
