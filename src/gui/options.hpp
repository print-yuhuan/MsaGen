#pragma once
constexpr float optionsGridMinWidth = 1100;

template <typename Left, typename Right>
void pairedCards(Ui &u, const std::string &id, float w, Left left, Right right,
                 float splitWidth = optionsGridMinWidth) {
    if (w < splitWidth) {
        left(u, w);
        right(u, w);
        return;
    }
    constexpr float gap = 20;
    const float column = (w - gap) / 2;
    u.row(id)
        .width(w)
        .gap(gap)
        .alignItems(eui::Align::STRETCH)
        .content([&] {
            left(u, column);
            right(u, column);
        })
        .build();
}
void chartStyleSettings(Ui &u, float w);
void chartExportSettings(Ui &u, float w);
void openChartOptions() {
    state.optionsTab = chartOptionsTab;
    state.configOffset = 0;
    state.navigate(Page::Options);
}
// The location card ends the File tab. Let the scroll view measure the actual
// content (including any wrapped notices) before resolving this one-shot jump.
constexpr float configLocationOffset = std::numeric_limits<float>::max();
void openConfigLocation() {
    state.optionsTab = fileOptionsTab;
    state.configOffset = configLocationOffset;
    menu.id.clear();
    state.navigate(Page::Options);
}
void config(Ui &u, float w, float disclosureProgress = state.searchBudgetProgress()) {
    notice(u, w);
    configActions(u, w);
    if (state.optionsTab == 0) {
        pairedCards(u, "options.study.definition", w, designSettings, generationSettings);
        pairedCards(
            u, "options.study.generation", w, generationRules,
            [disclosureProgress](Ui &v, float c) { searchSettings(v, c, disclosureProgress); });
    } else if (state.optionsTab == 1) {
        pairedCards(u, "options.analysis.method", w, methodSettings, evaluationSettings);
        if (state.draft.analysisMethod)
            pairedCards(u, "options.analysis.evaluation", w, processSettings, statisticsSettings);
        else
            processSettings(u, w);
    } else if (state.optionsTab == chartOptionsTab) {
        chartStyleSettings(u, w);
        chartExportSettings(u, w);
    } else if (state.optionsTab == fileOptionsTab) {
        fileSettings(u, w, false);
        if (state.draft.csvFormat == 0)
            exportSettings(u, w);
        else
            pairedCards(u, "options.output", w, exportSettings, runOrderSettings);
        fileSettings(u, w, true);
    }
    if (state.optionsTab == fileOptionsTab)
        pathSettings(u, w);
}
void optionsPage(Ui &u, float w, float h) {
    const float navigationWidth = w - tokens().metrics.control.scrollbar - scrollGutter;
    constexpr float titleWidth = 66;
    const float disclosureProgress = state.searchBudgetProgress();
    u.column("options.page")
        .size(w, h)
        .gap(sectionGap)
        .content([&] {
            navigationCard(u, "options.navigation", "options.intro", navigationWidth, [&] {
                text(u, "options.title", "选项", titleWidth, 38, 16, accentInk);
                const float tabsWidth =
                    navigationWidth - titleWidth - secondaryNavGap - 2 * secondaryNavInset;
                tabs(
                    u, "options.tabs", {"研究", "分析", "图表", "文件"}, state.optionsTab,
                    std::min(tabsWidth, 480.f),
                    [](int i) {
                        state.optionsTab = i;
                        state.configOffset = 0;
                        menu.id.clear();
                    },
                    38);
            });
            components::scrollView(u, "configscroll")
                .size(w, h - secondaryNavHeight - sectionGap)
                .contentKey(formMeasureKey(w, h, disclosureProgress != (state.advanced ? 1.f : 0.f)))
                .offset(state.configOffset)
                .theme(tokens())
                .scrollbarGap(scrollGutter)
                .reserveScrollbar()
                .transition(transition())
                .onChange([](float offset) {
                    state.configOffset = offset;
                    menu.id.clear();
                })
                .content([disclosureProgress](Ui &v, float cw, float) {
                    v.column("configcontent")
                        .width(cw)
                        .gap(16)
                        .padding(0, 0, 0, 12)
                        .disabled(state.busy())
                        .content([&] { config(v, cw, disclosureProgress); })
                        .build();
                })
                .build();
            if (state.configOffset == configLocationOffset && u.find("copypath.bg"))
                u.requestFocus("copypath.bg");
            state.configOffset = u.find("configscroll")->scrollOffset;
        })
        .build();
}
