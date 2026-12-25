#pragma once
void inputControl(Ui &u, const std::string &id, std::string &value, float w,
                  const std::string &hint, std::function<void()> changed,
                  const std::string &label = "", bool disabled = false, bool multiline = false) {
    const bool focused = !disabled && u.isFocused(id + ".hit");
    if (focused && state.page == Page::Data && !state.resultVisible)
        state.inputFocus = id + ".hit";
    auto style = components::InputStyle(tokens());
    style.background = eui::Color(disabled ? surfaceDisabled : surface);
    style.border = eui::Color(disabled ? line : fieldBorder);
    style.focusBorder = brandColor;
    style.text = eui::Color(disabled ? inkDisabled : ink);
    style.placeholder = eui::Color(disabled ? inkDisabled : muted);
    style.shadow = {};
    style.radius = controlRadius;
    // Reserve the scrollbar and two complete lines even for an empty multiline field.
    constexpr float twoLines = 2 * fieldInset + 2 * controlFont * 1.2f;
    components::input(u, id)
        .size(w, multiline ? std::ceil(twoLines) : controlHeight)
        .multiline(multiline)
        .scrollbar(multiline)
        .accessibleName(label)
        .value(value)
        .placeholder(hint)
        .fontSize(controlFont)
        .inset(fieldInset)
        .theme(tokens())
        .style(style)
        .transition(transition())
        .onChange([&value, changed = std::move(changed)](const std::string &s) {
            if (value == s)
                return;
            value = s;
            if (changed)
                changed();
        })
        .build();
    if (auto *hit = u.find(id + ".hit")) {
        hit->customFocusIndicator = true;
        hit->transition.properties = eui::AnimProperty::Color;
        hit->disabled = disabled;
        hit->focusable = !disabled;
        if (focused)
            hit->border = {2, brandColor};
        if (!disabled && !focused) {
            hit->hasStateColors = true;
            hit->smoothStateColors = false;
            hit->hoverColor = eui::Color(surfaceHover);
            hit->pressedColor = eui::Color(surface);
        }
    }
}
void input(Ui &u, const std::string &id, std::string &value, float w, const std::string &hint = "",
           bool exportOnly = false, const std::string &label = "", bool disabled = false) {
    inputControl(u, id, value, w, hint, [exportOnly] {
        if (exportOnly)
            state.outputChanged();
        else
            state.changed();
    }, label, disabled);
}
void fieldLabel(Ui &u, const std::string &id, const std::string &label, float w,
                bool disabled = false) {
    u.text(id)
        .size(w, labelHeight)
        .text(label)
        .fontSize(labelFont)
        .color(disabled ? inkDisabled : fieldInk)
        .verticalAlign(eui::VerticalAlign::Center)
        .build();
}
void field(Ui &u, const std::string &id, const std::string &label, std::string &v, float w,
           const std::string &hint = "", bool exportOnly = false, bool disabled = false) {
    u.column(id + ".field")
        .width(w)
        .disabled(disabled)
        .gap(labelGap)
        .content([&] {
            fieldLabel(u, id + ".label", label, w, disabled);
            input(u, id, v, w, hint, exportOnly, label, disabled);
        })
        .build();
}
eui::Shadow cardShadow() {
    eui::Shadow shadow;
    shadow.enabled = true;
    shadow.offset = {0, 3};
    shadow.blur = 14;
    shadow.color = eui::Color("#142B480A");
    return shadow;
}
constexpr float secondaryNavHeight = 50.f, secondaryNavInset = 12.f, secondaryNavGap = 14.f;
void navigationCard(Ui &u, const std::string &id, const std::string &rowId, float w,
                    const std::function<void()> &content) {
    components::card(u, id)
        .size(w, secondaryNavHeight)
        .theme(tokens())
        .padding(0)
        .radius(cardRadius)
        .color(surface)
        .border(1, line)
        .shadow(cardShadow())
        .content([&] {
            u.row(rowId)
                .size(w, secondaryNavHeight)
                .padding(secondaryNavInset, 0)
                .gap(secondaryNavGap)
                .alignItems(eui::Align::CENTER)
                .content(content)
                .build();
        })
        .build();
}
constexpr float resultInset = 16, resultGap = 9, sectionTitleHeight = 27;
constexpr float resultSummaryHeight = 72, resultTabHeight = 40;
constexpr float resultTableHeaderHeight = 40, previewPaginationHeight = 32;
void importInsightData();
void importDataButton(Ui &u, const std::string &id, float width, bool primary = false);
void compareGeneratedStudy();
void copyStudyNumbers() {
    if (!state.displayedResult()) return;
    try {
        const auto &r = *state.result;
        std::string content = "研究\t" + msa::study_label(r) + "\r\n指标\t实际值\t下限\t上限\r\n";
        for (const auto *key : msa::metric_keys) {
            const auto bounds = msa::acceptance(r.config, key);
            const auto label = [](double v) { return std::isfinite(v) ? Json(v).dump() : std::string("无界"); };
            content += std::string(key) + "\t" + r.metrics.at(key).dump() + "\t" +
                (bounds ? label(bounds->first) : "") + "\t" + (bounds ? label(bounds->second) : "") + "\r\n";
        }
        platform::clipboard(platform::wide(content));
        state.feedback("已复制完整指标与接受范围");
    } catch (const std::exception &e) { state.feedback("复制失败", e.what(), Level::Warning); }
}
constexpr float resultFixedHeight = 2 * resultInset + controlHeight + resultSummaryHeight +
                                    resultTabHeight + 3 * resultGap;

void section(Ui &u, const std::string &id, const std::string &title, float w,
             std::function<void(float)> fn) {
    const bool compact = id == "rules" || id == "targets" || id == "results";
    const float inset = compact || w < 610 ? resultInset : 20.0f;
    const float verticalInset = id == "summary" || id == "rules" ? 12.f
                                : id == "targets"                ? 14.f
                                                                 : inset;
    const float contentGap = id == "summary" ? 4.f
                             : id == "rules" ? 7.f
                             : compact       ? resultGap
                                             : sectionGap;
    components::card(u, id + ".card")
        .width(w)
        .wrapContentHeight()
        .theme(tokens())
        .padding(0)
        .color(surface)
        .radius(cardRadius)
        .border(1, line)
        .shadow(cardShadow())
        .content([&] {
            u.column(id)
                .width(w)
                .padding(inset, verticalInset)
                .gap(contentGap)
                .content([&] {
                    if (id != "summary" && !title.empty())
                        u.row(id + ".heading")
                            .width(w - inset * 2)
                            .gap(9)
                            .alignItems(eui::Align::CENTER)
                            .content([&] {
                                symbols::draw(u, id + ".accent", symbols::heading(id), 22);
                                const bool result = id == "results";
                                const float available = w - inset * 2 - 31;
                                const bool shortTitle = available < 520;
                                const float bw = shortTitle ? 98.f : 122.f;
                                const float label = result ? available - 2 * (bw + 9) : available;
                                text(u, id + ".title", labelThatFits(title, label, 21), label,
                                     result ? controlHeight : sectionTitleHeight, 15.5f, ink);
                                if (result) {
                                    button(u, "result.copy", shortTitle ? "复制数值" : "复制原始值", bw, copyStudyNumbers,
                                           false, !state.validResult());
                                    button(u, "result.compare", "方法对比", bw, compareGeneratedStudy, false, !state.validResult());
                                }
                            })
                            .build();
                    fn(w - inset * 2);
                })
                .build();
        })
        .build();
}
// Errors stay beside the form until resolved.
void showLatestLog() {
    state.logFilter = 0;
    state.followLogs = true;
    state.logOffset = 1000000.f;
    state.logPageOffset = 0;
    state.logsCopied = false;
    state.navigate(Page::Logs);
}
const std::string &currentIssue() {
    if (state.page == Page::Options && !state.saveError.empty())
        return state.saveError;
    return state.dataExportError.empty() ? state.message : state.dataExportError;
}
// ScrollView 只缓存内容高度。额外区分临界宽度、显示缩放、草稿和结果，
// 避免跨页复用折行高度。错误、变更详情及正在展开的区域始终实时测量。
std::string formMeasureKey(float width, float height, bool animating = false) {
    if (animating || !currentIssue().empty() ||
        (state.page == Page::Options && (!state.loadedConfig || state.showChanges)))
        return {};
    return std::to_string(width) + "/" + std::to_string(height) + "/" +
           std::to_string(state.pixelScale) + "/" + std::to_string(state.formRevision) + "/" +
           std::to_string(static_cast<int>(state.status)) + "/" + std::to_string(state.resultTab) +
           "/" + std::to_string(state.optionsTab) + (state.advanced ? "/open" : "/closed");
}
Level issueLevel() {
    return (state.page != Page::Options || state.saveError.empty()) && state.dataExportError.empty() &&
                   (state.status == Status::Infeasible || state.status == Status::SearchFailed)
               ? Level::Warning
               : Level::Error;
}
