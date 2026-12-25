#pragma once
msa::charts::Editor chartEditor(int index) { return chartEdits().editors.at(index); }
void discardChartEdits(int index) {
    auto &edits = chartEdits();
    const auto &editor = edits.editors[index];
    edits.drafts[index] = editor;
    edits.lower[index] = editor.y_min ? Json(*editor.y_min).dump() : "";
    edits.upper[index] = editor.y_max ? Json(*editor.y_max).dump() : "";
    edits.ticks[index] = editor.y_tick_intervals ? std::to_string(editor.y_tick_intervals) : "";
    edits.bins[index] = editor.histogram_bins ? std::to_string(editor.histogram_bins) : "";
    edits.editDirty[index] = false;
    edits.editError[index].clear();
    ++edits.editEpoch[index];
    if (visual.errorKind == "edit" && visual.errorChart == index)
        clearVisualError();
}
msa::charts::Editor proposedChartEditor(int index) {
    const auto &edits = chartEdits();
    auto proposed = edits.drafts[index];
    // Editing wraps within two lines. The chart and vector exports share a one-line title.
    std::replace(proposed.title.begin(), proposed.title.end(), '\n', ' ');
    const auto bound = [](const std::string &value) -> std::optional<double> {
        if (native_ui::trim(value).empty())
            return std::nullopt;
        const double parsed = msa::parse_number(value);
        if (!std::isfinite(parsed))
            throw std::runtime_error("纵轴范围需要有限数值，留空可自动设定范围");
        return parsed;
    };
    const auto count = [](const std::string &value, int low, int high, const char *message) {
        if (native_ui::trim(value).empty())
            return 0;
        try {
            const auto n = msa::parse_integer(native_ui::trim(value));
            if (n >= low && n <= high)
                return static_cast<int>(n);
        } catch (const msa::ConfigError &) {
        }
        throw std::runtime_error(message);
    };
    proposed.y_min = bound(edits.lower[index]);
    proposed.y_max = bound(edits.upper[index]);
    if (proposed.y_min && proposed.y_max && *proposed.y_min >= *proposed.y_max)
        throw std::runtime_error("纵轴下限必须小于上限");
    proposed.y_tick_intervals =
        count(edits.ticks[index], 2, 10, "纵轴刻度间隔数须为 2 至 10 的整数");
    proposed.histogram_bins = count(edits.bins[index], 3, 40, "直方图分箱数须为 3 至 40 的整数");
    if (proposed.title.size() > 600 || proposed.x_label.size() > 300 ||
        proposed.y_label.size() > 300)
        throw std::runtime_error("图表标题或坐标轴名称过长，请精简后应用");
    return proposed;
}
bool applyChartEdits(int index) {
    try {
        auto proposed = proposedChartEditor(index);
        if (const auto *result = insightResult())
            (void)msa::charts::make_scene(*result, msa::charts::all_kinds()[index], proposed, 900,
                                          560);
        visual.undoCharts.at(state.draft.charts.style) = chartEdits();
        visual.autoRange = false;
        chartEdits().editors[index] = std::move(proposed);
        discardChartEdits(index);
        visual.preview.attempted = false;
        state.hint("图表编辑已应用");
        return true;
    } catch (const std::exception &e) {
        chartEdits().editError[index] = e.what();
        visualError("edit", e.what(), "请修正或撤销草稿，再应用编辑。", index);
        return false;
    }
}
bool applyAllChartEdits() {
    const auto *result = insightResult();
    if (!result) return false;
    auto next = chartEdits().editors;
    for (int i = 0; i < 7; ++i) {
        if (!chartEdits().editDirty[i]) continue;
        try {
            next[i] = proposedChartEditor(i);
            (void)msa::charts::make_scene(*result, msa::charts::all_kinds().at(i), next[i], 900, 560);
        } catch (const std::exception &e) {
            visual.selected = i;
            chartEdits().editError[i] = e.what();
            visualError("edit", e.what(), "本次未应用任何草稿，请修正后重试。", i);
            return false;
        }
    }
    visual.undoCharts.at(state.draft.charts.style) = chartEdits();
    chartEdits().editors = std::move(next);
    for (int i = 0; i < 7; ++i)
        if (chartEdits().editDirty[i]) discardChartEdits(i);
    visual.autoRange = false;
    visual.preview.attempted = false;
    state.hint("当前风格的所有草稿已应用");
    return true;
}
void undoChartAction() {
    auto &backup = visual.undoCharts.at(state.draft.charts.style);
    if (!backup) return;
    const auto epoch = chartEdits().editEpoch;
    chartEdits() = std::move(*backup);
    backup.reset();
    for (int i = 0; i < 7; ++i)
        chartEdits().editEpoch[i] = epoch[i] + 1;
    visual.preview.attempted = false;
    visual.autoRange = false;
    clearVisualError();
    state.hint("已撤销上次应用或重置，保留编辑前的外观及草稿");
}
void resetChart(int index, bool remember = true) {
    visual.autoRange = false;
    if (remember) visual.undoCharts.at(state.draft.charts.style) = chartEdits();
    chartEdits().editors[index] = msa::charts::default_editor(msa::charts::all_kinds()[index], activeChartStyle());
    discardChartEdits(index);
    visual.preview.attempted = false;
    if (visual.errorKind == "render" && visual.errorChart == index)
        clearVisualError();
    state.hint("当前图表已恢复默认外观");
}
void resetAllCharts() {
    visual.undoCharts.at(state.draft.charts.style) = chartEdits();
    for (int i = 0; i < 7; ++i)
        resetChart(i, false);
    state.hint("全部图表已恢复默认外观");
}
bool sameChartEditor(const msa::charts::Editor &a, const msa::charts::Editor &b) {
    return a.style == b.style && a.title == b.title && a.x_label == b.x_label && a.y_label == b.y_label &&
           a.primary_color == b.primary_color && a.line_width == b.line_width &&
           a.point_radius == b.point_radius && a.show_grid == b.show_grid &&
           a.show_legend == b.show_legend && a.show_limits == b.show_limits && a.y_min == b.y_min &&
           a.y_max == b.y_max && a.legend_position == b.legend_position &&
           a.marker_shape == b.marker_shape && a.y_tick_intervals == b.y_tick_intervals &&
           a.histogram_bins == b.histogram_bins;
}
const msa::charts::Scene *chartPreview(const msa::Result &result, float width, float height) {
    const auto &edits = chartEdits();
    auto &cache = visual.preview;
    const int i = visual.selected;
    const bool draft = visual.editing && edits.editDirty[i];
    const auto &editor = draft ? edits.drafts[i] : edits.editors[i];
    const std::array<std::string, 4> inputs{edits.lower[i], edits.upper[i], edits.ticks[i],
                                            edits.bins[i]};
    const bool sameData = cache.snapshot == result.export_study;
    if (cache.attempted && sameData && cache.imported == visual.importedSelected &&
        cache.selected == visual.selected && cache.width == width && cache.height == height &&
        cache.draft == draft && (!draft || cache.draftInputs == inputs) &&
        sameChartEditor(cache.editor, editor))
        return cache.scene ? &*cache.scene : nullptr;
    // 仅缓存逻辑坐标的矢量场景。跨屏时按当前像素比例重新排字、绘线，不复用位图。
    if (!sameData)
        cache.snapshot = result.export_study;
    cache.imported = visual.importedSelected;
    cache.selected = visual.selected;
    cache.editor = editor;
    cache.draft = draft;
    cache.draftInputs = inputs;
    cache.draftError.clear();
    cache.width = width;
    cache.height = height;
    cache.attempted = true;
    cache.error.clear();
    cache.scene.reset();
    ++cache.generation;
    cache.inspection = {};
    cache.focusReading = false;
    const int locate = cache.locateGroup;
    cache.locateGroup = -1;
    try {
        const auto kind = msa::charts::all_kinds()[i];
        const auto scene = [&](msa::charts::Editor e) {
            if (visual.autoRange) {
                e.y_min.reset();
                e.y_max.reset();
            }
            return msa::charts::make_scene(result, kind, e, width, height);
        };
        if (draft) {
            try {
                cache.scene = scene(proposedChartEditor(i));
            } catch (const std::exception &e) {
                cache.draftError = e.what();
            }
        }
        if (!cache.scene)
            cache.scene = scene(edits.editors[i]);
        if (locate >= 0) {
            const auto &readings = cache.scene->readings;
            const auto it = std::find_if(readings.begin(), readings.end(),
                                         [locate](const auto &r) { return r.subgroup == locate; });
            if (it == readings.end())
                state.hint("所选子组超出纵轴范围，可临时切换为自动范围", Level::Warning);
            else {
                cache.inspection.pinned = int(it - readings.begin());
                cache.focusReading = true;
            }
        }
        if (visual.errorKind == "render")
            clearVisualError();
    } catch (const std::exception &e) {
        cache.error = e.what();
        visualError("render", e.what(),
                    "请重新绘制、恢复当前图表的默认外观，或切换数据源。",
                    visual.selected);
    }
    return cache.scene ? &*cache.scene : nullptr;
}
