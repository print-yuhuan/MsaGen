#pragma once
void footer(Ui &u, float w) {
    const bool compact = w < 760;
    // Keep four controls and the three gaps inside the padded client area.
    const bool narrow = w < 514.f;
    const float cell = (w - 36.f) / 4.f;
    if (state.page == Page::Charts && !state.busy()) {
        if (visual.workspace) {
            studyFooter(u, w);
            return;
        }
        if (visual.comparing) {
            const float settingsWidth = narrow ? cell - 6 : compact ? 100.f : 116.f;
            const float formatWidth = narrow ? cell + 18 : compact ? 150.f : 184.f;
            const float exportWidth = narrow ? cell - 6 : compact ? 122.f : 162.f;
            const float details = narrow ? cell - 6 : w >= 585 ? 116.f : 94.f;
            const float room = w - settingsWidth - formatWidth - exportWidth - details - 48;
            if (room >= 56) footerStatus(u, room, chartFooterSummary(room));
            button(u, "compare.summary", visual.exportInfo ? "收起摘要" : "导出摘要", details, showExportSummary, false, !insightResult());
            button(u, "compare.settings", "文件选项", settingsWidth, openFileOptions);
            segments(u, "compare.format", {"PDF", "HTML"}, state.draft.reportFormat, formatWidth,
                     [](int format) {
                         if (state.draft.reportFormat == format)
                             return;
                         state.draft.reportFormat = format;
                         state.outputChanged();
                         if (visual.errorKind == "report")
                             clearVisualError();
                     });
            actionButton(u, "compare.export", symbols::Mark::Export,
                         visual.busy() && visual.exportingReport ? "导出中…" : "导出报告", exportWidth,
                         fileCommand(u, exportComparisonReport), true,
                         visual.busy() || !insightResult() || !visual.comparison.data || needsImportDecision());
            return;
        }
        const float applyWidth = narrow ? cell : compact ? 110.f : 132.f;
        const float exportWidth = narrow ? cell : compact ? 124.f : 152.f;
        const float settingsWidth = narrow ? cell : compact ? 96.f : 112.f;
        const float formatWidth = w >= 980 ? 252.f : w >= 680 ? 108.f : 0.f;
        const float details = narrow ? cell : compact ? 100.f : 132.f;
        const float room = w - settingsWidth - applyWidth - exportWidth - details - 48 -
                           (formatWidth > 0 ? formatWidth + 12 : 0);
        if (room >= 56) footerStatus(u, room, chartFooterSummary(room));
        const std::string summaryLabel = visual.exportInfo ? "收起摘要" : state.draft.charts.scope ?
            (compact ? "组合摘要" : "组合导出摘要") : (compact ? "单图摘要" : "单图导出摘要");
        button(u, "chart.summary", summaryLabel, details, showExportSummary, false, !insightResult());
        button(u, "charts.options", "图表选项", settingsWidth, openChartOptions);
        if (chartEdits().editDirty[visual.selected] && !visual.expandedPlot)
            button(u, "charts.apply", "应用编辑", applyWidth, [] { applyChartEdits(visual.selected); },
                   false, visual.busy() || !insightResult());
        else
            button(u, "charts.expand", visual.expandedPlot ? "还原视图" : "放大图表", applyWidth,
                   [] { expandPlot(!visual.expandedPlot); }, false, !insightResult());
        const auto setFormat = [](int format) {
            if (state.draft.charts.format == format)
                return;
            state.draft.charts.format = format;
            state.outputChanged();
            if (visual.errorKind == "export")
                clearVisualError();
        };
        if (formatWidth > 200)
            segments(u, "charts.format.tabs", chartFormatLabels, state.draft.charts.format,
                     formatWidth, setFormat);
        else if (formatWidth > 0)
            combo(u, "charts.format", chartFormatLabels, state.draft.charts.format,
                  formatWidth, setFormat);
        actionButton(u, "charts.export", symbols::Mark::Export,
               visual.busy() && !visual.exportingReport ? "导出中…" : "导出图表", exportWidth,
               fileCommand(u, exportVisuals), true,
               visual.busy() || !insightResult() || selectedChartCount() == 0 || needsImportDecision());
        return;
    }
    if (state.page == Page::Data) {
        const std::string fallback =
            state.busy()
                ? (w >= 760 ? "已搜索候选 " + std::to_string(state.ticks) + " / " +
                                  state.draft.attempts + " · " + msa::fixed(state.elapsed, 1) + " 秒"
                            : std::to_string(state.ticks) + " 次 · " +
                                  msa::fixed(state.elapsed, 1) + " 秒")
            : !state.dataExportError.empty() ? "测量数据导出失败，请查看页面提示"
            : state.retainedResult() ? "保留上次成功结果，可复核或导出"
            : !state.message.empty() ? "操作失败，请查看页面提示"
            : state.validResult()    ? "模拟数据已生成，可复核或导出"
            : state.result && state.resultRevision != state.revision ? "研究设置已改动，重新生成后可导出"
            : native_ui::trim(state.draft.lsl).empty() && native_ui::trim(state.draft.usl).empty() &&
              state.draft.compliance == 0 ? "请填写规格限或载入示例"
                                          : "准备就绪";
        const bool jump = state.oneColumn && state.validResult();
        const bool sharedWidth = jump && narrow;
        const float generateWidth = sharedWidth ? cell : compact ? 112.f : 146.f;
        const float exportWidth = sharedWidth ? cell : compact ? 124.f : 158.f;
        const float importWidth = sharedWidth ? cell : compact ? 100.f : 124.f;
        const float jumpWidth = importWidth;
        const auto freeWidth = w - generateWidth - exportWidth - importWidth - 36 - (jump ? jumpWidth + 12 : 0);
        if (freeWidth >= 72)
            footerStatus(u, freeWidth, jump && freeWidth < 172 ? "可复核或导出" : fallback);
        if (jump)
            actionButton(u, "data.review", state.resultVisible ? symbols::Mark::Edit : symbols::Mark::Review,
                         state.resultVisible ? "返回输入" : "查看结果", jumpWidth, [&u] { toggleReview(u); });
        actionButton(u, "data.import", symbols::Mark::Import, "导入数据", importWidth, fileCommand(u, importInsightData), false,
               importUnavailable());
        actionButton(
            u, "generate",
            state.busy() ? symbols::Mark::Cancel
                         : state.validResult() ? symbols::Mark::Refresh : symbols::Mark::Play,
            state.status == Status::Cancelling ? "取消中…"
            : state.busy()                     ? "取消生成"
            : state.validResult()              ? "重新生成"
                                               : "生成数据",
            generateWidth,
            [cancelAction = state.busy()] {
                if (cancelAction)
                    state.requestCancel();
                else if (!state.busy())
                    state.start();
            },
            state.busy() || !state.validResult(), state.status == Status::Cancelling);
        actionButton(
            u, "export", symbols::Mark::Export, dataWrite.busy() ? "导出中…" : "导出数据", exportWidth,
            fileCommand(u, exportData), state.validResult(), !state.validResult() || dataWrite.busy());
    } else if (state.busy()) {
        footerStatus(u, w - 284, "生成中 · " + msa::fixed(state.elapsed, 1) + " 秒");
        button(u, "showtask", "返回数据", 140, [] { state.navigate(Page::Data); });
        button(
            u, "cancel", state.status == Status::Cancelling ? "取消中…" : "取消", 120,
            [] { state.requestCancel(); }, true, state.status == Status::Cancelling);
    } else if (state.page == Page::Options) {
        const float resetWidth = compact ? 96.f : 116.f, saveWidth = compact ? 110.f : 142.f;
        const float locationWidth = compact ? 96.f : 114.f, diffWidth = compact ? 96.f : 116.f;
        const auto room = w - resetWidth - saveWidth - locationWidth - diffWidth - 48;
        const auto stage = !state.loadedConfig ? "请重新载入配置" : saveJob.busy() ? "正在保存…"
            : !state.configDirty ? "配置已保存" : state.changes.scope + "未保存";
        if (room > 56) footerStatus(u, room, compact ? stage : stage + "  ·  Ctrl+S 保存");
        button(u, "config.location", "配置位置", locationWidth, openConfigLocation);
        button(u, "config.diff", state.showChanges ? "收起差异" : "查看差异", diffWidth, [] {
            state.showChanges = !state.showChanges;
            state.configOffset = 0;
        }, false, !state.loadedConfig);
        button(u, "defaults", state.undoDraft ? "撤销替换" : "恢复默认", resetWidth, [] {
            if (state.undoDraft) { state.restoreDraft(); return; }
            state.undoDraft = state.draft;
            state.draft = Draft{};
            state.changed();
            state.status = Status::Ready;
            state.message.clear();
            state.feedback("已恢复默认 · 尚未保存", "已恢复默认设置。点击「保存配置」可供下次启动使用。");
            state.configOffset = 0;
        }, false, saveJob.busy());
        actionButton(u, "saveconfig", symbols::Mark::Save, "保存配置", saveWidth, saveSettings, true,
               !state.configDirty || !state.loadedConfig || saveJob.busy());
    } else {
        footerStatus(u, w - 132, msa::window_title);
        button(u, "returntask", "返回数据", 120, [] { state.navigate(Page::Data); });
    }
}
