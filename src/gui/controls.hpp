#pragma once
void text(Ui &u, const std::string &id, const std::string &s, float w, float h = 24,
          float size = 15, const char *c = ink) {
    u.text(id)
        .size(w, h)
        .text(s)
        .fontSize(size * 1.35f)
        .color(c)
        .verticalAlign(eui::VerticalAlign::Center)
        .build();
}
void paragraph(Ui &u, const std::string &id, const std::string &content, float w,
               const char *color = muted, float fontSize = 19) {
    u.text(id).width(w).text(content).wrap().maxWidth(w).fontSize(fontSize)
        .lineHeight(std::ceil(fontSize * 1.36f)).color(color).build();
}
void badge(Ui &u, const std::string &id, const std::string &label, float w,
           const char *color = blue, const char *fill = blueWash) {
    u.stack(id)
        .size(w, 28)
        .content([&] {
            u.rect(id + ".bg").size(w, 28).color(fill).radius(7).build();
            u.text(id + ".text")
                .size(w, 28)
                .text(label)
                .fontSize(16)
                .color(color)
                .horizontalAlign(eui::HorizontalAlign::Center)
                .verticalAlign(eui::VerticalAlign::Center)
                .build();
        })
        .build();
}
void button(Ui &u, const std::string &id, const std::string &s, float w, std::function<void()> fn,
            bool primary = false, bool disabled = false, float h = controlHeight) {
    const bool focus = !disabled && u.isFocused(id + ".bg");
    constexpr auto black = eui::Color::fromHex(0x000000);
    components::button(u, id)
        .size(w, h)
        .text(s)
        .fontSize(controlFont)
        .theme(tokens(), primary)
        .colors(disabled  ? surfaceDisabled
                : primary ? blue
                          : surface,
                primary ? core::mixColor(brandColor, black, .10f) : eui::Color(surfaceHover),
                primary ? core::mixColor(brandColor, black, .20f) : eui::Color(surfacePressed))
        .textColor(disabled  ? inkDisabled
                   : primary ? surface
                             : ink)
        .radius(controlRadius)
        .border(focus ? 2.0f : 1.0f, focus ? accentInk : disabled ? line : primary ? blue : fieldBorder)
        .shadow(7.0f, 0, 2, components::theme::withAlpha(brandColor, .16f))
        .pressScale(1.0f)
        .transition(transition())
        .disabled(disabled)
        .onClick(fn)
        .build();
    keyboard(u, id + ".bg", [fn, disabled](const eui::KeyEvent &key) {
        if (disabled || !activate(key))
            return false;
        fn();
        return true;
    });
    if (auto *hit = u.find(id + ".bg")) {
        if (!primary || disabled)
            hit->shadow = {};
        if (disabled)
            hit->focusable = false;
    }
}
// The icon and caption share one hit target. Compact buttons drop only the icon.
void actionButton(Ui &u, const std::string &id, symbols::Mark mark, const std::string &label,
                  float w, std::function<void()> action, bool primary = false, bool disabled = false) {
    const float labelWidth = measuredWidth(label, controlFont);
    constexpr float icon = 20, gap = 7;
    u.stack(id + ".action")
        .size(w, controlHeight)
        .content([&] {
            button(u, id, label, w, action, primary, disabled);
            if (labelWidth + icon + gap + 18 > w)
                return;
            if (auto *content = u.find(id + ".text"))
                content->transform.translate.x = (icon + gap) * .5f;
            platform::icons::draw(u, id + ".symbol", symbols::source(mark),
                                  (w - labelWidth - icon - gap) * .5f, (controlHeight - icon) * .5f,
                                  icon, state.pixelScale,
                                  eui::Color(disabled ? inkDisabled : primary ? surface : accentInk));
        })
        .build();
}
// Mouse and keyboard events share one batch. A file picker can run its own
// message loop, so latch before entering it and rearm on the next composition.
auto fileCommand(Ui &u, std::function<void()> run, const std::string &id = "file.command") {
    auto &handled = u.state<bool>(id);
    handled = false;
    return [&handled, run = std::move(run), page = state.page] {
        if (handled || page != state.page || state.busy())
            return;
        handled = true;
        run();
    };
}
// 短选项直接呈现，按文字宽度换行；只过渡颜色，不移动控件或输入焦点。
void choiceChips(Ui &u, const std::string &id, const std::vector<std::string> &items, int selected,
                 float w, std::function<void(int)> select, bool disabled = false) {
    if (items.empty())
        return;
    auto &choice = u.state<int>(id + ".choice");
    choice = selected;
    const int count = static_cast<int>(items.size());
    float minimum = 80;
    for (const auto &item : items)
        minimum = std::max(minimum, measuredWidth(item, controlFont) + 36);
    const int columns = std::clamp(static_cast<int>((w + 8) / (minimum + 8)), 1, count);
    const float cell = (w - 8 * (columns - 1)) / columns;
    auto choose = [&u, id, &choice, disabled, callback = std::move(select)](int next) {
        if (disabled)
            return;
        if (next != choice) {
            choice = next;
            callback(next);
        }
        u.requestFocus(id + ".item." + std::to_string(next) + ".bg");
    };
    u.column(id)
        .width(w)
        .gap(8)
        .content([&] {
            for (int first = 0; first < count; first += columns)
                u.row(id + ".row." + std::to_string(first))
                    .width(w)
                    .gap(8)
                    .content([&] {
                        for (int i = first; i < std::min(count, first + columns); ++i) {
                            const auto itemId = id + ".item." + std::to_string(i);
                            const bool active = selected == i;
                            const bool focus = !disabled && u.isFocused(itemId + ".bg");
                            components::button(u, itemId)
                                .size(cell, 36)
                                .text(items[i])
                                .fontSize(controlFont)
                                .theme(tokens())
                                .colors(disabled ? surfaceDisabled
                                        : active ? blueWash
                                                 : surface,
                                        active ? blueWashActive : surfaceHover,
                                        active ? blueWashActive : surfacePressed)
                                .textColor(disabled ? inkDisabled
                                           : active ? accentInk
                                                    : ink)
                                .radius(controlRadius)
                                .border(focus ? 2.f : 1.f, !disabled && (focus || active) ? blue : line)
                                .pressScale(1)
                                .transition(transition())
                                .disabled(disabled)
                                .onClick([choose, i] { choose(i); })
                                .build();
                            if (auto *hit = u.find(itemId + ".bg"))
                                hit->shadow = {};
                            keyboard(
                                u, itemId + ".bg",
                                [choose, &choice, i, count, disabled](const eui::KeyEvent &key) {
                                    if (disabled || !key.isDown())
                                        return false;
                                    int next = choice >= 0 ? choice : i;
                                    if (activate(key))
                                        next = i;
                                    else if (key.key == eui::InputKey::Right ||
                                             key.key == eui::InputKey::Down)
                                        next = (next + 1) % count;
                                    else if (key.key == eui::InputKey::Left ||
                                             key.key == eui::InputKey::Up)
                                        next = (next + count - 1) % count;
                                    else if (key.key == eui::InputKey::Home)
                                        next = 0;
                                    else if (key.key == eui::InputKey::End)
                                        next = count - 1;
                                    else
                                        return false;
                                    choose(next);
                                    return true;
                                });
                            if (auto *hit = u.find(itemId + ".bg"))
                                hit->focusable = !disabled && i == std::max(0, selected);
                        }
                    })
                    .build();
        })
        .build();
}
void checkOption(Ui &u, const std::string &id, const std::string &label, bool value, float w,
                 std::function<void(bool)> change, bool disabled = false) {
    auto style = components::CheckboxStyle(tokens());
    style.radius = 5;
    if (disabled) {
        style.text = eui::Color(inkDisabled);
        style.checked = style.checkedHover = style.checkedPressed = eui::Color("#A7B7D9");
        style.rowHover = style.rowPressed = eui::Color("#00000000");
    }
    auto &checked = u.state<bool>(id + ".checked");
    checked = value;
    auto changeValue = [&checked, disabled, change](bool next) {
        if (!disabled && next != checked) {
            checked = next;
            change(next);
        }
    };
    components::checkbox(u, id)
        .size(w, 36)
        .text(label)
        .checked(value)
        .boxSize(20)
        .fontSize(controlFont)
        .theme(tokens())
        .style(style)
        .transition(transition())
        .onChange(changeValue)
        .build();
    keyboard(u, id + ".hit", [changeValue, &checked, disabled](const eui::KeyEvent &key) {
        if (disabled || !activate(key))
            return false;
        changeValue(!checked);
        return true;
    });
    if (auto *hit = u.find(id + ".hit")) {
        hit->disabled = disabled;
        hit->focusable = !disabled;
    }
    // EUI 的勾选标记有独立时长；系统关闭动画时一并关闭。
    for (const auto *suffix : {".mark.short", ".mark.long"})
        if (auto *mark = u.find(id + suffix))
            mark->transition.durationSeconds = state.motion ? stateSeconds : 0.f;
}
void subheading(Ui &u, const std::string &id, const std::string &title,
                const std::string &description, float w) {
    u.column(id)
        .width(w)
        .gap(4)
        .content([&] {
            text(u, id + ".title", title, w, 26, 15, accentInk);
            if (!description.empty())
                u.text(id + ".description")
                    .width(w)
                    .text(description)
                    .fontSize(17)
                    .lineHeight(23)
                    .color(muted)
                    .wrap()
                    .maxWidth(w)
                    .build();
        })
        .build();
}
