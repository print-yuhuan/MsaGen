#include "study.hpp"
#include "analysis_detail.hpp"
#include "csv_encoding.hpp"
#include <algorithm>
#include <cmath>
#include <set>

namespace msa {
namespace {
bool valid_digest(const Json &raw) {
    if (!raw.is_string()) return false;
    const auto &s = raw.get_ref<const std::string &>();
    return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == s.npos;
}
bool integer(const Json &j, std::int64_t low, std::int64_t high) {
    if (!j.is_number_integer() ||
        (j.is_number_unsigned() && j.get<std::uint64_t>() > std::uint64_t(INT64_MAX))) return false;
    const auto n = j.get<std::int64_t>();
    return n >= low && n <= high;
}
bool data_name(const Json &name, const std::string &type) {
    if (!name.is_string()) return false;
    const auto &text = name.get_ref<const std::string &>();
    if (text.empty() || text.find_first_of("/\\:") != text.npos ||
        std::any_of(text.begin(), text.end(), [](unsigned char ch) { return ch < 32; })) return false;
    return data_file_type(std::filesystem::u8path(text)) == type;
}
void check_receipt(const Json &receipt, const Json &output) {
    const auto type = output.at("file_type").get<std::string>();
    const bool csv = type == "csv";
    if (!receipt.is_object() || receipt.size() != (csv ? 7u : 6u) ||
        !data_name(receipt.at("data_path"), type) || !valid_digest(receipt.at("sha256")) ||
        receipt.at("file_type") != type || receipt.at("format") != output.at("format") ||
        receipt.at("run_order") != output.at("run_order") ||
        (csv && receipt.at("encoding") != output.at("encoding")))
        throw ConfigError("导出清单不完整或与研究记录的输出设置不一致");
    const auto &order = output.at("run_order"), &seed = receipt.at("effective_run_seed");
    const bool shuffled = output.at("format") == "long" && order.at("mode") != "standard";
    if (shuffled ? (!integer(seed, 1, INT64_MAX) ||
                    (!order.at("seed").is_null() && order.at("seed") != seed)) : !seed.is_null())
        throw ConfigError("导出清单中的实际排序种子与运行顺序不一致");
}
void check_source(const Json &source, const Json &design) {
    const bool long_table = source.at("layout") == "long";
    const bool xlsx = source.at("encoding") == "xlsx";
    if (!source.is_object() || source.size() != 6u + (long_table ? 1u : 0u) + (xlsx ? 3u : 0u) ||
        source.at("design") != design || !valid_digest(source.at("sha256")) ||
        !data_name(source.at("file"), xlsx ? "xlsx" : "csv") ||
        (!long_table && source.at("layout") != "wide"))
        throw ConfigError("记录中的文件来源、读数布局或研究设计不一致");
    if (xlsx) {
        const auto &status = source.at("visibility");
        if (!source.at("sheet").is_string() || source.at("sheet").get_ref<const std::string &>().empty() ||
            !integer(source.at("cached_formulas"), 0, INT64_MAX) ||
            (status != "visible" && status != "hidden" && status != "veryHidden"))
            throw ConfigError("记录中的工作表信息不完整");
    } else if (std::none_of(csv_encodings.begin(), csv_encodings.end(),
                            [&](const auto &entry) { return source.at("encoding") == entry.key; })) {
        throw ConfigError("记录中的 CSV 编码无效");
    }
    if (long_table) {
        const auto &columns = source.at("columns");
        std::set<int> positions;
        for (const auto *name : {"Operator","Part","Trial","Measurement","StdOrder"}) {
            if (!columns.contains(name) && std::string_view(name) == "StdOrder") continue;
            const auto &column = columns.at(name);
            if (!integer(column, 1, 512) || !positions.insert(column.get<int>()).second)
                throw ConfigError("记录中的长表列号无效或重复");
        }
        if (columns.size() != positions.size()) throw ConfigError("记录中包含未知的长表列");
    }
}
bool matches(const Json &expected, const Json &saved);
void check_search(const Result &r) {
    const auto &search = r.search_diagnostics;
    const auto &g = r.config.at("generation");
    if ((!g.at("seed").is_null() && g.at("seed") != r.seed) || r.attempts < 1 ||
        r.attempts > g.at("max_attempts").get<int>() || search.at("seed") != r.seed ||
        search.at("attempts") != r.attempts || !integer(search.at("accepted"), 1, r.attempts))
        throw ConfigError("记录中的生成种子或搜索次数不一致");
    const auto &stop = search.at("stop_reason");
    if (stop != "optimal_score" && stop != "timeout" && stop != "refinement_limit" &&
        !(stop == "max_attempts" && g.at("max_attempts") == r.attempts))
        throw ConfigError("研究记录中的搜索停止原因无效。");
    int total = search.at("accepted").get<int>();
    const auto &rejected = search.at("rejected");
    for (const auto *key : {"construction", "placement", "indicators", "part_span", "normality"}) {
        const auto &count = rejected.at(key);
        if (!integer(count, 0, r.attempts)) throw ConfigError("记录中的搜索计数无效");
        total += count.get<int>();
    }
    if (rejected.size() != 5 || total != r.attempts) throw ConfigError("记录中的搜索计数不一致");
    Json expected{{"stop_reason", stop}, {"seed", r.seed}, {"attempts", r.attempts},
                  {"accepted", search.at("accepted")}, {"rejected", rejected}};
    detail::summarize_search(expected, &r.matrix, r.config);
    if (!matches(expected, search))
        throw ConfigError("搜索摘要与测量数据或生成设置不一致。");
}
Matrix record_matrix(const Json &matrix, const Json &design) {
    const auto rows = design.at("operators").get<std::size_t>() * design.at("replicates").get<std::size_t>();
    const auto parts = design.at("parts").get<std::size_t>();
    if (!matrix.is_array() || matrix.size() != rows)
        throw ConfigError("研究记录中的测量行数与操作员数、重复测量次数不符。");
    for (const auto &row : matrix) {
        if (!row.is_array() || row.size() != parts)
            throw ConfigError("研究记录中的测量列数与部件数不符。");
        for (const auto &value : row)
            if (!value.is_number() || !std::isfinite(value.get<double>()))
                throw ConfigError("研究记录中的测量值必须是有限数字。");
    }
    return matrix.get<Matrix>();
}
} // namespace
bool imported_study(const Result &study) {
    return study.source.at("kind") == "imported";
}
std::string study_id(const Result &study) {
    // A study keeps its identity when only the destination or chart style changes.
    const auto &c = study.config;
    return sha256(Json::array({study.matrix, c.at("design"), c.at("analysis"), c.at("specification"),
                               study.source, study.seed}).dump()).substr(0, 12);
}
std::string study_label(const Result &study) {
    const auto id = study.parent_study_id.empty() ? study_id(study) : study.parent_study_id;
    return std::string(imported_study(study) ? "文件导入 · " : "模拟生成 · ") + id;
}

Json Result::as_json(const Json &receipt) const {
    const bool imported = imported_study(*this);
    auto cfg = config;
    // Directory preferences are private to this computer.
    cfg["input"]["directory"] = "";
    cfg["output"]["directory"] = "";
    cfg["output"]["charts"]["directory"] = "";
    cfg["output"]["comparison_report"]["directory"] = "";
    Json doc{{"schema", report_schema}, {"version", version}, {"study_id", study_id(*this)},
             {"analysis_only", imported}, {"source", source}, {"matrix", matrix},
             {"metrics", metrics}, {"checks", checks(metrics, config)}, {"config", std::move(cfg)},
             {"seed", imported ? Json(nullptr) : Json(seed)}, {"attempts", attempts},
             {"elapsed_seconds", elapsed_seconds}};
    if (!imported && !search_diagnostics.is_null()) doc["search"] = search_diagnostics;
    if (!receipt.is_null()) {
        if (imported) throw ConfigError("导入研究不能保存为生成记录");
        doc["export"] = receipt;
        doc["export"]["data_path"] = std::filesystem::u8path(
            receipt.at("data_path").get<std::string>()).filename().u8string();
        check_receipt(doc.at("export"), doc.at("config").at("output"));
    }
    doc["record_sha256"] = sha256(doc.dump());
    return doc;
}

void save_record(const std::filesystem::path &path, const Result &result, const Json &receipt,
                 ExistingFile policy) {
    if (is_config_file(path)) throw ConfigError("研究记录不能覆盖共享配置");
    if (!receipt.is_null() && same_file_path(path, std::filesystem::u8path(
            receipt.at("data_path").get<std::string>())))
        throw ConfigError("研究记录不能覆盖数据文件");
    auto text = result.as_json(receipt).dump(2) + '\n';
    if (text.size() > config_read_limit) throw ConfigError("研究记录超过 64 MiB，未写入文件。");
    atomic_text(path, text, policy);
}

namespace {
bool matches(const Json &expected, const Json &saved) {
    if (expected.is_number_float() && saved.is_number()) {
        const double a = expected.get<double>(), b = saved.get<double>();
        return a == b || std::abs(a - b) <= 1e-10 * std::max(std::abs(a), std::abs(b));
    }
    if (expected.type() != saved.type() && !(expected.is_number_integer() && saved.is_number_integer()))
        return false;
    if (expected.is_object()) {
        if (expected.size() != saved.size()) return false;
        for (const auto &entry : expected.items())
            if (!saved.contains(entry.key()) || !matches(entry.value(), saved.at(entry.key()))) return false;
        return true;
    }
    if (expected.is_array()) {
        if (expected.size() != saved.size()) return false;
        for (std::size_t i = 0; i < expected.size(); ++i)
            if (!matches(expected.at(i), saved.at(i))) return false;
        return true;
    }
    return expected == saved;
}
} // namespace

StudyRecord open_record(const std::filesystem::path &path) {
    auto doc = read_json(path);
    if (!doc.is_object() || !doc.contains("schema") || doc.at("schema") != report_schema ||
        !doc.contains("version") || doc.at("version") != version)
        throw ConfigError("研究记录的格式或版本标识无效。请选择 MsaGen 导出的 JSON 研究记录。");
    try {
        const auto digest = doc.at("record_sha256").get<std::string>();
        doc.erase("record_sha256");
        if (sha256(doc.dump()) != digest)
            throw ConfigError("研究记录摘要不符，请核对原文件。");
        StudyRecord record;
        record.digest = digest;
        auto &r = record.result;
        r.source = doc.at("source");
        const auto imported = doc.at("analysis_only").get<bool>();
        if (r.source.at("kind") != (imported ? "imported" : "generated"))
            throw ConfigError("记录的研究类型与数据来源不符");
        r.config = imported ? normalize_config(doc.at("config")) : validate_request(doc.at("config"));
        if (r.config != doc.at("config") || !integer(doc.at("attempts"), 0, 1000000) ||
            !doc.at("elapsed_seconds").is_number() || doc.at("elapsed_seconds").get<double>() < 0)
            throw ConfigError("记录中的有效设置或耗时信息无效");
        r.matrix = record_matrix(doc.at("matrix"), r.config.at("design"));
        r.attempts = doc.at("attempts").get<int>();
        r.elapsed_seconds = doc.at("elapsed_seconds").get<double>();
        if (imported) {
            if (!doc.at("seed").is_null() || doc.contains("export") || doc.contains("search") ||
                r.attempts || r.elapsed_seconds != 0)
                throw ConfigError("导入记录不得包含生成信息或数据导出清单");
            check_source(r.source, r.config.at("design"));
        } else {
            if (r.source.size() != 1 || !integer(doc.at("seed"), INT64_MIN, INT64_MAX))
                throw ConfigError("生成记录缺少有效的来源或种子");
            r.seed = doc.at("seed").get<std::int64_t>();
            r.search_diagnostics = doc.at("search");
            if (doc.contains("export")) {
                check_receipt(doc.at("export"), r.config.at("output"));
                record.receipt = doc.at("export");
            }
        }
        if (doc.size() != 12u + (imported ? 0u : 1u) + (record.receipt.is_null() ? 0u : 1u))
            throw ConfigError("研究记录字段不完整或包含未知字段");
        r.metrics = calculate(r.matrix, r.config);
        if (!imported)
            check_search(r);
        if (study_id(r) != doc.at("study_id") || !matches(r.metrics, doc.at("metrics")) ||
            checks(r.metrics, r.config) != doc.at("checks") || (!imported && !qualified(r.metrics, r.config)))
            throw ConfigError("研究记录复算不一致，未载入数据。");
        return record;
    } catch (const Json::exception &) {
        throw ConfigError("研究记录缺少必填字段或字段类型有误，请核对原始 JSON 文件。");
    }
}
} // namespace msa
