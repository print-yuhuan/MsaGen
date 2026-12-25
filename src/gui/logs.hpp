#pragma once
constexpr float compactLogsWidth = 1024, narrowLogsWidth = 755, logVerticalInset = 12,
                logTitleHeight = 46, logToolbarGap = 8, logTableInset = 12,
                logMinimumRowsHeight = 72;

float logToolsHeight(float w) {
    return w < narrowLogsWidth ? 2 * controlHeight + logToolbarGap : controlHeight;
}

float logHeaderHeight(float w) {
    return logVerticalInset * 2 + logTitleHeight +
           (w < compactLogsWidth ? logToolbarGap + logToolsHeight(w) : 0.f);
}

constexpr float logEmptyHeight = 156.f;
float minimumLogPanelHeight(float w, bool shown) {
    if (!shown) return logHeaderHeight(w) + sectionGap + logEmptyHeight;
    return logHeaderHeight(w) + sectionGap + logTableInset * 2 + resultTableHeaderHeight +
           logMinimumRowsHeight;
}

std::string logLine(const LogEntry &entry, bool hide) {
    return entry.time + " [" + levelName(entry.level) + "] " +
           (hide ? entry.safeMessage : entry.message) + "\r\n";
}
void actOnLog(const LogEntry &event) {
    if (event.action == LogAction::Folder) {
        const auto directory = event.folder;
        safe([directory] { platform::openDirectory(directory); });
    } else if (event.action == LogAction::Input) {
        openIssue(findIssueTarget(event.field, event.message));
    } else if (event.action == LogAction::Settings) {
        if (event.field.empty() || event.field == "disk") {
            state.optionsTab = fileOptionsTab;
            state.configOffset = 0;
            state.showChanges = true;
            state.navigate(Page::Options);
        } else openIssue(findIssueTarget(event.field, event.message));
    } else if (event.action == LogAction::Import || event.action == LogAction::Chart) {
        state.navigate(Page::Charts);
        if (event.action == LogAction::Import) {
            state.focusRequest = "charts.dataset.import.bg";
            importInsightData();
        }
    }
}
bool logMatches(const LogEntry &entry) {
    return state.logFilter == 0 ||
           (state.logFilter == 1 ? entry.level == Level::Warning : entry.level == Level::Error);
}
void filterLogs(int filter) {
    state.logFilter = filter;
    state.logsCopied = false;
    state.logOffset = state.logPageOffset = 0;
    state.followLogs = false;
}
void logsPanel(Ui &u, float w, float h, bool shown) {
    const auto count = [](Level level) {
        return std::count_if(state.logs.begin(), state.logs.end(),
                             [level](const LogEntry &entry) { return entry.level == level; });
    };
    const std::vector<std::string> filters{"全部 " + std::to_string(state.logs.size()),
                                           "警告 " + std::to_string(count(Level::Warning)),
                                           "错误 " + std::to_string(count(Level::Error))};
    const auto copy = [] {
        safe([] {
            std::string content;
            for (const auto &entry : state.logs)
                if (logMatches(entry))
                    content += logLine(entry, state.privateLogs);
            if (content.empty())
                return;
            platform::clipboard(platform::wide(content));
            state.logsCopied = true;
            state.hint(state.privateLogs ? "已复制摘要，省略路径、姓名与文件内容" : "已复制完整日志");
        });
    };

    const bool compact = w < compactLogsWidth;
    constexpr float inset = 16;
    constexpr float panelGap = sectionGap;
    const float toolsHeight = logToolsHeight(w), headerHeight = logHeaderHeight(w);
    const float controlsWidth = w - inset * 2;
    constexpr float captionWidth = 192;
    const float toolsWidth = compact ? controlsWidth : controlsWidth - captionWidth - inset;
    const float followWidth = compact ? 124.f : 138.f;
    const float privateWidth = 132.f;
    const float copyWidth = compact ? 126.f : 138.f;
    const float filtersWidth =
        std::min(300.f, toolsWidth - followWidth - copyWidth - privateWidth - 4 * logToolbarGap);
    const auto heading = [&] {
        u.row("logs.heading")
            .size(compact ? controlsWidth : captionWidth, logTitleHeight)
            .alignItems(eui::Align::CENTER)
            .gap(9)
            .content([&] {
                symbols::draw(u, "logs.heading.accent", symbols::Mark::Log, 22);
                u.column("logs.heading.copy")
                    .width(captionWidth - 31)
                    .gap(2)
                    .content([&] {
                        text(u, "logs.title", "运行日志", captionWidth - 31, 26, 17);
                        text(u, "logs.retention",
                             "本次运行最多保留 " + std::to_string(logLimit) + " 条",
                             captionWidth - 31, 18, 11, muted);
                    })
                    .build();
            })
            .build();
    };
    const auto filterControl = [&](float width) {
        segments(u, "logfilter", filters, state.logFilter, width, filterLogs, 38);
    };
    const auto actions = [&] {
        toggle(u, "logfollow", "跟随最新", state.followLogs, followWidth, [](bool follow) {
            state.followLogs = follow;
            if (follow)
                state.logOffset = 1000000;
        });
        toggle(u, "logprivacy", "脱敏复制", state.privateLogs, privateWidth, [](bool on) {
            state.privateLogs = on;
            state.logsCopied = false;
            state.hint(on ? "仅复制摘要，省略文件路径和人员信息" : "完整日志可能包含路径和人员信息", on ? Level::Info : Level::Warning);
        });
        button(u, "copylogs", state.logsCopied ? "已复制日志" : "复制当前日志", copyWidth, copy,
               false, !shown, 38);
    };
    const auto toolbar = [&] {
        if (w < narrowLogsWidth) {
            u.column("logs.toolbar")
                .size(toolsWidth, toolsHeight)
                .gap(logToolbarGap)
                .content([&] {
                    filterControl(toolsWidth);
                    u.row("logs.toolbar.actions")
                        .size(toolsWidth, controlHeight)
                        .gap(logToolbarGap)
                        .justifyContent(eui::Align::END)
                        .alignItems(eui::Align::CENTER)
                        .content(actions)
                        .build();
                })
                .build();
            return;
        }
        u.row("logs.toolbar")
            .size(toolsWidth, toolsHeight)
            .gap(logToolbarGap)
            .alignItems(eui::Align::CENTER)
            .content([&] {
                filterControl(filtersWidth);
                u.rect("logs.toolbar.space")
                    .width(eui::SizeValue::fill())
                    .height(1)
                    .color("#00000000")
                    .build();
                actions();
            })
            .build();
    };

    constexpr float tableHeaderHeight = resultTableHeaderHeight, rowMinimum = 46;
    constexpr float cellInset = 14, timeWidth = 84, levelWidth = 58, cellGap = 12;
    constexpr float barWidth = 6, barGap = 4;
    const float tableWidth = w - logTableInset * 2;
    const float messageWidth = tableWidth - cellInset * 2 - timeWidth - levelWidth - cellGap * 2;
    // 测量真实换行行高，按当前宽度与缩放缓存。只省略视口外不带操作的行，
    // 保留所有按钮的键盘焦点顺序，完整复制和脱敏仍使用原始日志。
    struct LogLayout {
        unsigned sequence = 0;
        int filter = -1;
        float width = 0, scale = 0, height = 0;
        std::vector<float> edges;
    };
    auto &layout = u.state<LogLayout>("logs.layout");
    const auto rows = [&](Ui &v, float, float viewport) {
        const float offset = std::clamp(state.logOffset, 0.f, std::max(0.f, layout.height - viewport));
        const bool cull = &v == &u && layout.height > 2 * viewport;
        std::size_t index = 0;
        float skipped = 0;
        const auto spacer = [&] {
            if (skipped > 0)
                v.stack("log.space." + std::to_string(index)).size(tableWidth, skipped).build();
            skipped = 0;
        };
        for (const auto &entry : state.logs) {
            if (!logMatches(entry))
                continue;
            const auto i = index++;
            if (cull && entry.action == LogAction::None &&
                (layout.edges[i + 1] < offset - viewport / 2 ||
                 layout.edges[i] > offset + viewport * 1.5f)) {
                skipped += layout.edges[i + 1] - layout.edges[i];
                continue;
            }
            spacer();
            const bool alternate = i % 2 != 0;
            const auto id = "log." + std::to_string(entry.sequence);
            v.stack(id + ".wrap")
                .width(tableWidth)
                .content([&] {
                    v.rect(id + ".bg")
                        .width(eui::SizeValue::fill())
                        .height(eui::SizeValue::fill())
                        .ignoreLayout()
                        .color(alternate ? tableStripe : surface)
                        .build();
                    v.row(id)
                        .width(tableWidth)
                        .minHeight(rowMinimum)
                        .padding(cellInset, 9)
                        .gap(cellGap)
                        .content([&] {
                            text(v, id + ".time", entry.time, timeWidth, 28, 12, muted);
                            badge(v, id + ".level", levelName(entry.level), levelWidth,
                                  levelColor(entry.level), levelSurface(entry.level));
                            const float actionWidth = entry.action == LogAction::None ? 0 : 102.f;
                            const float mw = messageWidth - (actionWidth > 0 ? actionWidth + cellGap : 0);
                            v.text(id + ".message")
                                .width(mw)
                                .minHeight(28)
                                .text(entry.message)
                                .fontSize(tableValueFont)
                                .lineHeight(24)
                                .color(ink)
                                .verticalAlign(eui::VerticalAlign::Center)
                                .wrap()
                                .maxWidth(mw)
                                .build();
                            if (actionWidth > 0) {
                                const char *caption = entry.action == LogAction::Folder ? "打开目录"
                                    : entry.action == LogAction::Input ? "检查参数"
                                    : entry.action == LogAction::Settings ? "配置核对"
                                    : entry.action == LogAction::Import ? "重新导入" : "查看图表";
                                button(v, id + ".action", caption, actionWidth, [sequence = entry.sequence] {
                                    const auto it = std::find_if(state.logs.begin(), state.logs.end(),
                                        [sequence](const auto &e) { return e.sequence == sequence; });
                                    if (it != state.logs.end()) actOnLog(*it);
                                }, false, state.busy(), 34);
                            }
                        })
                        .build();
                })
                .build();
        }
        spacer();
    };

    const float available = std::max(
        logMinimumRowsHeight, h - headerHeight - panelGap - logTableInset * 2 - tableHeaderHeight);
    if (shown && (layout.sequence != state.logSequence || layout.filter != state.logFilter ||
                  layout.width != tableWidth || layout.scale != state.pixelScale)) {
        Ui measure;
        measure.begin("logs.measure");
        measure.column("rows")
            .width(tableWidth)
            .content([&] { rows(measure, tableWidth, available); })
            .build();
        measure.end();
        measure.layout(tableWidth, 0);
        layout.edges.clear();
        for (const auto &entry : state.logs) {
            if (!logMatches(entry)) continue;
            const auto *row = measure.find("log." + std::to_string(entry.sequence) + ".wrap");
            layout.edges.push_back(row->frame.y);
        }
        layout.height = measure.find("rows")->frame.height;
        layout.edges.push_back(layout.height);
        layout.sequence = state.logSequence;
        layout.filter = state.logFilter;
        layout.width = tableWidth;
        layout.scale = state.pixelScale;
    }
    const float bodyHeight = std::min(available, layout.height);
    const float tableHeight = shown ? logTableInset * 2 + tableHeaderHeight + bodyHeight
                                    : std::clamp(h - headerHeight - panelGap, logEmptyHeight, 300.f);
    u.column("logs.page")
        .size(w, h)
        .gap(panelGap)
        .content([&] {
            components::card(u, "logs.controls.card")
                .size(w, headerHeight)
                .theme(tokens())
                .padding(0)
                .color(surface)
                .radius(cardRadius)
                .border(1, line)
                .shadow(cardShadow())
                .content([&] {
                    if (compact)
                        u.column("logs.controls")
                            .size(w, headerHeight)
                            .padding(inset, logVerticalInset)
                            .gap(logToolbarGap)
                            .content([&] {
                                heading();
                                toolbar();
                            })
                            .build();
                    else
                        u.row("logs.controls")
                            .size(w, headerHeight)
                            .padding(inset, logVerticalInset)
                            .gap(inset)
                            .alignItems(eui::Align::CENTER)
                            .content([&] {
                                heading();
                                toolbar();
                            })
                            .build();
                })
                .build();
            components::card(u, "logs.card")
                .size(w, tableHeight)
                .theme(tokens())
                .padding(0)
                .color(surface)
                .radius(cardRadius)
                .border(1, line)
                .shadow(cardShadow())
                .content([&] {
                    if (!shown) {
                        const bool filtered = state.logFilter != 0;
                        const char *title = !filtered ? "暂无运行记录"
                                            : state.logFilter == 1 ? "暂无警告" : "暂无错误";
                        const char *hint = filtered && !state.logs.empty()
                            ? "本次运行没有符合当前筛选条件的记录。"
                            : "生成、保存和导出后的操作记录会显示在这里。";
                        emptyState(u, "logs.empty", w, tableHeight, searchIllustration(), title, hint, [&] {
                            if (filtered)
                                button(u, "logs.empty.all", "查看全部", 124, [] { filterLogs(0); });
                            else
                                button(u, "logs.empty.data", "前往数据", 124, [] { state.navigate(Page::Data); }, true);
                        });
                        return;
                    }
                    u.column("logs.table")
                        .size(w, tableHeight)
                        .padding(logTableInset)
                        .content([&] {
                            u.stack("logs.table.heading")
                                .size(tableWidth, tableHeaderHeight)
                                .content([&] {
                                    u.rect("logs.table.surface")
                                        .size(tableWidth, tableHeaderHeight)
                                        .color(tableHeader)
                                        .radius(controlRadius)
                                        .build();
                                    u.row("logs.table.labels")
                                        .size(tableWidth, tableHeaderHeight)
                                        .padding(cellInset, 0)
                                        .gap(cellGap)
                                        .alignItems(eui::Align::CENTER)
                                        .content([&] {
                                            text(u, "logs.table.time", "时间", timeWidth, 28, 12,
                                                 muted);
                                            u.text("logs.table.level")
                                                .size(levelWidth, 28)
                                                .text("级别")
                                                .fontSize(tableLabelFont)
                                                .color(muted)
                                                .horizontalAlign(eui::HorizontalAlign::Center)
                                                .verticalAlign(eui::VerticalAlign::Center)
                                                .build();
                                            text(u, "logs.table.message", "操作记录", messageWidth,
                                                 28, 12, muted);
                                        })
                                        .build();
                                })
                                .build();
                            components::scrollView(u, "logscroll")
                                .size(tableWidth + barWidth + barGap, bodyHeight)
                                .offset(state.logOffset)
                                .contentHeight(layout.height)
                                .composeOnScrollOffsetChange()
                                .theme(tokens())
                                .scrollbarWidth(barWidth)
                                .scrollbarGap(barGap)
                                .reserveScrollbar()
                                .onChange([&u](float offset) {
                                    state.logOffset = offset;
                                    const auto *scroll = u.find("logscroll");
                                    state.followLogs =
                                        scroll && offset >= scroll->scrollMaxOffset - 1;
                                    menu.id.clear();
                                })
                                .content(rows)
                                .build();
                        })
                        .build();
                })
                .build();
        })
        .build();
}

void logsPage(Ui &u, float w, float h) {
    const bool shown = std::any_of(state.logs.begin(), state.logs.end(), logMatches);
    if (h >= minimumLogPanelHeight(w, shown)) {
        state.logPageOffset = 0;
        logsPanel(u, w, h, shown);
        return;
    }
    components::scrollView(u, "logs.page.scroll")
        .size(w, h)
        .offset(state.logPageOffset)
        .theme(tokens())
        .scrollbarWidth(6)
        .scrollbarGap(4)
        .reserveScrollbar()
        .onChange([](float offset) {
            state.logPageOffset = offset;
            menu.id.clear();
        })
        .content([shown](Ui &v, float width, float) {
            logsPanel(v, width, minimumLogPanelHeight(width, shown), shown);
        })
        .build();
}
