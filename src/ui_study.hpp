#pragma once
#include "ui_model.hpp"

namespace native_ui {
// Both the primary result and the paired comparison belong to a study. Even when
// Xbar-R is primary, the interaction rule still changes the paired ANOVA column.
inline msa::Json analysis_key(const msa::Json &config) {
    const auto &a = config.at("analysis"), &s = config.at("specification");
    const auto &ci = a.at("confidence");
    msa::Json key{{"分析方法", a.at("method")}, {"研究变异倍数", a.at("study_multiplier")},
                  {"交互项", a.at("interaction")}, {"分析容差", a.at("tolerance")},
                  {"历史标准差", a.at("historical_sd")}, {"历史均值", a.at("historical_mean")},
                  {"规格下限 LSL", s.at("lsl")}, {"规格上限 USL", s.at("usl")}};
    if (a.at("interaction") == "auto")
        key["交互项显著性水平"] = a.at("interaction_alpha");
    if (a.at("historical_sd").is_number())
        key["过程变异"] = a.at("process_variation");
    if (a.at("method") == "crossed_anova") {
        if (!s.at("lsl").is_null() || !s.at("usl").is_null())
            key["误分类概率"] = a.at("misclassification");
        key["置信区间"] = ci.at("enabled");
        if (ci.at("enabled") == true) {
            key["置信水平"] = ci.at("level");
            key["置信界"] = ci.at("bound");
            key["区间算法"] = ci.at("method");
        }
    }
    return key;
}
inline msa::Json import_config(const Draft &draft, const msa::Json &design) {
    auto cfg = to_config(draft, ConfigUse::DataImport);
    cfg["design"] = design;
    return msa::normalize_config(std::move(cfg));
}
inline std::string option_text(const msa::Json &v) {
    if (v.is_null()) return "未指定";
    if (v.is_boolean()) return v == true ? "开启" : "关闭";
    if (!v.is_string()) return v.dump();
    const auto &s = v.get_ref<const std::string &>();
    static const std::pair<const char *, const char *> names[] = {
        {"crossed_anova", "ANOVA"}, {"crossed_xbarr", "Xbar-R"}, {"auto","自动检验"},
        {"include","保留"}, {"exclude","移除"}, {"historical","历史估计"}, {"study","研究估计"},
        {"both","双侧"}, {"lower","单侧下界"}, {"upper","单侧上界"}, {"mls","MLS"},
        {"satterthwaite","Satterthwaite"}};
    for (const auto &[value, label] : names)
        if (s == value) return label;
    return s;
}
inline std::string analysis_difference(const msa::Json &previous, const msa::Json &current) {
    auto old = analysis_key(previous), next = analysis_key(current);
    auto keys = old;
    keys.update(next);
    std::string differences;
    for (const auto &entry : keys.items()) {
        const auto &k = entry.key();
        const auto before = old.contains(k) ? option_text(old.at(k)) : "未启用";
        const auto after = next.contains(k) ? option_text(next.at(k)) : "未启用";
        if (before != after && (!old.contains(k) || !next.contains(k) || old.at(k) != next.at(k)))
            differences += (differences.empty() ? "" : "；") + k + " " + before + " → " + after;
    }
    return differences;
}
inline msa::Json generation_key(const msa::Json &cfg) {
    auto d = cfg.at("design"), g = cfg.at("generation"), t = cfg.at("targets");
    auto names = msa::operator_names(d);
    d["operator_names"] = msa::Json::array();
    for (int i = 0; i < d.at("operators").get<int>(); ++i)
        d["operator_names"].push_back(names.at(i));
    const auto &s = cfg.at("specification");
    if (s.at("lsl").is_number() && s.at("usl").is_number() && g.at("scale_mode") == "auto")
        g.erase("reference_tv_sd");
    if (cfg.at("analysis").at("method") != "crossed_anova")
        g.erase("residual_model");
    for (auto &target : t.items()) {
        auto &value = target.value();
        if (!value.is_object() || value.at("mode") != "target") continue;
        const bool ndc = target.key() == "ndc";
        const char *tol = ndc ? "tolerance" : "tolerance_pp";
        if (!value.contains(tol))
            value[tol] = cfg.at("target_defaults").at(ndc ? "ndc_tolerance" : "percentage_tolerance_pp");
    }
    return {{"design", d}, {"generation", g}, {"targets", t}, {"analysis", analysis_key(cfg)},
            {"compliance", s.at("compliance")}};
}
// 两侧都是已校验的配置，直接投影生效的字段，避免反复在表单和配置之间转换。
inline msa::Json file_key(const msa::Json &config) {
    auto output = config.at("output");
    const auto &input = config.at("input");
    for (auto *group : {&output, &output.at("charts"), &output.at("comparison_report")})
        group->at("directory") = trim(group->at("directory").get_ref<const std::string &>());
    auto &order = output["run_order"];
    if (output["format"] == "default")
        output.erase("run_order");
    else if (order["mode"] == "standard") {
        order.erase("seed");
        order.erase("randomize_operators");
    } else if (order["mode"] == "all")
        order.erase("randomize_operators");
    if (output["file_type"] == "xlsx")
        output.erase("encoding");
    msa::Json key;
    key["output"] = std::move(output);
    key["directory"] = trim(input.at("directory").get_ref<const std::string &>());
    key["filename"] = input.at("filename");
    return key;
}
inline bool matches_generation(const Draft &draft, const msa::Result &result) {
    try {
        return generation_key(to_config(draft, ConfigUse::Generation)) == generation_key(result.config);
    } catch (const std::exception &) {
        return false;
    }
}
} // namespace native_ui
