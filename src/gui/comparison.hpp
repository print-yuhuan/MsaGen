// 由 visualization.hpp 包含。预览和 HTML/PDF 使用相同的指标顺序与计算口径。
void switchChartWorkspace(bool compare) {
    if (visual.comparing == compare)
        return;
    visual.comparing = compare;
    visual.autoRange = false;
    if (compare && visual.returnToDetail) {
        visual.focusDetail = true;
        visual.returnToDetail = false;
    }
    expandPlot(false);
    if (compare) {
        if (insightResult() && visual.comparison.snapshot &&
            visual.comparison.snapshot == insightResult()->export_study)
            visual.offset = visual.comparison.detailOffset;
        visual.comparison.detailOffset = 0;
    }
    visual.preview.attempted = false;
    state.footerMessage.clear();
    if (visual.errorKind == "edit" || visual.errorKind == "render" || visual.errorKind == "export")
        clearVisualError();
    visual.preview.locateGroup = -1;
}

void selectChart(int index) {
    if (visual.selected != index) {
        visual.selected = index;
        visual.autoRange = false;
        visual.editorOffset = 0;
        visual.preview.inspection = {};
        if (visual.errorKind == "render" || visual.errorKind == "edit")
            clearVisualError();
    }
    menu.id.clear();
}

void showComparisonChart(msa::charts::Kind kind) {
    const auto &kinds = msa::charts::all_kinds();
    const auto it = std::find(kinds.begin(), kinds.end(), kind);
    if (it != kinds.end()) {
        switchChartWorkspace(false);
        visual.editing = false;
        selectChart(int(it - kinds.begin()));
        if (chartEdits().editDirty[visual.selected])
            state.hint("正在显示已应用的图表外观，编辑草稿仍保留");
    }
}

const msa::MethodComparison *comparisonPreview(const msa::Result &study) {
    auto &cache = visual.comparison;
    if (cache.snapshot != study.export_study) {
        cache.snapshot = study.export_study;
        cache.error.clear();
        cache.data.reset();
        cache.expanded = false;
        cache.filter = 0;
        cache.focusCell = 0;
        cache.detailOffset = 0;
        try {
            cache.data = msa::compare_methods(study);
        } catch (const std::exception &e) {
            cache.error = e.what();
        }
    }
    return cache.data ? &*cache.data : nullptr;
}

void copyComparisonTable() {
    if (!visual.comparing || !insightResult())
        return;
    const auto *data = comparisonPreview(*insightResult());
    if (!data)
        return;
    try {
        std::string content = "指标\t单位\tXbar-R\tANOVA\tANOVA - Xbar-R\t差值单位\r\n";
        const auto raw = [](const Json &value) { return value.is_number() ? value.dump() : ""; };
        for (const auto &metric : msa::comparison_metrics) {
            const bool percent = metric.unit == msa::ComparisonUnit::Percent;
            const auto unit = percent                                     ? "%"
                              : metric.unit == msa::ComparisonUnit::Count ? "个"
                                                                          : "测量单位";
            content += std::string(metric.name) + "\t" + unit + "\t" +
                       raw(data->reference.metrics.at(metric.key)) + "\t" +
                       raw(data->anova.at(metric.key)) + "\t" + raw(data->difference(metric)) + "\t" +
                       (percent ? "百分点" : unit) + "\r\n";
        }
        platform::clipboard(platform::wide(content));
        state.hint("已复制 10 项指标，可直接粘贴到电子表格");
    } catch (const std::exception &e) {
        state.feedback("复制对比结果失败", e.what(), Level::Warning);
    }
}

void comparisonLabel(Ui &u, const std::string &id, const std::string &value, float left, float top,
                     float w, float h, float size, const char *color, bool right = false,
                     int weight = 400) {
    const float measured = measuredWidth(value, size, weight);
    if (measured > w)
        size = std::max(14.f, size * (w - 2) / measured);
    u.text(id)
        .position(left, top)
        .size(w, h)
        .text(labelThatFits(value, w, size, weight))
        .accessibleName(value)
        .fontSize(size)
        .fontWeight(weight)
        .color(color)
        .horizontalAlign(right ? eui::HorizontalAlign::Right : eui::HorizontalAlign::Left)
        .verticalAlign(eui::VerticalAlign::Center)
        .clip()
        .build();
}

void comparisonTile(Ui &u, const msa::MethodComparison &data, const msa::ComparisonMetric &metric,
                    float w) {
    const std::string id = std::string("compare.tile.") + metric.key;
    const auto &x = data.reference.metrics.at(metric.key), &a = data.anova.at(metric.key);
    const auto delta = data.difference(metric);
    const double top = data.scale_limit(metric);
    const float width = w - 32;
    u.stack(id)
        .size(w, 154)
        .content([&] {
            u.rect(id + ".surface").size(w, 154).radius(10).color(surfaceSoft).border(1, line).build();
            comparisonLabel(u, id + ".title", metric.name, 16, 9, width, 26, 19, ink, false, 600);
            const auto pair = [&](const std::string &key, const Json &value, const char *tone, float y) {
                const auto name = id + "." + key;
                comparisonLabel(u, name, key, 16, y, 61, 24, 16, muted);
                comparisonLabel(u, name + ".value", msa::comparison_number(value, metric.unit), 80, y,
                                width - 64, 24, 21, tone, true, 600);
                u.rect(name + ".scale")
                    .position(16, y + 26)
                    .size(width, 4)
                    .color("#E3EAF4")
                    .radius(2)
                    .build();
                if (value.is_number() && value.get<double>() > 0) {
                    const auto length = float(value.get<double>() / top) * width;
                    u.rect(name + ".bar")
                        .position(16, y + 26)
                        .size(length, 4)
                        .color(tone)
                        .radius(2)
                        .build();
                }
            };
            pair("Xbar-R", x, accentInk, 38);
            pair("ANOVA", a, green, 76);
            comparisonLabel(u, id + ".change", "差值", 16, 115, 38, 28, 16, muted);
            comparisonLabel(u, id + ".delta", msa::comparison_number(delta, metric.unit, true), 55, 115,
                            width - 39, 28, 17, fieldInk, true, 600);
        })
        .build();
}

void comparisonMetrics(Ui &u, float w, const msa::MethodComparison &data) {
    const bool tiles = w >= 684;
    if (tiles) {
        u.row("compare.tiles")
            .width(w)
            .gap(12)
            .content([&] {
                for (int i = 0; i < 3; ++i)
                    comparisonTile(u, data, msa::comparison_metrics[i], (w - 24) / 3);
            })
            .build();
    }
    const float nameWidth = std::clamp(w * .30f, 128.f, 290.f);
    const float valueWidth = (w - nameWidth) / 3;
    const auto row = [&](const std::string &key, bool stripe, const std::string &name,
                         const std::string &x, const std::string &a, const std::string &diff,
                         bool header = false) {
        const auto id = "compare.metrics." + key;
        const auto size = header ? tableLabelFont : tableValueFont;
        u.stack(id)
            .size(w, 36)
            .content([&] {
                u.rect(id + ".bg")
                    .size(w, 36)
                    .color(header   ? tableHeader
                           : stripe ? tableStripe
                                    : surface)
                    .radius(header ? 6.f : 0.f)
                    .build();
                comparisonLabel(u, id + ".label", name, 12, 0, nameWidth - 16, 36, size, fieldInk);
                const std::array<std::string, 3> columns{x, a, diff};
                for (int j = 0; j < 3; ++j)
                    comparisonLabel(u, id + "." + std::to_string(j), columns[j],
                                    nameWidth + j * valueWidth, 0, valueWidth - 12, 36, size,
                                    j == 0   ? accentInk
                                    : j == 1 ? green
                                             : fieldInk,
                                    true, header ? 600 : 400);
            })
            .build();
    };
    u.column("compare.metrics")
        .width(w)
        .gap(0)
        .content([&] {
            row("header", false, "指标", "Xbar-R", "ANOVA", "差值", true);
            int start = tiles ? 3 : 0;
            for (int i = start; i < int(msa::comparison_metrics.size()); ++i) {
                const auto &metric = msa::comparison_metrics[i];
                const auto delta = data.difference(metric);
                const auto deltaText = msa::comparison_number(delta, metric.unit, true);
                const auto suffix = deltaText.find(" 个百分点");
                row(metric.key, (i - start) % 2 == 1, metric.name,
                    msa::comparison_number(data.reference.metrics.at(metric.key), metric.unit),
                    msa::comparison_number(data.anova.at(metric.key), metric.unit),
                    w < 730 ? deltaText.substr(0, suffix) : deltaText);
            }
        })
        .build();
    paragraph(u, "compare.caption",
              "差值取 ANOVA 减 Xbar-R，百分比之差以百分点计。EV、AV、GRR、PV 和 TV 为标准差。"
              "「—」表示无法计算。",
              w, muted, 16);
}

void subgroupLink(Ui &u, float left, float width, const std::string &label, int group, int cell,
                  int count) {
    const auto id = "compare.locate." + std::to_string(cell);
    const auto open = [group, cell] {
        if (!visual.comparing || !insightResult())
            return;
        const float offset = visual.offset;
        showComparisonChart(cell % 2 == 0 ? msa::charts::Kind::RangeChart : msa::charts::Kind::MeanChart);
        visual.preview.locateGroup = group;
        visual.comparison.detailOffset = offset;
        visual.returnToDetail = true;
        visual.returnGroup = group;
        visual.comparison.focusCell = cell;
    };
    u.rect(id)
        .position(left, 2)
        .size(width - 2, 31)
        .radius(6)
        .states("#00000000", blueWashActive, "#D7E4FF")
        .accessible(core::AccessibleRole::Button, label)
        .focusGroup("compare.locate")
        .onClick(open)
        .build();
    keyboard(u, id, [&u, cell, count, open](const eui::KeyEvent &key) {
        if (activate(key)) {
            open();
            return true;
        }
        if (!key.isDown())
            return false;
        int next = cell;
        if (key.key == eui::InputKey::Up)
            next = cell >= 2 ? cell - 2 : cell;
        else if (key.key == eui::InputKey::Down)
            next = cell + 2 < count ? cell + 2 : cell;
        else if (key.key == eui::InputKey::Right || key.key == eui::InputKey::Left)
            next = cell ^ 1;
        else if (key.key == eui::InputKey::Home)
            next = 0;
        else if (key.key == eui::InputKey::End)
            next = count - 1;
        else
            return false;
        visual.comparison.focusCell = next;
        u.requestFocus("compare.locate." + std::to_string(next));
        return true;
    });
    if (auto *hit = u.find(id))
        hit->focusable = cell == visual.comparison.focusCell;
}

void subgroupDetails(Ui &u, float w, const msa::MethodComparison &data) {
    const auto &controls = data.controls;
    const auto &groups = controls.groups;
    const auto names = msa::operator_names(data.reference.config.at("design"));
    auto &cache = visual.comparison;
    const auto n = std::to_string(groups.size());
    const auto r = std::to_string(controls.range_count), m = std::to_string(controls.mean_count);
    const auto count = "共 " + n + " 个子组    ·    极差界外 " + r + " 组    ·    均值界外 " + m + " 组";
    u.row("compare.groups.summary")
        .width(w)
        .gap(10)
        .alignItems(eui::Align::CENTER)
        .content([&] {
            paragraph(u, "compare.groups.count", count, w - 138, ink, 18);
            button(u, "compare.groups.open", cache.expanded ? "收起明细" : "查看明细", 128,
                   [] { visual.comparison.expanded = !visual.comparison.expanded; });
        })
        .build();
    if (!cache.expanded)
        return;
    const auto setFilter = [](int filter) {
        visual.comparison.filter = filter;
        visual.comparison.focusCell = 0;
    };
    segments(u, "compare.filter", {"全部 " + n, "极差界外 " + r, "均值界外 " + m}, cache.filter, w,
             setFilter, 38, true);
    const int visibleCount = cache.filter == 1   ? controls.range_count
                             : cache.filter == 2 ? controls.mean_count
                                                 : int(groups.size());
    const auto &rLimit = controls.ranges, &mLimit = controls.mean_axis;
    const auto meanCaption = controls.mean_origin ? "均值偏差" : "子组均值";
    if (controls.mean_origin)
        paragraph(u, "compare.groups.origin",
                  "均值偏差 = 子组均值 − (" + msa::Json(controls.mean_origin).dump() +
                      ")。与均值控制图共用基准，图中可查看原始均值。",
                  w, fieldInk, 16.5f);
    const auto countLabel = [&](const std::string &id, const msa::charts::ControlLimits &limit,
                                const std::string &caption) {
        paragraph(u, id,
                  caption + "    LCL  " + msa::comparison_number(limit.lower) + "    ·    CL  " +
                      msa::comparison_number(limit.center) + "    ·    UCL  " +
                      msa::comparison_number(limit.upper),
                  w, muted, 16.5f);
    };
    if (cache.filter != 2)
        countLabel("compare.limits.r", rLimit, "极差");
    if (cache.filter != 1)
        countLabel("compare.limits.m", mLimit, meanCaption);
    using Side = msa::charts::LimitSide;
    const auto annotated = [](double value, Side side) {
        const char *direction = side == Side::Below ? "↓ " : side == Side::Above ? "↑ " : "";
        return direction + msa::comparison_number(value);
    };
    if (!visibleCount) {
        emptyState(u, "compare.groups.empty", w, 204, searchIllustration(), "当前筛选没有界外子组",
                   cache.filter == 1 ? "各子组的极差均在控制限内。" : "各子组的均值均在控制限内。", [&] {
            button(u, "compare.groups.all", "查看全部子组", 144, [setFilter] { setFilter(0); });
        });
        return;
    }
    paragraph(u, "compare.groups.link", "点击极差或均值可在图中定位该子组。↑ 高于上限，↓ 低于下限。",
              w, accentInk, 16);
    u.column("compare.groups.table")
        .width(w)
        .gap(0)
        .content([&] {
            int shown = 0;
            for (int index = -1; index < int(groups.size()); ++index) {
                const bool title = index < 0;
                const auto &group = groups[title ? 0 : index];
                const bool rangeOut = !title && group.range_side != Side::Within;
                const bool meanOut = !title && group.mean_side != Side::Within;
                if (!title && ((cache.filter == 1 && !rangeOut) || (cache.filter == 2 && !meanOut)))
                    continue;
                const auto id = "compare.group." + std::to_string(index);
                const auto part = std::to_string(group.part_index + 1);
                const float opWidth = w * .31f, partWidth = w * .15f, numberWidth = w * .27f;
                const float size = title ? tableLabelFont : tableValueFont;
                u.stack(id)
                    .size(w, 35)
                    .content([&] {
                        u.rect(id + ".bg")
                            .size(w, 35)
                            .color(title            ? tableHeader
                                   : shown % 2 == 0 ? surface
                                                    : tableStripe)
                            .build();
                        comparisonLabel(u, id + ".op", title ? "操作员" : names[group.operator_index], 12,
                                        0, opWidth - 14, 35, size, fieldInk);
                        comparisonLabel(u, id + ".part", title ? "部件" : part, opWidth, 0, partWidth - 8,
                                        35, size, fieldInk, true);
                        if (!title) {
                            const auto caption =
                                "定位操作员 " + names[group.operator_index] + " 部件 " + part;
                            subgroupLink(u, opWidth + partWidth, numberWidth,
                                         caption + " 的极差 " + annotated(group.range, group.range_side), index,
                                         shown * 2, visibleCount * 2);
                            subgroupLink(u, w - numberWidth, numberWidth,
                                         caption + " 的" + meanCaption + " " + annotated(group.mean_coordinate, group.mean_side), index,
                                         shown * 2 + 1, visibleCount * 2);
                        }
                        comparisonLabel(u, id + ".range",
                                        title ? "极差 R" : annotated(group.range, group.range_side),
                                        opWidth + partWidth, 0, numberWidth - 12, 35, size,
                                        rangeOut ? levelColor(Level::Error)
                                        : title  ? fieldInk
                                                 : accentInk,
                                        true, rangeOut ? 600 : 400);
                        comparisonLabel(u, id + ".mean",
                                        title ? meanCaption : annotated(group.mean_coordinate, group.mean_side),
                                        w - numberWidth, 0, numberWidth - 12, 35, size,
                                        meanOut ? levelColor(Level::Error)
                                        : title ? fieldInk
                                                : accentInk,
                                        true, meanOut ? 600 : 400);
                    })
                    .build();
                if (!title)
                    ++shown;
            }
        })
        .build();
    paragraph(u, "compare.groups.note", "界外标记按未舍入的读数计算，均值界外也可能来自部件间差异。", w,
              muted, 16);
}

void comparisonEvidence(Ui &u, float w, const msa::MethodComparison &data) {
    const auto &model = data.anova.at("anova");
    const auto &xs = data.reference.metrics.at("study"), &as = data.anova.at("study");
    section(u, "compare.model", "分析口径与交互项", w, [&](float c) {
        const bool included = model.at("interaction_included").get<bool>();
        const auto levels = msa::charts::interaction_labels(model);
        const auto modelInfo = "完整模型 P = " + levels.p + "    ·    α = " + levels.alpha;
        u.row("compare.model.selection")
            .width(c)
            .gap(12)
            .alignItems(eui::Align::CENTER)
            .content([&] {
                badge(u, "compare.model.policy", included ? "保留交互项" : "合并至误差", 106);
                paragraph(u, "compare.model.p", modelInfo, c - 118, ink, 18);
            })
            .build();
        paragraph(u, "compare.model.decision", msa::interaction_explanation(model), c, fieldInk, 17);
        const auto denom =
            "有效容差  " + msa::comparison_number(xs.at("effective_tolerance")) + "（" +
            msa::tolerance_name(xs) + "）    ·    研究变异倍数  " +
            msa::comparison_number(data.reference.config.at("analysis").at("study_multiplier"));
        paragraph(u, "compare.tolerance", denom, c, muted, 17);
        paragraph(u, "compare.ndc", msa::ndc_explanation(data), c, muted, 17);
        const auto source = "TV 来源    Xbar-R 采用" + msa::variation_source(xs) + "，ANOVA 采用" +
                            msa::variation_source(as) + "。";
        paragraph(u, "compare.denom", source, c,
                  xs.at("historical_applied") == as.at("historical_applied") ? muted
                                                                             : levelColor(Level::Warning),
                  17);
    });
    section(u, "compare.subgroups", "子组控制与明细", w, [&](float c) {
        subgroupDetails(u, c, data);
        const float width = (c - 24) / 3;
        u.row("compare.jump")
            .width(c)
            .gap(12)
            .content([&] {
                using Kind = msa::charts::Kind;
                button(u, "compare.range", "查看极差图", width,
                       [] { showComparisonChart(Kind::RangeChart); });
                button(u, "compare.mean", "查看均值图", width,
                       [] { showComparisonChart(Kind::MeanChart); });
                button(u, "compare.interaction", "查看交互图", width,
                       [] { showComparisonChart(Kind::Interaction); });
            })
            .build();
    });
}
