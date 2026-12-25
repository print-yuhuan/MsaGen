#pragma once
#include "ui_study.hpp"
#include <map>

namespace native_ui {
struct DraftChanges {
    std::string scope, invalid;
    std::vector<std::string> lines;
};
inline std::string field_caption(const std::string &path) {
    static const std::map<std::string, std::string> labels{
        {"design","研究设计"}, {"operator_names","操作员名称"}, {"operators","操作员数"},
        {"replicates","重复次数"}, {"parts","部件数"}, {"generation","生成"},
        {"center","数据中心"}, {"decimal_places","小数位"}, {"seed","种子"}, {"priority","优先级"},
        {"minimum_part_span_pct","最低部件跨度"}, {"part_sampling","部件取样"},
        {"residual_model","子组波动"}, {"require_normality","正态筛选"},
        {"reference_tv_sd","参考 TV_SD"}, {"scale_mode","生成尺度"},
        {"max_attempts","候选次数"}, {"timeout_seconds","时限（秒）"}, {"targets","指标约束"},
        {"EV_pct","EV/TV"}, {"AV_pct","AV/TV"}, {"GRR_pct","GRR/TV"}, {"PT_pct","P/T"},
        {"mode","模式"}, {"min","下限"}, {"max","上限"}, {"value","值"},
        {"target_defaults","默认允许误差"}, {"percentage_tolerance_pp","百分点"},
        {"ndc_tolerance","ndc"}, {"tolerance_pp","允许误差（百分点）"},
        {"specification","规格"}, {"lsl","LSL"}, {"usl","USL"}, {"compliance","生成范围"},
        {"analysis","分析"}, {"method","方法"}, {"interaction","交互项"},
        {"interaction_alpha","显著性水平"}, {"historical_sd","历史标准差"},
        {"historical_mean","历史均值"}, {"process_variation","过程变异"},
        {"study_multiplier","研究变异倍数"}, {"tolerance","容差"}, {"misclassification","误分类概率"},
        {"confidence","置信区间"}, {"bound","区间类型"}, {"level","置信水平"}, {"enabled","启用"},
        {"input","导入"}, {"output","导出"}, {"file_type","文件类型"}, {"directory","目录"},
        {"filename","文件名"}, {"encoding","编码"}, {"format","格式"}, {"existing_file","同名处理"},
        {"run_order","运行顺序"}, {"randomize_operators","随机化操作员"},
        {"store_standard_order","保留 StdOrder"}, {"silent","静默保存"}, {"csv","数据"},
        {"charts","图表"}, {"style","风格"}, {"scope","范围"}, {"included","选中图表"},
        {"columns","组合列数"}, {"panel_width","画布宽度"}, {"comparison_report","方法对比报告"}};
    std::string result;
    for (std::size_t pos = 0; pos < path.size();) {
        const auto end = path.find('/', pos + 1);
        const auto key = path.substr(pos + 1, end - pos - 1);
        const auto label = labels.find(key);
        if (!result.empty()) result += " › ";
        result += label == labels.end() ? key : label->second;
        pos = end;
    }
    return result;
}
inline DraftChanges describe_changes(const Draft &draft, const msa::Json &saved) {
    DraftChanges out;
    try {
        const auto next = to_config(draft);
        if (next == saved) return out;
        auto add = [&](const char *scope) {
            if (!out.scope.empty()) out.scope += "、";
            out.scope += scope;
        };
        for (const auto key : {"design","generation","specification","targets","target_defaults"})
            if (next.at(key) != saved.at(key)) { add("研究"); break; }
        if (next.at("analysis") != saved.at("analysis")) add("分析");
        if (next.at("input") != saved.at("input") || next.at("output") != saved.at("output")) {
            add(file_key(next) == file_key(saved) ? "未启用的文件偏好" : "文件与图表");
        }
        const auto changes = msa::Json::diff(saved, next);
        for (const auto &change : changes) {
            const auto path = change.at("path").get<std::string>();
            const auto pointer = msa::Json::json_pointer(path);
            auto show = [&](const msa::Json &item) {
                if (!item.contains(pointer)) return std::string("未设置");
                const auto &v = item.at(pointer);
                if (v == "") return std::string("留空");
                if (path.find("name") != path.npos || path.find("directory") != path.npos)
                    return v.is_string() ? v.get<std::string>() : v.dump();
                return option_text(v);
            };
            out.lines.push_back(field_caption(path) + "    " + show(saved) + "  →  " + show(next));
        }
    } catch (const std::exception &e) {
        out.invalid = e.what();
        out.scope = "草稿待修正";
    }
    return out;
}
} // namespace native_ui
