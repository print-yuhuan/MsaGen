#pragma once
// Keep only the painted layer until its exit is complete. EUI retargets opacity
// from the displayed value if the same layer opens again mid-transition. A
// one-frame seed and an exit timer avoid rebuilding a chart on every fade frame.
struct OverlayFade {
    bool mounted = false;

    bool visible(bool open) {
        if (!state.motion)
            mounted = open;
        return open || mounted;
    }
    void apply(core::dsl::Element &layer, bool open, bool drive = true) {
        layer.disabled = layer.accessibleHidden = !open;
        // A zero-opacity subtree cannot receive focus on the opening keystroke.
        layer.opacity = !open ? 0.f : mounted ? 1.f : .01f;
        layer.transition = transition(mounted ? selectionSeconds : 0.f);
        layer.transition.properties = eui::AnimProperty::Opacity;
        if (!drive || !state.motion)
            return;
        if (!mounted)
            layer.onFrame = [this](float) { mounted = true; };
        else if (!open) {
            layer.timerSeconds = selectionSeconds;
            layer.onTimer = [this] { mounted = false; };
        }
    }
};
constexpr float menuRowHeight = 38;
struct Menu {
    std::string id;
    std::vector<std::string> items;
    std::function<void(int)> select;
    eui::Rect anchor{};
    int highlighted = 0;
    float offset = 0, viewportHeight = 0;
    bool revealHighlighted = true;
    float labelWidth = 0;
} menu;
eui::Rect menuAnchor(const Ui &ui, const core::dsl::Element &target) {
    eui::Rect anchor{target.frame.x, target.frame.y, target.frame.width, target.frame.height};
    // 布局坐标不含滚动变换；仅累加目标实际所属的滚动内容祖先。
    // 固定导航不受正文滚动影响，嵌套滚动则分别应用各自的偏移。
    const auto visit = [&](const auto &self, const core::dsl::Element &node,
                           float offset) -> bool {
        if (!node.scrollContentSourceId.empty())
            if (const auto *owner = ui.find(node.scrollContentSourceId))
                offset += std::round(std::clamp(owner->scrollOffset, 0.f, owner->scrollMaxOffset) *
                                     state.pixelScale) / state.pixelScale;
        if (&node == &target) {
            anchor.y -= offset;
            return true;
        }
        for (const auto &child : node.children)
            if (self(self, *child, offset))
                return true;
        return false;
    };
    for (const auto &root : ui.roots())
        if (visit(visit, *root, 0.f))
            break;
    return anchor;
}
std::string labelThatFits(const std::string &label, float width, float size, int weight = 400);
void combo(Ui &u, const std::string &id, const std::vector<std::string> &items, int selected,
           float w, std::function<void(int)> select) {
    selected = items.empty() ? 0 : std::clamp(selected, 0, int(items.size()) - 1);
    auto &choice = u.state<int>(id + ".choice");
    choice = selected;
    select = [&choice, count = int(items.size()), callback = std::move(select)](int next) {
        if (next >= 0 && next < count && next != choice) {
            choice = next;
            callback(next);
        }
    };
    if (menu.id == id) {
        if (items.empty())
            menu = {};
        else {
            if (menu.items != items) {
                menu.items = items;
                menu.highlighted = selected;
                menu.offset = 0;
                menu.labelWidth = 0;
                menu.revealHighlighted = true;
            }
            menu.select = select;
        }
    }
    const bool expanded = menu.id == id;
    const bool f = u.isFocused(id) || expanded;
    u.stack(id + ".wrap")
        .size(w, controlHeight)
        .content([&] {
            u.rect(id)
                .size(w, controlHeight)
                .states(items.empty() ? surfaceDisabled : surface,
                        surfaceHover, blueWashActive)
                .border(f ? 2.0f : 1.0f, f ? blue : items.empty() ? line : fieldBorder)
                .radius(controlRadius)
                .transition(transition())
                .animate(eui::AnimProperty::Color)
                .accessible(core::AccessibleRole::ComboBox, items.empty() ? "暂无可选项" : items[selected])
                .accessibleExpanded(expanded)
                .focusable()
                .onPress(
                    [id, items, select, &choice](const eui::PointerEvent &, const eui::Rect &r) {
                        if (items.empty())
                            return;
                        if (menu.id == id) {
                            menu.id.clear();
                            return;
                        }
                        menu = {id,
                                items,
                                select,
                                {r.x / state.pixelScale, r.y / state.pixelScale,
                                 r.width / state.pixelScale, r.height / state.pixelScale},
                                choice};
                    })
                .onKeyEvent([id, items, select, &choice, &u](const eui::KeyEvent &k) {
                    if (!k.isDown() || items.empty())
                        return false;
                    const bool open = menu.id == id;
                    if ((k.key == eui::InputKey::F4 && !k.modifiers.alt) ||
                        (k.modifiers.alt && (k.key == eui::InputKey::Down || k.key == eui::InputKey::Up))) {
                        if (k.action != core::KeyAction::Press)
                            return true;
                        if (open && k.key != eui::InputKey::Down)
                            menu.id.clear();
                        else if (!open && k.key != eui::InputKey::Up)
                            if (const auto *e = u.find(id))
                                menu = {id, items, select, menuAnchor(u, *e), choice};
                        return true;
                    }
                    if (k.key == eui::InputKey::Escape) {
                        menu.id.clear();
                        return true;
                    }
                    if (k.key == eui::InputKey::Tab) {
                        menu.id.clear();
                        return false;
                    }
                    if (open && (k.key == eui::InputKey::PageDown || k.key == eui::InputKey::PageUp)) {
                        const int rows = std::max(1, int(menu.viewportHeight / menuRowHeight));
                        const int delta = k.key == eui::InputKey::PageUp ? -rows : rows;
                        menu.highlighted = std::clamp(menu.highlighted + delta, 0, int(items.size()) - 1);
                        menu.revealHighlighted = true;
                        return true;
                    }
                    if (k.key == eui::InputKey::Down || k.key == eui::InputKey::Up ||
                        k.key == eui::InputKey::Home || k.key == eui::InputKey::End) {
                        int i = open ? menu.highlighted : choice;
                        i = k.key == eui::InputKey::Home ? 0
                            : k.key == eui::InputKey::End
                                ? int(items.size()) - 1
                                : (i + (k.key == eui::InputKey::Down ? 1 : -1) +
                                   int(items.size())) %
                                      int(items.size());
                        if (open) {
                            menu.highlighted = i;
                            menu.revealHighlighted = true;
                        } else
                            select(i);
                        return true;
                    }
                    if (activate(k)) {
                        if (open) {
                            auto fn = menu.select;
                            int i = menu.highlighted;
                            menu.id.clear();
                            if (fn)
                                fn(i);
                        } else if (const auto *e = u.find(id))
                            menu = {id, items, select, menuAnchor(u, *e), choice};
                        return true;
                    }
                    return false;
                })
                .build();
            u.row(id + ".caption")
                .size(w, controlHeight)
                .padding(fieldInset, 0)
                .alignItems(eui::Align::CENTER)
                .content([&] {
                    u.text(id + ".value")
                        .size(w - 2 * fieldInset - 20, controlHeight)
                        .text(labelThatFits(items.empty() ? "暂无可选项" : items.at(selected),
                                            w - 2 * fieldInset - 20, controlFont))
                        .fontSize(controlFont)
                        .lineHeight(controlFont * 1.2f)
                        .color(items.empty() ? muted : ink)
                        .verticalAlign(eui::VerticalAlign::Center)
                        .clip()
                        .build();
                    u.stack(id + ".arrow")
                        .size(20, 20)
                        .rotate(expanded ? 3.14159265f : 0.f)
                        .transition(transition(selectionSeconds))
                        .animate(eui::AnimProperty::Transform)
                        .content([&] {
                            for (int side : {-1, 1})
                                u.rect(id + (side < 0 ? ".arrow.left" : ".arrow.right"))
                                    .position(5.5f + side * 3, 9)
                                    .size(9, 2)
                                    .radius(1)
                                    .color(f ? blue : muted)
                                    .rotate(-side * .78539816f)
                                    .transition(transition())
                                    .build();
                        })
                        .build();
                })
                .build();
        })
        .build();
    if (auto *control = u.find(id)) {
        control->customFocusIndicator = true;
        control->smoothStateColors = false;
        if (items.empty()) {
            control->disabled = true;
            control->focusable = false;
        }
    }
}
