#pragma once
void openFileOptions() {
    state.optionsTab = fileOptionsTab;
    state.configOffset = 0;
    state.navigate(Page::Options);
}
void openLastVisualDirectory(bool report) {
    try {
        const auto directory = (report ? visual.lastReportPath : visual.lastExportPath).parent_path();
        if (!std::filesystem::is_directory(directory))
            throw std::runtime_error("上次导出目录已不存在");
        platform::openDirectory(directory);
        if (visual.errorKind == "directory")
            clearVisualError();
    } catch (const std::exception &e) {
        visualError("directory", e.what(), "请在「选项 → 文件 → 目录与文件名」检查保存位置。");
    }
}
void visualRecovery(Ui &u, float w) {
    if (visual.errorText.empty())
        return;
    const auto kind = visual.errorKind;
    const auto level = kind == "edit" || kind == "directory" ? Level::Warning : Level::Error;
    section(u, "chart.recovery", "", w, [&](float c) {
        u.row("chart.recovery.warning")
            .width(c)
            .gap(sectionGap)
            .content([&] {
                badge(u, "chart.recovery.badge", "!", 28, levelColor(level), levelSurface(level));
                const float copyWidth = c - 28 - sectionGap;
                u.column("chart.recovery.copy")
                    .width(copyWidth)
                    .gap(4)
                    .content([&] {
                        paragraph(u, "chart.recovery.reason", visual.errorText, copyWidth,
                                  levelColor(level), 18);
                        paragraph(u, "chart.recovery.action", visual.recovery, copyWidth, muted,
                                  17);
                    })
                    .build();
            })
            .build();
        u.row("chart.recovery.buttons")
            .width(c)
            .gap(12)
            .content([&] {
                const float bw = (c - 12) / 2;
                if (kind == "import" || kind == "reanalysis") {
                    if (kind == "reanalysis")
                        button(u, "chart.recovery.reanalyze", "重新计算", bw, reanalyzeInsightData,
                               true, state.busy() || !visual.importedSelected);
                    else
                        button(u, "chart.recovery.import", "重新选择数据", bw, fileCommand(u, importInsightData),
                               true, state.busy());
                    button(u, "chart.recovery.study", "检查研究设置", bw, [] {
                        state.optionsTab = 0;
                        state.navigate(Page::Options);
                    });
                } else if (kind == "report") {
                    button(u, "chart.recovery.report", "重新导出报告", bw,
                           fileCommand(u, [] { exportComparisonReportAs(visual.reportPdf); }),
                           true, visual.busy() || state.busy() || !insightResult());
                    if (visual.reportPdf)
                        button(u, "chart.recovery.html", "改用 HTML 导出", bw,
                               fileCommand(u, [] { exportComparisonReportAs(false); }), false,
                               visual.busy() || state.busy() || !insightResult());
                    else
                        button(u, "chart.recovery.files", "报告保存设置", bw, openFileOptions);
                } else if (kind == "directory") {
                    button(u, "chart.directory.settings", "目录与文件名", bw, openFileOptions, true);
                    button(u, "chart.directory.close", "关闭提示", bw, clearVisualError);
                } else if (kind == "edit") {
                    button(
                        u, "chart.recovery.edit", "打开对应编辑器", bw,
                        [] {
                            if (visual.errorChart >= 0 && visual.selected != visual.errorChart) {
                                visual.selected = visual.errorChart;
                                visual.editorOffset = 0;
                            }
                            visual.editing = true;
                        },
                        true);
                    button(u, "chart.recovery.discard", "撤销对应草稿", bw, [] {
                        discardChartEdits(visual.errorChart >= 0 ? visual.errorChart
                                                                 : visual.selected);
                    });
                } else if (kind == "render") {
                    button(
                        u, "chart.recovery.render", "重新绘制", bw,
                        [] {
                            visual.preview.attempted = false;
                            clearVisualError();
                        },
                        true);
                    button(u, "chart.recovery.reset", "重置当前图表", bw,
                           [] { resetChart(visual.selected); });
                } else {
                    button(u, "chart.recovery.export", "重试导出", bw, fileCommand(u, exportVisuals), true,
                           visual.busy() || state.busy() || !insightResult());
                    button(u, "chart.recovery.directory", "目录与文件名", bw, openFileOptions);
                }
            })
            .build();
    });
}
