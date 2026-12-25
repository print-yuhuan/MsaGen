#pragma once
#include "platform_win.hpp"
namespace platform {
// A study and its batch summary always receive separate, new files. The dialog
// and atomic writer both enforce that expectation if a name is taken meanwhile.
inline std::optional<std::filesystem::path>
chooseStudyFile(const std::filesystem::path &directory, const wchar_t *title,
                const std::wstring &suggestion = {}) {
    using dialog::require;
    Microsoft::WRL::ComPtr<IFileDialog> picker;
    const bool save = !suggestion.empty();
    require(CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr,
            CLSCTX_INPROC_SERVER, IID_PPV_ARGS(picker.GetAddressOf())), "无法打开文件选择器");
    FILEOPENDIALOGOPTIONS options{};
    require(picker->GetOptions(&options), "无法读取文件选择选项");
    options |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT;
    if (!save) options |= FOS_FILEMUSTEXIST;
    else options &= ~FOS_OVERWRITEPROMPT;
    require(picker->SetOptions(options), "无法设置文件选择选项");
    require(picker->SetTitle(title), "无法设置窗口标题");
    const COMDLG_FILTERSPEC filter{L"JSON 文件 (*.json)", L"*.json"};
    require(picker->SetFileTypes(1, &filter), "无法设置文件筛选");
    require(picker->SetDefaultExtension(L"json"), "无法设置扩展名");
    if (save) require(picker->SetFileName(suggestion.c_str()), "无法设置文件名");
    dialog::startIn(picker.Get(), directory);
    auto path = dialog::show(picker.Get(), owner());
    if (path && _wcsicmp(path->extension().c_str(), L".json"))
        throw msa::ConfigError("请选择扩展名为 .json 的文件。");
    if (save && path && std::filesystem::exists(*path))
        throw msa::ConfigError("目标文件已存在，请另选名称。原文件已保留。");
    return path;
}
inline std::vector<std::filesystem::path> chooseStudies(const std::filesystem::path &directory) {
    using dialog::require;
    Microsoft::WRL::ComPtr<IFileOpenDialog> picker;
    require(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                             IID_PPV_ARGS(picker.GetAddressOf())), "无法打开文件选择器");
    FILEOPENDIALOGOPTIONS options{};
    require(picker->GetOptions(&options), "无法读取文件选择选项");
    require(picker->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST |
             FOS_NOCHANGEDIR | FOS_DONTADDTORECENT | FOS_FILEMUSTEXIST | FOS_ALLOWMULTISELECT),
             "无法设置多选");
    require(picker->SetTitle(L"批量分析 · 选择测量数据"), "无法设置窗口标题");
    const COMDLG_FILTERSPEC filter{L"测量数据 (*.csv;*.xlsx)", L"*.csv;*.xlsx"};
    require(picker->SetFileTypes(1, &filter), "无法设置文件筛选");
    dialog::startIn(picker.Get(), directory);
    const auto hr = picker->Show(owner());
    if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return {};
    require(hr, "文件选择未完成");
    Microsoft::WRL::ComPtr<IShellItemArray> items;
    require(picker->GetResults(items.GetAddressOf()), "无法读取所选文件");
    DWORD count = 0;
    require(items->GetCount(&count), "无法读取文件数量");
    std::vector<std::filesystem::path> paths;
    for (DWORD i = 0; i < count; ++i) {
        Microsoft::WRL::ComPtr<IShellItem> item;
        require(items->GetItemAt(i, item.GetAddressOf()), "无法读取选中文件");
        PWSTR value = nullptr;
        require(item->GetDisplayName(SIGDN_FILESYSPATH, &value), "无法取得文件路径");
        const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> storage(value, &CoTaskMemFree);
        paths.emplace_back(value);
    }
    return paths;
}
} // namespace platform
