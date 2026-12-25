#pragma once
#include "nlohmann/json.hpp"
#include "msa/version.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace msa {
using Json = nlohmann::json;
Json anova_confidence_intervals(const Json &anova, const Json &cfg);
void validate_mls_confidence(int operators, const Json &confidence);
double chi_square_quantile(double probability, double df);
using Matrix = std::vector<std::vector<double>>;
using Bounds = std::optional<std::pair<double, double>>;
inline constexpr std::array<const char *, 5> metric_keys{"EV_pct", "AV_pct", "GRR_pct", "PT_pct",
                                                         "ndc"};
struct ConfigError : std::invalid_argument {
    using invalid_argument::invalid_argument;
    std::string field;
    ConfigError(const std::string &message, std::string key)
        : std::invalid_argument(message), field(std::move(key)) {}
};
struct InfeasibleError : std::invalid_argument {
    using invalid_argument::invalid_argument;
};
struct SearchError : std::runtime_error {
    using runtime_error::runtime_error;
    Json diagnostics;
    SearchError(const std::string &message, const Json &details)
        : std::runtime_error(message), diagnostics(details) {}
};
struct CancelledError : std::runtime_error {
    using runtime_error::runtime_error;
};
struct FileExistsError : std::runtime_error {
    using runtime_error::runtime_error;
};
enum class ExistingFile { Replace, Preserve };
inline constexpr char config_schema[] = "MsaGen.config/1";
inline constexpr char report_schema[] = "MsaGen.report/1";
inline const std::array<std::string, 3> default_operator_names{"A", "B", "C"};
// 共享只读默认值。需要修改时用 auto cfg = default_config() 获得独立副本。
const Json &default_config();
std::array<std::string, 3> operator_names(const Json &design);
Json normalize_config(Json config);
Json validate_request(const Json &raw);
Bounds acceptance(const Json &cfg, const std::string &key);
std::array<double, 6> ratios(const Json &cfg);
double accurate_sum(const std::vector<double> &values);
double grid_bound(double value, int dp, bool lower);
std::string fixed(double value, int dp);
double parse_number(const std::string &text);
std::int64_t parse_integer(const std::string &text);
double ev_divisor(int operators, int replicates, int parts);
double av_divisor(int operators);
double pv_divisor(int parts);
Json calculate(const Matrix &matrix, const Json &cfg);
double f_survival(double f, int numerator_df, int denominator_df);
Json checks(const Json &metrics, const Json &cfg);
bool qualified(const Json &metrics, const Json &cfg);
struct ExportStudyState;
std::shared_ptr<ExportStudyState> make_export_study_state();
struct Result {
    Matrix matrix;
    Json metrics, config;
    std::int64_t seed = 0;
    int attempts = 0;
    double elapsed_seconds = 0;
    // Copies of one study share its lazily chosen export-only random seed.
    std::shared_ptr<ExportStudyState> export_study = make_export_study_state();
    Json search_diagnostics;
    Json source = {{"kind", "generated"}};
    // A derived chart can refer back to the parent study, even when comparing a second method.
    std::string parent_study_id;
    Json as_json(const Json &receipt = nullptr) const;
};
struct FilenameVariable {
    const char *name, *alias, *description, *example;
};
const std::vector<FilenameVariable> &filename_variables();
enum class FilenameKind { Import, Data, Chart, ComparisonReport };
enum class StudySource { Generated, ImportedData };
std::string normalize_basename(const std::string &name, FilenameKind kind,
                               const std::string &extension = {});
inline constexpr char default_data_basename[] = "MsaGen_Data";
inline constexpr char default_chart_basename[] = "MsaGen_Charts";
inline constexpr char default_report_basename[] = "MsaGen_Comparison";
struct ChartPreferences {
    int style = 0, format = 0, scope = 0, columns = 1, resolution = 1;
    std::array<bool, 7> included{true, true, true, true, true, true, false};
    // GUI choices use zero-based indices. Config files use stable keys, column counts and pixels.
    void write_to(Json &charts) const;
    static ChartPreferences read(const Json &charts);
};
Json normalize_output(Json output);
std::string render_study_basename(const std::string &name, FilenameKind kind,
                                  const Result &study, StudySource source,
                                  std::chrono::system_clock::time_point when,
                                  const std::string &extension);
std::string render_basename(const std::string &name, FilenameKind kind, const Json &options,
                            const Result *study, StudySource source,
                            std::chrono::system_clock::time_point when,
                            const std::string &extension = {});
std::filesystem::path configured_data_path(const Result &result, const Json &output,
                                           std::chrono::system_clock::time_point when);
std::filesystem::path
export_configured_data(const Result &result, const Json &output,
                       std::chrono::system_clock::time_point when = std::chrono::system_clock::now(),
                       const std::filesystem::path &reserved_report = {},
                       const std::filesystem::path &comparison_report = {}, Json *receipt = nullptr);
using Progress = std::function<void(int, double, bool)>;
Result generate(const Json &raw, const std::atomic<bool> *cancel = nullptr, Progress progress = {});
std::filesystem::path config_path();
bool is_config_file(const std::filesystem::path &path);
std::filesystem::path desktop_directory();
std::filesystem::path resolve_output_directory(const std::string &directory);
void atomic_text(const std::filesystem::path &path, const std::string &bytes,
                 ExistingFile policy = ExistingFile::Replace);
bool same_file_path(const std::filesystem::path &a, const std::filesystem::path &b);
inline constexpr std::size_t csv_read_limit = 4 * 1024 * 1024;
inline constexpr std::size_t config_read_limit = 64 * 1024 * 1024;
std::string read_file_bytes(const std::filesystem::path &path, std::size_t max_bytes);
std::string read_text(const std::filesystem::path &path,
                      std::size_t max_bytes = (std::numeric_limits<std::size_t>::max)());
Json read_config();
Json load_config();
std::string invalid_config_digest();
std::filesystem::path rebuild_config(const std::string &confirmed_digest);
void save_config(const Json &cfg, const std::optional<Json> &previous);
std::string data_file_type(const std::filesystem::path &path);
Json effective_run_seed(const Result &result, const Json &output);
std::string sha256(const std::string &bytes);
std::string replay_data(const std::filesystem::path &report_path, const std::filesystem::path &path,
                        ExistingFile policy, const std::string &expected_record = {});
Json export_data(const Result &result, const std::filesystem::path &path, const Json &output,
                 ExistingFile policy = ExistingFile::Replace, Json *receipt = nullptr);
} // namespace msa
