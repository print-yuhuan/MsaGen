#pragma once
struct BatchState {
    std::atomic<bool> cancel{false};
    std::atomic<std::size_t> processed{0};
    std::vector<msa::BatchInput> entries;
    std::string unit, error;
    Json config, report;
    int tab = 0, page = 0;
    unsigned epoch = 0;
    bool manifest = false;
    BackgroundJob<Json> job;
    bool busy() const { return job.busy(); }
    void stop() {
        cancel = true;
        job.stop();
    }
    void replace(std::vector<msa::BatchInput> next, bool fromManifest) {
        if (busy() || next.empty()) return;
        if (next.size() > msa::batch_limit)
            throw msa::ConfigError("一次可选择 1～256 份测量文件。");
        entries = std::move(next);
        manifest = fromManifest;
        report = config = nullptr;
        tab = page = 0;
        ++epoch;
        error.clear();
        visual.offset = 0;
    }
    void start(bool retry) {
        if (busy() || entries.empty() || studyFiles.busy() || state.busy()) return;
        if (retry && !report.is_object()) return;
        try {
            if (!retry) {
                config = native_ui::to_config(state.draft, native_ui::ConfigUse::DataImport);
                if (!manifest) for (auto &item : entries) item.unit = native_ui::trim(unit);
            }
            cancel = false;
            processed = 0;
            error.clear();
            job.start([this, list = entries, snapshot = config, resume = retry ? report : Json(nullptr)] {
                auto last = Clock::now();
                return msa::analyze_batch(list, snapshot, &cancel, [this, &last](std::size_t count) {
                    processed = count;
                    const auto now = Clock::now();
                    if (now - last >= std::chrono::milliseconds(50)) {
                        last = now;
                        app::requestUpdate();
                    }
                }, resume);
            });
            state.hint(retry ? "正在重试失败和未处理项…" : "正在逐文件复核…");
        } catch (const std::exception &e) {
            error = e.what();
            state.feedback("批量分析未启动", error, Level::Error);
        }
    }
    void poll() {
        if (!job.ready()) return;
        try {
            report = job.take();
            tab = page = 0;
            const bool stopped = report.at("cancelled");
            const auto notice = std::string(stopped ? "已取消" : "分析结束") +
                "  ·  完成 " + report.at("completed").dump() + "  ·  失败 " +
                report.at("failed").dump() + "  ·  未处理 " + std::to_string(report.at("pending").size());
            state.feedback(notice, notice, stopped || !report.at("failures").empty() ? Level::Warning : Level::Info);
        } catch (const std::exception &e) {
            error = e.what();
            state.feedback("批量分析未完成", error, Level::Error);
        }
    }
} batch;

void chooseBatch(bool manifest) {
    if (batch.busy() || studyFiles.busy()) return;
    try {
        const auto directory = msa::resolve_output_directory(state.draft.importDirectory);
        if (manifest) {
            if (auto path = platform::chooseStudyFile(directory, L"打开批量分析清单"))
                studyFiles.start("正在读取清单…", [path = *path] {
                    auto items = msa::read_manifest(path);
                    return [items = std::move(items)]() mutable { batch.replace(std::move(items), true); };
                });
        } else {
            std::vector<msa::BatchInput> entries;
            for (const auto &path : platform::chooseStudies(directory)) entries.push_back({path, {}, {}});
            batch.replace(std::move(entries), false);
        }
    } catch (const std::exception &e) { studyFiles.failed(e); }
}
void exportBatch() {
    if (studyFiles.busy() || batch.busy() || batch.report.is_null()) return;
    try {
        if (auto path = platform::chooseStudyFile(msa::resolve_output_directory(state.draft.reportDirectory),
                                                  L"导出批量明细与失败清单", L"MsaGen_Batch.json")) {
            protectExportSources(*path);
            studyFiles.start("正在写入批量明细…", [path = *path, items = batch.entries, report = batch.report] {
                msa::save_batch(path, report, items);
                return [path] { state.saved("明细与失败清单已保存", path); };
            });
        }
    } catch (const std::exception &e) { studyFiles.failed(e); }
}
void batchResults(Ui &u, float w) {
    const auto &r = batch.report;
    const bool ready = r.is_object();
    section(u, "batch.results", ready ? "分析明细" : "待分析文件", w, [&](float c) {
        if (ready) {
            paragraph(u, "batch.counts", "完成 " + r.at("completed").dump() +
                      "    ·    失败 " + r.at("failed").dump() + "    ·    未处理 " +
                      std::to_string(r.at("pending").size()) + "    ·    " +
                      native_ui::option_text(r.at("analysis").at("method")), c, ink, 19);
            segments(u, "batch.tabs", {"文件", "分组趋势", "待处理"}, batch.tab, std::min(c, 426.f),
                     [](int i) { batch.tab = i; batch.page = 0; });
        }
        std::vector<std::size_t> list;
        const bool grouped = ready && batch.tab == 1;
        if (grouped) {
            for (std::size_t i = 0; i < r.at("groups").size(); ++i) list.push_back(i);
            paragraph(u, "batch.criteria", "仅当单位、设计、规格及分析口径相同且有多份结果时，按清单顺序显示 GRR/TV 趋势。", c, muted, 17);
        } else {
            for (std::size_t i = 0; i < batch.entries.size(); ++i)
                if (!ready || batch.tab != 2 || r.at("items").at(i).at("status") != "completed")
                    list.push_back(i);
        }
        if (list.empty()) {
            emptyState(u, "batch.none", c, 204, searchIllustration(),
                       grouped ? "暂无可分组的结果" : "所有文件都已处理",
                       grouped ? "请查看各文件的分析状态，处理失败或未完成的项目。"
                               : "本批次没有失败或未处理的文件。", [&] {
                button(u, "batch.none.files", "查看全部文件", 144, [] { batch.tab = batch.page = 0; });
            });
            return;
        }
        constexpr int perPage = 8;
        const int count = int(list.size()), pages = (count + perPage - 1) / perPage;
        const int page = std::clamp(batch.page, 0, pages - 1);
        if (pages > 1) {
            u.row("batch.pages").gap(12).content([&] {
                button(u, "batch.back", "上一页", 90, [] { --batch.page; }, false, page == 0);
                text(u, "batch.pageno", std::to_string(page + 1) + " / " + std::to_string(pages), 76, 40, 13, muted);
                button(u, "batch.next", "下一页", 90, [] { ++batch.page; }, false, page + 1 == pages);
            }).build();
        }
        for (int j = page * perPage; j < std::min(count, (page + 1) * perPage); ++j) {
            const auto i = list[j];
            const auto id = "batch.entry." + std::to_string(i);
            const auto no = std::to_string(i + 1);
            if (grouped) {
                const auto &group = r.at("groups").at(i);
                const auto &criteria = group.at("criteria"), &design = criteria.at("design");
                const auto unit = criteria.at("unit").get<std::string>();
                const auto header = "组 " + no + "   ·   " + (unit.empty() ? "单位未声明" : unit) + "   ·   " +
                    design.at("operators").dump() + " 人 × " + design.at("parts").dump() + " 件 × " +
                    design.at("replicates").dump() + " 轮   ·   " + std::to_string(group.at("indices").size()) + " 份";
                paragraph(u, id + ".caption", header, c, ink, 18);
                std::string trend;
                for (const auto &item : group.at("trend")) {
                    if (!trend.empty()) trend += "   →   ";
                    trend += "#" + item.at("index").dump() + "  " + studyMetric(item, "GRR_pct");
                }
                paragraph(u, id, trend.empty() ? "缺少可比项，不显示趋势。" : trend, c, trend.empty() ? muted : accentInk, 17);
            } else {
                const auto &item = batch.entries.at(i);
                const auto caption = "#" + no + "    " + item.path.filename().u8string() +
                    (item.options.sheet.empty() ? "" : "  /  " + item.options.sheet);
                paragraph(u, id + ".name", caption, c, ink, 18);
                if (ready) {
                    const auto &row = r.at("items").at(i);
                    if (row.at("status") == "completed")
                        paragraph(u, id, "组 " + row.at("group").dump() + "    " + studyMeasures(row.at("metrics")), c, accentInk, 17);
                    else if (row.at("status") == "failed")
                        paragraph(u, id, "失败  ·  " + row.at("reason").get<std::string>(), c, levelColor(Level::Error), 17);
                    else paragraph(u, id, "未处理", c, muted, 17);
                }
            }
            if ((j+1) % perPage && j + 1 < count) u.rect(id + ".line").size(c, 1).color(line).build();
        }
    });
}
void batchPanel(Ui &u, float w, float viewport) {
    studyFileStatus(u, w);
    const bool locked = batch.busy() || studyFiles.busy() || state.busy();
    const bool empty = batch.entries.empty();
    section(u, "batch.main", empty ? "" : "批量分析", w, [&](float c) {
        const auto choose = [&] {
            button(u, "batch.files", "选择文件", 122, fileCommand(u, [] { chooseBatch(false); }), true, locked);
            button(u, "batch.manifest", "打开清单", 122, fileCommand(u, [] { chooseBatch(true); }), false, locked);
        };
        const char *hint = "一次选择 1～256 个 CSV 或 XLSX。混合单位、非标准列或多工作表可用 JSON 清单逐项指定。";
        if (empty)
            emptyState(u, "batch.empty", c, emptyCardHeight(viewport), sheetIllustration(),
                       "选择要批量分析的文件", hint, choose);
        else {
            paragraph(u, "batch.desc", hint, c, muted, 18);
            u.row("batch.choose").gap(10).content(choose).build();
        }
        if (!empty && !batch.manifest && batch.report.is_null() && !batch.busy())
            localField(u, "batch.unit." + std::to_string(batch.epoch), "统一测量单位（选填）", batch.unit, std::min(c, 380.f), "如 mm。留空时各文件单独分组");
        if (batch.busy())
            paragraph(u, "batch.active", std::string(batch.cancel ? "正在取消" : "正在复核") +
                      "   " + std::to_string(batch.processed.load()) + " / " + std::to_string(batch.entries.size()), c, accentInk, 18);
        if (!batch.error.empty()) paragraph(u, "batch.error", batch.error, c, levelColor(Level::Error), 18);
    });
    if (!empty) batchResults(u, w);
}
void studyFooter(Ui &u, float w) {
    const bool working = studyFiles.busy();
    if (visual.workspace == 3) {
        const bool ready = batch.report.is_object(), running = batch.busy();
        const bool partial = ready && (!batch.report.at("pending").empty() || !batch.report.at("failures").empty());
        const auto hint = running ? "正在逐文件分析" : partial ? "重试保留已完成项" : ready ? "仅供复核，不判定合格" : "选择文件后开始分析";
        const bool run = running || partial || !ready;
        footerStatus(u, w - (run ? 298 : 148), hint);
        if (run)
            button(u, "batch.run", running ? "取消分析" : partial ? "重试未完成" : "开始分析", 138, [running, partial] {
                if (running) batch.cancel = true;
                else batch.start(partial);
            }, !running, working || batch.entries.empty() || (running && batch.cancel));
        button(u, "batch.export", "导出明细", 124, fileCommand(u, exportBatch), ready, !ready || running || working);
        return;
    }
    const bool opened = recordSelected();
    const float bw = w < 700 ? 116.f : 150.f;
    footerStatus(u, w - 2 * bw - 24, opened ? "只读复核" : "保存为新文件");
    button(u, "study.open", bw < 120 ? "打开记录" : "只读打开记录", bw, fileCommand(u, chooseStudyRecord), false,
           working || visual.busy());
    if (opened)
        button(u, "study.restore", "还原数据", bw, fileCommand(u, restoreStudyData), true, working || !canReplay());
    else
        button(u, "study.save", bw < 120 ? "保存记录" : "保存研究记录", bw, fileCommand(u, saveStudyRecord), true,
               working || dataWrite.busy() || !insightResult() || needsImportDecision());
}
