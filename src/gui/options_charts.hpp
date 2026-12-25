#pragma once
void chartStyleSettings(Ui &u, float w) {
    section(u, "chart.styles", "图表风格", w, [&](float c) {
        const auto choice = [&](float width) {
            segments(u, "chart.style", {"默认风格", "Origin 风格"}, state.draft.charts.style, width,
                     [](int index) {
                         if (state.busy() || index == state.draft.charts.style)
                             return;
                         state.draft.charts.style = index;
                         visual.editorOffset = 0;
                         visual.preview.attempted = false;
                         if (visual.errorKind == "edit" || visual.errorKind == "render")
                             clearVisualError();
                         menu.id.clear();
                         state.outputChanged();
                     });
        };
        const auto palette = [&](float width) {
            const auto colors = msa::charts::series_colors(
                msa::charts::default_editor(msa::charts::Kind::Interaction, activeChartStyle()));
            const float span = std::clamp((width - 98) / 3, 24.f, 42.f);
            u.row("chart.style.palette")
                .size(width, controlHeight)
                .gap(8)
                .alignItems(eui::Align::CENTER)
                .content([&] {
                    fieldLabel(u, "chart.palette.label", "系列配色", 74);
                    // 对照默认图例的方形、圆形和三角形，便于同时比较颜色和标记。
                    for (int i = 0; i < 3; ++i) {
                        const auto id = "chart.palette." + std::to_string(i);
                        u.stack(id)
                            .size(span, 18)
                            .content([&] {
                                u.rect(id + ".line")
                                    .position(0, 8).size(span, 2).pixelAligned().radius(1).color(colors[i]).build();
                                if (i == 2)
                                    u.polygon(id + ".marker")
                                        .position(span / 2 - 8, 1)
                                        .size(16, 16)
                                        .points({{8, 1}, {15, 14}, {1, 14}})
                                        .color(colors[i])
                                        .build();
                                else
                                    u.rect(id + ".marker")
                                        .position(span / 2 - 6, 3)
                                        .size(12, 12)
                                        .radius(i == 0 ? 1.f : 6.f)
                                        .color(colors[i])
                                        .build();
                            })
                            .build();
                    }
                })
                .build();
        };
        const auto open = [&] {
            button(u, "chart.style.open", "查看图表", 108, [] {
                visual.comparing = false;
                expandPlot(false);
                state.navigate(Page::Charts);
            });
        };
        if (c < 550) {
            choice(c);
            if (c < 290) {
                palette(c);
                open();
                return;
            }
            u.row("chart.style.actions")
                .width(c)
                .gap(12)
                .content([&] {
                    palette(c - 120);
                    open();
                })
                .build();
        } else {
            const float width = std::min(360.f, c - 320);
            u.row("chart.style.actions")
                .width(c)
                .gap(12)
                .alignItems(eui::Align::CENTER)
                .content([&] {
                    choice(width);
                    palette(c - width - 132);
                    open();
                })
                .build();
        }
    });
}
void chartExportSettings(Ui &u, float w) {
    section(u, "chart.output", "图表导出", w, [&](float c) {
        const bool combination = state.draft.charts.scope == 1;
        auto &prefs = state.draft.charts;
        struct ChartField {
            const char *id;
            const char *label;
            const std::vector<std::string> &items;
            int &value;
            bool disabled = false;
        };
        static const std::vector<std::string> scopes{"当前单图", "多图组合"};
        static const std::vector<std::string> resolutions{"1200 px", "1800 px", "2400 px"};
        static const std::vector<std::string> columns{"单列", "双列"};
        const std::array<ChartField, 4> fields{{
            {"chart.scope", "导出范围", scopes, prefs.scope},
            {"chart.format", "文件格式", chartFormatLabels, prefs.format},
            {"chart.resolution", prefs.format == 3 ? "画布宽度" : "单图宽度", resolutions, prefs.resolution},
            {"chart.columns", "组合排版", columns, prefs.columns, !combination},
        }};
        const int visibleFields = combination ? 4 : 3;
        const int fieldsPerRow = c >= 1080 ? visibleFields : c >= 524 ? 2 : 1;
        const float fieldWidth = (c - 12 * (fieldsPerRow - 1)) / fieldsPerRow;
        for (int first = 0; first < visibleFields; first += fieldsPerRow) {
            u.row(first == 0 ? "chart.output.row" : "chart.output.row." + std::to_string(first))
                .width(c)
                .gap(12)
                .content([&] {
                    for (int i = first; i < std::min(visibleFields, first + fieldsPerRow); ++i) {
                        const auto &setting = fields[i];
                        const std::string id = setting.id;
                        optionField(u, id + ".field", id + ".label", setting.label, fieldWidth, [&] {
                            segments(u, id, setting.items, setting.value, fieldWidth,
                                     [setting](int next) {
                                         if (setting.disabled || state.busy() || setting.value == next)
                                             return;
                                         setting.value = next;
                                         state.outputChanged();
                                     });
                        }, setting.disabled);
                    }
                })
                .build();
        }
        if (combination) {
            const int selected = selectedChartCount();
            const int total = int(state.draft.charts.included.size());
            u.rect("chart.selection.rule").size(c, 1).color(line).build();
            u.row("chart.selection.actions")
                .width(c)
                .gap(8)
                .alignItems(eui::Align::CENTER)
                .content([&] {
                    const float countWidth = c >= 340 ? 92.f : c - 160;
                    if (c >= 340)
                        text(u, "chart.selection.title", "组合图表", c - countWidth - 168,
                             controlHeight, 15, accentInk);
                    badge(u, "chart.selection.count",
                          std::to_string(selected) + " / " + std::to_string(total) + " 张", countWidth,
                          selected ? green : levelColor(Level::Warning),
                          selected ? greenWash : levelSurface(Level::Warning));
                    const auto setAll = [](bool checked) {
                        auto &included = state.draft.charts.included;
                        if (state.busy() || state.draft.charts.scope != 1 ||
                            std::find(included.begin(), included.end(), !checked) == included.end())
                            return;
                        included.fill(checked);
                        state.outputChanged();
                    };
                    button(u, "chart.selection.all", "全选", 72, [setAll] { setAll(true); },
                           false, selected == total);
                    button(u, "chart.selection.none", "清空", 72, [setAll] { setAll(false); },
                           false, selected == 0);
                })
                .build();
            const auto item = [&](int i, float width) {
                checkOption(u, "chart.select." + std::to_string(i),
                            msa::charts::label(msa::charts::all_kinds()[i]),
                            state.draft.charts.included[i], width, [i](bool value) {
                                if (state.busy() || state.draft.charts.scope != 1 ||
                                    state.draft.charts.included[i] == value)
                                    return;
                                state.draft.charts.included[i] = value;
                                state.outputChanged();
                            });
            };
            const int count = c >= 1010 ? 4 : c >= 760 ? 3 : c >= 460 ? 2 : 1;
            u.column("chart.selection.list")
                .width(c)
                .gap(4)
                .content([&] {
                    for (int first = 0; first < total; first += count)
                        u.row("chart.select.row." + std::to_string(first))
                            .width(c)
                            .gap(12)
                            .content([&] {
                                for (int i = first; i < std::min(total, first + count); ++i)
                                    item(i, (c - 12 * (count - 1)) / count);
                            })
                            .build();
                })
                .build();
            // 空选择仅改变文案与颜色，不插入额外提示行。
            text(u, "chart.selection.empty",
                 selected ? "按列表顺序导出选中的图表。" : "请至少选择一张图表。", c,
                 26, 13, selected ? muted : levelColor(Level::Warning));
        }
        u.rect("chart.destination.rule").size(c, 1).color(line).build();
        u.row("chart.directory.actions")
            .width(c)
            .gap(12)
            .alignItems(eui::Align::CENTER)
            .content([&] {
                const float width = std::min(156.f, (c - 12) / 2);
                if (c >= 448)
                    text(u, "chart.destination.title", "保存位置", c - width * 2 - 24,
                         controlHeight, 15, accentInk);
                button(u, "chart.file.options", "目录与文件名", width, openFileOptions);
                button(u, "chart.last.folder", "上次导出目录", width,
                       [] { openLastVisualDirectory(false); },
                       false, visual.lastExportPath.empty());
            })
            .build();
        u.text("chart.output.note")
            .width(c)
            .minHeight(44)
            .text(std::string(state.draft.silentCharts ? "静默导出时，同名文件会追加序号。\n"
                                                       : "另存为时可选择目录和文件名。\n") +
                  (state.draft.charts.format == 3 ? "SVG 保留矢量线条、数据点和文字。"
                   : state.draft.charts.format == 2 ? "PDF 保存为单页图像。"
                   : combination      ? "所选图表保存为一张合成图片。"
                                      : "目录留空时，图片保存在 Windows 桌面。"))
            .fontSize(labelFont)
            .lineHeight(22)
            .color(muted)
            .verticalAlign(eui::VerticalAlign::Center)
            .wrap()
            .maxWidth(c)
            .build();
    });
}
