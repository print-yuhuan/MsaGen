#pragma once
void drawChartScene(Ui &u, const std::string &id, const msa::charts::Scene &scene) {
    using P = msa::charts::Primitive;
    u.stack(id)
        .size(scene.width, scene.height)
        .clip()
        .content([&] {
            int n = 0;
            for (const auto &p : scene.items) {
                const auto key = id + ".p" + std::to_string(n++);
                if (p.type == P::Type::Text) {
                    // EUI 按字体设计高度计量，导出按 em 计量。内嵌 Noto CJK 的
                    // hhea 上升/下降值为 1160/-288，每 em 为 1000 个字体单位。
                    constexpr float designHeightPerEm = (1160.f + 288.f) / 1000.f;
                    float size = p.font_size * designHeightPerEm;
                    const int weight = p.emphasis ? 600 : 400;
                    // 纵轴标注靠右，直方图横轴刻度、规格限和柱顶数值居中。
                    // 按渲染字号测宽，完整保留负号、小数和科学记数法的指数。
                    const bool centeredNumber = p.align == P::Align::Center &&
                        (p.text.rfind("LSL ", 0) == 0 || p.text.rfind("USL ", 0) == 0 ||
                         p.text.rfind("LCL ", 0) == 0 || p.text.rfind("UCL ", 0) == 0 ||
                         p.text.rfind("CL ", 0) == 0 ||
                         (p.text.find_first_of("0123456789") != std::string::npos &&
                          p.text.find_first_not_of("0123456789.eE+-<") == std::string::npos));
                    const bool numericLabel = p.align == P::Align::Right || centeredNumber;
                    if (numericLabel) {
                        const float measured = measuredWidth(p.text, size, weight);
                        const float available = std::max(1.f, p.x2 - 1.f / state.pixelScale);
                        if (measured > available)
                            size *= available / measured;
                    }
                    const bool multiline = !numericLabel && !p.emphasis && p.y2 >= 2 * size;
                    auto label =
                        u.text(key)
                            .position(p.x, p.y)
                            .size(p.x2, p.y2)
                            .text(numericLabel || multiline
                                      ? p.text
                                      : labelThatFits(p.text, p.x2, size, weight))
                            .fontFamily(font())
                            .fontSize(size)
                            .fontWeight(weight)
                            .color(p.color)
                            .horizontalAlign(
                                p.align == P::Align::Center  ? eui::HorizontalAlign::Center
                                : p.align == P::Align::Right ? eui::HorizontalAlign::Right
                                                             : eui::HorizontalAlign::Left)
                            .verticalAlign(multiline ? eui::VerticalAlign::Top
                                                     : eui::VerticalAlign::Center)
                            .maxWidth(p.x2)
                            .lineHeight(size)
                            .clip();
                    label.wrap(multiline).build();
                } else if (p.type == P::Type::Rect) {
                    u.rect(key)
                        .position(p.x, p.y)
                        .size(p.x2, p.y2)
                        .color(p.color)
                        .build();
                } else if (p.type == P::Type::Circle) {
                    u.rect(key)
                        .position(p.x - p.x2, p.y - p.x2)
                        .size(p.x2 * 2, p.x2 * 2)
                        .radius(p.x2)
                        .color(p.color)
                        .build();
                } else {
                    const float dx = p.x2 - p.x, dy = p.y2 - p.y;
                    const float length = std::hypot(dx, dy);
                    if (length < .001f)
                        continue;
                    const float nx = -dy / length * p.stroke_width / 2;
                    const float ny = dx / length * p.stroke_width / 2;
                    const int pieces = p.dashed ? std::max(1, int(std::ceil(length / 9))) : 1;
                    for (int j = 0; j < pieces; ++j) {
                        const float a = float(j) / pieces;
                        const float b = p.dashed ? std::min(1.f, (j + .58f) / pieces) : 1.f;
                        const float x1 = p.x + dx * a, y1 = p.y + dy * a;
                        const float x2 = p.x + dx * b, y2 = p.y + dy * b;
                        if (dx == 0 || dy == 0) {
                            // 网格、刻度及参考线按原中心和线宽构造。到渲染时再对齐物理
                            // 像素，包含卡片、嵌套滚动与窗口缩放，虚线分段沿用场景坐标。
                            const float half = p.stroke_width * .5f;
                            const bool vertical = dx == 0;
                            u.rect(key + "." + std::to_string(j))
                                .position(vertical ? x1 - half : std::min(x1, x2),
                                          vertical ? std::min(y1, y2) : y1 - half)
                                .size(vertical ? p.stroke_width : std::abs(x2 - x1),
                                      vertical ? std::abs(y2 - y1) : p.stroke_width)
                                .pixelAligned()
                                .color(p.color)
                                .build();
                            continue;
                        }
                        // EUI shades the entire polygon frame. Bound each stroke to its ink,
                        // including the antialias fringe for dirty-region and scroll clipping.
                        const float padX = std::abs(nx) + 2, padY = std::abs(ny) + 2;
                        const float left = std::min(x1, x2) - padX, top = std::min(y1, y2) - padY;
                        u.polygon(key + "." + std::to_string(j))
                            .position(left, top)
                            .size(std::abs(x2 - x1) + 2 * padX, std::abs(y2 - y1) + 2 * padY)
                            .color(p.color)
                            .points({{x1 + nx - left, y1 + ny - top}, {x2 + nx - left, y2 + ny - top},
                                     {x2 - nx - left, y2 - ny - top}, {x1 - nx - left, y1 - ny - top}})
                            .build();
                    }
                }
            }
            chartInspector(u, id, scene);
        })
        .build();
}
// 图形会话仅由串行导出任务访问，关闭时先等任务退出，再释放会话。
std::shared_ptr<const platform::ChartGraphics> chartGraphics;
void exportVisuals() {
    if (needsImportDecision()) {
        state.hint("请先重算或明确沿用当前报告", Level::Warning);
        return;
    }
    if (visual.busy() || state.busy() || !insightResult())
        return;
    try {
        if (const auto pending = pendingChartExportEdit()) {
            expandPlot(false);
            const int i = *pending;
            if (visual.selected != i)
                visual.editorOffset = 0;
            visual.selected = i;
            visual.editing = true;
            visualError("edit",
                        "「" + std::string(msa::charts::label(msa::charts::all_kinds()[i])) +
                            "」还有未应用的编辑",
                        "请先应用编辑或撤销草稿，再导出。", i);
            return;
        }
        std::vector<msa::charts::Scene> scenes;
        for (int i = 0; i < int(msa::charts::all_kinds().size()); ++i)
            if (chartSelectedForExport(i))
                scenes.push_back(msa::charts::make_scene(
                    *insightResult(), msa::charts::all_kinds()[i], chartEditor(i), 900, 560));
        if (scenes.empty())
            throw std::runtime_error("请至少选择一张组合图表");
        const auto directory = msa::resolve_output_directory(native_ui::trim(state.draft.chartDirectory));
        platform::ChartExportOptions options;
        options.format = static_cast<platform::ChartFormat>(state.draft.charts.format);
        options.columns = state.draft.charts.scope == 0 ? 1 : state.draft.charts.columns + 1;
        options.panel_width = 1200 + state.draft.charts.resolution * 600;
        options.dpi = 144 + state.draft.charts.resolution * 72;
        const int count = int(scenes.size());
        const auto extension = platform::chart_extension(options.format);
        const auto basename = msa::render_study_basename(state.draft.chartFilename,
            msa::FilenameKind::Chart, *insightResult(), insightSource(), std::chrono::system_clock::now(), extension);
        const auto initial = directory / std::filesystem::u8path(basename + extension);
        std::optional<platform::SaveTarget> chosen;
        if (!state.draft.silentCharts) {
            constexpr std::array kinds{platform::ExportKind::Png, platform::ExportKind::Jpeg,
                                       platform::ExportKind::ChartPdf, platform::ExportKind::Svg};
            const auto kind = kinds.at(static_cast<std::size_t>(options.format));
            chosen = platform::chooseExportPath(initial, kind);
            if (!chosen)
                return;
            protectExportSources(chosen->path);
        }
        startVisualExport(false, count, [initial, chosen, scenes = std::move(scenes), options]() mutable {
            // 首次初始化可能与 OpenGL 争用系统资源，浏览图表和导出 SVG 都不需要它。
            if (options.format != platform::ChartFormat::Svg) {
                if (!chartGraphics)
                    chartGraphics = platform::start_chart_graphics();
                options.graphics = chartGraphics;
            }
            return writeVisualExport(initial, chosen, [&](const auto &path, auto policy) {
                platform::export_charts(scenes, path, options, policy);
            });
        });
        clearVisualError();
        state.hint("正在导出 " + std::to_string(count) + " 张图表…");
    } catch (const std::exception &e) {
        visualError("export", e.what(), "请核对图表选择、文件名和目录后重试。");
    }
}
void pollVisuals() {
    if (visual.exporting.ready())
        try {
            const auto path = visual.exporting.take();
            if (visual.errorKind == (visual.exportingReport ? "report" : "export"))
                clearVisualError();
            if (visual.exportingReport) {
                visual.lastReportPath = path;
                state.saved("方法对比报告已导出", path);
            } else {
                visual.lastExportPath = path;
                state.saved("图表已导出", path);
            }
        } catch (const std::exception &e) {
            visualError(visual.exportingReport ? "report" : "export", e.what(),
                        visual.exportingReport ? "可使用当前数据点击「重新导出报告」。"
                                               : "请检查保存位置或修改导出设置后重试。");
        }
}
void stopVisuals() {
    visual.exporting.stop();
    chartGraphics.reset();
}
