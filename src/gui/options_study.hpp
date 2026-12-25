#pragma once
// Inputs and compound selectors share one label baseline and the same keyboard order.
template <typename Draw>
void optionField(Ui &u, const std::string &id, const std::string &labelId,
                 const std::string &label, float w, Draw draw, bool disabled = false) {
    u.column(id)
        .width(w)
        .gap(labelGap)
        .disabled(disabled)
        .content([&] {
            fieldLabel(u, labelId, label, w, disabled);
            draw();
        })
        .build();
}
void methodSettings(Ui &u, float w) {
    section(u, "analysis", "分析方法", w, [&](float c) {
        choiceChips(u, "analysis.method", {"Xbar-R（均值极差法）", "ANOVA（方差分析法）"},
                    state.draft.analysisMethod, c, [](int i) {
                        if (state.busy() || state.draft.analysisMethod == i)
                            return;
                        state.draft.analysisMethod = i;
                        state.resultTab = 0;
                        state.changed();
                    });
        if (!state.draft.analysisMethod) {
            paragraph(u, "analysis.xbarr.note",
                      "用均值和极差估计重复性、再现性和部件间变异。要分析交互项或计算置信区间，请选 ANOVA。",
                      c, muted, labelFont);
            return;
        }
        const float f = (c - 12) / 2;
        u.row("analysis.interaction.values")
            .width(c)
            .gap(12)
            .content([&] {
                optionField(u, "analysis.interaction.field", "analysis.interaction.label",
                            "部件 × 操作员交互项", f, [&] {
                    combo(u, "analysis.interaction",
                          {"按 P 值判断", "保留交互项", "并入重复性误差"},
                          state.draft.interactionMode, f, [](int i) {
                              if (state.busy() || !state.draft.analysisMethod ||
                                  state.draft.interactionMode == i)
                                  return;
                              state.draft.interactionMode = i;
                              state.changed();
                          });
                });
                field(u, "analysis.alpha", "显著性水平 α", state.draft.interactionAlpha, f,
                      "0 < α < 1", false, state.draft.interactionMode != 0);
            })
            .build();
        paragraph(u, "analysis.note",
                  state.draft.interactionMode == 0
                      ? "P 值小于 α 时保留交互项并计入再现性（AV），否则并入重复性误差。"
                      : "当前固定处理交互项。选择「按 P 值判断」后可设置显著性水平。",
                  c, muted, labelFont);
    });
}
void designSettings(Ui &u, float w) {
    section(u, "design", "研究设计", w, [&](float c) {
        const float f = (c - 24) / 3;
        u.row("designrow")
            .width(c)
            .gap(12)
            .content([&] {
                optionField(u, "ocol", "olabel", "操作员数", f, [&] {
                    segments(u, "operators", {"2 人", "3 人"},
                             state.draft.operators == "2" ? 0 : 1, f, [](int i) {
                                 if (state.busy() || state.draft.operators == std::to_string(i + 2))
                                     return;
                                 state.draft.operators = std::to_string(i + 2);
                                 state.changed();
                             });
                });
                optionField(u, "rcol", "rlabel", "重复测量次数", f, [&] {
                    segments(u, "replicates", {"2 次", "3 次"},
                             state.draft.replicates == "2" ? 0 : 1, f, [](int i) {
                                 if (state.busy() || state.draft.replicates == std::to_string(i + 2))
                                     return;
                                 state.draft.replicates = std::to_string(i + 2);
                                 state.changed();
                             });
                });
                optionField(u, "pcol", "plabel", "部件数", f, [&] {
                    stepper(u, "parts", state.draft.parts, f, 5, 10);
                });
            })
            .build();
        const int records = std::atoi(state.draft.operators.c_str()) *
                            std::atoi(state.draft.replicates.c_str()) *
                            std::atoi(state.draft.parts.c_str());
        u.row("design.summary")
            .width(c)
            .gap(12)
            .alignItems(eui::Align::CENTER)
            .content([&] {
                paragraph(u, "design.note", "每位操作员按相同次数测量所有部件。", c - 148,
                          muted, labelFont);
                badge(u, "design.records", "共 " + std::to_string(records) + " 次测量", 136);
            })
            .build();
        u.column("operator.names")
            .width(c)
            .gap(8)
            .content([&] {
                subheading(u, "operator.names.heading", "默认操作员", "", c);
                u.row("operator.names.row")
                    .width(c)
                    .gap(12)
                    .content([&] {
                        for (int i = 0; i < 3; ++i) {
                            const auto number = std::to_string(i + 1);
                            field(u, "operator.name." + number, "操作员 " + number,
                                  state.draft.operatorNames[i], f, std::string(1, char('A' + i)),
                                  false, i == 2 && state.draft.operators == "2");
                        }
                    })
                    .build();
                paragraph(u, "operator.names.hint",
                          state.draft.operators == "2" ? "名称留空时使用 A、B。第三位名称会保留。"
                                                       : "名称留空时，依次使用 A、B、C。",
                          c, muted, labelFont);
            })
            .build();
    });
}
void generationSettings(Ui &u, float w) {
    section(u, "generation", "生成参数", w, [&](float c) {
        const float f = (c - 12) / 2;
        u.row("precisionrow")
            .width(c)
            .gap(12)
            .content([&] {
                optionField(u, "decimals.field", "decimals.label", "小数位数", f, [&] {
                    stepper(u, "decimals", state.draft.decimals, f, 0, 10);
                });
                field(u, "seed", "数据生成种子", state.draft.seed, f, "留空则自动选取");
            })
            .build();
        u.column("generation.precision")
            .width(c)
            .minHeight(28)
            .justifyContent(eui::Align::CENTER)
            .content([&] {
                paragraph(u, "generation.note", "小数位用于生成和导出。种子决定候选顺序，提前超时可能改变结果。",
                          c, muted, labelFont);
            })
            .build();
        const bool useReference = state.draft.scale == 1 || native_ui::trim(state.draft.lsl).empty() ||
                                  native_ui::trim(state.draft.usl).empty();
        u.column("generation.variation")
            .width(c)
            .gap(8)
            .content([&] {
                subheading(u, "generation.variation.heading", "测量值波动", "", c);
                u.row("generation.references")
                    .width(c)
                    .gap(12)
                    .content([&] {
                        optionField(u, "scalecol", "scalelabel", "生成尺度", f, [&] {
                            combo(u, "scale", {"自动确定", "参考总变异"}, state.draft.scale, f,
                                  [](int i) {
                                      if (state.busy() || state.draft.scale == i)
                                          return;
                                      state.draft.scale = i;
                                      state.changed();
                                  });
                        });
                        field(u, "reference", "参考总变异标准差（TV_SD）", state.draft.reference, f,
                              useReference ? "留空使用历史标准差" : "按规格宽度确定", false,
                              !useReference);
                    })
                    .build();
                paragraph(u, "generation.reference.note",
                          useReference ? "可在「分析」中填写历史标准差，或直接指定 TV_SD。"
                                       : "已填写规格上下限，自动模式按规格宽度确定尺度。",
                          c, muted, labelFont);
            })
            .build();
    });
}
void generationRules(Ui &u, float w) {
    static const auto samplingNames = [] {
        std::vector<std::string> names;
        for (const auto &method : msa::part_sampling_methods)
            names.emplace_back(method.label);
        return names;
    }();
    section(u, "generation.rules", "生成规则", w, [&](float c) {
        const float f = (c - 12) / 2;
        const bool anova = state.draft.analysisMethod == 1;
        u.row("generation.rules.values")
            .width(c)
            .gap(12)
            .content([&] {
                optionField(u, "prioritycol", "prioritylabel", "生成优先级", f, [&] {
                    segments(u, "priority", {"中心优先", "指标优先"}, state.draft.priority, f,
                             [](int i) {
                                 if (state.busy() || state.draft.priority == i)
                                     return;
                                 state.draft.priority = i;
                                 state.changed();
                             });
                });
                optionField(u, "strictrow", "compliance.label.heading", "生成范围", f, [&] {
                    toggle(u, "compliance", "规格内生成", state.draft.compliance == 0, f,
                           [](bool strict) {
                               const int mode = strict ? 0 : 1;
                               if (state.busy() || state.draft.compliance == mode)
                                   return;
                               state.draft.compliance = mode;
                               state.changed();
                           });
                });
            })
            .build();
        u.row("generation.rules.hints")
            .width(c)
            .gap(12)
            .content([&] {
                paragraph(u, "priority.note",
                          state.draft.priority == 1 ? "优先接近目标指标。"
                          : native_ui::trim(state.draft.center).empty() ? "填写数据中心后生效。"
                                                                       : "优先接近数据中心。",
                          f, muted, labelFont);
                paragraph(u, "stricthint",
                          state.draft.compliance == 0 ? "至少需要一侧规格限。"
                                                      : "允许测量值超出规格限。",
                          f, muted, labelFont);
            })
            .build();
        u.row("generation.rules.normality")
            .width(c)
            .gap(12)
            .alignItems(eui::Align::CENTER)
            .content([&] {
                toggle(u, "normality", "要求近似正态", state.draft.requireNormality, f,
                       [](bool enabled) {
                           if (state.busy() || state.draft.requireNormality == enabled)
                               return;
                           state.draft.requireNormality = enabled;
                           state.changed();
                       });
                if (anova)
                    toggle(u, "residual.varied", "子组波动不等", state.draft.variedResiduals, f,
                           [](bool value) {
                               if (state.busy() || !state.draft.analysisMethod ||
                                   state.draft.variedResiduals == value)
                                   return;
                               state.draft.variedResiduals = value;
                               state.changed();
                           });
                else
                    paragraph(u, "normality.note", "筛选最终测量值的正态性。", f, muted, labelFont);
            })
            .build();
        if (anova)
            u.row("generation.rules.filters")
                .width(c)
                .gap(12)
                .content([&] {
                    paragraph(u, "normality.note", "筛选最终测量值的正态性。", f, muted, labelFont);
                    paragraph(u, "residual.note", "教学用，可在极差图中比较。", f, muted, labelFont);
                })
                .build();
        const int selected = std::clamp(state.draft.partSampling, 0, int(samplingNames.size()) - 1);
        const auto &method = msa::part_sampling_methods[selected];
        const bool hasBothLimits = !native_ui::trim(state.draft.lsl).empty() &&
                                   !native_ui::trim(state.draft.usl).empty();
        u.column("generation.rules.sampling")
            .width(c)
            .gap(8)
            .content([&] {
                subheading(u, "sampling.heading", "部件分布", "", c);
                u.row("generation.part.span")
                    .width(c)
                    .gap(12)
                    .content([&] {
                        optionField(u, "part.sampling.field", "part.sampling.label", "部件取样", f,
                                    [&] {
                            combo(u, "part.sampling", samplingNames, selected, f, [](int i) {
                                if (state.busy() || state.draft.partSampling == i)
                                    return;
                                state.draft.partSampling = i;
                                state.changed();
                            });
                        });
                        field(u, "part.span", "最低部件跨度（%）", state.draft.minimumPartSpanPct, f,
                              "留空按生成尺度");
                    })
                    .build();
                u.row("generation.part.hints")
                    .width(c)
                    .gap(12)
                    .content([&] {
                        paragraph(u, "part.sampling.note", method.description, f, muted, labelFont);
                        paragraph(u, "part.span.note",
                                  hasBothLimits ? "部件均值的最大差占规格宽度的百分比。"
                                                : "设置跨度前，请在「数据」页填写规格上下限。",
                                  f, !hasBothLimits && !native_ui::trim(state.draft.minimumPartSpanPct).empty()
                                         ? levelColor(Level::Warning) : muted,
                                  labelFont);
                    })
                    .build();
                if (method.mode == msa::PartSampling::UniformRandom && !hasBothLimits)
                    paragraph(u, "part.sampling.limits", "请在「数据」页填齐规格上下限，再生成随机取样数据。",
                              c, levelColor(Level::Warning), labelFont);
            })
            .build();
    });
}
