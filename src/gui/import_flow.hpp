#pragma once
// Import decisions refer to one immutable file image. Only confirmation replaces the active study.
void cancelStudyImport() { pendingImport.reset(); }
void importStep(ImportStep step) {
    pendingImport->step = step;
    pendingImport->generation = ++importStepGeneration;
}
void backStudyImport() {
    if (pendingImport && !pendingImport->sheetNames.empty())
        importStep(ImportStep::Worksheet);
}
void refreshImportDifference() {
    if (visual.importRevision == state.revision && visual.imported &&
        visual.importIdentity == visual.imported->export_study)
        return;
    visual.importRevision = state.revision;
    visual.importIdentity = visual.imported ? visual.imported->export_study : nullptr;
    visual.difference.clear();
    visual.keepSnapshot = visual.showDifference = false;
    if (!visual.imported || visual.readOnly)
        return;
    const auto &cfg = visual.imported->config;
    try {
        visual.difference = native_ui::analysis_difference(
            cfg, native_ui::import_config(state.draft, cfg.at("design")));
    } catch (const std::exception &e) {
        visual.difference = "当前草稿无法计算。" + std::string(e.what());
    }
}
bool needsImportDecision() {
    if (!visual.importedSelected || !visual.imported || visual.readOnly)
        return false;
    refreshImportDifference();
    return !visual.keepSnapshot && !visual.difference.empty();
}
void selectSecondary(msa::Result result, const std::filesystem::path &path, bool readOnly) {
    const auto &source = result.source;
    visual.importedName = source.value("file", path.filename().u8string());
    visual.importedSheet = source.value("sheet", "");
    visual.importedPath = path;
    visual.imported = std::move(result);
    ++visual.selectionRevision;
    visual.exportInfo = false;
    visual.importedSelected = true;
    visual.readOnly = readOnly;
    visual.recordReceipt = nullptr;
    visual.recordDigest.clear();
    visual.originalStatus.clear();
    visual.preview.attempted = false;
    visual.offset = 0;
    visual.workspace = 0;
    visual.returnToDetail = visual.autoRange = false;
    refreshImportDifference();
    clearVisualError();
}
void prepareMapping(PendingStudyImport &p) {
    p.headers = p.document->headers(p.options);
    if (p.headers.size() < 4)
        throw msa::ConfigError("长表至少需要操作员、部件、轮次和测量值四列。请核对表头。");
    if (p.options.columns)
        p.mapping = *p.options.columns;
    else {
        p.mapping = {};
        constexpr const char *labels[][4] = {{"Operator", "操作员", "测量员", "人员"},
            {"Part","部件","零件","部件号"}, {"Trial","轮次","试次","重复"},
            {"Measurement","测量值","读数","Value"}, {"StdOrder","标准序号","标准顺序","标准序"}};
        for (int i = 0; i < 5; ++i)
            for (const auto label : labels[i]) {
                auto it = std::find(p.headers.begin(), p.headers.end(), label);
                if (it != p.headers.end()) {
                    p.mapping[i] = int(it - p.headers.begin()) + 1;
                    break;
                }
            }
    }
    p.diagnostic.clear();
    p.field = -1;
    p.step = ImportStep::Mapping;
}
void readImport(PendingStudyImport &input) {
    if (!input.document) {
        input.document = std::make_unique<msa::InputDocument>(input.path);
        if (auto *book = input.document->workbook()) {
            const auto &visibility = book->sheet_states();
            for (std::size_t i = 0; i < visibility.size(); ++i) {
                input.sheetNames.push_back(book->sheet_names().at(i) +
                    (visibility[i] == "hidden" ? "  ·  隐藏" :
                     visibility[i] == "veryHidden" ? "  ·  深度隐藏" : ""));
            }
            auto first = std::find(visibility.begin(), visibility.end(), "visible");
            input.sheetIndex = first == visibility.end() ? 0 : int(first - visibility.begin());
            if (std::count(visibility.begin(), visibility.end(), "visible") != 1) {
                input.step = ImportStep::Worksheet;
                return;
            }
            input.options.sheet = book->sheet_names()[input.sheetIndex];
        }
    }
    auto data = input.document->parse(input.config, input.options);
    input.sample = std::move(data.sample);
    input.candidate = std::move(data).analyze();
    input.step = ImportStep::Preview;
}
void pollImport() {
    if (!importJob.ready()) return;
    auto next = importJob.take();
    // A cancelled read is allowed to finish, but must never reopen the panel.
    if (!pendingImport || pendingImport->generation != next.generation) return;
    pendingImport = std::move(next);
    auto &input = *pendingImport;
    importStep(input.step);
    if (input.step == ImportStep::Error)
        state.log(input.path.filename().u8string() + " · " + input.diagnostic, Level::Warning,
                  LogAction::Import, {}, "导入未完成，请核对文件及字段");
}
void startImport(bool mapping) {
    if (!pendingImport || importJob.busy()) return;
    auto input = std::move(*pendingImport);
    auto &wait = pendingImport.emplace();
    wait.path = input.path;
    importStep(ImportStep::Reading);
    input.generation = wait.generation;
    importStarted = Clock::now();
    try {
        importJob.start([input = std::move(input), mapping]() mutable {
            input.diagnostic.clear();
            input.candidate.reset();
            try {
                if (mapping) prepareMapping(input);
                else readImport(input);
            } catch (const msa::DesignChoice &) {
                input.step = ImportStep::Design;
            } catch (const msa::EncodingChoice &e) {
                input.diagnostic = e.what();
                input.step = ImportStep::Encoding;
            } catch (const std::exception &e) {
                input.diagnostic = e.what();
                input.step = ImportStep::Error;
            }
            return std::move(input);
        });
    } catch (const std::exception &e) {
        wait.diagnostic = e.what();
        importStep(ImportStep::Error);
    }
}
void mapStudyColumns() { startImport(true); }
bool advanceStudyImport() {
    startImport(false);
    return false;
}
void selectImportEncoding(std::string encoding) {
    if (!pendingImport) return;
    auto &p = *pendingImport;
    p.options.encoding = std::move(encoding);
    advanceStudyImport();
}
bool confirmStudyImport() {
    if (!pendingImport) return false;
    auto &p = *pendingImport;
    switch (p.step) {
    case ImportStep::Preview: {
        if (!p.candidate) return false;
        selectSecondary(std::move(*p.candidate), p.path, false);
        const auto count = visual.imported->matrix.size() * visual.imported->matrix.front().size();
        state.feedback("已导入 " + std::to_string(count) + " 条读数", importedSourceName() +
                       " · " + msa::study_label(*visual.imported), Level::Info, LogAction::Chart);
        pendingImport.reset();
        state.navigate(Page::Charts);
        return true;
    }
    case ImportStep::Design:
        if (p.replicates != 2 && p.replicates != 3) return false;
        p.options.replicates = p.replicates;
        break;
    case ImportStep::Worksheet:
        p.options = {};
        p.options.sheet = p.document->workbook()->sheet_names().at(p.sheetIndex);
        p.replicates = 0;
        p.headers.clear();
        break;
    case ImportStep::Mapping:
        p.options.columns = p.mapping;
        p.options.replicates.reset();
        break;
    default:
        return false;
    }
    return advanceStudyImport();
}
bool loadInsightData(const std::filesystem::path &path) {
    if (importUnavailable())
        return false;
    try {
        auto &input = pendingImport.emplace();
        input.path = std::filesystem::absolute(path);
        input.config = native_ui::to_config(state.draft, native_ui::ConfigUse::DataImport);
        return advanceStudyImport();
    } catch (const std::exception &e) {
        pendingImport.reset();
        visualError("import", path.filename().u8string() + " · " + e.what(),
                    "请核对文件及分析设置，再重新选择文件。");
        return false;
    }
}
bool reanalyzeInsightData() {
    if (!visual.importedSelected || !visual.imported || visual.readOnly || state.busy() || visual.busy())
        return false;
    try {
        msa::Result next;
        next.config = native_ui::import_config(state.draft, visual.imported->config.at("design"));
        next.matrix = visual.imported->matrix;
        next.source = visual.imported->source;
        next.metrics = msa::calculate(next.matrix, next.config);
        ++visual.selectionRevision;
        visual.imported = std::move(next);
        visual.preview.attempted = false;
        visual.returnToDetail = false;
        refreshImportDifference();
        clearVisualError();
        state.feedback("测量数据已按当前设置重算", "已使用导入的原始记录重算 " + importedSourceName());
        return true;
    } catch (const std::exception &e) {
        visualError("reanalysis", e.what(), "已保留原分析结果。请调整选项后重算。");
        return false;
    }
}
