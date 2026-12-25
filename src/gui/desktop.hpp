#pragma once
// MsaGen desktop application. The statistical core is shared with MsaGen-cli.
#include "eui/dsl_app.h"
#include "components/button.h"
#include "components/card.h"
#include "components/checkbox.h"
#include "components/datatable.h"
#include "components/input.h"
#include "components/progress.h"
#include "components/radio.h"
#include "components/scrollview.h"
#include "components/segmented.h"
#include "components/stepper.h"
#include "components/switch.h"
#include "components/tabs.h"
#include "components/theme.h"
#include "core/render/text.h"
#include "nlohmann/json.hpp"
#include "platform_win.hpp"
#include "platform/study_dialog_win.hpp"
#include "platform/embedded_resources_win.hpp"
#include "platform/about_icons.hpp"
#include "platform/window_icons_win.hpp"
#include "ui_changes.hpp"
#include "msa/import.hpp"
#include "msa/batch.hpp"
#include "msa/study.hpp"
#include "msa/brand.hpp"
#include "msa/task.hpp"
#include "msa/project.hpp"
#include "msa/charts.hpp"
#include "msa/comparison_report.hpp"
#include "msa/xlsx.hpp"
#include "platform/chart_export.hpp"
#include <commctrl.h>
#include <dwmapi.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <future>
#include <iomanip>
#include <locale>
#include <sstream>
#include <thread>

namespace gui {
using eui::Ui;
using Json = nlohmann::json;
using Clock = std::chrono::steady_clock;
constexpr const char *ink = "#132541", *muted = "#51637B", *blue = msa::brand_blue, *line = "#DBE3ED",
                     *bg = "#F1F4F9", *surface = "#FFFFFF", *surfaceSoft = "#F7F9FC",
                     *surfaceHover = "#EFF4FC", *surfacePressed = "#E4EDFC",
                     *surfaceDisabled = "#F0F3F7", *inkDisabled = "#69788D", *blueWash = "#F3F7FF",
                     *blueWashActive = "#EAF1FF", *accentInk = "#264DB6", *fieldBorder = "#C1CDDE",
                     *green = "#0D6959", *greenWash = "#E4F6F0", *tableHeader = "#F0F4F9",
                     *fieldInk = "#364B66";
const eui::Color brandColor(blue);
const auto brandBorder = core::mixColor(eui::Color(surface), brandColor, .20f);
constexpr const char *tableStripe = "#F9FBFD";
constexpr float cardRadius = 12.f, controlRadius = 8.f, controlHeight = 40.f, sectionGap = 12.f,
                scrollGutter = 8.f, controlFont = 19.f, tableLabelFont = 16.f,
                tableValueFont = 17.5f, labelHeight = 22.f, labelGap = 6.f, labelFont = 17.5f,
                fieldHeight = labelHeight + labelGap + controlHeight, fieldInset = 10.f;
constexpr eui::Color headerSurface = eui::Color::fromHex(0xFFFFFF);
constexpr COLORREF headerBackground =
    RGB(headerSurface.r * 255.f + .5f, headerSurface.g * 255.f + .5f,
        headerSurface.b * 255.f + .5f);
constexpr std::array<const char *, 5> metricNames{"EV/TV (%)", "AV/TV (%)", "GRR/TV (%)", "P/T (%)", "ndc"};
const std::vector<std::string> modes{"不约束", "目标值", "区间", "不高于", "不低于"};
using native_ui::Draft;
using native_ui::Target;
#include "jobs.hpp"
#include "state.hpp"
#include "symbols.hpp"
std::string font() { return "memory:msa-noto-cjk"; }

// Measure at the same physical font size used to render this frame. Layout
// and input continue to use logical units, including at fractional scales.
float measuredWidth(const std::string &value, float size, int weight = 400) {
    return core::TextPrimitive::measureTextWidth(value, font(), size * state.pixelScale, weight) /
           state.pixelScale;
}

std::future<std::shared_ptr<const platform::FontBytes>> &fontLoad() {
    static auto loading = [] {
        const auto load = [] { return platform::embeddedFont(); };
        try {
            return std::async(std::launch::async, load);
        } catch (const std::system_error &) {
            // 线程资源不足时保留同步加载路径，字体仍在首帧前完成注册。
            return std::async(std::launch::deferred, load);
        }
    }();
    return loading;
}

void initializeFont() {
    static const bool initialized = [] {
        const auto bytes = fontLoad().get();
        if (!core::TextPrimitive::registerMemoryFontShared(font(), bytes))
            throw std::runtime_error("无法加载内嵌中文字体");
        return true;
    }();
    (void)initialized;
}
auto tokens() {
    auto t = components::theme::light();
    t.primary = brandColor;
    t.background = eui::Color(bg);
    t.surface = eui::Color(surfaceSoft);
    t.surfaceHover = eui::Color(surfaceHover);
    t.surfaceActive = eui::Color(surfacePressed);
    t.text = eui::Color(ink);
    t.border = eui::Color(line);
    return t;
}
eui::Transition transition(float seconds = stateSeconds) {
    auto value = eui::Transition::make(state.motion ? seconds : 0.0f, eui::Ease::OutCubic);
    // 常规控件仅过渡颜色；几何过渡交由分段指示条、开关和进度条明确启用。
    value.properties =
        eui::AnimProperty::Color | eui::AnimProperty::TextColor | eui::AnimProperty::Border;
    return value;
}
#include "selectors.hpp"
#include "controls.hpp"
#include "combo.hpp"
#include "fields.hpp"
#include "diagnostics.hpp"
#include "empty_state.hpp"
#include "review.hpp"
#include "preview.hpp"
#include "results.hpp"
#include "data_files.hpp"
#include "options_study.hpp"
#include "options_analysis.hpp"
#include "options_files.hpp"
#include "options.hpp"
#include "menu.hpp"
#include "data.hpp"
#include "logs.hpp"
#include "help.hpp"

#include "about.hpp"
void footerStatus(Ui &u, float w, const std::string &fallback) {
    // Keep the action row stable even when there is no room for status text.
    if (w < 28) return;
    const bool showHint = state.visibleHint();
    if (w >= 86 && !state.busy() && (state.page == Page::Data || state.page == Page::Options) &&
        (!showHint || state.footerLevel != Level::Info) && !currentIssue().empty()) {
        const auto &issue = currentIssue();
        u.row("footer.issue")
            .size(w, controlHeight)
            .gap(8)
            .alignItems(eui::Align::CENTER)
            .content([&] {
                u.text("footer.status")
                    .size(w - 68, controlHeight)
                    .text(labelThatFits(issue, w - 68, 16.5f))
                    .accessibleName(issue)
                    .fontSize(16.5f)
                    .color(levelColor(issueLevel()))
                    .verticalAlign(eui::VerticalAlign::Center)
                    .clip()
                    .build();
                button(u, "footer.details", "日志", 60, showLatestLog, false, false, 34);
            })
            .build();
        return;
    }
    const auto &message = showHint ? state.footerMessage : fallback;
    u.text("footer.status")
        .size(std::max(w, 1.f), controlHeight)
        .text(labelThatFits(message, w, 16.5f))
        .accessibleName(message)
        .fontSize(16.5f)
        .color(!showHint ? muted : state.footerLevel == Level::Info ? green : levelColor(state.footerLevel))
        .verticalAlign(eui::VerticalAlign::Center)
        .clip()
        .build();
}
// 图表和导入面板共用研究状态与主题。
#include "visualization.hpp"
#include "import_panel.hpp"
#include "status.hpp"
#include "events.hpp"
#include "footer.hpp"
// EUI components can create their own transitions and hover blends on child nodes.
void disableElementMotion(core::dsl::Element &element) {
    element.transition.enabled = false;
    element.smoothStateColors = false;
    for (auto &child : element.children)
        disableElementMotion(*child);
}
void compose(Ui &u, const eui::Screen &screen) {
    state.poll();
    studyFiles.poll();
    pollImport();
    if (visual.importedSelected) refreshImportDifference();
    batch.poll();
    pollSettings();
    pollDataWrite();
    pollVisuals();
    const HWND window = platform::owner();
    if (const UINT dpi = GetDpiForWindow(window))
        state.systemDpi = dpi;
    // Use this frame's render scale, not a second sample of a resizing window.
    const bool scaleChanged = state.pixelScale != screen.pixelScale;
    state.pixelScale = screen.pixelScale;
    if (scaleChanged)
        menu.labelWidth = 0;
    static Page previousPage = Page::Data;
    if (state.previousWidth != screen.width || state.previousHeight != screen.height ||
        previousPage != state.page) {
        if (previousPage == Page::Charts && state.page != Page::Charts) {
            visual.preview.inspection = {};
            if (visual.expandedPlot)
                expandPlot(false);
        }
        menu = {};
        u.state<OverlayFade>("menu.fade") = {};
        state.previousWidth = screen.width;
        state.previousHeight = screen.height;
        previousPage = state.page;
    }
    // Window constraints follow the monitor. The content scale can be smaller on short work areas.
    const float windowScale = state.systemDpi / 96.f;
    if (window && glfwGetCurrentContext() && state.limitScale != windowScale) {
        state.limitScale = windowScale;
        state.limitMonitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
        MONITORINFO monitor{sizeof(MONITORINFO)};
        RECT outer{}, physical{};
        int minWidth = int(native_ui::windowWidth * windowScale);
        int minHeight = int(native_ui::windowHeight * windowScale);
        if (GetMonitorInfoW(state.limitMonitor, &monitor) && GetWindowRect(window, &outer) &&
            GetClientRect(window, &physical)) {
            minWidth =
                std::min(minWidth,
                         int(std::max(160L, monitor.rcWork.right - monitor.rcWork.left -
                                                (outer.right - outer.left - physical.right) - 32)));
            minHeight = std::min(
                minHeight,
                int(std::max(160L, monitor.rcWork.bottom - monitor.rcWork.top -
                                       (outer.bottom - outer.top - physical.bottom) - 32)));
        }
        glfwSetWindowSizeLimits(glfwGetCurrentContext(), minWidth, minHeight, GLFW_DONT_CARE,
                                GLFW_DONT_CARE);
    }
    const bool compact = screen.width < 760;
    const float pad = screen.width < 1120 ? 16.0f : 24.0f, c = screen.width - pad * 2;
    // A short work area (for instance, a 768 px screen at 200%) cannot
    // afford two header rows. Keep the app mark, all six tabs and the status.
    const bool shortHeader = screen.height < 390.f && screen.width < 1024.f;
    const bool inlineNav = screen.width >= 1024 || shortHeader;
    const float headerHeight = inlineNav && !shortHeader ? 68.f : 52.f;
    const float navHeight = inlineNav ? 0.f : 48.f;
    const auto navigation = [&](float width) {
        const float rowHeight = inlineNav ? headerHeight : navHeight;
        const float tabHeight = inlineNav ? 42.f : 38.f;
        u.row("navigation")
            .size(inlineNav ? width : screen.width, rowHeight)
            .padding(inlineNav ? 0.f : pad, 0)
            .alignItems(eui::Align::CENTER)
            .content([&] {
                tabs(u, "pages", {"数据", "图表", "日志", "选项", "帮助", "关于"},
                     static_cast<int>(state.page), width, [](int i) {
                         state.navigate(static_cast<Page>(i));
                         menu.id.clear();
                     }, tabHeight);
            })
            .build();
    };
    const float footerHeight = compact ? 56.f : 60.f, bodyInset = compact ? 8.f : 12.f;
    const float h = std::max(1.0f, screen.height - headerHeight - navHeight - footerHeight -
                                       bodyInset);
    u.rect("header.surface")
        .size(screen.width, headerHeight + navHeight)
        .color(headerSurface)
        .build();
    u.rect("header.divider")
        .position(0, headerHeight + navHeight - 1.f)
        .size(screen.width, 1)
        .color(line)
        .build();
    u.rect("footer.surface")
        .position(0, screen.height - footerHeight)
        .size(screen.width, footerHeight)
        .color(surface)
        .build();
    u.rect("footer.divider")
        .position(0, screen.height - footerHeight)
        .size(screen.width, 1)
        .color(line)
        .build();
    u.column("shell")
        .size(screen.width, screen.height)
        .disabled(pendingImport.has_value())
        .content([&] {
            const float headerGap = shortHeader ? 8.f : 12.f;
            u.row("header")
                .size(screen.width, headerHeight)
                .padding(pad, 0)
                .gap(headerGap)
                .alignItems(eui::Align::CENTER)
                .content([&] {
                    constexpr float statusWidth = 176.f;
                    const float brandWidth = shortHeader ? 32.f : inlineNav ? 169.f : 156.f;
                    u.row("brandgroup")
                        .size(brandWidth, 42)
                        .gap(11)
                        .alignItems(eui::Align::CENTER)
                        .content([&] {
                            appMark(u, "brand.mark", inlineNav && !shortHeader ? 37.f : 32.f);
                            if (shortHeader) return;
                            u.text("brand")
                                .height(42)
                                .text("MsaGen")
                                .fontSize(inlineNav ? 27.f : 24.f)
                                .color(ink)
                                .verticalAlign(eui::VerticalAlign::Center)
                                .build();
                        })
                        .build();
                    if (inlineNav) {
                        navigation(std::min(708.f, c - brandWidth - statusWidth - 3 * headerGap));
                    } else if (c >= 580) {
                        text(u, "title", "交叉量具 R&R", 124, 42, 13, muted);
                    }
                    u.rect("header.spacer")
                        .width(eui::SizeValue::fill())
                        .height(1)
                        .color("#00000000")
                        .build();
                    headerStatusIndicator(u, c);
                })
                .build();
            if (!inlineNav)
                navigation(c);
            u.rect("body.inset").size(screen.width, bodyInset).color(bg).build();
            auto body = u.column("body").size(screen.width, h).padding(pad, 0);
            // 正文始终清晰；过渡仅作用于导航和控件状态。
            body.content([&] {
                    switch (state.page) {
                    case Page::Data:
                        dataPage(u, c, h);
                        break;
                    case Page::Charts:
                        chartsPage(u, c, h);
                        break;
                    case Page::Logs:
                        logsPage(u, c, h);
                        break;
                    case Page::Options:
                        optionsPage(u, c, h);
                        break;
                    case Page::Help:
                        helpPage(u, c, h);
                        break;
                    case Page::About:
                        aboutPage(u, c, h);
                        break;
                    }
                })
                .build();
            u.row("footer")
                .size(screen.width, footerHeight)
                .padding(pad, 0)
                .gap(12)
                .alignItems(eui::Align::CENTER)
                .justifyContent(state.page == Page::Data ? eui::Align::END : eui::Align::START)
                .content([&] { footer(u, c); })
                .build();
        })
        .build();
    auto &returnFocus = u.state<std::string>("import.returnFocus");
    if (pendingImport) {
        menu = {};
        u.state<OverlayFade>("menu.fade") = {};
        if (returnFocus.empty())
            returnFocus = state.page == Page::Data ? "data.import.bg"
                          : u.isFocused("chart.recovery.import.bg") ? "chart.recovery.import.bg"
                                                                   : "charts.dataset.import.bg";
    } else {
        // A cancelled read may still be finishing. Its trigger is disabled until pollImport drains it.
        if (!returnFocus.empty() && !importJob.busy()) {
            const auto *fallback = state.page == Page::Data ? "data.import.bg" : "charts.dataset.import.bg";
            u.requestFocus(u.find(returnFocus) ? returnFocus : fallback);
            returnFocus.clear();
        }
        menuOverlay(u, screen);
    }
    importPanel(u, screen);
    requestFieldFocus(u);
    if (closing) {
        for (const auto &root : u.roots()) root->disabled = true;
        if (hasPendingWork()) {
            u.rect("closing.scrim").size(screen.width, screen.height).color("#12244532")
                .blockPointer().zIndex(1100).build();
            constexpr float w = 362.f;
            u.stack("closing").position((screen.width - w) / 2, (screen.height - 74) / 2)
                .size(w, 74).zIndex(1101).content([&] {
                    u.rect("closing.panel").size(w, 74).color(surface).radius(cardRadius).build();
                    importPanelText(u, "closing.status", "正在完成文件操作，随后自动关闭…",
                                    28, 18, w - 56, 38, 18, ink);
                }).build();
        } else {
            closing = false;
            if (window) PostMessageW(window, WM_CLOSE, 0, 0);
        }
    }
    if (!state.motion)
        for (const auto &root : u.roots())
            disableElementMotion(*root);
}
} // namespace gui
