// 由 gui.cpp 在 gui 命名空间、通用控件之后包含。
struct ChartInspection {
    int hovered = -1, pressed = -1, pinned = -1;
    int active() const { return pinned >= 0 ? pinned : hovered; }
};
struct VisualPreview {
    std::shared_ptr<const msa::ExportStudyState> snapshot;
    std::optional<msa::charts::Scene> scene;
    msa::charts::Editor editor;
    int selected = -1;
    float width = 0, height = 0;
    bool attempted = false, imported = false, draft = false;
    std::array<std::string, 4> draftInputs;
    std::string error, draftError;
    unsigned generation = 0;
    ChartInspection inspection;
    int locateGroup = -1;
    bool focusReading = false;
};
struct ComparisonPreview {
    std::shared_ptr<const msa::ExportStudyState> snapshot;
    std::optional<msa::MethodComparison> data;
    std::string error;
    bool expanded = false;
    int filter = 0;
    int focusCell = 0;
    float detailOffset = 0;
};
struct ChartEdits {
    std::array<msa::charts::Editor, 7> editors, drafts;
    std::array<std::string, 7> lower, upper, ticks, bins;
    std::array<bool, 7> editDirty{};
    std::array<std::string, 7> editError;
    std::array<unsigned, 7> editEpoch{};

    explicit ChartEdits(msa::charts::Style style) {
        for (std::size_t i = 0; i < editors.size(); ++i)
            editors[i] = drafts[i] =
                msa::charts::default_editor(msa::charts::all_kinds()[i], style);
    }
};
struct VisualState {
    int selected = 0, editorTab = 0;
    float offset = 0, editorOffset = 0;
    bool importedSelected = false, editing = false, comparing = false, expandedPlot = false;
    std::optional<msa::Result> imported;
    std::shared_ptr<const msa::ExportStudyState> importIdentity;
    unsigned importRevision = 0, selectionRevision = 0;
    bool readOnly = false, keepSnapshot = false, showDifference = false, appendix = false;
    bool returnToDetail = false, focusDetail = false;
    float comparisonOffset = 0, recordsOffset = 0;
    int workspace = 0, returnGroup = -1;
    bool autoRange = false, exportInfo = false;
    std::shared_ptr<const msa::ExportStudyState> labelIdentity;
    std::string label;
    std::array<std::optional<ChartEdits>, 2> undoCharts;
    std::string difference, originalStatus, recordDigest;
    Json recordReceipt;
    std::string importedName, importedSheet;
    std::array<ChartEdits, 2> styles{ChartEdits(msa::charts::Style::Default),
                                     ChartEdits(msa::charts::Style::Origin)};
    std::string errorKind, errorText, recovery;
    std::filesystem::path importedPath;
    std::filesystem::path lastExportPath, lastReportPath;
    int exportingCount = 0, errorChart = -1;
    bool exportingReport = false, reportPdf = true;
    VisualPreview preview;
    ComparisonPreview comparison;
    BackgroundJob<std::filesystem::path> exporting;
    bool busy() const { return exporting.busy(); }
} visual;

enum class ImportStep { Reading, Worksheet, Design, Preview, Mapping, Encoding, Error };
struct PendingStudyImport {
    std::filesystem::path path;
    Json config;
    std::unique_ptr<msa::InputDocument> document;
    msa::ImportOptions options;
    std::optional<msa::Result> candidate;
    std::vector<msa::InputRow> sample;
    msa::ColumnMapping mapping{};
    std::vector<std::string> sheetNames, headers;
    std::string diagnostic;
    int sheetIndex = 0, replicates = 0, field = -1, first = 0;
    ImportStep step = ImportStep::Worksheet;
    unsigned generation = 0;
};
std::optional<PendingStudyImport> pendingImport;
unsigned importStepGeneration = 0;
BackgroundJob<PendingStudyImport> importJob;
Clock::time_point importStarted;
bool studyFileBusy();
bool importUnavailable() {
    return state.busy() || visual.busy() || pendingImport || importJob.busy() || studyFileBusy();
}

msa::charts::Style activeChartStyle() {
    return static_cast<msa::charts::Style>(state.draft.charts.style);
}
ChartEdits &chartEdits() { return visual.styles.at(state.draft.charts.style); }
std::string chartEditId(int index) {
    return "chart.edit." + std::to_string(state.draft.charts.style) + "." + std::to_string(index) +
           "." + std::to_string(chartEdits().editEpoch[index]);
}

// 图表编辑使用相同的表单样式，并保留独立的变更回调。
void localField(Ui &u, const std::string &id, const std::string &label, std::string &value, float w,
                const std::string &hint = "", std::function<void()> changed = {}, bool multiline = false) {
    u.column(id + ".field")
        .width(w)
        .gap(labelGap)
        .content([&] {
            fieldLabel(u, id + ".label", label, w);
            inputControl(u, id, value, w, hint, changed, label, false, multiline);
        })
        .build();
}
const msa::Result *insightResult() {
    if (visual.importedSelected)
        return visual.imported ? &*visual.imported : nullptr;
    return state.displayedResult() ? &*state.result : nullptr;
}
const std::string &insightLabel() {
    const auto *study = insightResult();
    if (study && visual.labelIdentity != study->export_study) {
        visual.labelIdentity = study->export_study;
        visual.label = msa::study_label(*study);
    }
    return visual.label;
}
msa::StudySource insightSource() {
    const auto *r = insightResult();
    return r && msa::imported_study(*r) ? msa::StudySource::ImportedData : msa::StudySource::Generated;
}
std::string importedSourceName() {
    return visual.importedSheet.empty() ? visual.importedName
                                        : visual.importedName + " · " + visual.importedSheet;
}
void clearVisualError() {
    visual.errorKind.clear();
    visual.errorText.clear();
    visual.recovery.clear();
    visual.errorChart = -1;
}
void visualError(const std::string &kind, const std::string &message, const std::string &recovery,
                 int chart = -1) {
    visual.errorKind = kind;
    visual.errorText = message;
    visual.recovery = recovery;
    visual.errorChart = chart;
    if (kind == "import" || kind == "reanalysis" || kind == "report")
        visual.offset = 0;
    if (kind == "report")
        state.feedback("方法对比报告导出失败", message, Level::Error, LogAction::Chart);
    else
        state.feedback("图表操作未完成，请查看页面提示", message + "。" + recovery, Level::Warning,
                       kind == "import" ? LogAction::Import : LogAction::Chart);
}
void protectExportSources(const std::filesystem::path &path) {
    if ((!visual.importedPath.empty() && msa::same_file_path(path, visual.importedPath)) ||
        msa::is_config_file(path))
        throw msa::ConfigError("导出路径与输入数据文件或配置文件相同，请另选文件名");
}
template <typename Writer>
std::filesystem::path writeVisualExport(const std::filesystem::path &initialPath,
                                        const std::optional<platform::SaveTarget> &chosen,
                                        Writer write) {
    if (chosen) {
        write(chosen->path, chosen->policy);
        return chosen->path;
    }
    for (int i = 0; i < 10000; ++i) {
        auto path = initialPath;
        if (i)
            path.replace_filename(initialPath.stem().wstring() + L"_" + std::to_wstring(i) +
                                 initialPath.extension().wstring());
        if (std::filesystem::exists(path))
            continue;
        try {
            write(path, msa::ExistingFile::Preserve);
            return path;
        } catch (const msa::FileExistsError &) {
            // 其他导出可能在路径检查后先提交了同名文件。
        }
    }
    throw std::runtime_error("同名文件过多，请修改文件名或目录");
}
template <typename Writer>
void startVisualExport(bool report, int chartCount, Writer write) {
    visual.exporting.start(std::move(write));
    visual.exportingReport = report;
    visual.exportingCount = chartCount;
}
int selectedChartCount() {
    return state.draft.charts.scope == 0
               ? 1
               : int(std::count(state.draft.charts.included.begin(), state.draft.charts.included.end(), true));
}
bool chartSelectedForExport(int index) {
    return state.draft.charts.scope == 0 ? index == visual.selected : state.draft.charts.included[index];
}
std::optional<int> pendingChartExportEdit() {
    for (int i = 0; i < int(chartEdits().editDirty.size()); ++i)
        if (chartSelectedForExport(i) && chartEdits().editDirty[i])
            return i;
    return {};
}
const std::vector<std::string> chartFormatLabels{"PNG", "JPEG", "PDF", "SVG"};
void expandPlot(bool expand) {
    visual.expandedPlot = expand;
    visual.offset = 0;
    visual.preview.inspection = {};
    menu.id.clear();
    if (expand)
        visual.editing = false;
}
std::string chartFooterSummary(float room) {
    const bool brief = room < 180;
    if (visual.busy())
        return brief ? "正在导出…" : visual.exportingReport ? "正在导出方法对比报告…"
                                      : "正在导出 " + std::to_string(visual.exportingCount) + " 张图表…";
    if (!visual.errorText.empty())
        return brief ? "操作未完成" : visual.errorKind == "report" ? "方法对比报告导出失败" : "图表操作未完成，请查看页面提示";
    if (!insightResult())
        return brief ? "待载入数据" : "请先生成或导入数据";
    if (visual.importedSelected && !visual.difference.empty() && !visual.keepSnapshot)
        return brief ? "设置有变动" : "当前报告仍使用上次计算设置";
    if (visual.comparing)
        return brief ? (state.draft.silentReport ? "静默保存" : "另存为")
                     : (state.draft.silentReport ? "方法对比 · 静默保存" : "方法对比 · 另存为");
    if (visual.preview.inspection.pinned >= 0)
        return brief ? "已固定读数" : room < 315 ? "方向键切换　·　Esc 取消固定"
                                                  : "方向键切换读数　·　Ctrl+C 复制　·　Esc 取消固定";
    if (pendingChartExportEdit())
        return brief ? "编辑待应用" : state.draft.charts.scope == 0 ? "当前图表有待应用的编辑" : "待导出的组合含未应用的编辑";
    const auto &format = chartFormatLabels.at(state.draft.charts.format);
    if (brief)
        return room < 84 ? format : format + (state.draft.charts.scope ? " · 组合" : " · 单图");
    if (state.draft.charts.scope == 0 && visual.expandedPlot)
        return format + " · " + (visual.importedSelected ? importedSourceName() : "当前生成结果");
    if (state.draft.charts.scope == 0) {
        const auto label = format + " · 单图 · " + msa::charts::label(msa::charts::all_kinds()[visual.selected]);
        const auto hint = label + "　悬停查看读数，单击固定";
        return measuredWidth(hint, 16.5f) <= room ? hint : label;
    }
    const auto count = selectedChartCount();
    return count ? format + " · 组合 " + std::to_string(count) + " / 7 张图表"
                 : "请在图表选项中勾选要导出的图表";
}
#include "import_flow.hpp"
void exportComparisonReportAs(bool pdf) {
    if (needsImportDecision()) {
        state.hint("请先重算或明确沿用当前报告", Level::Warning);
        return;
    }
    visual.reportPdf = pdf;
    const auto *result = insightResult();
    if (!result || state.busy() || visual.busy())
        return;
    try {
        const auto directory = msa::resolve_output_directory(native_ui::trim(state.draft.reportDirectory));
        const auto source = insightSource();
        const auto extension = pdf ? ".pdf" : ".html";
        const auto basename = msa::render_study_basename(state.draft.reportFilename,
            msa::FilenameKind::ComparisonReport, *result, source, std::chrono::system_clock::now(), extension);
        const auto initial = directory / std::filesystem::u8path(basename + extension);
        std::optional<platform::SaveTarget> chosen;
        if (!state.draft.silentReport) {
            chosen = platform::chooseExportPath(initial, pdf ? platform::ExportKind::ReportPdf
                                                        : platform::ExportKind::Html);
            if (!chosen)
                return;
            visual.reportPdf = chosen->format == platform::ExportKind::ReportPdf;
            protectExportSources(chosen->path);
        }
        const std::string name = source == msa::StudySource::ImportedData ? importedSourceName() : "";
        startVisualExport(true, 0, [initial, chosen, snapshot = *result, source, name, style = activeChartStyle(), appendix = visual.appendix] {
            return writeVisualExport(initial, chosen, [&](const auto &path, auto policy) {
                msa::write_comparison_report(path, snapshot, source, name, policy, style, appendix);
            });
        });
        if (visual.errorKind == "report")
            clearVisualError();
        state.hint("正在导出方法对比报告…");
    } catch (const std::exception &e) {
        visualError("report", e.what(), "请检查保存位置、文件名和当前数据源后重试。");
    }
}
void exportComparisonReport() { exportComparisonReportAs(state.draft.reportFormat == 0); }
void importInsightData() {
    if (pendingImport || state.busy() || visual.busy()) return;
    if (importJob.busy() || studyFileBusy()) {
        state.hint("正在完成文件读取，请稍后再试");
        return;
    }
    const auto showCharts = [] {
        if (state.page == Page::Data) {
            visual.offset = 0;
            state.navigate(Page::Charts);
        }
    };
    try {
        const auto directory = msa::resolve_output_directory(native_ui::trim(state.draft.importDirectory));
        const auto name = msa::render_basename(state.draft.importFilename, msa::FilenameKind::Import,
            native_ui::filename_options(state.draft), insightResult(), insightSource(),
            std::chrono::system_clock::now(), "");
        if (const auto path = platform::chooseImportData(directory, name)) {
            loadInsightData(*path);
            if (!pendingImport && !visual.errorText.empty()) showCharts();
        }
    } catch (const std::exception &e) {
        showCharts();
        visualError("import", e.what(), "请重新选择 CSV 或 XLSX 文件。");
    }
}
void importDataButton(Ui &u, const std::string &id, float width, bool primary) {
    button(u, id, "导入数据", width, fileCommand(u, [&u, id] {
        importInsightData();
        if (pendingImport) u.state<std::string>("import.returnFocus") = id + ".bg";
    }), primary, importUnavailable());
}
constexpr float chartSourceHeight = 44, chartSourceControlsMin = 310,
                chartSourcePairWidth = 500, chartSourceInlineWidth = 910;
void selectInsightSource(int index) {
    const bool imported = index == 1;
    if (visual.importedSelected == imported) return;
    ++visual.selectionRevision;
    visual.exportInfo = false;
    visual.importedSelected = imported;
    visual.returnToDetail = visual.autoRange = false;
    visual.preview.attempted = false;
    visual.offset = 0;
    menu.id.clear();
    clearVisualError();
}
void insightSourceControls(Ui &u, const std::string &id, float w) {
    constexpr float importWidth = 118;
    const auto source = [&](float width) {
        segments(
            u, id + ".source", {"当前结果", visual.readOnly ? "只读记录" : "已导入数据"}, visual.importedSelected ? 1 : 0, width,
            selectInsightSource, controlHeight, true);
    };
    const auto importButton = [&](float width) {
        importDataButton(u, id + ".import", width);
    };
    if (w >= chartSourceControlsMin)
        u.row(id)
            .width(w)
            .gap(sectionGap)
            .content([&] {
                source(w - importWidth - sectionGap);
                importButton(importWidth);
            })
            .build();
    else {
        source(w);
        importButton(w);
    }
}
void insightSourceSummary(Ui &u, const std::string &id, float w) {
    std::string heading = "数据源";
    std::string summary = visual.importedSelected ? "尚未导入数据"
                          : state.status == Status::Cancelling ? "正在取消生成…"
                          : state.busy()          ? "正在生成测量数据…"
                          : state.result          ? "研究参数已修改"
                                                  : "暂无生成结果";
    const char *color = muted;
    if (const auto *result = insightResult()) {
        try {
            const auto &config = result->config;
            const std::string method =
                config.at("analysis").at("method") == "crossed_anova" ? "ANOVA" : "Xbar-R";
            std::size_t count = 0;
            for (const auto &row : result->matrix)
                count += row.size();
            if (visual.importedSelected && !visual.importedName.empty())
                heading = visual.importedSheet.empty() ? visual.importedName
                                                       : visual.importedSheet + " · " + visual.importedName;
            else if (!visual.importedSelected)
                heading = "模拟测量数据";
            if (visual.importedSelected && visual.readOnly)
                heading = "只读  ·  " + msa::study_label(*result);
            const auto &design = config.at("design");
            const auto operators = design.at("operators").dump();
            summary = method + " · " + operators + " 人 × " + design.at("parts").dump() +
                      " 件 × " + design.at("replicates").dump() + " 次 · " + std::to_string(count) + " 条";
            if (measuredWidth(summary, 16) > w)
                summary = method + " · " + operators + " 人 · " + std::to_string(count) + " 条记录";
            if (measuredWidth(summary, 16) > w)
                summary = method + " · " + std::to_string(count) + " 条记录";
        } catch (const std::exception &) {
            summary = "研究信息不完整，请重新生成或导入";
            color = levelColor(Level::Error);
        }
    }
    // 文件名与研究摘要各占一行，切换来源时预览保持原位。
    u.column(id + ".note")
        .size(w, chartSourceHeight)
        .content([&] {
            u.text(id + ".name")
                .size(w, 23)
                .text(labelThatFits(heading, w, controlFont, 600))
                .accessibleName(heading)
                .fontSize(controlFont)
                .fontWeight(600)
                .color(ink)
                .verticalAlign(eui::VerticalAlign::Center)
                .build();
            u.text(id + ".summary")
                .size(w, chartSourceHeight - 23)
                .text(labelThatFits(summary, w, 16))
                .fontSize(16)
                .color(color)
                .verticalAlign(eui::VerticalAlign::Center)
                .build();
        })
        .build();
}
#include "chart_editor.hpp"
#include "chart_inspector.hpp"

#include "chart_render.hpp"
#include "chart_appearance.hpp"
#include "chart_recovery.hpp"
#include "options_charts.hpp"
#include "comparison.hpp"
#include "study_tools.hpp"
#include "batch.hpp"
#include "chart_details.hpp"
void chartSourceCard(Ui &u, float w) {
    section(u, "charts.source", "", w, [&](float c) {
        const auto summary = [&](float width) {
            constexpr float icon = 36, spacing = 10;
            const bool ready = insightResult() != nullptr;
            u.row("charts.source.details")
                .size(width, chartSourceHeight)
                .alignItems(eui::Align::CENTER)
                .gap(spacing)
                .content([&] {
                    u.stack("charts.source.heading")
                        .size(icon, icon)
                        .content([&] {
                            u.rect("charts.source.tile")
                                .size(icon, icon)
                                .color(ready ? greenWash : blueWash)
                                .radius(10)
                                .build();
                            platform::icons::draw(u, "charts.source.icon", symbols::source(symbols::Mark::Data),
                                                  7, 7, 22, state.pixelScale, eui::Color(ready ? green : accentInk));
                        })
                        .build();
                    insightSourceSummary(u, "charts.dataset", width - icon - spacing);
                })
                .build();
        };
        const auto actions = [&](float width) {
            u.row("charts.dataset.actions")
                .width(width)
                .gap(12)
                .content([&] {
                    const float bw = std::min(188.f, (width - 12) / 2);
                    if (recordSelected())
                        actionButton(u, "charts.record.details", symbols::Mark::Study,
                                     "查看研究记录", bw, [] { selectWorkspace(2); });
                    else if (visual.importedSelected)
                        actionButton(u, "charts.dataset.reanalyze", symbols::Mark::Refresh,
                                     "按新设置重算", bw, reanalyzeInsightData, false,
                                     state.busy() || !visual.imported);
                    else
                        actionButton(u, "charts.dataset.data", symbols::Mark::Data,
                                     insightResult() ? "查看测量数据" : "前往数据", bw,
                                     [] { state.navigate(Page::Data); });
                    if (visual.comparing)
                        actionButton(u, "charts.dataset.folder", symbols::Mark::Files, "上次报告目录",
                                     bw, [] { openLastVisualDirectory(true); }, false,
                                     visual.lastReportPath.empty());
                    else
                        actionButton(u, "charts.dataset.report", symbols::Mark::Export,
                                     visual.busy() && visual.exportingReport ? "报告导出中…"
                                                                            : "导出方法对比报告",
                                     bw, fileCommand(u, exportComparisonReport), false,
                                     visual.busy() || state.busy() || !insightResult() || needsImportDecision());
                })
                .build();
        };
        if (c >= chartSourceInlineWidth) {
            constexpr float actionWidth = 328, controlWidth = 344, gap = 20;
            u.row("charts.source.toolbar")
                .width(c)
                .gap(gap)
                .alignItems(eui::Align::CENTER)
                .content([&] {
                    summary(c - actionWidth - controlWidth - 2 * gap);
                    insightSourceControls(u, "charts.dataset", controlWidth);
                    actions(actionWidth);
                })
                .build();
            return;
        }
        if (c >= chartSourcePairWidth) {
            const float controlWidth = std::clamp(c * .5f, chartSourceControlsMin, 380.f);
            u.row("charts.source.toolbar")
                .width(c)
                .gap(16)
                .alignItems(eui::Align::CENTER)
                .content([&] {
                    summary(c - controlWidth - 16);
                    insightSourceControls(u, "charts.dataset", controlWidth);
                })
                .build();
        } else {
            summary(c);
            insightSourceControls(u, "charts.dataset", c);
        }
        actions(c);
    });
}
constexpr float chartToolbarHeight = 42;

void chartPreviewToolbar(Ui &u, float w) {
    static const auto names = [] {
        std::vector<std::string> labels;
        for (const auto kind : msa::charts::all_kinds())
            labels.emplace_back(msa::charts::label(kind));
        return labels;
    }();
    static const std::vector<std::string> quick{
        "变异分量", "部件读数", "操作员", "极差图", "均值图", "交互图", "直方图"};
    constexpr float gap = 10, editWidth = 112, badgeWidth = 96;
    const bool draft = chartEdits().editDirty[visual.selected];
    const auto controls = [&](float width) {
        if (visual.comparing) {
            constexpr float copyWidth = 128;
            const float labelWidth = width - copyWidth - gap;
            const std::string caption = labelWidth < 430 ? "差值 = ANOVA − Xbar-R"
                : "同一组读数    ·    差值 = ANOVA − Xbar-R    ·    百分比差值用百分点";
            u.text("compare.title").size(labelWidth, 36)
                .text(labelThatFits(caption, labelWidth, 18, 600)).accessibleName(caption).color(ink)
                .fontSize(18).fontWeight(600).verticalAlign(eui::VerticalAlign::Center).build();
            button(u, "compare.copy", "复制对比表", copyWidth, copyComparisonTable, false,
                   !insightResult() || !visual.comparison.data);
            return;
        }
        const bool goBack = visual.returnToDetail && insightResult() &&
                            visual.comparison.snapshot == insightResult()->export_study;
        const float picker = width - editWidth - gap;
        const bool quickTabs = picker >= 560;
        const bool badgeFits = picker >= (quickTabs ? 560 : 210) + gap + badgeWidth;
        const float pickerWidth = picker - (badgeFits ? badgeWidth + gap : 0.f);
        if (quickTabs)
            segments(u, "charts.quick", quick, visual.selected, pickerWidth, selectChart);
        else
            combo(u, "charts.kind", names, visual.selected, pickerWidth, selectChart);
        if (badgeFits) {
            if (draft)
                badge(u, "charts.preview.state",
                      !visual.editing || !insightResult() ? "草稿待应用"
                      : !visual.preview.draftError.empty() ? "显示已应用" : "草稿预览", badgeWidth,
                      levelColor(Level::Warning), levelSurface(Level::Warning));
            else
                badge(u, "charts.preview.style",
                      state.draft.charts.style ? "Origin 风格" : "默认风格", badgeWidth,
                      muted, surfaceSoft);
        }
        if (goBack) {
            button(u, "charts.back.detail", "返回明细", editWidth, returnFromControlChart, true);
            return;
        }
        actionButton(u, "charts.edit", symbols::Mark::Edit,
                     visual.editing ? "收起编辑" : draft ? "继续编辑" : "编辑图表", editWidth,
                     [] {
                         expandPlot(false);
                         visual.editing = !visual.editing;
                     });
    };
    u.row("charts.preview.toolbar")
        .size(w, chartToolbarHeight).gap(gap).alignItems(eui::Align::CENTER)
        .content([&] { controls(w); }).build();
}

void chartEmptyState(Ui &u, float w, float h) {
    const bool imported = visual.importedSelected;
    if (state.busy()) {
        const char *hint = imported ? "任务结束后，可导入 CSV 或 XLSX 文件。"
                           : visual.comparing ? "完成后将显示两种方法的对比结果。"
                                              : "完成后将显示所选图表。";
        pendingGeneration(u, "charts.empty", w, h, sheetIllustration(), hint);
        return;
    }
    const bool currentAvailable = imported && state.displayedResult();
    const bool loadedAvailable = !imported && visual.imported.has_value();
    const char *title = imported ? (visual.comparing ? "导入测量数据以比较方法" : "导入测量数据以查看图表")
                        : state.result ? "研究设置已改动，请重新生成"
                                       : "先准备测量数据";
    const char *hint = currentAvailable ? "选择 CSV 或 XLSX 文件，或使用已生成的测量数据。"
                       : loadedAvailable ? "在「数据」页生成测量值，或查看已载入的研究数据。"
                       : imported ? "选择 CSV 或 XLSX 文件，或前往「数据」页生成测量值。"
                                  : "在「数据」页生成测量值，或导入 CSV 或 XLSX 文件。";
    emptyState(u, "charts.empty", w, h, sheetIllustration(), title, hint, [&] {
        if (imported)
            importDataButton(u, "charts.empty.import", 128, true);
        if (currentAvailable)
            button(u, "charts.empty.current", "查看当前结果", 144, [] { selectInsightSource(0); });
        else
            button(u, "charts.empty.generate", "前往数据", 128, [] { state.navigate(Page::Data); }, !imported);
        if (loadedAvailable)
            button(u, "charts.empty.loaded", visual.readOnly ? "查看只读记录" : "查看已导入数据",
                   156, [] { selectInsightSource(1); });
        else if (!imported)
            importDataButton(u, "charts.empty.import", 128);
    });
}
std::string chartMeasureKey(float w, float h) {
    // 导入决策、草稿、错误和导出摘要可能改变段落数量或换行，保持实时测量。
    if (visual.workspace || visual.importedSelected || visual.exportInfo || !visual.errorKind.empty())
        return {};
    const auto *result = insightResult();
    if (!result) return {};
    const auto key = formMeasureKey(w, h);
    if (key.empty()) return {};
    if (visual.comparing) {
        const auto &comparison = visual.comparison;
        if (comparison.snapshot != result->export_study || !comparison.data) return {};
        return key + "/compare/" + std::to_string(comparison.filter) +
               (comparison.expanded ? "/details" : "/summary") + (visual.appendix ? "/extra" : "");
    }
    const auto &preview = visual.preview;
    if (visual.editing || !preview.attempted || !preview.scene || preview.draft ||
        preview.snapshot != result->export_study || preview.selected != visual.selected)
        return {};
    return key + "/chart/" + std::to_string(preview.generation) +
           (visual.expandedPlot ? "/expanded" : "") + (visual.returnToDetail ? "/return" : "");
}
void chartScroll(Ui &u, float w, float h) {
    if (visual.expandedPlot && (!insightResult() || visual.comparing))
        expandPlot(false);
    components::scrollView(u, "charts.scroll")
        .size(w, h)
        .contentKey(chartMeasureKey(w, h))
        .offset(visual.offset)
        .theme(tokens())
        .reserveScrollbar()
        .scrollbarGap(scrollGutter)
        .transition(transition())
        .onChange([](float y) {
            visual.offset = y;
            visual.preview.inspection.hovered = -1;
            menu.id.clear();
        })
        .content([h, &u](Ui &v, float cw, float) {
            v.column("charts.content")
                .width(cw)
                .gap(sectionGap)
                .padding(0, 0, 0, sectionGap)
                .content([&] {
                    if (visual.workspace == 2) {
                        studyRecords(v, cw, h);
                        return;
                    }
                    if (visual.workspace == 3) {
                        batchPanel(v, cw, h);
                        return;
                    }
                    if (!visual.expandedPlot) chartSourceCard(v, cw);
                    analysisChoice(v, cw);
                    reviewExport(v, cw, visual.comparing);
                    const bool sourceError = visual.errorKind == "import" ||
                                             visual.errorKind == "reanalysis" ||
                                             visual.errorKind == "report";
                    if (sourceError)
                        visualRecovery(v, cw);
                    const auto *result = insightResult();
                    if (visual.comparing) {
                        const auto *data = result ? comparisonPreview(*result) : nullptr;
                        section(v, "compare.preview", "", cw, [&](float c) {
                            chartPreviewToolbar(v, c);
                            if (!result)
                                chartEmptyState(v, c, emptyCardHeight(h - chartToolbarHeight - sectionGap));
                            else if (data)
                                comparisonMetrics(v, c, *data);
                            else {
                                paragraph(v, "compare.error", "暂时无法比较两种方法。" +
                                          visual.comparison.error, c, levelColor(Level::Error), 18);
                                button(v, "compare.retry", "重新计算", 130,
                                       [] { visual.comparison.snapshot.reset(); });
                            }
                        });
                        if (data) {
                            comparisonOptions(v, cw, *result);
                            comparisonEvidence(v, cw, *data);
                        }
                        if (!sourceError)
                            visualRecovery(v, cw);
                        return;
                    }
                    const bool sideBySide = visual.editing && cw >= 950;
                    constexpr float editorWidth = 360;
                    const float previewWidth = sideBySide ? cw - editorWidth - sectionGap : cw;
                    // 与 section() 的边距同步。断行占用固定行高，数据源和草稿状态不改变画布尺寸。
                    const auto inset = [](float width) { return width < 610 ? resultInset : 20.f; };
                    const float sourceWidth = cw - 2 * inset(cw);
                    const float sourceHeight = 2 * inset(cw) + chartSourceHeight +
                        (sourceWidth < chartSourceInlineWidth ? controlHeight + sectionGap : 0.f) +
                        (sourceWidth < chartSourcePairWidth ? controlHeight + sectionGap : 0.f) +
                        (sourceWidth < chartSourceControlsMin ? controlHeight + sectionGap : 0.f);
                    const float toolbarHeight = chartToolbarHeight;
                    const float previewHeader = 2 * inset(previewWidth) + toolbarHeight + sectionGap;
                    const float plotHeight = visual.expandedPlot
                        ? std::clamp(h - previewHeader - sectionGap, 304.f, 1440.f)
                        : std::clamp(h - sourceHeight - previewHeader - 2 * sectionGap, 304.f, 820.f);
                    auto preview = [&](float width) {
                        section(v, "charts.preview", "", width, [&](float c) {
                            const auto *scene = result ? chartPreview(*result, c, plotHeight) : nullptr;
                            chartPreviewToolbar(v, c);
                            if (result) {
                                if (scene) {
                                    // The scroll view first builds a separate tree to measure its
                                    // contents. Only the fixed-size plot frame affects that layout.
                                    if (&v == &u)
                                        drawChartScene(v, "plot." + std::to_string(visual.selected),
                                                       *scene);
                                    else
                                        v.stack("charts.measure").size(scene->width, scene->height).build();
                                    chartNotes(v, c, *scene);
                                } else
                                    v.column("charts.invalid.panel")
                                        .size(c, plotHeight)
                                        .justifyContent(eui::Align::CENTER)
                                        .content([&] {
                                            paragraph(v, "charts.invalid",
                                                      "暂时无法绘制图表，请查看下方提示。", c,
                                                      levelColor(Level::Error), 18);
                                        })
                                        .build();
                            } else
                                chartEmptyState(v, c, std::clamp(h - previewHeader - sectionGap,
                                                                 180.f, plotHeight));
                        });
                    };
                    if (sideBySide)
                        v.row("charts.layout")
                            .width(cw)
                            .gap(sectionGap)
                            .content([&] {
                                const float editorViewport = plotHeight + previewHeader -
                                    2 * inset(editorWidth) - sectionTitleHeight - sectionGap;
                                preview(previewWidth);
                                chartAppearance(v, editorWidth, editorViewport);
                            })
                            .build();
                    else {
                        preview(cw);
                        if (visual.editing)
                            chartAppearance(v, cw);
                    }
                    if (!sourceError)
                        visualRecovery(v, cw);
                })
                .build();
        })
        .build();
}

void chartsPage(Ui &u, float w, float h) {
    if (visual.expandedPlot && insightResult() && !visual.workspace && !visual.comparing) {
        chartScroll(u, w, h);
        return;
    }
    const int active = visual.workspace ? visual.workspace : int(visual.comparing);
    const float tabs = std::min(w, 512.f);
    u.column("charts.workspace.page").size(w, h).gap(sectionGap).content([&] {
        u.row("charts.header").size(w, controlHeight).gap(16).alignItems(eui::Align::CENTER).content([&] {
            segments(u, "charts.workspace", {"图表浏览", "方法对比", "研究记录", "批量分析"},
                     active, tabs, selectWorkspace, controlHeight, true);
            const auto *study = insightResult();
            if (w > tabs + 244 && study && active != 3)
                text(u, "charts.identity", insightLabel(), w - tabs - 16, 38, 12, muted);
        }).build();
        chartScroll(u, w, h - controlHeight - sectionGap);
    }).build();
    if (visual.focusDetail && visual.comparing && !visual.workspace) {
        const auto id = "compare.locate." + std::to_string(visual.comparison.focusCell);
        if (u.find(id)) u.requestFocus(id);
        visual.focusDetail = false;
    }
}
