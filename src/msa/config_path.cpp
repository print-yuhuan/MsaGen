#include "core.hpp"
#include <cstdlib>

namespace msa {
namespace {
std::filesystem::path shared_settings_file() {
#ifdef _WIN32
    return LR"(C:\Users\Public\Documents\MsaGen\settings.json)";
#else
    const auto home = std::getenv("HOME");
    if (!home || !std::filesystem::path(home).is_absolute())
        return {};
    return std::filesystem::path(home) / "MsaGen" / "settings.json";
#endif
}
} // namespace

std::filesystem::path config_path() {
    auto file = shared_settings_file();
    if (file.empty())
        throw ConfigError("无法确定 MsaGen 配置目录，请检查用户主目录设置。");
    return file;
}
bool is_config_file(const std::filesystem::path &path) {
    const auto file = shared_settings_file();
    return !file.empty() && same_file_path(path, file);
}
} // namespace msa
