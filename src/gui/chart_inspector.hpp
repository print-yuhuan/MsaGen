// 由 visualization.hpp 在预览缓存定义之后包含。
int chartReadingAt(const msa::charts::Scene &scene, const eui::PointerEvent &event,
                   const eui::Rect &bounds) {
    if (bounds.width <= 0 || bounds.height <= 0)
        return -1;
    // 移动事件和按下事件分别提供逻辑坐标与像素坐标，用各自的边界映射到场景。
    const float x = float((event.x - bounds.x) * scene.width / bounds.width);
    const float y = float((event.y - bounds.y) * scene.height / bounds.height);
    float best = 11 * 11;
    int nearest = -1;
    for (int i = 0; i < int(scene.readings.size()); ++i) {
        const auto &r = scene.readings[i];
        const float dx = x - std::clamp(x, r.x, r.x + r.width);
        const float dy = y - std::clamp(y, r.y, r.y + r.height);
        const float d = dx * dx + dy * dy;
        if (d <= best) {
            best = d;
            nearest = i;
        }
    }
    return nearest;
}

bool chartInspectorReady(unsigned generation) {
    return state.page == Page::Charts && !visual.workspace && !visual.comparing && !pendingImport && menu.id.empty() &&
           visual.preview.generation == generation && visual.preview.selected == visual.selected &&
           visual.preview.imported == visual.importedSelected && visual.preview.scene &&
           !visual.preview.scene->readings.empty();
}

bool inspectByKey(unsigned generation, const eui::KeyEvent &key) {
    if (!key.isDown() || !chartInspectorReady(generation))
        return false;
    const auto &readings = visual.preview.scene->readings;
    auto &selection = visual.preview.inspection;
    const int count = int(readings.size()), current = selection.active();
    using Key = eui::InputKey;
    if (key.key == Key::Escape) {
        selection = {};
    } else if (key.key == Key::C && key.modifiers.control && current >= 0) {
        if (key.action == core::KeyAction::Press) {
            try {
                const auto &r = readings.at(current);
                platform::clipboard(platform::wide(r.title + "\t" + r.value));
                state.hint("已复制图表读数");
            } catch (const std::exception &e) {
                state.feedback("复制读数失败", e.what(), Level::Warning);
            }
        }
    } else if ((key.key == Key::Up || key.key == Key::Down) && current >= 0) {
        // Vertical navigation cycles coincident points before leaving the group.
        const int delta = key.key == Key::Down ? 1 : -1;
        selection.pinned = (current + count + delta) % count;
        const auto &point = readings.at(current);
        for (int i = 1; i < count; ++i) {
            const int k = (current + count + delta * i) % count;
            if (std::abs(readings[k].x - point.x) < .5f && std::abs(readings[k].y - point.y) < .5f) {
                selection.pinned = k;
                break;
            }
        }
    } else if (key.key == Key::Right || key.key == Key::Down) {
        selection.pinned = (current + 1) % count;
    } else if (key.key == Key::Left || key.key == Key::Up) {
        selection.pinned = current <= 0 ? count - 1 : current - 1;
    } else if (key.key == Key::Home || key.key == Key::End) {
        selection.pinned = key.key == Key::Home ? 0 : count - 1;
    } else if (activate(key)) {
        selection.pinned = selection.pinned >= 0 ? -1 : std::max(0, current);
    } else
        return false;
    return true;
}

void chartInspector(Ui &u, const std::string &id, const msa::charts::Scene &scene) {
    if (scene.readings.empty())
        return;
    const unsigned generation = visual.preview.generation;
    const auto &selection = visual.preview.inspection;
    const int active = selection.active();
    const bool pinned = selection.pinned >= 0;
    const bool show =
        active >= 0 && active < int(scene.readings.size()) && chartInspectorReady(generation);
    const std::string hitId = id + ".inspect";
    const auto accessible = show ? scene.readings[active].title + " " + scene.readings[active].value
                                 : scene.title + "，方向键逐项查看，Ctrl+C 复制读数";
    u.rect(hitId)
        .size(scene.width, scene.height)
        .color("#00000000")
        .radius(6)
        .accessible(core::AccessibleRole::Button, accessible)
        .onMove([generation](const eui::PointerEvent &event, const eui::Rect &bounds) {
            if (!chartInspectorReady(generation))
                return false;
            auto &selected = visual.preview.inspection;
            const int before = selected.active();
            selected.hovered = chartReadingAt(*visual.preview.scene, event, bounds);
            return selected.active() != before;
        })
        .onHover([generation](bool inside) {
            if (!inside && visual.preview.generation == generation)
                visual.preview.inspection.hovered = -1;
        })
        .onPress([generation](const eui::PointerEvent &event, const eui::Rect &bounds) {
            if (chartInspectorReady(generation))
                visual.preview.inspection.pressed = chartReadingAt(*visual.preview.scene, event, bounds);
        })
        .onClick([generation] {
            if (!chartInspectorReady(generation))
                return;
            auto &selected = visual.preview.inspection;
            selected.pinned = selected.pressed == selected.pinned ? -1 : selected.pressed;
            selected.hovered = selected.pressed;
            selected.pressed = -1;
        })
        .cursor(selection.hovered >= 0 ? core::CursorShape::Hand : core::CursorShape::Arrow)
        .build();
    keyboard(u, hitId, [generation](const auto &key) { return inspectByKey(generation, key); });
    if (visual.preview.focusReading && show) {
        u.requestFocus(hitId);
        visual.preview.focusReading = false;
    }
    if (!show)
        return;
    const auto &r = scene.readings[active];
    const bool bar = r.width > 0;
    const float center = r.x + r.width / 2;
    const auto color = r.color;
    if (bar) {
        u.rect(id + ".highlight")
            .position(r.x - 1, r.y - 2)
            .size(r.width + 2, std::max(4.f, r.height + 3))
            .color("#FFFFFF22")
            .border(2, ink)
            .radius(2)
            .build();
    } else {
        u.rect(id + ".ring")
            .position(r.x - 9, r.y - 9)
            .size(18, 18)
            .color("#00000000")
            .border(2, color)
            .radius(9)
            .build();
    }
    // 提示框锚定到数据而非鼠标，光标在同一点附近移动时不会抖动。
    const float height = pinned ? 88.f : 67.f;
    const float width =
        std::min(scene.width - 16,
                 std::clamp(std::max(measuredWidth(r.title, 16), measuredWidth(r.value, 19, 600)) + 40,
                            216.f, 430.f));
    const float left = std::clamp(center - width / 2, 8.f, scene.width - width - 8);
    const float top =
        std::clamp(r.y > height + 25 ? r.y - height - 14 : r.y + 14, 6.f, scene.height - height - 6);
    u.rect(id + ".tip")
        .position(left, top)
        .size(width, height)
        .color(surface)
        .radius(9)
        .border(1, fieldBorder)
        .shadow(14, 0, 3, "#14264724")
        .build();
    u.rect(id + ".stripe")
        .position(left + 10, top + 12)
        .size(3, height - 24)
        .radius(1.5f)
        .color(color)
        .build();
    const auto label = [&](const char *name, const std::string &value, float y, float size, int weight,
                           const char *shade) {
        const float available = width - 34;
        const float measured = measuredWidth(value, size, weight);
        if (measured > available)
            size = std::max(14.f, size * available / measured);
        u.text(id + name)
            .position(left + 22, top + y)
            .size(available, 23)
            .text(labelThatFits(value, available, size, weight))
            .accessibleName(value)
            .fontSize(size)
            .fontWeight(weight)
            .color(shade)
            .verticalAlign(eui::VerticalAlign::Center)
            .clip()
            .build();
    };
    label(".caption", r.title, 7, 16, 400, muted);
    label(".value", r.value, 32, 19, 600, ink);
    if (pinned)
        label(".hint", std::to_string(active + 1) + "/" + std::to_string(scene.readings.size()) +
              "  ·  ↑↓ 重叠点  ·  Ctrl+C 复制", 57, 15, 400, accentInk);
}
