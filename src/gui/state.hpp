#pragma once
enum class Status {
    Ready,
    Running,
    Cancelling,
    Success,
    Cancelled,
    Error,
    Infeasible,
    SearchFailed
};
enum class Page { Data, Charts, Logs, Options, Help, About };
constexpr int chartOptionsTab = 2, fileOptionsTab = 3;
enum class Level { Info, Warning, Error };
const char *levelColor(Level level) {
    return level == Level::Error ? "#9F3229" : level == Level::Warning ? "#80580B" : blue;
}
const char *levelSurface(Level level) {
    return level == Level::Error ? "#FCEDEA" : level == Level::Warning ? "#FFF3D9" : blueWash;
}
enum class LogAction { None, Folder, Input, Import, Settings, Chart };
struct LogEntry {
    unsigned sequence;
    std::string time;
    Level level;
    std::string message, safeMessage;
    LogAction action;
    std::filesystem::path folder;
    std::string field;
};
constexpr std::size_t logLimit = 100;
constexpr auto footerHintDuration = std::chrono::milliseconds(6000);
constexpr float stateSeconds = .12f, selectionSeconds = .16f, disclosureSeconds = .18f;
constexpr UINT_PTR footerHintTimer = 0x4D534148;
std::string searchSummary(const Json &diagnostics) {
    if (diagnostics.empty())
        return {};
    const std::string reason = diagnostics.at("stop_reason");
    const auto &rejected = diagnostics.at("rejected");
    const std::string label = reason == "optimal_score"    ? "已达到最优评分"
                              : reason == "refinement_limit" ? "已完成候选比较"
                              : reason == "timeout"       ? "到达时间上限"
                                                           : "到达次数上限";
    return label + "。共尝试 " + diagnostics.at("attempts").dump() + " 次，合格 " +
           diagnostics.at("accepted").dump() + " 次。淘汰次数：构造 " +
           rejected.at("construction").dump() + "，缩放放置 " + rejected.at("placement").dump() +
           "，规格及指标 " + rejected.at("indicators").dump() + "，部件跨度 " +
           rejected.at("part_span").dump() + "，正态筛选 " + rejected.at("normality").dump() + "。";
}
struct State {
    Draft draft;
    std::optional<Json> loadedConfig;
    Status status = Status::Ready;
    Page page = Page::Data;
    int resultTab = 0, previewPage = 0, logFilter = 0;
    int optionsTab = 0, helpTopic = 0;
    bool advanced = false, followLogs = true, logsCopied = false, versionCopied = false;
    bool motion = true, privateLogs = true;
    bool configDirty = true, showChanges = false;
    std::string rebuildDigest;
    native_ui::DraftChanges changes;
    Level footerLevel = Level::Info;
    Page footerPage = Page::Data;
    Clock::time_point footerEntered{};
    Clock::time_point advancedChanged{};
    float advancedFrom = 0;
    float generateOffset = 0, resultOffset = 0, configOffset = 0, pixelScale = 1;
    float previousWidth = 0, previousHeight = 0, limitScale = 0;
    HMONITOR limitMonitor = nullptr;
    unsigned systemDpi = 96;
    std::string message, dataExportError, saveError, footerMessage;
    float logOffset = 0, logPageOffset = 0, helpOffset = 0, aboutOffset = 0;
    unsigned logSequence = 0;
    std::vector<LogEntry> logs;
    unsigned revision = 0, resultRevision = 0, taskRevision = 0;
    std::uint64_t taskId = 0, formRevision = 0;
    int ticks = 0;
    Json diagnostics, lastReceipt, lastOutput;
    std::filesystem::path lastExportPath;
    std::optional<Draft> undoDraft;
    bool detailExpanded = false, resultVisible = false, requestedReview = false;
    float inputOffset = 0, reviewTop = 0;
    std::string inputFocus, focusRequest, issueField, saveField;
    bool oneColumn = false, preserveFocusOffset = false;
    msa::SearchTask task;
    std::optional<msa::Result> result;
    bool found = false;
    Clock::time_point started{};
    double elapsed = 0;
    State() {
        log("程序已就绪，可使用均值极差法（Xbar-R）或方差分析法（ANOVA）生成交叉量具 R&R 数据。");
    }
    ~State() { stop(); }
    void stop() { task.stop(); }
    bool busy() const { return status == Status::Running || status == Status::Cancelling; }
    void requestCancel() {
        if (status != Status::Running)
            return;
        task.cancel();
        status = Status::Cancelling;
    }
    bool validResult() const { return !busy() && displayedResult(); }
    bool displayedResult() const { return result.has_value() && resultRevision == revision; }
    bool retainedResult() const {
        return displayedResult() &&
               (status == Status::Cancelled || status == Status::Error ||
                status == Status::Infeasible || status == Status::SearchFailed);
    }
    float searchBudgetProgress(Clock::time_point now = Clock::now()) const {
        const float target = advanced ? 1.f : 0.f;
        if (!motion || advancedFrom == target)
            return target;
        const float seconds =
            std::max(0.f, std::chrono::duration<float>(now - advancedChanged).count());
        return std::clamp(advancedFrom + (advanced ? seconds : -seconds) / disclosureSeconds, 0.f, 1.f);
    }
    void toggleSearchBudget(Clock::time_point now = Clock::now()) {
        if (busy())
            return;
        // Reverse the same timeline at the input event, even between layout frames.
        advancedFrom = searchBudgetProgress(now);
        advanced = !advanced;
        advancedChanged = now;
        if (!motion)
            advancedFrom = advanced ? 1.f : 0.f;
    }
    void navigate(Page next) {
        if (next == page)
            return;
        page = next;
        footerMessage.clear();
    }
    void hint(std::string summary, Level level = Level::Info) {
        footerMessage = std::move(summary);
        footerLevel = level;
        footerPage = page;
        footerEntered = Clock::now();
        if (auto *window = glfwGetCurrentContext())
            SetTimer(glfwGetWin32Window(window), footerHintTimer, UINT(footerHintDuration.count()), nullptr);
    }
    bool visibleHint() const {
        return !busy() && !footerMessage.empty() && footerPage == page &&
               Clock::now() - footerEntered < footerHintDuration;
    }
    void log(std::string s, Level level = Level::Info, LogAction action = LogAction::None,
             std::filesystem::path folder = {}, std::string safeMessage = {}) {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        char time[16]{};
        std::snprintf(time, sizeof(time), "%02u:%02u:%02u", now.wHour, now.wMinute, now.wSecond);
        if (logs.size() >= logLimit)
            logs.erase(logs.begin());
        if (safeMessage.empty()) safeMessage = action == LogAction::None ? s : "已隐藏文件或人员信息";
        logs.push_back({++logSequence, time, level, std::move(s), std::move(safeMessage), action,
                        std::move(folder), action == LogAction::Settings ? saveField : issueField});
        logsCopied = false;
        if (followLogs)
            logOffset = 1000000.0f;
    }
    void feedback(std::string summary, std::string detail = {}, Level level = Level::Info,
                  LogAction action = LogAction::None, std::filesystem::path folder = {}) {
        hint(summary, level);
        if (action == LogAction::None && level != Level::Info && page == Page::Data)
            action = LogAction::Input;
        auto shared = summary;
        if (action == LogAction::Input && diagnostics.is_object()) shared += " · " + searchSummary(diagnostics);
        log(detail.empty() ? std::move(summary) : std::move(detail), level, action,
            std::move(folder), std::move(shared));
    }
    void saved(const std::string &caption, const std::filesystem::path &path) {
        feedback(caption, caption + "  ·  " + path.u8string(), Level::Info,
                 LogAction::Folder, path.parent_path());
    }
    void syncDirty() {
        ++formRevision;
        changes = loadedConfig ? native_ui::describe_changes(draft, *loadedConfig)
                               : native_ui::DraftChanges{};
        configDirty = !loadedConfig || !changes.invalid.empty() || !changes.lines.empty();
    }
    void changed() {
        const bool displayed = displayedResult();
        saveError.clear();
        footerMessage.clear();
        message.clear();
        diagnostics = nullptr;
        issueField.clear();
        detailExpanded = false;
        dataExportError.clear();
        syncDirty();
        if (!busy())
            status = Status::Ready;
        ++revision;
        if (result && native_ui::matches_generation(draft, *result)) {
            resultRevision = revision;
            if (!displayed)
                feedback("已恢复同一批结果", "当前有效参数与研究 " + msa::study_id(*result) + " 一致。");
        } else if (displayed) {
            feedback("参数已修改，请重新生成", "研究参数已修改。改回原值可继续复核同一批结果。");
        }
    }
    void outputChanged() {
        footerMessage.clear();
        saveError.clear();
        syncDirty();
        dataExportError.clear();
    }
    void restoreDraft() {
        if (!undoDraft || busy()) return;
        draft = std::move(*undoDraft);
        undoDraft.reset();
        changed();
        feedback("已撤销整组替换", "已恢复替换前的表单，未写入公共配置。");
    }
    void sample() {
        if (busy()) return;
        const int method = draft.analysisMethod, interaction = draft.interactionMode;
        const std::string alpha = draft.interactionAlpha;
        const auto previous = draft;
        undoDraft = previous;
        draft = Draft{};
        // 示例使用当前操作员名称和导出偏好。
        draft.operatorNames = previous.operatorNames;
        draft.directory = previous.directory;
        draft.filename = previous.filename;
        draft.existingFile = previous.existingFile;
        draft.csvFormat = previous.csvFormat;
        draft.csvEncoding = previous.csvEncoding;
        draft.runMode = previous.runMode;
        draft.randomOperators = previous.randomOperators;
        draft.storeStandardOrder = previous.storeStandardOrder;
        draft.runSeed = previous.runSeed;
        draft.dataFileType = previous.dataFileType;
        draft.silentCsv = previous.silentCsv;
        draft.silentCharts = previous.silentCharts;
        draft.silentReport = previous.silentReport;
        draft.reportFormat = previous.reportFormat;
        draft.reportDirectory = previous.reportDirectory;
        draft.importDirectory = previous.importDirectory;
        draft.importFilename = previous.importFilename;
        draft.chartDirectory = previous.chartDirectory;
        draft.chartFilename = previous.chartFilename;
        draft.charts = previous.charts;
        draft.reportFilename = previous.reportFilename;
        draft.analysisMethod = method;
        draft.interactionMode = interaction;
        draft.interactionAlpha = alpha;
        draft.lsl = "9.5";
        draft.usl = "10.5";
        draft.targets[0] = {1, "10", "", "0.1"};
        draft.targets[1] = {3, "10"};
        draft.targets[2] = {2, "10", "20"};
        draft.targets[3] = {3, "20"};
        draft.targets[4] = {4, "5"};
        changed();
        status = Status::Ready;
        feedback("示例设置已填入", "已载入示例设置，可生成模拟测量数据并复核指标。");
        message.clear();
    }
    void loadInitial() {
        try {
            const auto settings = msa::load_config();
            draft = native_ui::from_config(settings);
            loadedConfig = settings;
            configDirty = false;
            log("已载入 MsaGen 共享配置 " + msa::config_path().u8string(), Level::Info,
                LogAction::Folder, msa::config_path().parent_path(), "已载入 MsaGen 公共配置");
        } catch (const std::exception &e) {
            message = std::string("无法载入共享配置。") + e.what();
            loadedConfig.reset();
            configDirty = true;
            status = Status::Error;
            feedback("配置载入失败", message, Level::Error, LogAction::Settings);
        }
    }
    void start() {
        if (busy())
            return;
        diagnostics = nullptr;
        issueField.clear();
        detailExpanded = false;
        message.clear();
        dataExportError.clear();
        footerMessage.clear();
        try {
            taskId = task.start(native_ui::to_config(draft, native_ui::ConfigUse::Generation),
                                [] { app::requestUpdate(); });
        } catch (const msa::InfeasibleError &e) {
            status = Status::Infeasible;
            message = e.what();
            feedback("约束冲突，请调整参数", message, Level::Error);
            return;
        } catch (const std::exception &e) {
            if (const auto *validation = dynamic_cast<const msa::ConfigError *>(&e))
                issueField = validation->field;
            status = Status::Error;
            message = e.what();
            feedback("参数校验失败", message, Level::Error);
            return;
        }
        status = Status::Running;
        ticks = 0;
        found = false;
        taskRevision = revision;
        started = Clock::now();
        log(draft.analysisMethod ? "开始生成模拟测量数据，使用 ANOVA 分析。"
                                 : "开始生成模拟测量数据，使用 Xbar-R 分析。");
    }
    void poll() {
        if (!busy())
            return;
        auto v = task.poll();
        if (v.id != taskId)
            return;
        ticks = v.attempts;
        elapsed = v.elapsed;
        found = v.found;
        if (v.status == msa::TaskStatus::Running || v.status == msa::TaskStatus::Cancelling)
            return;
        if (v.status == msa::TaskStatus::Cancelled) {
            status = Status::Cancelled;
            feedback(displayedResult() ? "已取消，保留上次结果" : "已取消生成",
                     displayedResult() ? "本次生成已取消。仍可复核或导出上次生成的数据。"
                                       : "本次生成已取消。可以再次生成。",
                     Level::Info);
        } else if (taskRevision != revision) {
            status = Status::Ready;
            feedback("参数已修改，请重新生成", "生成期间研究参数有变更，请重新生成数据。");
        } else if (v.status == msa::TaskStatus::Success && v.result) {
            result = std::move(v.result);
            ++formRevision;
            lastReceipt = lastOutput = nullptr;
            lastExportPath.clear();
            resultTab = previewPage = 0;
            resultOffset = 0;
            status = Status::Success;
            resultRevision = revision;
            if (!result->search_diagnostics.empty())
                log(searchSummary(result->search_diagnostics));
            feedback(oneColumn ? "模拟数据已生成 · 查看结果" : "模拟数据已生成", "已找到满足生成约束的数据。尝试 " +
                                       std::to_string(result->attempts) + " 次，种子 " +
                                       std::to_string(result->seed) + "。可导出数据复验。");
        } else {
            status = v.status == msa::TaskStatus::Infeasible     ? Status::Infeasible
                     : v.status == msa::TaskStatus::SearchFailed ? Status::SearchFailed
                                                                 : Status::Error;
            message = v.error;
            diagnostics = std::move(v.diagnostics);
            feedback(displayedResult() ? "生成失败，保留上次结果"
                     : status == Status::SearchFailed ? "预算用尽，暂未找到结果" : "生成失败，请查看原因",
                     message, Level::Error);
        }
    }

} state;
