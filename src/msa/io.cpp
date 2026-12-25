#include "study.hpp"
#include "analysis_detail.hpp"
#include "core.hpp"
#include "csv_fields.hpp"
#include "csv_encoding.hpp"
#include "xlsx.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <locale>
#include <set>
#include <sstream>
#include <string_view>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#else
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace msa {
std::string read_file_bytes(const std::filesystem::path &path, std::size_t max_bytes) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        throw std::runtime_error("无法读取文件：" + path.u8string());
    std::array<char, 64 * 1024> buffer;
    std::string bytes;
    do {
        const auto remaining = max_bytes - bytes.size();
        const auto request = remaining < buffer.size() ? remaining + 1 : buffer.size();
        in.read(buffer.data(), static_cast<std::streamsize>(request));
        const auto count = static_cast<std::size_t>(in.gcount());
        if (count > remaining)
            throw std::runtime_error("文件超过读取上限（" + std::to_string(max_bytes) +
                                     " 字节）：" + path.u8string());
        bytes.append(buffer.data(), count);
    } while (in);
    if (in.bad() || !in.eof())
        throw std::runtime_error("读取失败：" + path.u8string());
    return bytes;
}
std::filesystem::path desktop_directory() {
#ifdef _WIN32
    PWSTR raw = nullptr;
    const auto result = SHGetKnownFolderPath(FOLDERID_Desktop, KF_FLAG_DONT_VERIFY, nullptr, &raw);
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> storage(raw, &CoTaskMemFree);
    if (FAILED(result) || !raw || !*raw)
        throw ConfigError("无法确定系统桌面位置，请设置完整的数据目录。");
    return std::filesystem::path(raw);
#else
    const char *home_env = std::getenv("HOME");
    if (!home_env || !std::filesystem::path(home_env).is_absolute())
        throw ConfigError("无法确定用户桌面，请设置 HOME 或完整的数据目录。");
    const std::filesystem::path home(home_env);
    const char *xdg = std::getenv("XDG_CONFIG_HOME");
    const auto settings = xdg && std::filesystem::path(xdg).is_absolute()
                              ? std::filesystem::path(xdg) : home / ".config";
    std::ifstream dirs(settings / "user-dirs.dirs");
    std::string line;
    constexpr std::string_view key = "XDG_DESKTOP_DIR=";
    while (std::getline(dirs, line)) {
        if (line.compare(0, key.size(), key) != 0)
            continue;
        // The XDG file stores absolute paths or a quoted $HOME-relative path.
        // Interpret the value locally; shell expressions are never evaluated.
        std::istringstream field(line.substr(key.size()));
        std::string value;
        if (!(field >> std::quoted(value)) || value.empty())
            break;
        if (value == "$HOME" || value == "${HOME}")
            return home;
        for (const std::string_view prefix : {"$HOME/", "${HOME}/"})
            if (value.compare(0, prefix.size(), prefix) == 0)
                return (home / value.substr(prefix.size())).lexically_normal();
        if (std::filesystem::path(value).is_absolute())
            return std::filesystem::path(value).lexically_normal();
        break;
    }
    return home / "Desktop";
#endif
}
std::filesystem::path resolve_output_directory(const std::string &setting) {
    auto directory = std::filesystem::u8path(setting);
    if (directory.has_root_name() && !directory.has_root_directory())
        throw ConfigError("输出目录请使用完整路径或普通相对路径，不能使用盘符相对路径。");
#ifdef _WIN32
    if (!directory.has_root_name() && directory.has_root_directory())
        throw ConfigError("目录以路径分隔符开头时须包含盘符或完整网络共享路径。");
#endif
    if (directory.empty())
        return desktop_directory();
    if (directory.is_relative())
        directory = desktop_directory() / directory;
    return directory.lexically_normal();
}
void atomic_text(const std::filesystem::path &path, const std::string &bytes, ExistingFile policy) {
    auto dir = path.parent_path();
    if (dir.empty())
        dir = ".";
    std::filesystem::create_directories(dir);
    std::filesystem::path temp;
#ifdef _WIN32
    // CREATE_NEW avoids collisions between simultaneous exports and processes.
    static std::atomic<unsigned long> counter{0};
    HANDLE file = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 100; ++i) {
        // 临时名称不拼接目标名称，保留接近文件系统组件长度上限的合法文件名。
        temp = dir / (L".msa-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                      std::to_wstring(++counter) + L".tmp");
        file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE)
            break;
        if (GetLastError() != ERROR_FILE_EXISTS)
            throw std::runtime_error("无法创建临时文件：" + path.u8string());
    }
    if (file == INVALID_HANDLE_VALUE)
        throw std::runtime_error("无法分配临时文件");
    try {
        std::size_t offset = 0;
        while (offset < bytes.size()) {
            DWORD written = 0,
                  len =
                      static_cast<DWORD>(std::min<std::size_t>(bytes.size() - offset, 0x40000000));
            if (!WriteFile(file, bytes.data() + offset, len, &written, nullptr) || !written)
                throw std::runtime_error("文件写入失败");
            offset += written;
        }
        if (!FlushFileBuffers(file))
            throw std::runtime_error("文件同步失败");
        if (!CloseHandle(file)) {
            file = INVALID_HANDLE_VALUE;
            throw std::runtime_error("文件关闭失败");
        }
        file = INVALID_HANDLE_VALUE;
        const DWORD flags = MOVEFILE_WRITE_THROUGH |
                            (policy == ExistingFile::Replace ? MOVEFILE_REPLACE_EXISTING : 0);
        if (!MoveFileExW(temp.c_str(), path.c_str(), flags)) {
            const auto error = GetLastError();
            if (error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS)
                throw FileExistsError("文件已存在，未覆盖：" + path.u8string());
            throw std::runtime_error("无法替换目标文件：" + path.u8string());
        }
    } catch (...) {
        if (file != INVALID_HANDLE_VALUE)
            CloseHandle(file);
        std::error_code e;
        std::filesystem::remove(temp, e);
        throw;
    }
#else
    std::string pattern = (dir / ".msa-XXXXXX").string();
    std::vector<char> name(pattern.begin(), pattern.end());
    name.push_back(0);
    int fd = mkstemp(name.data());
    if (fd < 0)
        throw std::runtime_error("无法创建临时文件");
    temp = name.data();
    try {
        std::size_t off = 0;
        while (off < bytes.size()) {
            auto n = write(fd, bytes.data() + off, bytes.size() - off);
            if (n <= 0)
                throw std::runtime_error("文件写入失败");
            off += n;
        }
        if (fsync(fd))
            throw std::runtime_error("同步失败");
        if (close(fd)) {
            fd = -1;
            throw std::runtime_error("文件关闭失败");
        }
        fd = -1;
        if (policy == ExistingFile::Replace)
            std::filesystem::rename(temp, path);
        else {
            // Same-directory hard link is an atomic, portable no-replace commit.
            if (link(temp.c_str(), path.c_str())) {
                if (errno == EEXIST)
                    throw FileExistsError("文件已存在，未覆盖：" + path.u8string());
                throw std::runtime_error("无法提交目标文件：" + path.u8string());
            }
            std::filesystem::remove(temp);
        }
    } catch (...) {
        if (fd >= 0)
            close(fd);
        std::error_code e;
        std::filesystem::remove(temp, e);
        throw;
    }
#endif
}
bool same_file_path(const std::filesystem::path &a, const std::filesystem::path &b) {
    std::error_code error;
    if (std::filesystem::equivalent(a, b, error))
        return true;
    const auto aa = std::filesystem::weakly_canonical(std::filesystem::absolute(a));
    const auto bb = std::filesystem::weakly_canonical(std::filesystem::absolute(b));
#ifdef _WIN32
    return CompareStringOrdinal(aa.c_str(), -1, bb.c_str(), -1, TRUE) == CSTR_EQUAL;
#else
    return aa == bb;
#endif
}
std::string read_text(const std::filesystem::path &path, std::size_t max_bytes) {
    auto s = read_file_bytes(path, max_bytes);
    if (s.compare(0, 3, "\xef\xbb\xbf") == 0)
        s.erase(0, 3);
    return s;
}
Json read_json(const std::filesystem::path &path) {
    // Track decoded keys independently for each object, including escaped names.
    const auto text = read_text(path, config_read_limit);
    std::vector<std::set<std::string>> keys;
    try {
        return Json::parse(text, [&keys](int depth, Json::parse_event_t event, Json &value) {
            if (depth > 64)
                throw ConfigError("JSON 嵌套层数过多");
            if (event == Json::parse_event_t::object_start)
                keys.emplace_back();
            else if (event == Json::parse_event_t::object_end)
                keys.pop_back();
            else if (event == Json::parse_event_t::key) {
                const auto &name = value.get_ref<const std::string &>();
                if (!keys.back().insert(name).second)
                    throw ConfigError("同一对象内存在重复键：" + name);
            }
            return true;
        });
    } catch (const Json::parse_error &e) {
        throw ConfigError("JSON 无效：" + path.u8string() + "。请检查第 " + std::to_string(e.byte) +
                          " 个字节附近的引号、逗号和括号，并确认文件采用 UTF-8 编码。");
    } catch (const Json::exception &) {
        throw ConfigError("JSON 无效：" + path.u8string() + "。请检查字段类型和数值范围。");
    } catch (const ConfigError &e) {
        throw ConfigError(path.u8string() + "。" + e.what());
    }
}
namespace {
Json read_settings(const std::filesystem::path &path) {
    auto raw = read_json(path);
    try {
        return normalize_config(std::move(raw));
    } catch (const ConfigError &e) {
        throw ConfigError(path.u8string() + "。" + e.what());
    }
}
std::string config_bytes(const Json &config) {
    auto bytes = config.dump(2) + '\n';
    if (bytes.size() > config_read_limit)
        throw ConfigError("配置超过 64 MiB，未写入文件。");
    return bytes;
}
} // namespace
Json read_config() {
    const auto path = config_path();
    return std::filesystem::exists(path) ? read_settings(path) : default_config();
}
Json load_config() {
    const auto path = config_path();
    if (std::filesystem::exists(path))
        return read_settings(path);
    const auto initial = default_config();
    try {
        atomic_text(path, config_bytes(initial), ExistingFile::Preserve);
        return initial;
    } catch (const FileExistsError &) {
        // Another instance created the file between the existence check and the write.
        return read_settings(path);
    }
}
namespace {
template <typename Write>
void with_config_lock(const std::filesystem::path &path, Write write) {
#ifdef _WIN32
    const auto lock = path.parent_path() / L".MsaGen.lock";
    HANDLE handle = CreateFileW(lock.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW,
                                FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        throw ConfigError("无法保存配置。请确认公共目录可写，且其他窗口没有正在保存。");
    const std::unique_ptr<void, decltype(&CloseHandle)> guard(handle, &CloseHandle);
#else
    (void)path;
#endif
    write();
}
} // namespace
void save_config(const Json &cfg, const std::optional<Json> &previous) {
    if (!previous)
        throw ConfigError("无法确认磁盘配置，请先重新载入。原文件已保留。");
    const auto path = config_path();
    const auto normalized = normalize_config(cfg);
    with_config_lock(path, [&] {
        if (!std::filesystem::exists(path) || read_settings(path) != *previous)
            throw ConfigError("磁盘配置已变化或已移除。请重新载入后核对，当前草稿已保留。", "disk");
        atomic_text(path, config_bytes(normalized));
    });
}
std::string invalid_config_digest() {
    const auto path = config_path();
    const auto digest = sha256(read_file_bytes(path, config_read_limit));
    try {
        (void)read_settings(path);
    } catch (const ConfigError &) {
        if (sha256(read_file_bytes(path, config_read_limit)) == digest)
            return digest;
    }
    return {};
}
std::filesystem::path rebuild_config(const std::string &confirmed_digest) {
    const auto path = config_path();
    std::filesystem::path backup;
    with_config_lock(path, [&] {
        if (confirmed_digest.empty() || invalid_config_digest() != confirmed_digest)
            throw ConfigError("内容已变化或配置有效，请重新载入并核对。");
        const auto original = read_file_bytes(path, config_read_limit);
        if (sha256(original) != confirmed_digest)
            throw ConfigError("内容已变化，请重新载入并核对。");
        backup = path.parent_path() / ("settings.invalid-" + confirmed_digest.substr(0, 12) + ".txt");
        if (!std::filesystem::exists(backup))
            atomic_text(backup, original, ExistingFile::Preserve);
        if (read_file_bytes(backup, config_read_limit) != original ||
            read_file_bytes(path, config_read_limit) != original)
            throw ConfigError("备份与原文件不一致，已停止重建。");
        atomic_text(path, config_bytes(default_config()));
    });
    return backup;
}
std::string data_file_type(const std::filesystem::path &path) {
    auto extension = path.extension().u8string();
    for (char &ch : extension)
        if (ch >= 'A' && ch <= 'Z')
            ch = static_cast<char>(ch + ('a' - 'A'));
    if (extension == ".csv" || extension == ".xlsx")
        return extension.substr(1);
    throw ConfigError("测量数据文件扩展名须为 .csv 或 .xlsx");
}
namespace {
// Only reuse metrics for identical floating point inputs (including the sign of zero).
bool same_readings(const Matrix &a, const Matrix &b) {
    if (a.size() != b.size()) return false;
    for (std::size_t row = 0; row < a.size(); ++row) {
        if (a[row].size() != b[row].size() ||
            std::memcmp(a[row].data(), b[row].data(), a[row].size() * sizeof(double)) != 0)
            return false;
    }
    return true;
}
std::string encode_data(const Result &study, const Json &settings, const std::string &type,
                        int decimal_places) {
    const auto csv = format_csv(study, settings);
    if (type == "xlsx")
        return xlsx_from_csv(csv, decimal_places);
    return encode_csv(csv, settings.at("encoding"));
}
} // namespace
Json export_data(const Result &result, const std::filesystem::path &path, const Json &output,
                 ExistingFile policy, Json *receipt) {
    // Immutable generation configuration is the sole authority for all checks.
    auto cfg = validate_request(result.config);
    auto actual = calculate(result.matrix, cfg);
    if (!qualified(actual, cfg))
        throw std::invalid_argument("内存数据复验失败，未写入文件。");
    const int decimals = cfg.at("generation").at("decimal_places");
    auto rounded = result.matrix;
    for (auto &row : rounded)
        for (auto &value : row)
            value = detail::round_reading(value, decimals);
    if (!same_readings(result.matrix, rounded)) {
        actual = calculate(rounded, cfg);
        if (!qualified(actual, cfg))
            throw std::invalid_argument("导出精度复验失败，未写入文件。");
    }
    const auto type = data_file_type(path);
    const auto settings = normalize_output(output);
    const auto content = encode_data(result, settings, type, decimals);
    const auto &design = cfg.at("design");
    const auto decoded = type == "xlsx" ? parse_export_csv(csv_from_xlsx(content), design)
                                        : parse_export_csv(content, design);
    if (decoded != rounded)
        throw std::invalid_argument("导出记录对应关系复验失败，未写入文件。");
    if (!same_readings(decoded, rounded)) {
        actual = calculate(decoded, cfg);
        if (!qualified(actual, cfg))
            throw std::invalid_argument("导出数据复验失败，未写入文件。");
    }
    atomic_text(path, content, policy);
    // The bytes read from disk must match the verified table, including its row order.
    const auto saved = read_file_bytes(path, content.size());
    if (saved != content)
        throw std::invalid_argument("保存后的数据文件内容或运行顺序与预期不符，请勿使用该文件。");
    if (receipt) {
        *receipt = {{"file_type", type},
                    {"data_path", path.u8string()},
                    {"format", settings.at("format")},
                    {"run_order", settings.at("run_order")},
                    {"effective_run_seed", effective_run_seed(result, settings)},
                    {"sha256", sha256(saved)}};
        if (type == "csv")
            (*receipt)["encoding"] = settings.at("encoding");
    }
    return actual;
}
std::string replay_data(const std::filesystem::path &report_path, const std::filesystem::path &path,
                        ExistingFile policy, const std::string &expected_record) {
    if (is_config_file(path) || same_file_path(path, report_path))
        throw ConfigError("还原数据不能覆盖配置或研究记录");
    auto record = open_record(report_path);
    if (!expected_record.empty() && record.digest != expected_record)
        throw ConfigError("磁盘中的研究记录已变更，请重新打开并确认。");
    if (imported_study(record.result) || !record.receipt.is_object())
        throw ConfigError("还原需要含完整导出清单的模拟生成记录。分析记录不可用于还原。");
    const auto &receipt = record.receipt;
    const auto type = receipt.at("file_type").get<std::string>();
    if (type != data_file_type(path))
        throw ConfigError("还原文件的类型与报告记录的数据文件类型不一致");
    auto &study = record.result;
    auto settings = study.config.at("output");
    settings["run_order"]["seed"] = receipt.at("effective_run_seed");
    const auto bytes = encode_data(study, normalize_output(std::move(settings)), type,
                                   study.config["generation"]["decimal_places"]);
    const auto digest = sha256(bytes);
    if (digest != receipt.at("sha256"))
        throw ConfigError("重建数据文件的 SHA-256 与报告不一致，未写入文件");
    atomic_text(path, bytes, policy);
    return digest;
}
} // namespace msa
