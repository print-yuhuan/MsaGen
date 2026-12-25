#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
// clang-format off: Windows headers require this order.
#include <windows.h>
#include <commctrl.h>
// clang-format on
#include <new>

namespace platform {
namespace window_icons {
struct Icon {
    HICON handle = nullptr;
    int width = 0, height = 0;

    Icon() = default;
    Icon(const Icon &) = delete;
    Icon &operator=(const Icon &) = delete;
    ~Icon() {
        if (handle)
            DestroyIcon(handle);
    }

    void update(HWND window, WPARAM kind, int cx, int cy) {
        if (cx <= 0 || cy <= 0 || (cx == width && cy == height))
            return;
        // Load a private copy of the nearest frame in the executable's icon
        // group. Keep the previous image (or GLFW's class icon) on failure.
        const auto next = static_cast<HICON>(LoadImageW(
            GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR));
        if (!next)
            return;
        const auto previous = handle;
        handle = next;
        width = cx;
        height = cy;
        SendMessageW(window, WM_SETICON, kind, reinterpret_cast<LPARAM>(next));
        // The handle returned by WM_SETICON may belong to GLFW.
        if (previous)
            DestroyIcon(previous);
    }
};

struct WindowIcons {
    Icon caption, taskbar;

    static WindowIcons *get(HWND window) {
        DWORD_PTR data = 0;
        return GetWindowSubclass(window, proc, 0, &data) ? reinterpret_cast<WindowIcons *>(data)
                                                        : nullptr;
    }

    static void refresh(HWND window) {
        // Query after GLFW has applied the suggested bounds. WM_SETICON is
        // synchronous, so look up the window's owner again for the second icon.
        if (auto *icons = get(window)) {
            const UINT dpi = GetDpiForWindow(window);
            icons->caption.update(window, ICON_SMALL, GetSystemMetricsForDpi(SM_CXSMICON, dpi),
                                  GetSystemMetricsForDpi(SM_CYSMICON, dpi));
        }
        if (auto *icons = get(window)) {
            const UINT dpi = GetDpiForWindow(window);
            icons->taskbar.update(window, ICON_BIG, GetSystemMetricsForDpi(SM_CXICON, dpi),
                                  GetSystemMetricsForDpi(SM_CYICON, dpi));
        }
    }

    static LRESULT CALLBACK proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                                 UINT_PTR subclassId, DWORD_PTR data) {
        if (message == WM_NCDESTROY)
            RemoveWindowSubclass(window, proc, subclassId);
        const auto result = DefSubclassProc(window, message, wparam, lparam);
        if (message == WM_NCDESTROY)
            delete reinterpret_cast<WindowIcons *>(data);
        else if (message == WM_DPICHANGED || message == WM_SETTINGCHANGE)
            refresh(window);
        return result;
    }
};
} // namespace window_icons

inline void installWindowIcons(HWND window) {
    using window_icons::WindowIcons;
    if (!window || WindowIcons::get(window))
        return;
    auto *icons = new (std::nothrow) WindowIcons;
    if (!icons)
        return;
    if (!SetWindowSubclass(window, WindowIcons::proc, 0, reinterpret_cast<DWORD_PTR>(icons))) {
        delete icons;
        return;
    }
    WindowIcons::refresh(window);
}
} // namespace platform
