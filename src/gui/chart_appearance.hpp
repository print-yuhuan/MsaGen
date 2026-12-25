#pragma once
void chartAppearance(Ui &u, float w, float viewportHeight = 0) {
    const int i = visual.selected;
    auto &e = chartEdits().drafts[i];
    // 按图表隔离编辑状态。撤销时重建输入缓冲，使其与已应用的设置一致。
    const auto id = chartEditId(i);
    const auto changed = [i] {
        chartEdits().editDirty[i] = true;
        chartEdits().editError[i].clear();
        if (visual.errorKind == "edit" && visual.errorChart == i)
            clearVisualError();
    };
    const auto kind = msa::charts::all_kinds()[i];
    const bool hasPoints =
        kind != msa::charts::Kind::Histogram && kind != msa::charts::Kind::VarianceComponents;
    const auto tabs = [&](Ui &u, float c) {
        segments(u, id + ".tabs", {"坐标轴", "图形", "图例与线"}, visual.editorTab, c, [](int tab) {
            visual.editorTab = tab;
            visual.editorOffset = 0;
            menu.id.clear();
        });
    };
    const auto fields = [&](Ui &u, float c) {
        u.column(id + ".fields")
            .width(c)
            .gap(sectionGap)
            .content([&] {
                if (visual.editorTab == 0) {
                    localField(u, id + ".title", "图表标题（单行显示）", e.title, c, "", changed, true);
                    u.row(id + ".axis.names")
                        .width(c)
                        .gap(12)
                        .content([&] {
                            localField(u, id + ".x", "横轴名称", e.x_label, (c - 12) / 2, "",
                                       changed);
                            localField(u, id + ".y", "纵轴名称", e.y_label, (c - 12) / 2, "",
                                       changed);
                        })
                        .build();
                    u.row(id + ".range")
                        .width(c)
                        .gap(12)
                        .content([&] {
                            localField(u, id + ".min", "纵轴下限", chartEdits().lower[i], (c - 12) / 2,
                                       "自动", changed);
                            localField(u, id + ".max", "纵轴上限", chartEdits().upper[i], (c - 12) / 2,
                                       "自动", changed);
                        })
                        .build();
                    localField(u, id + ".ticks", "纵轴主刻度目标间隔数", chartEdits().ticks[i], c,
                               "自动（可填 2 至 10）", changed);
                } else if (visual.editorTab == 1) {
                    const std::vector<std::string> colors{msa::charts::default_primary_color(e.style), "#16866B", "#7B51C2",
                                                          "#D47B20", "#CB4A5B"};
                    int color = 0;
                    for (int k = 0; k < int(colors.size()); ++k)
                        if (e.primary_color == colors[k])
                            color = k;
                    optionField(u, id + ".color.field", id + ".color.label", "主色", c, [&] {
                        u.row(id + ".color.row")
                            .width(c)
                            .gap(10)
                            .alignItems(eui::Align::CENTER)
                            .content([&] {
                                u.rect(id + ".color.sample")
                                    .size(26, 26)
                                    .radius(8)
                                    .color(e.primary_color)
                                    .build();
                                combo(u, id + ".color", {"蓝色", "青绿", "紫色", "琥珀", "玫红"},
                                      color, c - 36, [i, colors, changed](int k) {
                                          chartEdits().drafts[i].primary_color = colors[k];
                                          changed();
                                      });
                            })
                            .build();
                    });
                    const auto weight = [&](float width) {
                        u.column(id + ".weight.field")
                            .width(width)
                            .gap(labelGap)
                            .content([&] {
                                fieldLabel(u, id + ".weight.label", "线条粗细", width);
                                segments(u, id + ".weight", {"细线", "标准", "加粗"},
                                         std::clamp(int(e.line_width) - 1, 0, 2), width,
                                         [i, changed](int k) {
                                             chartEdits().drafts[i].line_width = float(k + 1);
                                             changed();
                                         });
                            })
                            .build();
                    };
                    const auto points = [&](float width) {
                        u.column(id + ".points.field")
                            .width(width)
                            .gap(labelGap)
                            .content([&] {
                                fieldLabel(u, id + ".points.label", "数据点大小", width);
                                segments(u, id + ".points", {"小", "标准", "大"},
                                         std::clamp(int(e.point_radius) - 2, 0, 2), width,
                                         [i, changed](int k) {
                                             chartEdits().drafts[i].point_radius = float(k + 2);
                                             changed();
                                         });
                            })
                            .build();
                    };
                    if (c >= 460 && hasPoints)
                        u.row(id + ".marks.row")
                            .width(c)
                            .gap(12)
                            .content([&] {
                                weight((c - 12) / 2);
                                points((c - 12) / 2);
                            })
                            .build();
                    else {
                        if (kind != msa::charts::Kind::VarianceComponents)
                            weight(c);
                        if (hasPoints)
                            points(c);
                    }
                    if (hasPoints) {
                        optionField(u, id + ".marker.field", id + ".marker.label", "数据点形状", c, [&] {
                            combo(u, id + ".marker", {"按系列区分", "圆形", "方形", "菱形", "三角形"},
                                  static_cast<int>(e.marker_shape), c, [i, changed](int k) {
                                      chartEdits().drafts[i].marker_shape =
                                          static_cast<msa::charts::MarkerShape>(k);
                                      changed();
                                  });
                        });
                    }
                    if (kind == msa::charts::Kind::Histogram)
                        localField(u, id + ".bins", "直方图分箱数", chartEdits().bins[i], c,
                                   "自动（可填 3 至 40）", changed);
                } else {
                    u.row(id + ".display.row")
                        .width(c)
                        .gap(12)
                        .content([&] {
                            checkOption(u, id + ".grid", "网格", e.show_grid, (c - 12) / 2,
                                        [i, changed](bool value) {
                                            chartEdits().drafts[i].show_grid = value;
                                            changed();
                                        });
                            checkOption(u, id + ".legend", "图例", e.show_legend, (c - 12) / 2,
                                        [i, changed](bool value) {
                                            chartEdits().drafts[i].show_legend = value;
                                            changed();
                                        });
                        })
                        .build();
                    optionField(u, id + ".legend.field", id + ".legend.position.label",
                                "图例位置", c, [&] {
                        segments(u, id + ".legend.position", {"绘图区上方", "绘图区下方"},
                                 static_cast<int>(e.legend_position), c, [i, changed](int k) {
                                     auto &draft = chartEdits().drafts[i];
                                     if (!draft.show_legend)
                                         return;
                                     draft.legend_position = static_cast<msa::charts::LegendPosition>(k);
                                     changed();
                                 });
                    }, !e.show_legend);
                    const bool control = kind == msa::charts::Kind::RangeChart ||
                                         kind == msa::charts::Kind::MeanChart;
                    const bool noLimits = kind == msa::charts::Kind::VarianceComponents;
                    checkOption(
                        u, id + ".limits",
                        control    ? "中心线与控制限"
                        : noLimits ? "规格参考线（本图不适用）"
                                   : "规格参考线",
                        e.show_limits, c,
                        [i, changed](bool value) {
                            chartEdits().drafts[i].show_limits = value;
                            changed();
                        },
                        noLimits);
                }
            })
            .build();
    };
    const auto resets = [&](Ui &u, float c) {
        if (std::count(chartEdits().editDirty.begin(), chartEdits().editDirty.end(), true) > 1)
            button(u, id + ".apply.all", "应用本风格全部草稿", c, applyAllChartEdits);
        if (visual.undoCharts.at(state.draft.charts.style))
            button(u, id + ".undo", "撤销上次应用或重置", c, undoChartAction);
        u.row(id + ".reset.row")
            .width(c)
            .gap(12)
            .content([&] {
                button(u, id + ".reset", "重置当前图表", (c - 12) / 2, [i] { resetChart(i); });
                button(u, id + ".resetall", "重置本风格", (c - 12) / 2, resetAllCharts);
            })
            .build();
    };
    constexpr float editorStatusHeight = 44;
    const auto actions = [&](Ui &u, float c) {
        // 错误和草稿状态共用固定槽位，应用失败不推移编辑操作。
        const bool invalidPreview = insightResult() && chartEdits().editDirty[i] &&
                                    visual.preview.selected == i && visual.preview.draft &&
                                    !visual.preview.draftError.empty();
        u.text(id + ".status")
            .size(c, editorStatusHeight)
            .text(!chartEdits().editError[i].empty() ? chartEdits().editError[i]
                  : invalidPreview ? visual.preview.draftError
                  : chartEdits().editDirty[i] ? "应用草稿后，导出将使用新的外观。"
                                              : "图表外观保留在本次运行期间。")
            .fontSize(16)
            .lineHeight(22)
            .color(!chartEdits().editError[i].empty() || invalidPreview ? levelColor(Level::Error)
                   : chartEdits().editDirty[i] ? levelColor(Level::Warning) : muted)
            .wrap()
            .maxWidth(c)
            .verticalAlign(eui::VerticalAlign::Center)
            .clip()
            .build();
        u.row(id + ".apply.row")
            .width(c)
            .gap(12)
            .content([&] {
                button(
                    u, id + ".apply", "应用编辑", (c - 12) / 2, [i] { applyChartEdits(i); }, true,
                    !chartEdits().editDirty[i]);
                button(
                    u, id + ".discard", "撤销草稿", (c - 12) / 2,
                    [i] {
                        discardChartEdits(i);
                        state.hint("已撤销图表草稿");
                    },
                    false, !chartEdits().editDirty[i] && chartEdits().editError[i].empty());
            })
            .build();
    };
    section(u, "chart.editor", "图表编辑", w, [&](float c) {
        tabs(u, c);
        if (viewportHeight <= 0) {
            fields(u, c);
            actions(u, c);
            resets(u, c);
            return;
        }
        // 双栏模式固定页签、草稿反馈和应用操作，仅滚动所选类别的字段。
        constexpr float barWidth = 6, barGap = 4;
        const float fixedHeight = 2 * controlHeight + editorStatusHeight + 3 * sectionGap;
        components::scrollView(u, "chart.editor.scroll")
            .size(c + barWidth + barGap, viewportHeight - fixedHeight)
            .offset(visual.editorOffset)
            .theme(tokens())
            .scrollbarWidth(barWidth)
            .scrollbarGap(barGap)
            .reserveScrollbar()
            .onChange([](float offset) {
                visual.editorOffset = offset;
                menu.id.clear();
            })
            .content([&](Ui &v, float width, float) {
                v.column("chart.editor.body")
                    .width(width)
                    .gap(sectionGap)
                    .content([&] {
                        fields(v, width);
                        resets(v, width);
                    })
                    .build();
            })
            .build();
        actions(u, c);
    });
}
