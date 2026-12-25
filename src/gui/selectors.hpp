#pragma once
// Attach keyboard behavior to the component's actual hit area, so pointer and Tab
// focus use the same element. Keep this adaptation local to the application.
void keyboard(Ui &u, const std::string &id, std::function<bool(const eui::KeyEvent &)> fn) {
    if (auto *hit = u.find(id)) {
        hit->focusable = true;
        hit->interactive = true;
        hit->customFocusIndicator = true;
        hit->onKeyEvent = std::move(fn);
        // Use one finite color transition. EUI's independent hover blend otherwise
        // keeps retargeting it, including when the system disables animations.
        if (hit->hasStateColors) {
            hit->smoothStateColors = false;
            hit->transition = transition();
            hit->transition.properties = eui::AnimProperty::Color;
        }
        if (!hit->disabled && u.isFocused(id))
            hit->border = {2, eui::Color(blue)};
    }
}
bool activate(const eui::KeyEvent &key) {
    return key.action == core::KeyAction::Press &&
           (key.key == eui::InputKey::Enter || key.key == eui::InputKey::NumpadEnter ||
            key.key == eui::InputKey::Space);
}
// EUI's built-in indicators animate their entire screen-space frame. Only the
// horizontal selection offset should travel when a parent scrolls or changes layout.
void slideWithinControl(Ui &u, const std::string &id, float trackWidth) {
    if (auto *marker = u.find(id)) {
        auto &previousWidth = u.state<float>(id + ".trackWidth");
        marker->transform.translate.x = marker->x;
        marker->x = 0;
        marker->explicitFrameAnimation = false;
        marker->transition = transition(previousWidth == trackWidth ? selectionSeconds : 0.f);
        marker->transition.properties = eui::AnimProperty::Transform;
        previousWidth = trackWidth;
    }
}
void segments(Ui &u, const std::string &id, const std::vector<std::string> &items, int selected,
              float w, std::function<void(int)> select, float h = controlHeight,
              bool soft = false) {
    auto &choice = u.state<int>(id + ".choice");
    choice = selected;
    select = [&u, id, &choice, callback = std::move(select)](int next) {
        if (next != choice) {
            choice = next;
            callback(next);
        }
        u.requestFocus(id + ".hit." + std::to_string(next));
    };
    auto style = components::SegmentedStyle(tokens());
    // Every label stays legible as the selection passes underneath it.
    style.background = eui::Color(soft ? tableHeader : surfaceSoft);
    style.border = eui::Color(line);
    style.selected = eui::Color(soft ? surface : "#E0EAFF");
    style.selectedText = eui::Color(accentInk);
    style.text = eui::Color(fieldInk);
    components::segmented(u, id)
        .size(w, h)
        .items(items)
        .selected(selected)
        .theme(tokens())
        .style(style)
        .fontSize(controlFont)
        .transition(transition())
        .onChange(select)
        .build();
    slideWithinControl(u, id + ".indicator", w);
    for (int i = 0; i < int(items.size()); ++i) {
        const auto hitId = id + ".hit." + std::to_string(i);
        if (auto *hit = u.find(hitId)) {
            hit->hoverColor = components::theme::withAlpha(brandColor, .06f);
            hit->pressedColor = components::theme::withAlpha(brandColor, .13f);
        }
        keyboard(u, hitId,
                 [select, &choice, i, count = int(items.size())](const eui::KeyEvent &key) {
                     if (activate(key)) {
                         select(i);
                         return true;
                     }
                     if (!key.isDown())
                         return false;
                     int next = choice;
                     if (key.key == eui::InputKey::Right || key.key == eui::InputKey::Down)
                         next = (choice + 1) % count;
                     else if (key.key == eui::InputKey::Left || key.key == eui::InputKey::Up)
                         next = (choice + count - 1) % count;
                     else if (key.key == eui::InputKey::Home)
                         next = 0;
                     else if (key.key == eui::InputKey::End)
                         next = count - 1;
                     else
                         return false;
                     select(next);
                     return true;
                 });
        if (auto *hit = u.find(hitId))
            hit->focusable = i == selected;
    }
}
// Keep one focus group for the six destinations in both header layouts.
void mainTabs(Ui &u, const std::vector<std::string> &items, int selected, float w, float h,
              const std::function<void(int)> &select) {
    using symbols::Mark;
    constexpr std::array marks{Mark::Data, Mark::Chart, Mark::Log, Mark::Options, Mark::Help, Mark::About};
    const float cell = w / float(items.size());
    const bool icons = cell >= 82;
    const auto labelSize = icons ? 19.f : 18.f;
    constexpr float iconSize = 20.f, iconGap = 7.f;
    const float leading = icons ? iconSize + iconGap : 0.f;
    u.stack("pages")
        .size(w, h)
        .content([&] {
            for (int i = 0; i < int(items.size()); ++i) {
                const auto key = std::to_string(i);
                const auto hit = "pages.hit." + key;
                const bool active = selected == i;
                const float x = cell * i;
                const char *color = active ? accentInk : fieldInk;
                u.rect(hit)
                    .position(x + 2, 0)
                    .size(cell - 4, h)
                    .radius(8)
                    .states(active ? blueWashActive : surface, active ? "#E0EAFF" : surfaceHover,
                            "#D7E4FF")
                    .border(u.isFocused(hit) ? 1.5f : 0.f, blue)
                    .accessible(core::AccessibleRole::Tab, items[i])
                    .accessibleChecked(active)
                    .focusGroup("pages")
                    .transition(transition())
                    .animate(eui::AnimProperty::Color)
                    .onClick([select, i] { select(i); })
                    .build();
                u.find(hit)->customFocusIndicator = true;
                u.find(hit)->smoothStateColors = false;
                if (icons) {
                    const auto id = "pages.icon." + key;
                    const float center = x + (cell - iconGap - 2 * labelSize) * .5f;
                    platform::icons::draw(u, id, symbols::navigationSource(marks[i]),
                                          center - iconSize * .5f, (h - iconSize) * .5f,
                                          iconSize, state.pixelScale,
                                          eui::Color(active ? accentInk : muted));
                    u.find(id)->transition = transition();
                }
                u.text("pages.label." + key)
                    .position(x + leading, 0)
                    .size(cell - leading, h)
                    .fontSize(labelSize)
                    .text(items[i])
                    .color(color)
                    .horizontalAlign(eui::HorizontalAlign::Center)
                    .verticalAlign(eui::VerticalAlign::Center)
                    .transition(transition())
                    .animate(eui::AnimProperty::TextColor)
                    .build();
            }
            u.rect("pages.indicator")
                .position(cell * (selected + .5f) - 12, h - 2)
                .size(24, 2)
                .color(blue)
                .radius(1)
                .build();
        })
        .build();
}
void tabs(Ui &u, const std::string &id, const std::vector<std::string> &items, int selected,
          float w, std::function<void(int)> select, float h = controlHeight) {
    auto &choice = u.state<int>(id + ".choice");
    choice = selected;
    select = [&u, id, &choice, callback = std::move(select)](int next) {
        if (next != choice) {
            choice = next;
            callback(next);
        }
        u.requestFocus(id + ".hit." + std::to_string(next));
    };
    const bool main = id == "pages";
    if (main) {
        mainTabs(u, items, selected, w, h, select);
    } else {
        auto style = components::TabsStyle(tokens());
        style.text = eui::Color(muted);
        style.selectedText = eui::Color(accentInk);
        style.border = eui::Color(line);
        components::tabs(u, id)
            .size(w, h)
            .items(items)
            .selected(selected)
            .fontSize(controlFont)
            .theme(tokens())
            .style(style)
            .transition(transition())
            .onChange(select)
            .build();
    }
    slideWithinControl(u, id + ".indicator", w);
    for (int i = 0; i < int(items.size()); ++i) {
        const auto hitId = id + ".hit." + std::to_string(i);
        if (auto *hit = u.find(hitId); hit && !main) {
            hit->transition = transition();
            hit->smoothStateColors = false;
            hit->hoverColor = eui::Color(i == selected ? blueWashActive : surfaceHover);
            hit->pressedColor = eui::Color(surfacePressed);
        }
        keyboard(u, hitId,
                 [select, &choice, i, count = int(items.size())](const eui::KeyEvent &key) {
                     if (!key.isDown())
                         return false;
                     int next = choice;
                     if (activate(key))
                         next = i;
                     else if (key.key == eui::InputKey::Right || key.key == eui::InputKey::Down)
                         next = (choice + 1) % count;
                     else if (key.key == eui::InputKey::Left || key.key == eui::InputKey::Up)
                         next = (choice + count - 1) % count;
                     else if (key.key == eui::InputKey::Home)
                         next = 0;
                     else if (key.key == eui::InputKey::End)
                         next = count - 1;
                     else
                         return false;
                     select(next);
                     return true;
                 });
        if (auto *hit = u.find(hitId))
            hit->focusable = i == selected;
    }
}
void toggle(Ui &u, const std::string &id, const std::string &label, bool value, float w,
            std::function<void(bool)> change, bool disabled = false) {
    auto style = components::SwitchStyle(tokens());
    style.off = eui::Color("#8295AE");
    if (disabled) {
        style.off = eui::Color("#E2E7EF");
        style.on = eui::Color("#A7B7D9");
        style.text = eui::Color(inkDisabled);
        style.rowHover = style.rowPressed = eui::Color("#00000000");
    }
    auto &checked = u.state<bool>(id + ".checked");
    checked = value;
    auto flip = [&checked, disabled, change = std::move(change)] {
        if (!disabled) {
            checked = !checked;
            change(checked);
        }
    };
    components::toggleSwitch(u, id)
        .size(w, controlHeight)
        .checked(value)
        .text(label)
        .fontSize(controlFont)
        .trackSize(38, 22)
        .theme(tokens())
        .style(style)
        .disabled(disabled)
        .transition(transition())
        .onChange([flip](bool) { flip(); })
        .build();
    slideWithinControl(u, id + ".knob", 38.f);
    if (auto *hit = u.find(id + ".hit"))
        hit->disabled = disabled;
    keyboard(u, id + ".hit", [flip, disabled](const eui::KeyEvent &key) {
        if (disabled || !activate(key))
            return false;
        flip();
        return true;
    });
    if (auto *hit = u.find(id + ".hit"))
        hit->focusable = !disabled;
}
void stepper(Ui &u, const std::string &id, std::string &value, float w, int lo, int hi) {
    const int current = std::clamp(std::atoi(value.c_str()), lo, hi);
    // EUI may dispatch several actions before the next compose. Apply each step
    // to the current draft, not to the value captured by the rendered button.
    auto step = [&value, lo, hi](int delta) {
        const auto n = std::clamp(std::atoi(value.c_str()), lo, hi);
        const auto next = std::to_string(std::clamp(n + delta, lo, hi));
        if (next != value) {
            value = next;
            state.changed();
        }
    };
    auto style = components::StepperStyle(tokens());
    style.radius = controlRadius;
    style.button = eui::Color(surfaceSoft);
    style.buttonDisabled = eui::Color(surfaceDisabled);
    style.fieldBorder = eui::Color(fieldBorder);
    style.field = eui::Color(surface);
    style.accent = eui::Color(ink);
    style.text = eui::Color(accentInk);
    style.mutedText = eui::Color(inkDisabled);
    style.shadow = {};
    components::stepper(u, id)
        .size(w, controlHeight)
        .value(current)
        .min(lo)
        .max(hi)
        .fontSize(controlFont)
        .theme(tokens())
        .style(style)
        .transition(transition())
        .onChange([step, current](long long n) {
            if (n != current)
                step(n > current ? 1 : -1);
        })
        .build();
    for (const auto &part : {std::string(".minus.bg"), std::string(".plus.bg")}) {
        if (auto *hit = u.find(id + part)) {
            hit->accessibleName = part == ".minus.bg" ? "减少" : "增加";
            if (hit->disabled) {
                hit->focusable = false;
                continue;
            }
        }
        keyboard(u, id + part, [step, part](const eui::KeyEvent &key) {
            if (activate(key))
                step(part == ".minus.bg" ? -1 : 1);
            else if (key.isDown() &&
                     (key.key == eui::InputKey::Up || key.key == eui::InputKey::Right))
                step(1);
            else if (key.isDown() &&
                     (key.key == eui::InputKey::Down || key.key == eui::InputKey::Left))
                step(-1);
            else
                return false;
            return true;
        });
    }
}
