#pragma once
void studySummary(Ui &u, float w) {
    section(u, "summary", "", w, [&](float c) {
        const auto &draft = state.draft;
        const bool showSample = state.oneColumn || !showPendingReview();
        const bool narrow = c < 440.f;
        const float sampleWidth = narrow ? 90.f : 106.f;
        const float optionsWidth = narrow ? 98.f : 116.f;
        const float captionWidth = c - optionsWidth - 10.f - (showSample ? sampleWidth + 10.f : 0.f);
        const int readings = std::atoi(draft.operators.c_str()) * std::atoi(draft.replicates.c_str()) *
                             std::atoi(draft.parts.c_str());
        const std::string method = draft.analysisMethod ? "ANOVA" : "Xbar-R";
        u.row("study.summary")
            .width(c)
            .gap(10)
            .alignItems(eui::Align::CENTER)
            .content([&] {
                u.column("study.caption")
                    .width(captionWidth)
                    .gap(2)
                    .content([&] {
                        text(u, "study.label", "交叉量具 R&R　/　" + method +
                             (c >= 554 ? "　·　" + std::to_string(readings) + " 条读数" : ""),
                             captionWidth, 20, 12, accentInk);
                        text(u, "study.design",
                             state.draft.operators + " 人 × " + state.draft.replicates + " 次 × " +
                                 state.draft.parts + " 件",
                             captionWidth, 31, 19);
                    })
                    .build();
                if (showSample)
                    sampleButton(u, "study.sample", sampleWidth, false);
                button(
                    u, "study.options", narrow ? "研究选项" : "研究选项  →", optionsWidth,
                    [] {
                        state.navigate(Page::Options);
                        state.optionsTab = 0;
                        state.configOffset = 0;
                    },
                    false, false);
            })
            .build();
    });
}
void detailTable(Ui &u, const std::string &id, float w, const std::vector<std::string> &columns,
                 const std::vector<std::vector<std::string>> &rows, float availableHeight = 0) {
    auto theme = tokens();
    theme.metrics.typography.label = tableValueFont;
    theme.metrics.spacing.section = 7;
    theme.metrics.control.control = resultTableHeaderHeight;
    auto style = components::DataTableStyle(theme);
    style.header = eui::Color(tableHeader);
    style.row = eui::Color(surface);
    style.rowAlt = eui::Color(tableStripe);
    style.mutedText = eui::Color(muted);
    style.accent = style.mutedText;
    style.divider = eui::Color(line);
    style.radius = controlRadius;
    // All summary rows stay visible. The outer results pane owns wheel scrolling.
    constexpr float tableBorder = 2;
    const float minimumHeight = resultTableHeaderHeight + tableBorder + float(rows.size()) * 42;
    const float height = std::max(availableHeight, minimumHeight);
    const float bodyHeight = height - resultTableHeaderHeight - tableBorder;
    // Round down when supplying the height so multiplying it by the row count
    // cannot create a fractional overflow and a needless inner scrollbar.
    const float rowHeight = bodyHeight / std::max(1.f, float(rows.size()));
    components::dataTable(u, id)
        .size(w, height)
        .columns(columns)
        .rows(rows)
        .rowHeight(std::nextafter(rowHeight, 0.f))
        .sortable(false)
        .resizable(false)
        .theme(theme)
        .style(style)
        .transition(transition())
        .build();
    for (size_t column = 0; column < columns.size(); ++column) {
        if (auto *header = u.find(id + ".column." + std::to_string(column) + ".label")) {
            header->fontSize = tableLabelFont;
            if (column > 0)
                header->horizontalAlign = eui::HorizontalAlign::Right;
        }
        for (size_t row = 0; row < rows.size(); ++row)
            if (auto *cell =
                    u.find(id + ".body.slot." + std::to_string(row) + ".cell." + std::to_string(column))) {
                cell->wrap = true;
                if (column > 0)
                    cell->horizontalAlign = eui::HorizontalAlign::Right;
            }
    }
}
std::string componentName(const std::string &key) {
    if (key == "EV")
        return "重复性 EV";
    if (key == "AV")
        return "再现性 AV";
    if (key == "GRR")
        return "量具 R&R";
    if (key == "PV")
        return "部件间 PV";
    if (key == "TV")
        return "总变异 TV";
    return key == "Operator" ? "操作员" : "交互作用";
}
void results(Ui &u, float w, float visibleHeight, float contentHeight = 0) {
    const bool fixedPanel = contentHeight > 0;
    if (fixedPanel)
        studySummary(u, w);
    const bool hasResult = state.displayedResult();
    const std::string title = state.retainedResult() ? "复核结果 · 上次成功结果"
                              : !state.busy() ? "复核结果"
                              : state.status == Status::Cancelling ? "复核结果 · 正在取消"
                              : hasResult ? "复核结果 · 上次结果（更新中）"
                                          : "复核结果 · 正在生成";
    section(u, "results", title, w, [&](float c) {
        // Keep the same summary height and table throughout a task. A search
        // updates the local budget rail instead of replacing the entire panel.
        u.stack("result.summary")
            .size(c, resultSummaryHeight)
            .content([&] {
                u.rect("result.overview.bg")
                    .size(c, resultSummaryHeight)
                    .color("#F0F5FC")
                    .radius(10)
                    .build();
                u.row("result.overview")
                    .size(c, resultSummaryHeight)
                    .content([&] {
                        const std::array<const char *, 3> explanations{
                            "量具变异占比", "容差占比", "可区分类别数"};
                        const float width = c / 3;
                        for (int i : {2, 3, 4}) {
                            const auto id = "result.metric." + std::to_string(i);
                            const auto value = hasResult
                                ? native_ui::review_number(state.result->metrics[msa::metric_keys[i]],
                                                           i == 4 ? 0 : 2)
                                : std::string("—");
                            std::string label = metricNames[i];
                            const auto full = label + "  ·  " + explanations[i - 2];
                            if (measuredWidth(full, 16) <= width - 32)
                                label = full;
                            u.stack(id)
                                .size(width, resultSummaryHeight)
                                .content([&] {
                                    if (i != 2)
                                        u.rect(id + ".divider").position(0, 15)
                                            .size(1, resultSummaryHeight - 30).color("#D7E1F1").build();
                                    u.column(id + ".content")
                                        .width(width)
                                        .padding(16, 8)
                                        .gap(2)
                                        .content([&] {
                                            u.text(id + ".label").size(width - 32, 20)
                                                .text(label).accessibleName(full).fontSize(16)
                                                .verticalAlign(eui::VerticalAlign::Center)
                                                .color(muted).build();
                                            const float size =
                                                measuredWidth(value, 31.f) > width - 32 ? 22.f : 31.f;
                                            u.text(id + ".value")
                                                .size(width - 32, 34)
                                                .text(labelThatFits(value, width - 32, size))
                                                .accessibleName(value)
                                                .fontSize(size)
                                                .color(!hasResult ? "#8193AC" : i == 2 ? accentInk : ink)
                                                .verticalAlign(eui::VerticalAlign::Center)
                                                .clip()
                                                .build();
                                        }).build();
                                }).build();
                        }
                    }).build();
                u.stack("result.budget")
                    .position(0, resultSummaryHeight - 3)
                    .size(c, 3)
                    .opacity(state.busy() ? 1.0f : 0.0f)
                    .content([&] {
                        // This shows the consumed candidate budget, not completion probability.
                        const float budget =
                            std::max(1.0f, float(std::atof(state.draft.attempts.c_str())));
                        components::progress(u, "searchbudget")
                            .size(c, 3)
                            .value(state.ticks / budget)
                            .theme(tokens())
                            .transition(transition())
                            .build();
                    })
                    .build();
            })
            .build();
        tabs(
            u, "resulttabs",
            state.draft.analysisMethod
                ? std::vector<std::string>{"指标复核", "数据预览", "ANOVA 详情"}
                : std::vector<std::string>{"指标复核", "数据预览", "分析详情"},
            state.resultTab, c,
            [](int i) {
                state.resultTab = i;
                state.resultOffset = 0;
                menu.id.clear();
            },
            resultTabHeight);
        const auto columns = hasResult && state.resultTab == 1
                                 ? previewColumns(*state.result, c, fixedPanel)
                                 : PreviewColumns{};
        const bool paginated = columns.pages > 1;
        const float tableHeight =
            contentHeight - (fixedPanel && paginated ? previewPaginationHeight + resultGap : 0.f);
        const auto resultTab = [&](Ui &u, float c) {
            if (showPendingReview()) {
                const float preferred = fixedPanel ? tableHeight : c >= 600 ? 240.f : 295.f;
                pendingReview(u, c, std::min(preferred, std::max(180.f, visibleHeight)));
            } else if (state.resultTab == 0)
                review(u, c, tableHeight);
            else if (state.resultTab == 1)
                preview(u, c, columns, tableHeight);
            else {
                const auto &metrics = state.result->metrics;
                {
                    const auto &study = metrics.at("study");
                    std::vector<std::vector<std::string>> rows;
                    for (const auto *key : {"EV", "AV", "GRR", "PV", "TV"}) {
                        const auto &row = study["components"][key];
                        rows.push_back({componentName(key),
                                        native_ui::review_number(row["sd"], 6),
                                        native_ui::review_number(row["study_variation_pct"], 2),
                                        row["process_pct"].is_null()
                                            ? "—"
                                            : native_ui::review_number(row["process_pct"], 2)});
                    }
                    const bool hasMoreDetails = metrics.contains("misclassification") ||
                                                metrics.contains("confidence") ||
                                                metrics.contains("anova");
                    detailTable(u, "study.table", c,
                                {"变异来源", "标准差 SD", "研究变异 %", "过程 %"}, rows,
                                hasMoreDetails ? 0.f : tableHeight);
                }
                if (metrics.contains("misclassification")) {
                    const auto &probability = metrics["misclassification"];
                    text(u, "misclassification.title", "误分类概率（正态模型）", c, 30, 14);
                    const std::array<const char *, 4> keys{"bad_accepted", "good_rejected",
                                                           "accept_given_bad",
                                                           "reject_given_good"};
                    const std::array<const char *, 4> labels{"不合格且被接受", "合格且被拒绝",
                                                             "不合格品被接受（条件）",
                                                             "合格品被拒绝（条件）"};
                    for (std::size_t i = 0; i < keys.size(); ++i) {
                        const auto &value = probability[keys[i]];
                        text(u, std::string("misclassification.") + keys[i],
                             std::string(labels[i]) + "：" +
                                 (value.is_null()
                                      ? "不可计算"
                                      : msa::display::probability(value)),
                             c, 28, 13);
                    }
                }
                if (metrics.contains("confidence")) {
                    const auto &ci = metrics["confidence"];
                    text(u, "confidence.title",
                         "标准差置信限（" + native_ui::review_number(ci["level"], 2) + "% · " +
                             (ci["method"] == "Satterthwaite_variance_components"
                                  ? "Satterthwaite"
                                  : "MLS") +
                             "）",
                         c, 30, 14);
                    const auto limit = [](const msa::Json &v) {
                        return v.is_null() ? std::string("—") : native_ui::review_number(v, 6);
                    };
                    std::vector<std::vector<std::string>> rows;
                    for (const auto *key : {"EV", "AV", "GRR", "PV", "TV"}) {
                        const auto &bounds = ci["stddev"][key];
                        rows.push_back({componentName(key), limit(bounds["lower"]),
                                        limit(bounds["upper"])});
                    }
                    detailTable(u, "confidence.table", c, {"变异来源", "置信下限", "置信上限"},
                                rows);
                }
                if (metrics.contains("anova")) {
                    const auto &a = state.result->metrics["anova"];
                    text(u, "anova.model",
                         a["interaction_included"].get<bool>()
                             ? "最终模型保留部件 × 操作员交互项"
                             : "最终模型将交互项并入重复性误差",
                         c, 30, 14);
                    const auto levels = msa::charts::interaction_labels(a);
                    paragraph(u, "anova.p", "完整模型交互项 P = " + levels.p + "    ·    α = " +
                                                levels.alpha,
                              c, muted, 17.5f);
                    std::vector<std::vector<std::string>> anovaRows;
                    for (const auto &row : a["table"]) {
                        const auto source = row["source"].get<std::string>();
                        std::vector<std::string> cells{
                            source == "Part"            ? "部件"
                            : source == "Operator"      ? "操作员"
                            : source == "Part*Operator" ? "部件 × 操作员"
                            : source == "Repeatability" ? "重复性误差"
                            : source == "Total"         ? "合计"
                                                        : source,
                            row["df"].dump()};
                        for (const auto *key : {"ss", "ms", "f"})
                            cells.push_back(msa::comparison_number(row[key]));
                        cells.push_back(source == "Part*Operator" ? levels.p
                                                                 : msa::comparison_number(row["p"]));
                        anovaRows.push_back(std::move(cells));
                    }
                    const float pWidth = 24 + 10.5f * float(levels.p.size());
                    if (c >= std::max(900.f, 6 * pWidth))
                        detailTable(
                            u, "anova.table", c,
                            {"变异来源", "自由度 DF", "平方和 SS", "均方 MS", "F 值", "P 值"},
                            anovaRows);
                    else {
                        // 窄面板按来源分组，数值不压缩、不省略有效位。
                        for (size_t i = 0; i < anovaRows.size(); ++i) {
                            const auto id = "anova.row" + std::to_string(i);
                            const auto &cells = anovaRows[i];
                            u.column(id)
                                .width(c)
                                .gap(6)
                                .padding(0, 6)
                                .content([&] {
                                    text(u, id + ".source", cells[0] + " · DF = " + cells[1], c,
                                         24, 14);
                                    const std::array<const char *, 4> names{
                                        "平方和 SS", "均方 MS", "F 值", "P 值"};
                                    for (int pair = 0; pair < 2; ++pair)
                                        u.row(id + ".pair" + std::to_string(pair))
                                            .width(c)
                                            .gap(12)
                                            .content([&] {
                                                for (int j = pair * 2; j < pair * 2 + 2; ++j)
                                                    u.text(id + ".value" + std::to_string(j))
                                                        .width((c - 12) / 2)
                                                        .text(std::string(names[j]) + "  " +
                                                              cells[j + 2])
                                                        .fontSize(16)
                                                        .color(muted)
                                                        .wrap()
                                                        .maxWidth((c - 12) / 2)
                                                        .build();
                                            })
                                            .build();
                                    u.rect(id + ".line").size(c, 1).color(line).build();
                                })
                                .build();
                        }
                    }
                    text(u, "anova.components", "方差分量", c, 30, 14);
                    std::vector<std::vector<std::string>> rows;
                    for (const auto *key :
                         {"EV", "Operator", "OperatorPart", "AV", "GRR", "PV", "TV"}) {
                        rows.push_back(
                            {componentName(key),
                             native_ui::review_number(a["variance_components"][key], 6),
                             native_ui::review_number(a["stddev"][key], 6),
                             native_ui::review_number(a["contribution_pct"][key], 2)});
                    }
                    detailTable(u, "anova.components.table", c,
                                {"变异来源", "方差分量", "标准差 SD", "%贡献"}, rows);
                }
                if (!state.result->search_diagnostics.empty()) {
                    text(u, "search.summary.title", "生成搜索记录", c, 28, 14);
                    const auto &diagnostics = state.result->search_diagnostics;
                    {
                        const auto &settings = state.result->config.at("generation");
                        const auto *method = msa::find_part_sampling(
                            settings.at("part_sampling").get_ref<const std::string &>());
                        std::ostringstream summary;
                        summary.imbue(std::locale::classic());
                        if (method)
                            summary << "部件取样：" << method->label << "。";
                        summary << "实际部件均值跨度 " << std::setprecision(8)
                                << diagnostics.at("part_mean_span").get<double>();
                        const auto &pct = diagnostics.at("part_mean_span_pct");
                        if (native_ui::finite_metric(pct))
                            summary << "，占规格宽度的 " << native_ui::review_number(pct, 2) << "%";
                        paragraph(u, "search.sampling", summary.str() + "。", c, ink, 17.5f);
                    }
                    u.text("search.summary")
                        .width(c)
                        .text(searchSummary(diagnostics))
                        .fontSize(16)
                        .lineHeight(24)
                        .wrap()
                        .maxWidth(c)
                        .color(muted)
                        .build();
                }
            }
        };
        u.column("result.content")
            .width(c)
            .content([&] {
                if (!fixedPanel) {
                    resultTab(u, c);
                    return;
                }
                // Keep all table edges aligned. The scroll rail fits in the card's right inset.
                constexpr float scrollWidth = 6, scrollGap = 4;
                components::scrollView(u, "result.scroll")
                    .size(c + scrollWidth + scrollGap, tableHeight)
                    .contentKey(formMeasureKey(c, tableHeight))
                    .offset(state.resultOffset)
                    .theme(tokens())
                    .scrollbarWidth(scrollWidth)
                    .scrollbarGap(scrollGap)
                    .reserveScrollbar()
                    .onChange([](float offset) { state.resultOffset = offset; })
                    .content([&](Ui &v, float width, float) { resultTab(v, width); })
                    .build();
            })
            .build();
        if (paginated) {
            u.row("preview.pagination")
                .size(c, previewPaginationHeight)
                .gap(8)
                .justifyContent(eui::Align::END)
                .content([&] {
                    button(
                        u, "prevcols", "上一组", 88,
                        [] {
                            if (state.previewPage > 0)
                                --state.previewPage;
                        },
                        false, state.previewPage == 0, previewPaginationHeight);
                    button(
                        u, "nextcols", "下一组", 88,
                        [lastPage = columns.pages - 1] {
                            if (state.previewPage < lastPage)
                                ++state.previewPage;
                        },
                        false, state.previewPage == columns.pages - 1, previewPaginationHeight);
                })
                .build();
        }
    });
}
