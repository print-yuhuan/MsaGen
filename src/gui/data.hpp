#pragma once
std::string levelName(Level level) {
    return level == Level::Error ? "错误" : level == Level::Warning ? "警告" : "信息";
}
constexpr float dataCardSpacing = sectionGap;

struct ResultPaneHeights {
    float fixed = 0, table = 0;
};
ResultPaneHeights dataResultHeights(float left, float right) {
    // Fixed-height form rows vary by target mode, available width and display scale.
    struct Measurement {
        float left = 0, right = 0, scale = 0;
        ResultPaneHeights heights;
        std::array<int, 5> modes{};
    };
    static Measurement cache;
    std::array<int, 5> targetModes{};
    for (std::size_t i = 0; i < targetModes.size(); ++i) targetModes[i] = state.draft.targets[i].mode;
    if (cache.left == left && cache.right == right && cache.scale == state.pixelScale &&
        cache.modes == targetModes)
        return cache.heights;
    Ui measure;
    measure.begin("data.column.measure");
    measure.row("columns")
        .gap(16)
        .content([&] {
            measure.column("form")
                .width(left)
                .gap(dataCardSpacing)
                .content([&] { inputs(measure, left); })
                .build();
            studySummary(measure, right);
        })
        .build();
    measure.end();
    measure.layout(left + right + 16, 0);
    const float fixed = measure.find("summary.card")->frame.height + dataCardSpacing + resultFixedHeight;
    cache = {left, right, state.pixelScale, {fixed, measure.find("form")->frame.height - fixed}, targetModes};
    return cache.heights;
}

void toggleReview(Ui &u) {
    if (!state.validResult() || !state.oneColumn) return;
    if (state.resultVisible) {
        state.generateOffset = state.inputOffset;
        state.preserveFocusOffset = true;
        state.focusRequest = state.inputFocus.empty() ? "center.hit" : state.inputFocus;
        state.resultVisible = false;
        return;
    }
    const auto *card = u.find("results.card");
    const auto *content = u.find("generationcontent");
    if (!card || !content) return;
    state.inputOffset = state.generateOffset;
    state.reviewTop = state.generateOffset = std::max(0.f, card->frame.y - content->frame.y);
    state.resultTab = 0;
    state.resultOffset = 0;
    state.resultVisible = true;
    state.focusRequest = "resulttabs.hit.0";
    state.preserveFocusOffset = true;
    menu = {};
}
void dataPage(Ui &u, float w, float h) {
    // ScrollView measures and builds its content at the same width with the reserved scrollbar.
    std::optional<ResultPaneHeights> heights;
    components::scrollView(u, "generatescroll")
        .size(w, h)
        .contentKey(formMeasureKey(w, h))
        .offset(state.generateOffset)
        .theme(tokens())
        .scrollbarGap(scrollGutter)
        .reserveScrollbar()
        .onChange([](float offset) {
            state.generateOffset = offset;
            if (state.resultVisible && offset + 90 < state.reviewTop)
                state.resultVisible = false;
            menu.id.clear();
        })
        .content([&heights](Ui &v, float cw, float viewport) {
            v.column("generationcontent")
                .width(cw)
                .gap(dataCardSpacing)
                .padding(0, 0, 0, 10)
                .content([&] {
                    state.oneColumn = cw < 1080;
                    if (!state.oneColumn) state.resultVisible = false;
                    notice(v, cw);
                    if (cw >= 1080) {
                        const float left = std::clamp(cw * .38f, 460.f, 500.f),
                                    right = cw - left - 16;
                        if (!heights)
                            heights = dataResultHeights(left, right);
                        v.row("split")
                            .width(cw)
                            .gap(16)
                            .content([&] {
                                v.column("inputcolumn")
                                    .width(left)
                                    .gap(dataCardSpacing)
                                    .disabled(state.busy())
                                    .content([&] { inputs(v, left); })
                                    .build();
                                v.column("resultcolumn")
                                    .width(right)
                                    .gap(dataCardSpacing)
                                    .content([&] {
                                        // Align the cards, but center the prompt above the fixed footer.
                                        results(v, right, viewport - heights->fixed, heights->table);
                                    })
                                    .build();
                            })
                            .build();
                    } else {
                        studySummary(v, cw);
                        v.column("inputcolumn")
                            .width(cw)
                            .gap(dataCardSpacing)
                            .disabled(state.busy())
                            .content([&] { inputs(v, cw); })
                            .build();
                        // Keep the tabs and actions together when scrolled to the end of the form.
                        results(v, cw, viewport - resultTabHeight - resultGap - resultInset - 20);
                    }
                })
                .build();
        })
        .build();
}
