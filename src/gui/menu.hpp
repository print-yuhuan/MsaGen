#pragma once
void menuOverlay(Ui &u, const eui::Screen &screen) {
    auto &fade = u.state<OverlayFade>("menu.fade");
    auto &lastOwner = u.state<std::string>("menu.owner");
    const bool open = !menu.id.empty();
    if (!open)
        menu.select = {};
    if (!fade.visible(open))
        return;
    if (open && lastOwner != menu.id) {
        lastOwner = menu.id;
        fade.mounted = !state.motion;
    }
    const std::string owner = lastOwner;
    const auto *control = u.find(owner);
    if (!control || control->disabled || menu.items.empty() || screen.width <= 24 || screen.height <= 24) {
        menu = {};
        fade = {};
        return;
    }
    constexpr float rowHeight = menuRowHeight, inset = 4, maxHeight = 388;
    const float contentHeight = float(menu.items.size()) * rowHeight;
    float h = std::min({contentHeight + inset * 2, maxHeight, screen.height - 16});
    if (menu.labelWidth == 0)
        for (const auto &item : menu.items)
            menu.labelWidth = std::max(menu.labelWidth, measuredWidth(item, controlFont));
    const float preferred = std::min(460.f, std::ceil(menu.labelWidth) + 2 * inset + 24 + 12);
    const float w = std::min(std::max({138.f, preferred, menu.anchor.width}), screen.width - 16);
    const float below = std::max(0.f, screen.height - 8 - menu.anchor.y - menu.anchor.height - 4);
    const float above = std::max(0.f, menu.anchor.y - 12);
    const bool upward = h > below && above > below;
    const float available = upward ? above : below;
    if (available >= rowHeight + inset * 2)
        h = std::min(h, available);
    float x = std::clamp(menu.anchor.x, 8.0f, std::max(8.0f, screen.width - w - 8)),
          y = upward ? menu.anchor.y - h - 4 : menu.anchor.y + menu.anchor.height + 4;
    y = std::clamp(y, 8.f, std::max(8.f, screen.height - h - 8));
    const float viewport = h - inset * 2;
    if (std::fabs(menu.viewportHeight - viewport) > .01f)
        menu.revealHighlighted = true;
    menu.viewportHeight = viewport;
    menu.highlighted = std::clamp(menu.highlighted, 0, int(menu.items.size()) - 1);
    const float maximum = std::max(0.f, contentHeight - viewport);
    menu.offset = std::clamp(menu.offset, 0.f, maximum);
    if (menu.revealHighlighted) {
        const float top = menu.highlighted * rowHeight;
        if (top < menu.offset)
            menu.offset = top;
        else if (top + rowHeight > menu.offset + viewport)
            menu.offset = top + rowHeight - viewport;
        menu.offset = std::clamp(menu.offset, 0.f, maximum);
        menu.revealHighlighted = false;
    }
    if (open)
        u.rect("menubackdrop")
            .size(screen.width, screen.height)
            .color("#00000000")
            .zIndex(1000)
            .preserveFocusOnPress()
            .tabStop(false)
            .onScroll([owner](const auto &) {
                if (menu.id == owner)
                    menu.id.clear();
            })
            .onClick([owner] {
                if (menu.id == owner)
                    menu.id.clear();
            })
            .build();
    else
        // A second click on a fading row must not activate a control behind it.
        u.rect("menu.exit")
            .position(x, y)
            .size(w, h)
            .color("#00000000")
            .zIndex(1000)
            .preserveFocusOnPress()
            .blockPointer()
            .build();
    u.stack("menubox")
        .position(x, y)
        .size(w, h)
        .zIndex(1001)
        .content([&] {
            u.rect("menubg")
                .size(w, h)
                .color(surface)
                .radius(controlRadius)
                .border(1, line)
                .shadow(20, 0, 6, "#182C4526")
                .build();
            components::scrollView(u, "menuoverlay")
                .position(inset, inset)
                .size(w - inset * 2, viewport)
                .offset(menu.offset)
                .step(rowHeight)
                .scrollbarWidth(8)
                .scrollbarGap(4)
                .theme(tokens())
                .transition(transition())
                .zIndex(1002)
                .onChange([owner](float next) {
                    if (menu.id == owner) {
                        menu.offset = next;
                        menu.revealHighlighted = false;
                    }
                })
                .content([owner](Ui &v, float width, float) {
                    for (int i = 0; i < int(menu.items.size()); ++i) {
                        std::string id = "menuitem" + std::to_string(i);
                        v.stack(id + ".wrap")
                            .size(width, menuRowHeight)
                            .content([&] {
                                v.rect(id)
                                    .size(width, menuRowHeight)
                                    .states(i == menu.highlighted ? blueWash : surface,
                                            i == menu.highlighted ? blueWashActive : surfaceHover,
                                            i == menu.highlighted ? blueWashActive : surfacePressed)
                                    .radius(6)
                                    .transition(transition())
                                    .animate(eui::AnimProperty::Color)
                                    .preserveFocusOnPress()
                                    .tabStop(false)
                                    .accessible(core::AccessibleRole::ListItem, menu.items[i])
                                    .accessibleChecked(i == menu.highlighted)
                                    .onClick([i, owner] {
                                        if (menu.id != owner || i >= int(menu.items.size()))
                                            return;
                                        auto fn = menu.select;
                                        menu.id.clear();
                                        if (fn)
                                            fn(i);
                                    })
                                    .build();
                                v.find(id)->smoothStateColors = false;
                                v.text(id + ".text")
                                    .position(12, 0)
                                    .size(std::max(1.f, width - 24), menuRowHeight)
                                    .text(labelThatFits(menu.items[i], width - 24, controlFont))
                                    .fontSize(controlFont)
                                    .color(i == menu.highlighted ? accentInk : ink)
                                    .verticalAlign(eui::VerticalAlign::Center)
                                    .clip()
                                    .build();
                            })
                            .build();
                    }
                })
                .build();
            // 拖动菜单滚动条后仍让方向键作用于原下拉框。
            for (const auto *id : {"menuoverlay", "menuoverlay.scroll.track",
                                   "menuoverlay.scroll.thumb"})
                if (auto *node = u.find(id))
                    node->preserveFocusOnPress = true;
        })
        .build();
    fade.apply(*u.find("menubox"), open);
}
