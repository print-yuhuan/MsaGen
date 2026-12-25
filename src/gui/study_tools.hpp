#pragma once
// Plain data crosses the worker boundary. Only the UI thread applies a completed action.
struct StudyFiles {
    BackgroundJob<std::function<void()>> operation;
    std::string error, status;
    bool busy() const { return operation.busy(); }
    void failed(const std::exception &e) {
        error = e.what();
        status.clear();
        state.feedback("文件操作未完成", error, Level::Error);
    }
    template <typename F> void start(const std::string &label, F work) {
        if (busy()) return;
        error.clear();
        status = label;
        operation.start(std::move(work));
    }
    void poll() {
        if (!operation.ready()) return;
        status.clear();
        try { operation.take()(); } catch (const std::exception &e) { failed(e); }
    }
} studyFiles;
bool studyFileBusy() { return studyFiles.busy(); }

void selectWorkspace(int next) {
    const int current = visual.workspace ? visual.workspace : int(visual.comparing);
    if (next == current) return;
    ++visual.selectionRevision;
    visual.exportInfo = false;
    menu = {};
    visual.offset = 0;
    expandPlot(false);
    visual.workspace = next >= 2 ? next : 0;
    if (!visual.workspace)
        switchChartWorkspace(next == 1);
    state.footerMessage.clear();
}
std::string originalFileStatus(const std::filesystem::path &path, const msa::StudyRecord &record) {
    const bool imported = msa::imported_study(record.result);
    if (!imported && !record.receipt.is_object())
        return "未关联导出文件。可查看研究数据与图表。";
    const auto &data = imported ? record.result.source : record.receipt;
    const auto file = std::filesystem::u8path(data.at(imported ? "file" : "data_path").get<std::string>());
    if (file.empty() || file != file.filename() || file.has_root_path() || file.has_parent_path())
        return "来源文件名无效，已跳过核对。";
    const auto candidate = path.parent_path() / file;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(candidate, ec)))
        return "同目录未找到原文件，已使用记录内的测量矩阵。";
    try {
        return msa::sha256(msa::read_file_bytes(candidate, msa::xlsx_read_limit)) == data.at("sha256")
            ? "同目录原文件与保存时的摘要一致。" : "原文件已变化，当前使用记录内的测量矩阵。";
    } catch (const std::exception &) {
        return "无法读取原文件，已使用记录内的测量矩阵。";
    }
}
void readStudyFile(const std::filesystem::path &path) {
    const auto revision = visual.selectionRevision;
    studyFiles.start("正在校验研究记录…", [path, revision] {
        auto record = msa::open_record(path);
        auto original = originalFileStatus(path, record);
        return [path, revision, record = std::move(record), original = std::move(original)]() mutable {
            if (revision != visual.selectionRevision || state.page != Page::Charts) {
                state.log("研究记录校验完成。页面或数据源已切换，已保留当前选择。");
                return;
            }
            selectSecondary(std::move(record.result), path, true);
            visual.workspace = 2;
            visual.recordReceipt = std::move(record.receipt);
            visual.recordDigest = std::move(record.digest);
            visual.originalStatus = std::move(original);
            state.feedback("已只读打开研究记录", "已复算研究记录 " + msa::study_label(*visual.imported));
        };
    });
}
void chooseStudyRecord() {
    if (studyFiles.busy() || state.busy() || visual.busy()) return;
    try {
        const auto path = platform::chooseStudyFile(msa::resolve_output_directory(state.draft.importDirectory),
                                                    L"只读打开研究记录");
        if (path) readStudyFile(*path);
    } catch (const std::exception &e) { studyFiles.failed(e); }
}
bool recordSelected() { return visual.importedSelected && visual.readOnly; }
void saveStudyFile(const std::filesystem::path &path) {
    if (!insightResult() || recordSelected() || dataWrite.busy() || needsImportDecision()) return;
    protectExportSources(path);
    auto study = *insightResult();
    const auto receipt = visual.importedSelected ? Json(nullptr) : state.lastReceipt;
    if (!receipt.is_null())
        study.config["output"] = state.lastOutput;
    studyFiles.start("正在保存研究记录…", [path, study = std::move(study), receipt] {
        msa::save_record(path, study, receipt, msa::ExistingFile::Preserve);
        return [path] { state.saved("已保存研究记录", path); };
    });
}
void saveStudyRecord() {
    if (!insightResult() || studyFiles.busy() || dataWrite.busy() || recordSelected()) return;
    try {
        const auto name = L"MsaGen_Study_" + platform::wide(msa::study_id(*insightResult())) + L".json";
        const auto path = platform::chooseStudyFile(msa::resolve_output_directory(state.draft.directory),
                                                    L"新建研究记录", name);
        if (path) saveStudyFile(*path);
    } catch (const std::exception &e) { studyFiles.failed(e); }
}
bool canReplay() {
    return recordSelected() && visual.imported && !msa::imported_study(*visual.imported) &&
           visual.recordReceipt.is_object();
}
void replayStudyFile(const std::filesystem::path &path) {
    if (!canReplay()) return;
    protectExportSources(path);
    studyFiles.start("正在还原并校验数据…", [path, record = visual.importedPath, digest = visual.recordDigest] {
        msa::replay_data(record, path, msa::ExistingFile::Preserve, digest);
        return [path] { state.saved("还原完成，文件摘要一致", path); };
    });
}
void restoreStudyData() {
    if (studyFiles.busy() || !canReplay()) return;
    try {
        const bool csv = visual.recordReceipt.at("file_type") == "csv";
        const auto target = platform::chooseExportPath(
            visual.importedPath.parent_path() / (csv ? L"MsaGen_Restored.csv" : L"MsaGen_Restored.xlsx"),
            csv ? platform::ExportKind::Csv : platform::ExportKind::Xlsx);
        if (!target) return;
        if (target->policy == msa::ExistingFile::Replace)
            throw msa::ConfigError("还原需要新文件名，已保留现有文件。");
        replayStudyFile(target->path);
    } catch (const std::exception &e) { studyFiles.failed(e); }
}
std::string studyMetric(const Json &metrics, const std::string &key) {
    const auto &value = metrics.at(key);
    if (!value.is_number()) return "—";
    return key == "ndc" ? value.dump() : msa::display::value(value.get<double>(), 3) + "%";
}
std::string studyMeasures(const Json &metrics) {
    return "GRR/TV  " + studyMetric(metrics, "GRR_pct") + "     P/T  " + studyMetric(metrics,"PT_pct") +
        "     ndc  " + studyMetric(metrics, "ndc");
}
void studyFileStatus(Ui &u, float w) {
    if (studyFiles.error.empty() && studyFiles.status.empty()) return;
    section(u, "study.feedback", "", w, [&](float c) {
        if (!studyFiles.error.empty()) {
            paragraph(u, "study.error", studyFiles.error, c, levelColor(Level::Error), 18);
            button(u, "study.dismiss", "知道了", 104, []{ studyFiles.error.clear(); });
        } else
            paragraph(u, "study.progress", studyFiles.status, c, accentInk, 18);
    });
}
void analysisChoice(Ui &u, float w) {
    if (!visual.importedSelected || !visual.imported || visual.readOnly) return;
    refreshImportDifference();
    if (visual.difference.empty()) return;
    section(u, "analysis.pending", "", w, [&](float c) {
        paragraph(u, "analysis.current", visual.keepSnapshot
            ? "已选择沿用当前报告。导出使用上次计算的设置和结果。"
            : "当前报告仍使用上次计算设置。请重算或选择沿用当前报告。", c,
            visual.keepSnapshot ? muted : levelColor(Level::Warning), 18);
        if (visual.showDifference)
            paragraph(u, "analysis.diff", visual.difference, c, fieldInk, 17);
        u.row("analysis.actions").gap(8).content([&] {
            const auto bw = std::min(160.f, (c - 16) / 3);
            button(u, "analysis.diff.toggle", visual.showDifference ? "收起差异" : "查看差异", bw,
                   [] { visual.showDifference = !visual.showDifference; });
            button(u, "analysis.keep", visual.keepSnapshot ? "已沿用" : "沿用报告", bw,
                   [] { visual.keepSnapshot = true; visual.showDifference = false;
                        state.feedback("已沿用当前报告", "已明确沿用上次计算设置。差异为 " + visual.difference); },
                   false, visual.keepSnapshot);
            button(u, "analysis.refresh", bw >= 135 ? "按新设置重算" : "重新计算", bw, reanalyzeInsightData, true, state.busy() || visual.busy());
        }).build();
    });
}
void studyRecords(Ui &u, float w, float viewport) {
    studyFileStatus(u, w);
    section(u, "study.records", "研究记录", w, [&](float c) {
        insightSourceControls(u, "study.dataset", std::min(460.f, c));
        paragraph(u, "study.guide",
                  "保存测量矩阵、分析设置和数据来源。只读打开会核对文件摘要并复算，不会修改本机配置。", c, muted, 18);
    });
    analysisChoice(u, w);
    const auto *study = insightResult();
    if (!study) {
        section(u, "study.placeholder", "", w, [&](float c) {
            const float height = emptyCardHeight(viewport);
            if (state.busy()) {
                pendingGeneration(u, "study.empty", c, height, sheetIllustration(),
                                  "任务结束后，可打开研究记录或保存生成结果。");
                return;
            }
            const bool currentAvailable = visual.importedSelected && state.displayedResult();
            const char *hint = currentAvailable ? "只读打开 JSON 研究记录，或保存已生成的测量数据。"
                                                : "只读打开 JSON 研究记录，或生成、导入数据后保存本次研究。";
            emptyState(u, "study.empty", c, height, sheetIllustration(), "开始复核研究记录", hint, [&] {
                button(u, "study.empty.open", "打开记录", 124, fileCommand(u, chooseStudyRecord),
                       true, studyFiles.busy() || visual.busy());
                if (currentAvailable)
                    button(u, "study.empty.current", "查看当前结果", 144, [] { selectInsightSource(0); });
                else if (visual.importedSelected)
                    importDataButton(u, "study.empty.import", 124);
                else
                    button(u, "study.empty.generate", "前往数据", 124, [] { state.navigate(Page::Data); });
            });
        });
        return;
    }
    section(u, "study.overview", insightLabel(), w, [&](float c) {
        if (recordSelected())
            paragraph(u, "study.record", "只读  ·  " + visual.importedPath.filename().u8string() + "    " +
                      visual.originalStatus, c, accentInk, 18);
        const auto &d = study->config.at("design");
        const auto &a = study->config.at("analysis");
        paragraph(u, "study.design", d.at("operators").dump() + " 人  ×  " + d.at("parts").dump() +
                  " 件  ×  " + d.at("replicates").dump() + " 轮    ·    " +
                  native_ui::option_text(a.at("method")) + "    ·    " +
                  a.at("study_multiplier").dump() + " σ", c, ink, 19);
        paragraph(u, "study.metrics", studyMeasures(study->metrics), c, accentInk, 20);
        if (msa::imported_study(*study)) {
            const auto &source = study->source;
            paragraph(u, "study.source", "来源  ·  " + importedSourceName() + "    " +
                      (source.at("layout") == "long" ? "长表" : "宽表") + "  /  " +
                      source.at("encoding").get<std::string>() + "。导入记录用于复核，不能还原为生成文件。", c, muted, 17);
        } else {
            const auto &receipt = recordSelected() ? visual.recordReceipt : state.lastReceipt;
            const std::string info = receipt.is_object()
                ? "已关联 " + std::filesystem::u8path(receipt.at("data_path").get<std::string>()).filename().u8string() +
                  (recordSelected() ? "。可还原至新文件。" : "。保存记录时将包含本次导出清单。")
                : recordSelected() ? "本记录缺少导出清单，无法还原。"
                                   : "如需逐字节还原，请先导出数据再保存研究记录。";
            paragraph(u, "study.seed", "生成种子  " + std::to_string(study->seed) + "    ·    " + info, c, muted, 17);
        }
        u.row("study.goto").gap(10).content([&] {
            button(u, "study.charts", "查看图表", 118, [] { selectWorkspace(0); });
            button(u, "study.compare", "方法对比", 118, [] { selectWorkspace(1); });
        }).build();
    });
}
