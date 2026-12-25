#pragma once
// Included in the desktop test host. No system dialogs or public settings are used.
Element &node(Ui &u, const std::string &id) {
    auto *element = u.find(id);
    require(element != nullptr, "frame " + std::to_string(frames) + " missing " + id);
    return *element;
}
void checkEmpty(Ui &u, const std::string &id, bool actions = true) {
    const auto panel = node(u, id).frame;
    const auto image = node(u, id + ".icon").frame;
    const auto &title = node(u, id + ".title"), &hint = node(u, id + ".hint");
    require(!title.text.empty() && !hint.text.empty() && title.fontSize == 22 && hint.fontSize == labelFont,
            id + " text hierarchy");
    require(bool(u.find(id + ".actions")) == actions, id + " actions");
    float bottom = panel.y;
    auto check = [&](const Element &item) {
        const auto r = item.frame;
        require(r.height > 0 && r.y >= bottom - .5f && r.x >= panel.x - .5f &&
                std::abs(r.x + r.width / 2 - panel.x - panel.width / 2) < 1, "placement " + item.id);
        bottom = r.y + r.height;
    };
    check(node(u, id + ".icon"));
    check(title);
    check(hint);
    if (actions) check(node(u, id + ".actions"));
    require(bottom <= panel.y + panel.height + .5f &&
            std::abs(image.y + bottom - 2 * panel.y - panel.height) < 1.5f, id + " vertical center");
}
void checkInBody(Ui &u, const std::string &id, float offset = 0) {
    const auto r = node(u, id).frame, body = node(u, "body").frame;
    const float top = r.y - offset;
    require(top >= body.y - 1 && top + r.height <= body.y + body.height + 1, "outside viewport " + id +
            " at frame " + std::to_string(frames) + " top " + std::to_string(top) + " body " + std::to_string(body.y) +
            " to " + std::to_string(body.y + body.height));
}
void emptyReviewTabs(Ui &u) {
    state.page = Page::Data;
    // Include each side of the split layout, a short work area and several fractional scales.
    struct View { float w,h,scale; };
    for (const auto &view : {View{1280,820,1}, View{1280,720,1.5f}, View{1280,640,2},
                            View{1144,720,1.25f}, View{1145,720,1.5f},
                            View{1024,640,1.75f}, View{620,500,1.25f}, View{683,375,2}}) {
        const auto draw = [&] { frame(u, view.w, view.h, view.scale); };
        state.generateOffset = 0;
        state.resultTab = 0;
        draw();
        if (state.oneColumn) {
            state.generateOffset = node(u, "generatescroll").scrollMaxOffset;
            draw();
        }
        const auto reference = node(u, "review.pending.actions").frame;
        const auto title = node(u, "review.pending.title").text;
        const auto hint = node(u, "review.pending.hint").text;
        for (int tab : {0, 1, 2, 1, 0}) {
            click(u, "resulttabs.hit." + std::to_string(tab));
            draw();
            require(state.resultTab == tab, "result tab switch");
            checkEmpty(u, "review.pending");
            const float offset = node(u, "generatescroll").scrollOffset;
            checkInBody(u, "resulttabs.hit.0", offset);
            checkInBody(u, "review.pending.actions", offset);
            const auto buttonRow = node(u, "review.pending.actions").frame;
            require(buttonRow.y + buttonRow.height - offset < node(u, "footer").frame.y - 8, "footer margin");
            if (!state.oneColumn) {
                const auto left = node(u, "inputcolumn").frame, right = node(u, "resultcolumn").frame;
                require(std::abs(left.y + left.height - right.y - right.height) < 1, "aligned cards");
            }
            require(std::abs(reference.x - buttonRow.x) < .1f && std::abs(reference.y - buttonRow.y) < .1f &&
                    node(u, "review.pending.title").text == title && node(u, "review.pending.hint").text == hint,
                    "first-use layout changes on switch");
            require(bool(u.find("study.sample.bg")) == state.oneColumn, "sample placement");
            for (const std::string action : {"review.pending.sample", "review.pending.import"}) {
                const auto &hit = node(u, action + ".bg");
                require(hit.onClick && hit.onKeyEvent && hit.focusable && !hit.disabled, "unavailable " + action);
            }
            require(!u.find("preview.table") && !u.find("study.table") && !u.find("preview.pagination") &&
                    node(u, "result.copy.bg").disabled && node(u, "result.compare.bg").disabled,
                    "actions require a result");
        }
    }
    state.generateOffset = 0;
    state.resultTab = 1;
    frame(u, 620, 500);
    core::KeyEvent key{};
    key.action = core::KeyAction::Press;
    key.key = eui::InputKey::Enter;
    require(node(u, "review.pending.sample.bg").onKeyEvent(key), "keyboard sample");
    click(u, "study.sample.bg");
    require(state.undoDraft && state.undoDraft->lsl.empty() && state.draft.lsl == "9.5", "one sample per frame");
    frame(u, 1280, 820);
    require(node(u, "review.pending.sample.text").text == "撤销替换", "protect undo");
    click(u, "resulttabs.hit.0");
    frame(u, 1280, 820);
    require(!u.find("review.pending") && (u.find("review0") || u.find("compact0")), "keep draft targets");
    click(u, "resulttabs.hit.2");
    frame(u, 1280, 820);
    checkEmpty(u, "review.pending");
    clicks(u, "review.pending.sample.bg");
    require(!state.undoDraft && state.draft.lsl.empty(), "undo once from details");
    state.draft.lsl = "9";
    state.draft.usl = "11";
    state.draft.analysisMethod = 1;
    state.changed();
    for (int tab : {0, 1, 2}) {
        state.resultTab = tab;
        frame(u, 1280, 820);
        require(node(u, "review.pending.hint").text.find("生成数据") != std::string::npos, "ready guidance");
        // Keep the idle task snapshot from consuming these two simulated in-flight states.
        ++state.taskId;
        for (auto status : {Status::Running, Status::Cancelling}) {
            state.status = status;
            frame(u, 1280, 820);
            checkEmpty(u, "review.pending", false);
            const auto *stage = status == Status::Cancelling ? "正在取消" : "正在生成";
            require(node(u, "review.pending.title").text.find(stage) != std::string::npos &&
                    node(u, "results.title").text.find(stage) != std::string::npos, "consistent generation status");
            require(!u.find("review.pending.sample.bg") && !u.find("review.pending.import.bg") &&
                    node(u, "data.import.bg").disabled && state.status == status, "busy review actions");
        }
        state.status = Status::Ready;
    }
}
void emptyWorkspaces(Ui &u) {
    state.page = Page::Charts;
    for (int workspace : {0, 1}) {
        selectWorkspace(workspace);
        for (int source : {0, 1}) {
            selectInsightSource(source);
            frame(u, 1280, 820);
            checkEmpty(u, "charts.empty");
            require(!node(u, "charts.empty.import.bg").disabled, "chart import");
            const int calls = importDialogs;
            clicks(u, "charts.empty.import.bg");
            click(u, "charts.dataset.import.bg");
            require(importDialogs == calls + 1 && !pendingImport && state.page == Page::Charts,
                    "shared chart file selection and cancel");
            click(u, "charts.empty.generate.bg");
            require(state.page == Page::Data, "go to data");
            state.page = Page::Charts;
        }
    }
    selectInsightSource(0);
    state.status = Status::Running;
    for (int workspace : {0, 1, 2}) {
        selectWorkspace(workspace);
        frame(u);
        checkEmpty(u, workspace == 2 ? "study.empty" : "charts.empty", false);
        if (workspace == 1)
            require(node(u, "charts.empty.hint").text.find("对比") != std::string::npos, "comparison progress");
    }
    state.status = Status::Ready;
    selectWorkspace(2);
    frame(u, 620, 500, 1.25f);
    checkEmpty(u, "study.empty");
    require(node(u, "study.empty.open.bg").onClick && node(u, "study.save.bg").disabled, "record actions");
    click(u, "study.empty.generate.bg");
    require(state.page == Page::Data, "record go to data");
    state.page = Page::Charts;
    selectInsightSource(1);
    frame(u);
    click(u, "study.empty.import.bg");
    require(!pendingImport && visual.workspace == 2, "record import dismissed");
    selectInsightSource(0);
    selectWorkspace(3);
    frame(u, 620, 500, 1.25f);
    checkEmpty(u, "batch.empty");
    checkInBody(u, "batch.empty.actions");
    require(node(u, "batch.files.bg").onClick && node(u, "batch.manifest.bg").onClick, "batch entry");
    selectWorkspace(0);
}
void emptyFilters(Ui &u) {
    state.page = Page::Logs;
    state.logs.clear();
    ++state.logSequence;
    frame(u, 620, 500, 1.25f);
    checkEmpty(u, "logs.empty");
    click(u, "logs.empty.data.bg");
    require(state.page == Page::Data, "logs go to data");
    state.log("已生成模拟数据");
    state.page = Page::Logs;
    for (int filter : {1, 2}) {
        state.logFilter = filter;
        state.logOffset = 100;
        frame(u, 620, 500, 1.25f);
        checkEmpty(u, "logs.empty");
        checkInBody(u, "logs.empty.actions");
        require(node(u, "copylogs.bg").disabled, "empty copy");
        click(u, "logs.empty.all.bg");
        frame(u, 620, 500, 1.25f);
        require(!state.logFilter && !state.logOffset && u.find("logscroll") &&
                !u.find("logs.empty") && !node(u, "copylogs.bg").disabled, "log filter reset");
    }
    state.page = Page::Help;
    guidance::nav.search();
    guidance::nav.query = "missing_help_123456";
    frame(u, 620, 500, 1.25f);
    checkEmpty(u, "help.none");
    checkInBody(u, "help.none.actions");
    click(u, "help.none.clear.bg");
    require(guidance::nav.focus && guidance::nav.query.empty() && !state.helpOffset, "reset search and focus");
    frame(u, 620, 500, 1.25f);
    require(!u.find("help.none") && u.find("help.found.title"), "matching chapters after clear");
    require(u.find("help.search.help.workflow.bg"), "first help match");
    require(u.state<components::input_detail::InputModel::InputState>("help.search").text.empty(),
            "clear search input");
    click(u, "help.search.help.rules.bg");
    frame(u, 620, 500, 1.25f);
    const auto reveal = node(u, "help.rules.card").onFrame;
    require(bool(reveal), "matching help anchor");
    reveal(0);
    require(state.helpOffset > 0, "scroll to matched chapter");
    guidance::nav.back();
    frame(u);
    require(guidance::nav.searching && !state.helpOffset, "return to cleared results");
    state.page = Page::Options;
    state.configDirty = false;
    state.showChanges = true;
    frame(u, 620, 500, 1.25f);
    checkEmpty(u, "config.unmodified");
    click(u, "config.close.bg");
    require(!state.showChanges, "close empty settings diff");
    state.draft.seed = "55";
    state.changed();
    state.showChanges = true;
    frame(u);
    require(!u.find("config.unmodified") && u.find("config.change.1"), "show real settings diff");
    state.showChanges = false;
    state.draft = Draft{};
    state.changed();
}
void emptyTransitions(Ui &u) {
    state.page = Page::Data;
    inputFixture();
    const auto original = state.result->export_study;
    for (int tab : {0, 1, 2}) {
        state.resultTab = tab;
        frame(u, 1280, 820);
        require(!u.find("review.pending") && (tab == 0 ? (u.find("review0") || u.find("compact0"))
            : tab == 1 ? bool(u.find("previewrow0")) : bool(u.find("anova.model"))), "generated view");
    }
    state.page = Page::Charts;
    selectInsightSource(1);
    frame(u, 1280, 820);
    click(u, "charts.empty.current.bg");
    frame(u, 1280, 820);
    require(!visual.importedSelected && !u.find("charts.empty") && visual.preview.scene, "restore source");
    selectWorkspace(1);
    frame(u);
    visual.comparison.expanded = true;
    visual.comparison.filter = 1;
    frame(u);
    checkEmpty(u, "compare.groups.empty");
    click(u, "compare.groups.all.bg");
    frame(u);
    require(!u.find("compare.groups.empty") && u.find("compare.locate.0"), "clear subgroup filter");
    selectWorkspace(0);
    state.page = Page::Data;
    exportData();
    waitFor([] { pollDataWrite(); return !dataWrite.busy(); });
    const auto path = state.lastExportPath;
    require(fs::is_regular_file(path) && path.parent_path() == scratch, "temporary study file");
    state.draft.usl = "12";
    state.changed();
    for (int tab : {0, 1, 2}) {
        state.resultTab = tab;
        frame(u);
        checkEmpty(u, "review.pending");
        require(node(u, "review.pending.title").text.find("重新生成") != std::string::npos, "stale guidance");
    }
    // Guard a queued activation after a file job has already been accepted.
    studyFiles.start("文件读取", [] { return [] {}; });
    click(u, "review.pending.import.bg");
    require(state.footerMessage.find("稍后再试") != std::string::npos, "import busy guard");
    waitStudy();
    selectedImportFile = path;
    for (int tab : {1, 2}) {
        state.resultTab = tab;
        frame(u);
        const int calls = importDialogs;
        clicks(u, "review.pending.import.bg");
        require(importDialogs == calls + 1 && pendingImport, "open selected file once");
        waitImport();
        frame(u);
        require(pendingImport && pendingImport->step == ImportStep::Preview &&
                u.state<std::string>("import.returnFocus") == "review.pending.import.bg", "import focus return");
        if (tab == 1) {
            cancelStudyImport();
            frame(u);
            require(state.resultTab == 1 && u.find("review.pending.import.bg") &&
                    u.state<std::string>("import.returnFocus").empty(), "cancel back to preview");
        } else {
            require(confirmStudyImport(), "confirm from details");
            frame(u);
            require(state.page == Page::Charts && insightResult() && !u.find("charts.empty"), "imported data");
            const auto imported = visual.imported->export_study;
            selectInsightSource(0);
            frame(u);
            click(u, "charts.empty.loaded.bg");
            frame(u);
            require(insightResult() && insightResult()->export_study == imported && !u.find("charts.empty"),
                    "return to loaded source without reimporting");
        }
    }
    selectWorkspace(3);
    batch.replace({{path, "mm", {}}}, true);
    batch.start(false);
    waitFor([] { batch.poll(); return !batch.busy(); });
    require(batch.report.at("completed") == 1, "complete one batch item");
    batch.tab = 2;
    frame(u);
    checkEmpty(u, "batch.none");
    click(u, "batch.none.files.bg");
    frame(u);
    require(batch.tab == 0 && u.find("batch.entry.0.name") && !u.find("batch.none"), "all batch items");
    batch.replace({{scratch / "missing.csv", "mm", {}}}, true);
    batch.start(false);
    waitFor([] { batch.poll(); return !batch.busy(); });
    require(batch.report.at("failed") == 1, "failed file");
    batch.tab = 1;
    frame(u);
    checkEmpty(u, "batch.none");
    click(u, "batch.none.files.bg");
    frame(u);
    require(node(u, "batch.entry.0").text.find("失败") != std::string::npos, "inspect failed item");
    state.page = Page::Data;
    state.draft.usl = "11";
    state.changed();
    frame(u);
    require(!u.find("review.pending") && state.validResult() && state.result->export_study == original,
            "restore result without a new generation");
    state.draft.analysisMethod = 0;
    state.changed();
    state.resultTab = 2;
    frame(u);
    checkEmpty(u, "review.pending");
    state.start();
    finishSearch();
    require(state.validResult(), "Xbar-R generation");
    frame(u);
    click(u, "resulttabs.hit.2");
    frame(u);
    require(!u.find("review.pending") && u.find("study.table") && !u.find("anova.model"),
            "Xbar-R details after generation");
    fs::remove(path);
}
void emptyStates() {
    Ui u;
    emptyFilters(u);
    emptyReviewTabs(u);
    emptyWorkspaces(u);
    emptyTransitions(u);
}
