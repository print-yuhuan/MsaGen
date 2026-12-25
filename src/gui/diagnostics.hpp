#pragma once
struct IssueTarget {
    Page page;
    int tab;
    std::string focus;
};
IssueTarget findIssueTarget(const std::string &field, const std::string &detail) {
    static const struct { const char *key, *id; int tab; } controls[]{
        {"LSL", "lsl.hit", -1}, {"USL", "usl.hit", -1}, {"lsl", "lsl.hit", -1}, {"usl", "usl.hit", -1},
        {"中心", "center.hit", -1}, {"历史标准差", "analysis.historical.sd.hit", 1},
        {"历史均值", "analysis.historical.mean.hit", 1}, {"分析容差", "analysis.tolerance.hit", 1},
        {"置信水平", "analysis.confidence.level.hit", 1}, {"置信区间", "analysis.confidence.method", 1},
        {"显著性水平", "analysis.alpha.hit", 1}, {"倍数", "multiplier.hit", 1},
        {"测量数据导入名称", "import.filename.hit", 3}, {"测量数据导出名称", "filename.hit", 3},
        {"图表导出名称", "chart.filename.hit", 3}, {"方法对比报告导出名称", "report.filename.hit", 3},
        {"测量数据导入目录", "import.directory.hit", 3}, {"测量数据导出目录", "directory.hit", 3},
        {"图表导出目录", "chart.directory.hit", 3}, {"方法对比报告导出目录", "report.directory.hit", 3},
        {"操作员数", "operators.hit", 0}, {"重复测量次数", "replicates.hit", 0}, {"部件数", "parts.hit", 0},
        {"运行顺序", "runorder.seed.hit", 3}, {"随机种子", "seed.hit", 0},
        {"参考 TV_SD", "reference.hit", 0}, {"最低部件跨度", "part.span.hit", 0},
        {"正态", "normality.hit", 0}, {"百分比误差", "percenterror.hit", 0},
        {"ndc 误差", "ndcerror.hit", 0}, {"候选次数", "attempts.hit", 0}, {"搜索次数", "attempts.hit", 0},
        {"时限", "timeout.hit", 0}, {"搜索秒数", "timeout.hit", 0}, {"小数位", "decimals.hit", 0},
        {"规格限", "lsl.hit", -1}};
    const auto &key = field.empty() ? detail : field;
    if (key == "operator.name.3" && state.draft.operators == "2")
        return {Page::Options, 0, "operators.hit"};
    if (key.find("operator.name.") == 0) return {Page::Options, 0, key + ".hit"};
    if (!state.dataExportError.empty() && detail == state.dataExportError)
        return {Page::Options, 3, "filename.hit"};
    for (const auto &match : controls)
        if (key.find(match.key) != std::string::npos)
            return {match.tab == -1 ? Page::Data : Page::Options, std::max(0, match.tab), match.id};
    for (int i = 0; i < 5; ++i) {
        if (key.find(msa::metric_keys[i]) == std::string::npos) continue;
        const bool upper = key.find("max") != key.npos || key.find("上限") != key.npos ||
                           key.find("误差") != key.npos;
        const auto mode = state.draft.targets[i].mode;
        return {Page::Data, 0, "target" + std::to_string(i) +
            (!mode ? ".mode" : upper && mode <= 2 ? ".second.hit" : ".first.hit")};
    }
    return {Page::Data, 0, "target2.mode"};
}
struct RejectionHint {
    const char *code, *name, *field;
};
constexpr RejectionHint rejections[] = {{"construction", "候选构造", "GRR_pct"},
    {"placement", "缩放与放置", "中心"}, {"indicators", "规格与指标", "GRR_pct"},
    {"part_span", "最低部件跨度", "最低部件跨度"}, {"normality", "正态筛选", "正态"}};
const RejectionHint *primaryRejection() {
    if (!state.diagnostics.is_object()) return nullptr;
    const auto it = state.diagnostics.find("primary_rejection");
    if (it != state.diagnostics.end()) for (const auto &hint : rejections)
        if (*it == hint.code) return &hint;
    return nullptr;
}
void openIssue(IssueTarget target) {
    if (state.busy()) return;
    state.navigate(target.page);
    if (target.page == Page::Options) {
        state.optionsTab = target.tab;
        state.configOffset = 0;
        if (target.focus == "attempts.hit" || target.focus == "timeout.hit") {
            state.advanced = true;
            state.advancedFrom = 1;
        }
    }
    state.focusRequest = std::move(target.focus);
    state.preserveFocusOffset = false;
    menu = {};
}
void locateIssue() {
    if (state.page == Page::Options && !state.saveError.empty())
        openIssue(findIssueTarget(state.saveField, state.saveError));
    else if (const auto *rule = primaryRejection())
        openIssue(findIssueTarget(rule->field, state.message));
    else if (!state.loadedConfig && state.status == Status::Error)
        openIssue({Page::Options, 3, "config.reload.bg"});
    else
        openIssue(findIssueTarget(state.issueField, currentIssue()));
}
void copyIssue() {
    try {
        auto detail = currentIssue();
        if (state.diagnostics.is_object())
            detail += "\r\n" + state.diagnostics.dump(2);
        platform::clipboard(platform::wide(detail));
        state.hint("已复制完整诊断");
    } catch (const std::exception &e) { state.feedback("复制失败", e.what(), Level::Warning); }
}
void reuseSeed(std::string seed) {
    if (state.busy()) return;
    state.draft.seed = std::move(seed);
    state.changed();
    state.feedback("已填入种子，尚未保存", "下次生成将从相同种子开始搜索。提前超时可能改变结果。");
}
void notice(Ui &u, float w) {
    const auto &issue = currentIssue();
    if (issue.empty()) return;
    const auto level = issueLevel();
    const bool saving = state.page == Page::Options && !state.saveError.empty();
    const auto *rule = saving || !state.dataExportError.empty() ? nullptr : primaryRejection();
    const std::string label = saving ? "配置未保存" : !state.dataExportError.empty() ? "测量数据导出失败"
        : state.status == Status::Infeasible ? "约束冲突"
        : state.status == Status::SearchFailed ? "预算用尽，暂未找到满足生成约束的数据" : "请检查输入";
    const std::string summary = rule ? "主要淘汰原因  ·  " + std::string(rule->name) + "  " +
          state.diagnostics.at("rejected").at(rule->code).dump() + " 次" : issue;
    u.stack("notice.card").width(w).content([&] {
        u.rect("notice.bg").width(eui::SizeValue::fill()).height(eui::SizeValue::fill()).ignoreLayout()
            .color(levelSurface(level)).border(1, level == Level::Warning ? "#E6D4A9" : "#EBC8C1").radius(cardRadius).build();
        const float c = w - 28;
        u.column("notice.content").width(w).padding(14, 12).gap(8).content([&] {
            text(u, "notice.title", label, c, 25, 14, levelColor(level));
            u.text("notice.text").size(c, 25).fontSize(18).color(ink).clip()
                .text(labelThatFits(summary, c, 18)).accessibleName(summary).build();
            u.row("notice.actions").width(c).gap(8).content([&] {
                const auto bw = std::min(115.f, (c - 24) / 4);
                button(u, "notice.fix", "定位字段", bw, locateIssue, true, state.busy());
                button(u, "notice.expand", state.detailExpanded ? "收起详情" : "完整详情", bw,
                       [] { state.detailExpanded = !state.detailExpanded; });
                button(u, "notice.copy", "复制诊断", bw, copyIssue);
                if (rule)
                    button(u, "notice.seed", "复用种子", bw, [] {
                        if (state.diagnostics.contains("seed")) reuseSeed(state.diagnostics.at("seed").dump());
                    });
                else button(u, "notice.log", "查看日志", bw, showLatestLog);
            }).build();
            if (state.detailExpanded) {
                paragraph(u, "notice.details", issue, c, ink, 17);
                if (rule) {
                    for (const auto &reject : rejections)
                        button(u, "notice.rejected." + std::string(reject.code), std::string(reject.name) +
                               "    " + state.diagnostics.at("rejected").at(reject.code).dump() + " 次    →",
                               std::min(c, 334.f), [reject] { openIssue(findIssueTarget(reject.field, "")); });
                    button(u, "notice.budget", "查看搜索预算", std::min(c, 334.f),
                           [] { openIssue({Page::Options, 0, "attempts.hit"}); });
                }
            }
        }).build();
    }).build();
}
