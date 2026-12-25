#include "gui/desktop.hpp"

std::optional<std::filesystem::path> platform::chooseImportData(const std::filesystem::path &directory,
                                                                const std::string &filename) {
    return dialog::open(directory, false, filename);
}

namespace app {
namespace {
bool comInitialized = false;
}
const DslAppConfig &dslAppConfig() {
    static const DslAppConfig config = [] {
        // 字体解压与图形初始化并行。FreeType 只在界面线程运行。
        (void)gui::fontLoad();
        RECT a{0, 0, 1280, 960};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0);
        const UINT dpi = GetDpiForSystem();
        const float effectiveScale = dpi / 96.0f;
        const int frameWidth = 2 * (GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) +
                                    GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi));
        const int frameHeight = 2 * (GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) +
                                     GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi)) +
                                GetSystemMetricsForDpi(SM_CYCAPTION, dpi);
        auto [w, h] = native_ui::initial_window_size(a.right - a.left, a.bottom - a.top,
                                                     effectiveScale, frameWidth, frameHeight);
        return DslAppConfig{}
            .title(msa::window_title)
            // Use the embedded, multi-size Windows icon for both small and large
            // shell surfaces; a single PNG would override it with scaled pixels.
            .iconPath("")
            .windowSize(w, h)
            .minWindowSize(std::min(w, int(native_ui::windowWidth * effectiveScale)),
                           std::min(h, int(native_ui::windowHeight * effectiveScale)))
            .minLayoutSize(native_ui::layoutWidth, native_ui::layoutHeight)
            .highDpi()
            .fonts(gui::font(), gui::font())
            .clearColor(eui::Color(gui::bg))
            .fps(0) // Pace active frames at the current monitor's refresh rate.
            .showDebugOverlay(false)
            .showDebugStatsInTitle(false)
            .onStart([] {
                // 首次显示前按实际外框居中，工作区不包含任务栏。
                RECT workArea{}, windowRect{};
                const HWND window = platform::owner();
                SetWindowSubclass(window, gui::guiWindowProc, 1, 0);
                gui::applyLightTitleBar(window);
                if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0) &&
                    GetWindowRect(window, &windowRect)) {
                    const int x =
                        workArea.left + std::max(0L, (workArea.right - workArea.left -
                                                      (windowRect.right - windowRect.left)) /
                                                         2);
                    const int y =
                        workArea.top + std::max(0L, (workArea.bottom - workArea.top -
                                                     (windowRect.bottom - windowRect.top)) /
                                                        2);
                    SetWindowPos(window, nullptr, x, y, 0, 0,
                                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                }
                platform::installWindowIcons(window);
                gui::initializeFont();
                comInitialized = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
                gui::refreshSystemMotionPreference();
                gui::state.systemDpi = GetDpiForWindow(platform::owner());
                gui::state.loadInitial();
            })
            .onShutdown([] {
                platform::icons::clear();
                gui::saveJob.stop();
                gui::batch.stop();
                gui::importJob.stop();
                gui::studyFiles.operation.stop();
                gui::dataWrite.stop();
                gui::stopVisuals();
                gui::state.stop();
                if (comInitialized) {
                    CoUninitialize();
                    comInitialized = false;
                }
            })
            .onKeyEvent(gui::appKeyEvent);
    }();
    return config;
}
void compose(eui::Ui &u, const eui::Screen &s) { gui::compose(u, s); }
} // namespace app
