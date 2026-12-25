#pragma once
void compareGeneratedStudy() {
    if (!state.validResult()) return;
    ++visual.selectionRevision;
    visual.exportInfo = false;
    visual.importedSelected = false;
    visual.returnToDetail = false;
    visual.comparison.detailOffset = visual.offset = 0;
    visual.workspace = 0;
    switchChartWorkspace(true);
    state.navigate(Page::Charts);
}
void requestFieldFocus(Ui &u) {
    if (state.focusRequest.empty() || pendingImport) return;
    auto id = std::exchange(state.focusRequest, {});
    const bool preserveOffset = std::exchange(state.preserveFocusOffset, false);
    auto acceptsFocus = [&](const std::string &name) {
        const auto *control = u.find(name);
        return control && control->focusable && !control->disabled;
    };
    if (!acceptsFocus(id)) {
        // Only the selected segment and enabled stepper buttons can receive focus.
        const auto prefix = id.substr(0, id.find(".hit"));
        for (const auto *suffix : {".plus.bg", ".minus.bg", ".hit.0", ".hit.1", ".bg", ""})
            if (acceptsFocus(prefix + suffix)) { id = prefix + suffix; break; }
    }
    if (!acceptsFocus(id)) return;
    auto *hit = u.find(id);
    u.requestFocus(id);
    if (preserveOffset || (state.page != Page::Data && state.page != Page::Options)) return;
    const auto page = state.page;
    hit->onFrame = [&u, id, page](float) {
        if (state.page != page) return;
        const auto *target = u.find(id);
        const auto *view = u.find(page == Page::Options ? "configscroll" : "generatescroll");
        if (!target || !view) return;
        auto &offset = page == Page::Options ? state.configOffset : state.generateOffset;
        const float context = std::clamp(view->frame.height - target->frame.height - 6.f, 0.f, 66.f);
        offset = std::clamp(target->frame.y - view->frame.y - context, 0.f, std::max(0.f, view->scrollMaxOffset));
        app::requestUpdate();
    };
}
bool closing = false;
bool hasPendingWork() {
    return state.busy() || batch.busy() || studyFiles.busy() || dataWrite.busy() ||
           saveJob.busy() || visual.busy() || importJob.busy();
}
// Keep the message pump responsive until atomic writes finish. Closing twice
// must not submit another command or bypass an in-flight file verification.
bool deferClose() {
    if (pendingImport) {
        cancelStudyImport();
        app::requestUpdate();
        return true;
    }
    if (!hasPendingWork()) return false;
    if (!closing) {
        closing = true;
        ++visual.selectionRevision;
        state.requestCancel();
        batch.cancel = true;
        menu = {};
        app::requestUpdate();
    }
    return true;
}
void appKeyEvent(const eui::KeyEvent &key) {
    if (closing || !key.isDown())
        return;
    if (pendingImport) {
        if (key.action == core::KeyAction::Press && key.key == eui::InputKey::Escape)
            cancelStudyImport();
        return;
    }
    if (state.page == Page::Help && key.action == core::KeyAction::Press && menu.id.empty()) {
        if (key.key == eui::InputKey::F && key.modifiers.control) {
            guidance::nav.search();
            app::requestUpdate();
            return;
        }
        if (key.key == eui::InputKey::Escape && guidance::nav.searching) {
            guidance::nav.back();
            app::requestUpdate();
            return;
        }
    }
    if (state.page == Page::Options && !state.busy() && menu.id.empty() &&
        key.action == core::KeyAction::Press && key.key == eui::InputKey::S &&
        key.modifiers.control && !key.modifiers.alt && !key.modifiers.shift) {
        saveSettings();
        return;
    }
    if (key.key == eui::InputKey::Escape && state.page == Page::Charts && menu.id.empty() &&
        !visual.comparing && visual.preview.inspection.active() >= 0) {
        visual.preview.inspection = {};
        app::requestUpdate();
    }
    if (key.key == eui::InputKey::Tab || key.key == eui::InputKey::Escape)
        menu.id.clear();
}

void applyMotionPreference(bool enabled) {
    if (state.motion == enabled)
        return;
    state.motion = enabled;
    if (!enabled)
        state.advancedFrom = state.advanced ? 1.f : 0.f;
    app::requestUpdate();
}
void refreshSystemMotionPreference() {
    BOOL enabled = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0))
        applyMotionPreference(enabled != FALSE);
}
void applyLightTitleBar(HWND window) {
    constexpr BOOL immersiveDarkMode = FALSE;
    DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &immersiveDarkMode,
                          sizeof(immersiveDarkMode));
    // 仅在标题栏背景设置成功后调整文字颜色。
    if (SUCCEEDED(DwmSetWindowAttribute(window, DWMWA_CAPTION_COLOR, &headerBackground,
                                        sizeof(headerBackground)))) {
        constexpr COLORREF captionText = RGB(19, 37, 65);
        DwmSetWindowAttribute(window, DWMWA_TEXT_COLOR, &captionText, sizeof(captionText));
    }
}
LRESULT CALLBACK guiWindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                               UINT_PTR subclassId, DWORD_PTR) {
    if (message == WM_THEMECHANGED || message == WM_SETTINGCHANGE)
        applyLightTitleBar(window);
    if (message == WM_SETTINGCHANGE)
        refreshSystemMotionPreference();
    if (message == WM_DISPLAYCHANGE || message == WM_SETTINGCHANGE ||
        (message == WM_WINDOWPOSCHANGED &&
         MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST) != state.limitMonitor)) {
        // A second display can have the same DPI but a smaller work area.
        state.limitScale = 0;
        app::requestUpdate();
    }
    if (message == WM_TIMER && wparam == footerHintTimer) {
        // A new hint can replace one whose timer message is already queued.
        const auto remaining = state.footerEntered + footerHintDuration - Clock::now();
        if (!state.footerMessage.empty() && remaining > Clock::duration::zero()) {
            const auto delay = std::chrono::ceil<std::chrono::milliseconds>(remaining);
            SetTimer(window, footerHintTimer, static_cast<UINT>(delay.count()), nullptr);
        } else {
            KillTimer(window, footerHintTimer);
            app::requestUpdate();
        }
        return 0;
    }
    if (message == WM_CLOSE && deferClose()) return 0;
    if (message == WM_NCDESTROY)
        RemoveWindowSubclass(window, guiWindowProc, subclassId);
    return DefSubclassProc(window, message, wparam, lparam);
}
