#pragma once

void motionChecks() {
    applyMotionPreference(true);
    for (double hz : {60., 90., 120., 144., 240.}) {
        app::AppRunner clock;
        clock.frameInterval = 1. / hz;
        clock.lastFrameTime = 1.;
        clock.resumeAfterWait(11.);
        const float first = clock.consumeFrameDelta(11.);
        require(std::abs(first - clock.frameInterval) < 1.e-6, "animation starts after idle");
        clock.advanceFrameClock(11., true);
        require(clock.nextFrameTime > 11., "no duplicate frame on wake");
        core::AnimatedValue<float> opacity;
        auto fade = transition(selectionSeconds);
        opacity.setTarget(0.f, fade);
        opacity.setTarget(1.f, fade);
        opacity.tick(first);
        const float partial = opacity.value();
        require(partial > 0 && partial < 1, "first visible state");
        opacity.setTarget(0.f, fade);
        require(opacity.value() == partial, "reverse at the painted value");
        opacity.tick(first);
        require(opacity.value() < partial && opacity.value() > 0, "fade out smoothly");
        opacity.setTarget(1.f, fade);
        opacity.tick(selectionSeconds + first);
        require(!opacity.isActive() && opacity.value() == 1, "animation settles");
    }

    Ui u;
    state.navigate(Page::Options);
    state.draft.parts = "8";
    state.changed();
    frame(u, 1280, 820);
    const bool initial = state.draft.requireNormality;
    clicks(u, "normality.hit");
    require(state.draft.requireNormality == initial, "two rapid switch actions");
    clicks(u, "parts.plus.bg");
    click(u, "parts.plus.bg");
    require(state.draft.parts == "10", "stepper clamps queued clicks");
    frame(u, 1280, 820);
    require(u.find("parts.plus.bg")->disabled && !u.find("parts.plus.bg")->focusable,
            "stepper limit removes the tab stop");

    const auto key = [&](eui::InputKey code) {
        eui::KeyEvent event{};
        event.key = code;
        event.action = core::KeyAction::Press;
        auto *control = u.find("scale");
        require(control && control->onKeyEvent && control->onKeyEvent(event), "menu shortcut");
    };
    key(eui::InputKey::F4);
    frame(u, 1280, 820);
    auto *panel = u.find("menubox");
    require(panel && panel->onFrame && !panel->disabled && panel->opacity > 0, "open dropdown");
    panel->onFrame(0.f);
    frame(u, 1280, 820);
    require(u.find("menubox")->opacity == 1.f, "dropdown fade target");
    key(eui::InputKey::Escape);
    frame(u, 1280, 820);
    panel = u.find("menubox");
    require(panel && panel->disabled && panel->accessibleHidden && panel->onTimer &&
            !u.find("menubackdrop") && u.find("menu.exit"), "exiting menu blocks repeat presses");
    key(eui::InputKey::F4);
    frame(u, 1280, 820);
    panel = u.find("menubox");
    require(panel && !panel->disabled && !panel->onTimer && panel->opacity == 1.f,
            "reopen during exit without a second fade seed");
    const auto changes = state.formRevision;
    clicks(u, "menuitem1");
    require(state.draft.scale == 1 && state.formRevision == changes + 1, "one menu selection");
    frame(u, 1280, 820);
    panel = u.find("menubox");
    require(panel && panel->onTimer && panel->timerSeconds == selectionSeconds, "menu exit delay");
    panel->onTimer();
    frame(u, 1280, 820);
    require(!u.find("menubox") && !u.find("menu.exit"), "menu fully released");

    for (int i = 0; i < 18; ++i) {
        click(u, "pages.hit." + std::to_string(i % 6));
        frame(u, i % 2 ? 1280.f : 620.f, 640, i % 2 ? 1.f : 1.5f);
        require(int(state.page) == i % 6 && menu.id.empty(), "rapid navigation");
    }
    state.navigate(Page::Options);
    state.toggleSearchBudget();
    applyMotionPreference(false);
    frame(u, 1280, 820);
    require(state.searchBudgetProgress() == 1.f && !u.find("advanced.reveal")->disabled,
            "system preference settles the disclosure");
    applyMotionPreference(true);
    require(state.searchBudgetProgress() == 1.f, "restoring motion does not replay");

    std::promise<void> finish;
    auto release = finish.get_future();
    const auto start = wakes.load();
    startVisualExport(false, 1, [gate = std::move(release)]() mutable {
        if (gate.wait_for(std::chrono::seconds(5)) != std::future_status::ready)
            throw std::runtime_error("export gate timeout");
        return scratch / "chart.svg";
    });
    frame(u);
    require(!u.find("body")->onTimer && visual.busy(), "export waits without periodic paints");
    finish.set_value();
    waitFor([&] { return wakes.load() > start; });
    frame(u);
    require(!visual.busy() && visual.lastExportPath == scratch / "chart.svg",
            "export notification publishes the completed path");
}
