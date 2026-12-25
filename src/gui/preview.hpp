#pragma once
struct PreviewColumns {
    int first = 0, count = 0, pages = 0;
    float labelWidth = 0;
};
std::string labelThatFits(const std::string &label, float width, float size, int weight) {
    const float pixels = width * state.pixelScale, pixelSize = size * state.pixelScale;
    const auto metrics = core::TextPrimitive::measureTextMetrics(label, font(), pixelSize, weight);
    if (metrics.width <= pixels)
        return label;
    const float space = pixels - core::TextPrimitive::measureTextWidth("…", font(), pixelSize, weight);
    const auto end = std::upper_bound(metrics.caretX.begin(), metrics.caretX.end(), space);
    const auto length = end == metrics.caretX.begin()
                            ? 0
                            : metrics.byteIndices[std::distance(metrics.caretX.begin(), end) - 1];
    return label.substr(0, length) + "…";
}
PreviewColumns previewColumns(const msa::Result &res, float w, bool fixedPanel) {
    const auto &design = res.config.at("design");
    const int parts = design.at("parts");
    const auto names = msa::operator_names(design);
    float labelWidth = fixedPanel ? 96.f : 106.f;
    for (int i = 0; i < design.at("operators").get<int>(); ++i) {
        const float natural =
            measuredWidth(names[i] + " / " + design.at("replicates").dump(), tableLabelFont) + 16;
        labelWidth = std::max(labelWidth, std::min(w * .38f, natural));
    }
    std::size_t maxDigits = 1;
    for (const auto &row : res.matrix)
        for (double v : row)
            maxDigits = std::max(maxDigits,
                                 msa::fixed(v, res.config["generation"]["decimal_places"]).size());
    const float numericWidth = measuredWidth(std::string(maxDigits, '0'), 17.5f);
    const int cols = std::clamp(
        int((w - labelWidth) / std::max(58.f, numericWidth + 10.f)), 1, parts);
    const int pages = (parts + cols - 1) / cols;
    state.previewPage = std::clamp(state.previewPage, 0, pages - 1);
    const int first = state.previewPage * cols;
    return {first, std::min(cols, parts - first), pages, labelWidth};
}
void preview(Ui &u, float w, const PreviewColumns &columns, float availableHeight) {
    const auto &res = *state.result;
    const int reps = res.config["design"]["replicates"];
    const bool fixedPanel = availableHeight > 0;
    const auto names = msa::operator_names(res.config.at("design"));
    const float labelWidth = columns.labelWidth;
    const float cell = (w - labelWidth) / columns.count;
    const int rows = int(res.matrix.size());
    const float minimumRowHeight = fixedPanel ? 26.f : 34.f;
    const float tableHeight =
        std::max(availableHeight, resultTableHeaderHeight + rows * minimumRowHeight);
    const float cellHeight = (tableHeight - resultTableHeaderHeight) / std::max(1, rows);
    const auto row = [&](int r) {
        const auto id = "previewrow" + std::to_string(r);
        const float rowHeight = r < 0 ? resultTableHeaderHeight : cellHeight;
        u.stack(id + ".wrap")
            .size(w, rowHeight)
            .content([&] {
                u.rect(id + ".bg")
                    .size(w, rowHeight)
                    .color(r < 0   ? tableHeader
                           : r % 2 ? tableStripe
                                   : surface)
                    .radius(r < 0 ? controlRadius : 0.f)
                    .build();
                if (r >= 0 && r % reps == 0)
                    u.rect(id + ".rule").size(w, 1).color(line).build();
                u.row(id)
                    .size(w, rowHeight)
                    .content([&] {
                        std::string label = "操作员 / 次";
                        if (r >= 0) {
                            const auto trial = " / " + std::to_string(r % reps + 1);
                            const float suffixWidth =
                                measuredWidth(trial, tableLabelFont);
                            label = labelThatFits(names[r / reps], labelWidth - 16 - suffixWidth,
                                                  tableLabelFont) + trial;
                        }
                        u.text("rowlabel" + std::to_string(r))
                            .size(labelWidth - 8, rowHeight)
                            .margin(8, 0, 0, 0)
                            .text(label)
                            .fontSize(tableLabelFont)
                            .color(muted)
                            .verticalAlign(eui::VerticalAlign::Center)
                            .clip()
                            .build();
                        for (int c = 0; c < columns.count; ++c)
                            u.text("cell" + std::to_string(r) + "_" + std::to_string(c))
                                .size(cell - 8, rowHeight)
                                .margin(0, 0, 8, 0)
                                .text(r < 0
                                          ? std::to_string(columns.first + c + 1)
                                          : msa::fixed(res.matrix[r][columns.first + c],
                                                       res.config["generation"]["decimal_places"]))
                                .fontSize(r < 0 ? tableLabelFont : tableValueFont)
                                .color(r < 0 ? muted : ink)
                                .horizontalAlign(eui::HorizontalAlign::Right)
                                .verticalAlign(eui::VerticalAlign::Center)
                                .clip()
                                .build();
                    })
                    .build();
            })
            .build();
    };
    u.column("preview.table")
        .size(w, tableHeight)
        .content([&] {
            for (int r = -1; r < rows; ++r)
                row(r);
        })
        .build();
}
