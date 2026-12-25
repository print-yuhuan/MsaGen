#pragma once
bool hasInference(const msa::Result &study) {
    return study.metrics.contains("anova") &&
        (study.metrics.contains("confidence") || study.metrics.contains("misclassification"));
}
void reviewExport(Ui &u, float w, bool report) {
    const auto *study = insightResult();
    if (!study || !visual.exportInfo) return;
    const auto &d = state.draft;
    const auto &context = study->metrics.at("study");
    const std::string style = d.charts.style ? "Origin" : "默认";
    const std::string format = report ? (d.reportFormat ? "HTML" : "PDF") : chartFormatLabels.at(d.charts.format);
    const auto scope = report ? "标准坐标  ·  " + style + "样式  ·  " +
                                      (visual.appendix && hasInference(*study) ? "四节及统计附录" : "四节")
                       : d.charts.scope ? "多图组合  ·  " + std::to_string(selectedChartCount()) + " 张  ·  " + style
                                        : "单图  ·  " + std::string(msa::charts::label(msa::charts::all_kinds()[visual.selected])) + "  ·  " + style;
    section(u, "export.summary", "导出摘要", w, [&](float c) {
        paragraph(u, "export.source", insightLabel() + "    ·    " +
                  native_ui::option_text(study->config.at("analysis").at("method")) + "    ·    " +
                  msa::variation_source(context) + "    ·    " + msa::tolerance_name(context), c, ink, 18);
        paragraph(u, "export.scope", scope + "    ·    " + format, c, accentInk, 18);
        if (report)
            paragraph(u, "export.reference", "两种方法使用相同读数。标准报告不使用图表编辑中的自定义坐标。", c, muted, 17);
        else if (visual.autoRange)
            paragraph(u, "export.axes", "自动范围仅用于当前预览。导出仍按已应用的纵轴范围绘图。", c, muted, 17);
        try {
            const auto dir = msa::resolve_output_directory(native_ui::trim(report ? d.reportDirectory : d.chartDirectory));
            const auto ext = report ? (d.reportFormat ? ".html" : ".pdf")
                                    : platform::chart_extension(static_cast<platform::ChartFormat>(d.charts.format));
            const auto filename = msa::render_study_basename(report ? d.reportFilename : d.chartFilename,
                report ? msa::FilenameKind::ComparisonReport : msa::FilenameKind::Chart,
                *study, insightSource(), std::chrono::system_clock::now(), ext);
            const bool automatic = report ? d.silentReport : d.silentCharts;
            paragraph(u, "export.destination", std::string(automatic ? "自动保存，同名追加序号" : "建议位置，导出时可更改") +
                "  ·  " + (dir / std::filesystem::u8path(filename + ext)).u8string(), c, muted, 17);
        } catch (const std::exception &e) {
            paragraph(u, "export.invalid", e.what(), c, levelColor(Level::Error), 17);
        }
    });
}
void showExportSummary() {
    visual.exportInfo = !visual.exportInfo;
    if (visual.exportInfo) visual.offset = 0;
}
void comparisonOptions(Ui &u, float w, const msa::Result &study) {
    const bool available = hasInference(study);
    section(u, "compare.output", "报告内容", w, [&](float c) {
        checkOption(u, "compare.appendix", "附加 ANOVA 统计附录", available && visual.appendix, std::min(306.f, c),
                    [](bool v) { visual.appendix = v; }, !available);
        paragraph(u, "compare.explain", available ?
            "默认报告共四节。附录仅列出这份 ANOVA 结果中实际计算的置信界和误分类概率。" :
            "当前研究没有可用的推断结果。可在分析选项中启用 ANOVA 置信区间或误分类概率，再重新计算。",
            c, muted, 17);
    });
}
void chartNotes(Ui &u, float w, const msa::charts::Scene &scene) {
    const auto kind = msa::charts::all_kinds()[visual.selected];
    const auto &editor = visual.preview.editor;
    const bool bounds = editor.y_min || editor.y_max || scene.omitted || scene.cropped_bars ||
        (visual.preview.draft && (!chartEdits().lower[visual.selected].empty() ||
                                 !chartEdits().upper[visual.selected].empty()));
    if (bounds || visual.autoRange) {
        u.row("chart.range.info").width(w).gap(12).alignItems(eui::Align::CENTER).content([&] {
            const auto msg = visual.autoRange ? std::string("临时自动范围，仅影响预览") :
                "省略 " + std::to_string(scene.omitted) + " 个读数，裁剪 " + std::to_string(scene.cropped_bars) + " 个柱形";
            paragraph(u, "chart.range.summary", msg, w - 158, levelColor(Level::Warning), 17);
            button(u, "chart.auto", visual.autoRange ? "恢复原范围" : "临时自动范围", 146, [] {
                visual.autoRange = !visual.autoRange;
                visual.preview.attempted = false;
                if (visual.returnToDetail)
                    visual.preview.locateGroup = visual.returnGroup;
            });
        }).build();
    }
    paragraph(u, "chart.description", msa::charts::description(kind), w, muted, 17);
    if (scene.histogram_mean) {
        const auto full = Json(*scene.histogram_mean).dump();
        u.row("chart.mean.info").gap(12).alignItems(eui::Align::CENTER).content([&] {
            paragraph(u, "chart.mean.value", "均值  " + full, w - 144, ink, 17);
            button(u, "chart.mean.copy", "复制均值", 132, [full] { safe([&] {
                platform::clipboard(platform::wide(full));
                state.feedback("已复制完整均值");
            }); });
        }).build();
    }
}
void returnFromControlChart() {
    if (!visual.returnToDetail || !insightResult() ||
        visual.comparison.snapshot != insightResult()->export_study) return;
    selectWorkspace(1);
    visual.focusDetail = true;
    visual.comparison.expanded = true;
}
