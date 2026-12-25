#pragma once
void compactField(Ui &u, const std::string &id, const std::string &label, std::string &value,
                  float w, const std::string &hint = "") {
    u.column(id + ".field")
        .width(w)
        .gap(labelGap)
        .content([&] {
            fieldLabel(u, id + ".label", label, w);
            input(u, id, value, w, hint, false, label);
        })
        .build();
}
void inputs(Ui &u, float w) {
    section(u, "rules", "生成设置", w, [&](float c) {
        const float limitWidth = (c - 12) / 2;
        field(u, "center", "数据中心", state.draft.center, c, "留空时自动确定");
        u.row("limits")
            .width(c)
            .gap(12)
            .content([&] {
                field(u, "lsl", "规格下限 LSL", state.draft.lsl, limitWidth, "同测量单位");
                field(u, "usl", "规格上限 USL", state.draft.usl, limitWidth, "同测量单位");
            })
            .build();
        text(u, "spechelp",
             state.draft.compliance == 0 ? "规格内生成需要至少填写一侧规格限。"
                                         : "当前允许测量值超出规格限。",
             c, 20, 12, muted);
    });
    section(u, "targets", "指标约束", w, [&](float c) {
        u.column("constraintrows")
            .width(c)
            .gap(2)
            .content([&] {
                for (int i = 0; i < 5; ++i) {
                    auto &t = state.draft.targets[i];
                    const std::string id = "target" + std::to_string(i);
                    constexpr float labelWidth = 98, modeWidth = 108, gap = 10;
                    const float valueWidth = c - labelWidth - modeWidth - 2 * gap;
                    u.row(id + ".row")
                        .size(c, labelHeight + labelGap + controlHeight)
                        .gap(gap)
                        .alignItems(eui::Align::END)
                        .content([&] {
                            text(u, id + ".name", metricNames[i], labelWidth, controlHeight, 13);
                            combo(u, id + ".mode", modes, t.mode, modeWidth, [i](int mode) {
                                if (state.busy() || state.draft.targets[i].mode == mode)
                                    return;
                                state.draft.targets[i].mode = mode;
                                state.changed();
                            });
                            if (t.mode) {
                                const bool two = t.mode == 1 || t.mode == 2;
                                const float f = two ? (valueWidth - 8) / 2 : valueWidth;
                                u.row(id + ".values")
                                    .width(valueWidth)
                                    .gap(8)
                                    .content([&] {
                                        const std::string unit = i == 4 ? "" : " %";
                                        compactField(u, id + ".first",
                                                     (t.mode == 1   ? "目标值"
                                                      : t.mode == 2 ? "下限"
                                                                    : "阈值") +
                                                         unit,
                                                     t.first, f);
                                        if (two)
                                            compactField(
                                                u, id + ".second",
                                                t.mode == 1
                                                    ? (i == 4 ? "误差 / 整数" : "误差 / 百分点")
                                                    : ("上限" + unit),
                                                t.mode == 1 ? t.tolerance : t.upper, f,
                                                t.mode == 1 ? (i == 4 ? state.draft.ndcError
                                                                      : state.draft.percentError)
                                                            : "");
                                    })
                                    .build();
                            } else
                                text(u, id + ".unconstrained", "—", valueWidth, 40, 13, muted);
                        })
                        .build();
                    if (i < 4)
                        u.rect(id + ".divider").size(c, 1).color(line).build();
                }
            })
            .build();
    });
}
std::string condition(int i) {
    const auto &t = state.draft.targets[i];
    if (!t.mode)
        return "不约束";
    auto display = [&](const std::string &value) {
        try {
            return msa::display::boundary(msa::parse_number(native_ui::trim(value)), i == 4 ? 0 : 2);
        } catch (const std::exception &) {
            return std::string("—");
        }
    };
    const std::string first = display(t.first);
    if (t.mode == 1)
        return first + " ± " +
               display(native_ui::trim(t.tolerance).empty()
                           ? (i == 4 ? state.draft.ndcError : state.draft.percentError)
                           : t.tolerance);
    if (t.mode == 2)
        return first + " ～ " + display(t.upper);
    return std::string(t.mode == 3 ? "≤ " : "≥ ") + first;
}
std::string boundText(double v, int dp) { return msa::display::boundary(v, dp); }
// A configured target is already useful information on the metrics tab.
bool showPendingReview() {
    return !state.displayedResult() &&
           (state.resultTab != 0 || std::none_of(state.draft.targets.begin(), state.draft.targets.end(),
                                                 [](const auto &target) { return target.mode != 0; }));
}
void sampleButton(Ui &u, const std::string &id, float width, bool primary) {
    button(u, id, state.undoDraft ? "撤销替换" : "载入示例", width,
           fileCommand(u, [] {
               if (state.undoDraft) state.restoreDraft();
               else state.sample();
           }, "review.sample.command"), primary && !state.undoDraft, state.busy());
}
void pendingReview(Ui &u, float w, float height) {
    // A measuring instrument indicates purpose without suggesting synthetic results.
    static const std::string gauge = R"svg(
<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 128 128">
  <circle cx="64" cy="64" r="57" fill="#F0F5FF"/>
  <g fill="none" stroke-linecap="round" stroke-linejoin="round">
    <path d="M10 85h108M23 28h14m-7-7v14M104 84v13m-6-6h12" stroke="#A3BCEF" stroke-width="2"/>
    <path d="M40 34v60M88 34v60M40 93h48m-43-4-5 4 5 4m38-8 5 4-5 4" stroke="#7795D8" stroke-width="1.8"/>
    <rect x="17" y="42" width="94" height="16" rx="3" fill="#FFFFFF" stroke="#315BD7" stroke-width="2.6"/>
    <path d="M46 43v7m7-7v4m7-4v7m7-7v4m7-4v7M99 43v5" stroke="#315BD7" stroke-width="2"/>
    <path d="M27 38h13v42l-8-6-5-16Z" fill="#315BD7" stroke="#315BD7" stroke-width="2"/>
    <path d="M88 40h-8v20h8v20l7-7 5-15V40Z" fill="#315BD7" stroke="#315BD7" stroke-width="2"/>
    <rect x="77" y="37" width="26" height="24" rx="4" fill="#FFFFFF" stroke="#315BD7" stroke-width="2.8"/>
    <path d="M86 44v10m7-10v10" stroke="#8AA6E6" stroke-width="2.6"/>
    <rect x="47" y="64" width="34" height="16" rx="4" fill="#C1F2E7" stroke="#0E9485" stroke-width="2.4"/>
    <path d="M57 71h14" stroke="#0E9485" stroke-width="2"/>
  </g>
</svg>)svg";
    if (state.busy()) {
        pendingGeneration(u, "review.pending", w, height, gauge, "完成后将显示测量数据、复核指标和分析详情。");
        return;
    }
    const bool missing = native_ui::trim(state.draft.lsl).empty() &&
                         native_ui::trim(state.draft.usl).empty() && state.draft.compliance == 0;
    const char *title = state.result ? "研究设置已改动，请重新生成"
                        : missing ? "从一组测量数据开始"
                        : state.resultTab == 1 ? "生成后可在这里预览数据"
                        : state.resultTab == 2 ? "生成后可在这里查看分析详情"
                                               : "生成后可在这里复核指标";
    const char *hint = missing && !state.undoDraft ? "填写规格限，或点击「载入示例」后生成数据。"
                       : missing ? "填写规格限后生成数据，或导入已有测量数据。"
                       : state.resultTab == 1 ? "点击「生成数据」，按操作员、轮次和部件查看测量值。"
                       : state.resultTab == 2 ? "点击「生成数据」，查看所选分析方法的统计结果。"
                                              : "点击「生成数据」。如需限定指标，可先设置目标或区间。";
    emptyState(u, "review.pending", w, height, gauge, title, hint, [&] {
        sampleButton(u, "review.pending.sample", 114, true);
        importDataButton(u, "review.pending.import", 144);
    });
}
void review(Ui &u, float w, float tableHeight = 0) {
    const bool hasResult = state.displayedResult();
    Json draftConfig;
    if (!hasResult) {
        try {
            draftConfig = native_ui::to_config(state.draft, native_ui::ConfigUse::Generation);
        } catch (const std::invalid_argument &) {
            // The draft can be incomplete while a field is being edited.
        }
    }
    const auto &cfg = hasResult ? state.result->config : draftConfig;
    const Json empty;
    const auto &m = hasResult ? state.result->metrics : empty;
    const Json status = hasResult ? msa::checks(m, cfg) : Json::object();
    bool detail = tableHeight > 0 || w >= 600;
    const float rowHeight =
        tableHeight > 0 ? (tableHeight - resultTableHeaderHeight) / metricNames.size() : 40.f;
    constexpr std::array<float, 6> ratios{.15f, .21f, .21f, .14f, .12f, .17f};
    constexpr auto left = eui::HorizontalAlign::Left;
    constexpr auto right = eui::HorizontalAlign::Right;
    constexpr auto center = eui::HorizontalAlign::Center;
    auto verdictChip = [&](const std::string &id, const std::string &verdict, float width) {
        const bool ok = verdict == "满足" || verdict == "满足生成约束", neutral = verdict == "未约束";
        badge(u, id, verdict, width,
              ok        ? green
              : neutral ? muted
                        : levelColor(Level::Error),
              ok        ? greenWash
              : neutral ? surfaceDisabled
                        : levelSurface(Level::Error));
    };
    auto row = [&](std::string id, std::array<std::string, 6> cells, bool header) {
        const float height = header ? resultTableHeaderHeight : rowHeight;
        u.stack(id + ".wrap")
            .size(w, height)
            .content([&] {
                u.rect(id + ".bg")
                    .size(w, height)
                    .color(header ? tableHeader : (id.back() % 2 ? tableStripe : surface))
                    .radius(header ? controlRadius : 0.f)
                    .build();
                u.row(id)
                    .size(w, height)
                    .padding(8)
                    .alignItems(eui::Align::CENTER)
                    .content([&] {
                        for (int j = 0; j < 6; ++j) {
                            const float width = (w - 16) * ratios[j];
                            if (j == 5 && !header && cells[j] != "—") {
                                u.row(id + ".verdict.cell")
                                    .size(width, 28)
                                    .justifyContent(eui::Align::CENTER)
                                    .content([&] {
                                        verdictChip(id + ".verdict", cells[j], std::min(width - 14, 84.f));
                                    })
                                    .build();
                            } else {
                                u.text(id + "c" + std::to_string(j))
                                    .size(width - 8, 26)
                                    .margin(0, 0, 8, 0)
                                    .text(cells[j])
                                    .fontSize(header ? tableLabelFont : tableValueFont)
                                    .color(header || j == 5 ? muted
                                           : j == 3         ? accentInk
                                                            : ink)
                                    .horizontalAlign(j == 5   ? center
                                                     : j >= 3 ? right
                                                              : left)
                                    .verticalAlign(eui::VerticalAlign::Center)
                                    .clip()
                                    .build();
                            }
                        }
                    })
                    .build();
            })
            .build();
    };
    using ReviewRow = std::array<std::string, 6>;
    const ReviewRow header{"指标", "目标条件", "接受范围", "实际值", "偏差", "生成约束"};
    std::array<ReviewRow, 5> rows{};
    const auto fits = [&](const ReviewRow &cells, float fontSize) {
        for (std::size_t j = 0; j < cells.size(); ++j) {
            const float available = (w - 16) * ratios[j] - (j == 5 ? 14.f : 8.f);
            if (measuredWidth(cells[j], fontSize) > available) return false;
        }
        return true;
    };
    detail = detail && fits(header, tableLabelFont);
    for (int i = 0; i < 5; ++i) {
        auto key = msa::metric_keys[i];
        auto b = cfg.is_null() ? msa::Bounds{} : msa::acceptance(cfg, key);
        const Json v = hasResult ? m[key] : Json(nullptr);
        const Json t = cfg.is_null() ? Json(nullptr) : cfg["targets"][key];
        const int dp = i == 4 ? 0 : 2;
        std::string range = b ? boundText(b->first, dp) + "～" + boundText(b->second, dp) : "—",
                    delta = "—";
        if (native_ui::finite_metric(v) && !t.is_null() &&
            (t["mode"] == "target" || t["mode"] == "between")) {
            double preferred = t["mode"] == "target"
                                   ? t["value"].get<double>()
                                   : (t["min"].get<double>() + t["max"].get<double>()) / 2;
            delta = native_ui::review_number(v.get<double>() - preferred, dp);
            if (delta == "-0.00")
                delta = "0.00";
        }
        std::string verdict = !hasResult                                     ? "—"
                              : !v.is_null() && !native_ui::finite_metric(v) ? "数值异常"
                              : status[key].is_null()                        ? "未约束"
                              : v.is_null()                                  ? "不可计算"
                              : status[key] == true                          ? "满足"
                                                                             : "不满足";
        auto actual = !hasResult ? std::string("—") : native_ui::review_number(v, dp);
        auto &cells = rows.at(i);
        cells = {metricNames[i], condition(i), range, actual, delta, verdict};
        detail = detail && fits(cells, tableValueFont);
    }
    if (detail) row("reviewheader", header, true);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto &cells = rows[i];
        if (detail) {
            row("review" + std::to_string(i), cells, false);
        } else {
            // Keep exact bounds available when either endpoint exceeds its column.
            const auto &actual = cells[3], &verdict = cells[5];
            const auto id = "compact" + std::to_string(i);
            u.stack(id)
                .width(w)
                .content([&] {
                    u.rect(id + ".bg")
                        .width(eui::SizeValue::fill())
                        .height(eui::SizeValue::fill())
                        .ignoreLayout()
                        .color(i % 2 == 0 ? surfaceSoft : surface)
                        .radius(controlRadius)
                        .build();
                    u.column(id + ".content")
                        .width(w)
                        .padding(12, 6)
                        .gap(3)
                        .content([&] {
                            u.row(id + ".headline")
                                .size(w - 24, 28)
                                .gap(10)
                                .alignItems(eui::Align::CENTER)
                                .content([&] {
                                    text(u, "metric" + std::to_string(i), metricNames[i], 104, 28, 14);
                                    const auto label = "实际值  " + actual;
                                    const float a = w - 260;
                                    u.text(id + ".actual").size(a, 28).text(label)
                                        .fontSize(measuredWidth(label, 18) <= a ? 18.f : 15.f)
                                        .verticalAlign(eui::VerticalAlign::Center)
                                        .color(hasResult ? accentInk : muted).build();
                                    if (hasResult)
                                        verdictChip(id + ".verdict", verdict == "满足" ? "满足生成约束" : verdict, 112);
                                })
                                .build();
                            u.text("condition" + std::to_string(i))
                                .width(w - 24)
                                .text("目标 " + cells[1] + "  ·  范围 " + cells[2] + "  ·  偏差 " +
                                      cells[4])
                                .wrap()
                                .maxWidth(w - 24)
                                .fontSize(16)
                                .color(muted)
                                .build();
                        })
                        .build();
                })
                .build();
        }
    }
}
