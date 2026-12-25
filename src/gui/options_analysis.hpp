#pragma once
void evaluationSettings(Ui &u, float w) {
    section(u, "analysis.evaluation", "评价口径", w, [&](float c) {
        u.row("analysis.evaluation.values")
            .width(c)
            .gap(12)
            .content([&] {
                field(u, "multiplier", "研究变异倍数 k", state.draft.multiplier, (c - 12) / 2,
                      "默认 " + msa::default_config().at("analysis").at("study_multiplier").dump());
                field(u, "analysis.tolerance", "分析容差", state.draft.analysisTolerance,
                      (c - 12) / 2, "可选，用于 P/T");
            })
            .build();
        paragraph(u, "analysis.tolerance.note",
                  "研究变异 = k × 标准差。分析容差与测量值同单位，优先用于 P/T。留空时按双侧规格宽度或参考均值到单侧规格限距离的两倍计算。",
                  c, muted, labelFont);
    });
}
void processSettings(Ui &u, float w) {
    section(u, "analysis.process", "历史过程参考", w, [&](float c) {
        const float f = (c - 12) / 2;
        u.row("analysis.historical.values")
            .width(c)
            .gap(12)
            .content([&] {
                field(u, "analysis.historical.sd", "历史标准差（1σ）", state.draft.historicalSd,
                      f, "选填，须大于 0");
                field(u, "analysis.historical.mean", "历史均值", state.draft.historicalMean, f,
                      "默认测量均值");
            })
            .build();
        optionField(u, "analysis.process.field", "analysis.process.label", "过程变异估计来源", c,
                    [&] {
            combo(u, "analysis.process.source", {"优先使用历史标准差", "按本次研究估计"},
                  state.draft.processVariation, c, [](int i) {
                      if (state.busy() || state.draft.processVariation == i)
                          return;
                      state.draft.processVariation = i;
                      state.changed();
                  });
        });
        paragraph(u, "analysis.process.note",
                  state.draft.processVariation == 0
                      ? "历史标准差不小于 GRR 时用作 TV，否则按研究估计。误分类概率另按历史标准差与 GRR 的关系估计部件波动。"
                      : "TV 按本次研究估计。误分类仍会使用有效的历史标准差和均值，单侧规格也使用参考均值。",
                  c, muted, labelFont);
    });
}
void statisticsSettings(Ui &u, float w) {
    section(u, "analysis.statistics", "统计推断", w, [&](float c) {
        const bool anova = state.draft.analysisMethod == 1;
        const bool hasSpec =
            !native_ui::trim(state.draft.lsl).empty() || !native_ui::trim(state.draft.usl).empty();
        const float f = (c - 12) / 2;
        u.row("analysis.statistics.switches")
            .width(c)
            .gap(12)
            .content([&] {
                u.column("analysis.misclassification.control")
                    .width(f)
                    .disabled(!anova || !hasSpec)
                    .content([&] {
                        toggle(
                            u, "analysis.misclassification", "计算误分类概率",
                            state.draft.misclassification, f,
                            [](bool enabled) {
                                if (state.busy() || state.draft.analysisMethod != 1 ||
                                    (native_ui::trim(state.draft.lsl).empty() &&
                                     native_ui::trim(state.draft.usl).empty()) ||
                                    state.draft.misclassification == enabled)
                                    return;
                                state.draft.misclassification = enabled;
                                state.changed();
                            },
                            !anova || !hasSpec);
                    })
                    .build();
                u.column("analysis.confidence.control")
                    .width(f)
                    .disabled(!anova)
                    .content([&] {
                        toggle(
                            u, "analysis.confidence", "计算置信区间", state.draft.confidenceEnabled,
                            f, [](bool enabled) {
                                if (state.busy() || state.draft.analysisMethod != 1 ||
                                    state.draft.confidenceEnabled == enabled)
                                    return;
                                state.draft.confidenceEnabled = enabled;
                                state.changed();
                            },
                            !anova);
                    })
                    .build();
            })
            .build();
        if (!anova)
            paragraph(u, "statistics.note", "切换到 ANOVA 后可设置误分类概率和置信区间。", c,
                      muted, labelFont);
        else
            u.row("analysis.statistics.hints")
                .width(c)
                .gap(12)
                .content([&] {
                    paragraph(u, "statistics.note",
                              hasSpec ? "估计判定与实际合格状态不一致的概率。"
                                      : "在「数据」页填写规格限后可用。",
                              f, muted, labelFont);
                    paragraph(u, "analysis.confidence.note", "可设置估计方法、置信水平和置信限类型。",
                              f, muted, labelFont);
                })
                .build();
        if (!state.draft.confidenceEnabled)
            return;
        // Keep the two columns wide enough for the full method name at every card width.
        u.column("analysis.confidence.options")
            .width(c)
            .gap(12)
            .disabled(!anova)
            .opacity(anova ? 1.f : .82f)
            .content([&] {
                u.row("analysis.confidence.values")
                    .width(c)
                    .gap(12)
                    .content([&] {
                        optionField(u, "analysis.confidence.method.field",
                                    "analysis.confidence.method.label", "置信区间估计方法", f, [&] {
                            combo(u, "analysis.confidence.method",
                                  {"MLS（Minitab）", "Satterthwaite（JMP）"},
                                  state.draft.confidenceMethod, f, [](int i) {
                                      if (state.busy() || state.draft.analysisMethod != 1 ||
                                          !state.draft.confidenceEnabled ||
                                          state.draft.confidenceMethod == i)
                                          return;
                                      state.draft.confidenceMethod = i;
                                      state.changed();
                                  });
                        });
                        field(u, "analysis.confidence.level", "置信水平（%）",
                              state.draft.confidenceLevel, f, "0.01～99.99");
                    })
                    .build();
                optionField(u, "analysis.confidence.bound.field", "analysis.confidence.bound.label",
                            "置信限类型", c, [&] {
                    segments(u, "analysis.confidence.bound", {"双侧区间", "单侧下限", "单侧上限"},
                             state.draft.confidenceBound, c, [](int i) {
                                 if (state.busy() || state.draft.analysisMethod != 1 ||
                                     !state.draft.confidenceEnabled ||
                                     state.draft.confidenceBound == i)
                                     return;
                                 state.draft.confidenceBound = i;
                                 state.changed();
                             });
                });
            })
            .build();
    });
}
void runOrderChoice(Ui &u, const std::string &id, const std::string &label, bool value, bool radio,
                    bool disabled, float w, std::function<void(bool)> change) {
    u.column(id + ".control")
        .width(w)
        .disabled(disabled)
        .content([&] {
            if (!radio) {
                checkOption(u, id, label, value, w, change, disabled);
                return;
            }
            auto style = components::RadioStyle(tokens());
            if (disabled) {
                style.text = eui::Color(inkDisabled);
                style.selected = eui::Color("#A7B7D9");
                style.outerHover = style.outer;
                style.rowHover = style.rowPressed = eui::Color("#00000000");
            }
            const auto select = [disabled, change](bool next) {
                if (!disabled)
                    change(next);
            };
            components::radio(u, id)
                .size(w, controlHeight)
                .group("runorder.modes")
                .disabled(disabled)
                .selected(value)
                .text(label)
                .fontSize(controlFont)
                .dotSize(18)
                .theme(tokens())
                .style(style)
                .transition(transition())
                .onChange(select)
                .build();
            keyboard(u, id + ".hit", [select, disabled](const eui::KeyEvent &key) {
                if (disabled || !activate(key))
                    return false;
                select(true);
                return true;
            });
            if (auto *hit = u.find(id + ".hit")) {
                hit->disabled = disabled;
                hit->focusable = !disabled;
            }
            if (auto *mark = u.find(id + ".inner")) {
                // Keep the dot anchored to the ring when the form reflows or scrolls.
                constexpr float diameter = 9;
                const auto *ring = u.find(id + ".outer");
                mark->x = ring->x + (ring->width.value - diameter) / 2;
                mark->y = ring->y + (ring->height.value - diameter) / 2;
                mark->width = mark->height = eui::SizeValue::fixed(diameter);
                mark->radius = diameter / 2;
                mark->transition = transition();
                mark->transition.properties = eui::AnimProperty::Opacity;
                mark->explicitFrameAnimation = false;
            }
        })
        .build();
}
void searchSettings(Ui &u, float w, float progress = state.searchBudgetProgress()) {
    section(u, "advanced", "约束与搜索", w, [&](float c) {
        const float f = (c - 12) / 2;
        u.row("target.defaults")
            .width(c)
            .gap(12)
            .content([&] {
                field(u, "percenterror", "百分比误差（百分点）", state.draft.percentError, f);
                field(u, "ndcerror", "ndc 允许误差", state.draft.ndcError, f);
            })
            .build();
        paragraph(u, "target.defaults.note",
                  "目标值未单独填写误差时，使用这里的默认值。ndc 的允许误差须为整数。",
                  c, muted, labelFont);
        u.rect("advanced.divider").size(c, 1).color(line).build();
        u.column("advanced.budget")
            .width(c)
            .content([&] {
                u.row("advanced.header")
                    .width(c)
                    .gap(12)
                    .alignItems(eui::Align::CENTER)
                    .content([&] {
                        button(u, "advancedtoggle",
                               state.advanced ? "收起搜索预算  ▴" : "展开搜索预算  ▾", 156,
                               [] { state.toggleSearchBudget(); }, false, state.busy());
                        u.find("advancedtoggle.bg")->accessibleExpanded = state.advanced;
                        const auto summary = "候选 " + state.draft.attempts + " 组  ·  限时 " +
                                             state.draft.timeout + " 秒";
                        u.text("advanced.note")
                            .size(c - 168, controlHeight)
                            .text(labelThatFits(summary, c - 168, labelFont))
                            .fontSize(labelFont)
                            .color(muted)
                            .verticalAlign(eui::VerticalAlign::Center)
                            .build();
                    })
                    .build();
                if (!state.advanced && progress == 0.f)
                    return;
                // Include the spacing in the clip so that neither endpoint jumps.
                constexpr float gap = 12.f;
                const float expanded = progress * progress * (3.f - 2.f * progress);
                auto panel = u.column("advanced.reveal")
                                 .size(c, (gap + fieldHeight) * expanded)
                                 .clip()
                                 .disabled(!state.advanced || progress < 1.f);
                if (progress != (state.advanced ? 1.f : 0.f))
                    panel.onFrame([](float) {});
                panel.content([&] {
                    u.row("advancedrow")
                        .width(c)
                        .margin(0, gap, 0, 0)
                        .gap(12)
                        .content([&] {
                            field(u, "attempts", "候选数据集上限", state.draft.attempts, f,
                                  "1～1000000");
                            field(u, "timeout", "搜索时限（秒）", state.draft.timeout, f,
                                  "0.01～3600");
                        })
                        .build();
                }).build();
            })
            .build();
        paragraph(u, "advanced.help",
                  "达到候选上限或搜索时限时停止搜索。未找到结果时，可先检查约束，再增加预算。",
                  c, muted, labelFont);
    });
}
