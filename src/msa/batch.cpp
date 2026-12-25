#include "batch.hpp"
#include "study.hpp"
#include "xlsx_package.hpp"
#include <algorithm>
#include <map>
#include <set>

namespace msa {
namespace {
void check_unit(const std::string &unit) {
    if (unit.size() > 64 || std::any_of(unit.begin(), unit.end(), [](unsigned char c) {return c < 32;}))
        throw ConfigError("单位须为单行文字，最长 64 字节");
}
std::string list_key(const std::vector<BatchInput> &items) {
    Json list = Json::array();
    for (const auto &item : items) {
        const auto &o = item.options;
        list.push_back(Json::array({std::filesystem::absolute(item.path).lexically_normal().u8string(),
                                    item.unit, o.sheet, o.encoding, o.replicates.value_or(0),
                                    o.columns.value_or(ColumnMapping{})}));
    }
    return sha256(list.dump());
}
Json criteria(const Result &r, const std::string &unit) {
    const auto &s = r.metrics.at("study");
    const auto &c = r.config;
    Json grouping{{"unit", unit}, {"design", c.at("design")}, {"analysis", c.at("analysis")},
                  {"specification", c.at("specification")},
                  {"historical_applied", s.at("historical_applied")},
                  {"tolerance_source", s.at("tolerance_source")},
                  {"effective_tolerance", s.at("effective_tolerance")}};
    if (r.metrics.contains("anova"))
        grouping["interaction_included"] = r.metrics.at("anova").at("interaction_included");
    return grouping;
}
Json analyze(const BatchInput &item, const Json &config) {
    auto r = read_study_data(item.path, config, item.options).analyze();
    Json row;
    row["status"] = "completed";
    row["study_id"] = study_id(r);
    row["criteria"] = criteria(r, item.unit);
    row["source"] = std::move(r.source);
    row["metrics"] = std::move(r.metrics);
    return row;
}
void summarize(Json &report) {
    std::map<std::string, std::size_t> groups;
    auto &summary = report["groups"] = Json::array();
    auto &failures = report["failures"] = Json::array();
    auto &pending = report["pending"] = Json::array();
    std::size_t complete = 0;
    for (auto &item : report.at("items")) {
        if (item.at("status") == "failed") {
            failures.push_back({{"index", item.at("index")}, {"file", item.at("file")},
                                {"reason", item.at("reason")}});
            continue;
        }
        if (item.at("status") != "completed") {
            pending.push_back(item.at("index"));
            continue;
        }
        ++complete;
        const auto &match = item.at("criteria");
        // Missing units stay separate. A filename or a magnitude cannot establish comparable units.
        const bool known = match.at("unit") != "";
        const auto key = known ? match.dump() : item.at("index").dump();
        const auto pos = groups.emplace(key, summary.size());
        if (pos.second)
            summary.push_back({{"criteria", match}, {"indices", Json::array()},
                               {"trend", Json::array()}});
        const auto group = pos.first->second;
        auto &g = summary[group];
        g["indices"].push_back(item.at("index"));
        item["group"] = group + 1;
        const auto &m = item.at("metrics");
        g["trend"].push_back({{"index", item.at("index")}, {"GRR_pct", m.at("GRR_pct")},
                              {"PT_pct", m.at("PT_pct")}, {"ndc", m.at("ndc")}});
    }
    for (auto &g : summary)
        if (g["indices"].size() < 2) g["trend"].clear();
    report["completed"] = complete;
    report["failed"] = failures.size();
    report["cancelled"] = !pending.empty();
}
} // namespace

std::vector<BatchInput> read_manifest(const std::filesystem::path &path) {
    const auto manifest = read_json(path);
    if (!manifest.is_array() || manifest.empty() || manifest.size() > batch_limit)
        throw ConfigError("批量清单须为含 1～256 个文件的 JSON 数组");
    std::vector<BatchInput> entries;
    for (const auto &row : manifest) {
        if (!row.is_object() || !row.contains("file") || !row.at("file").is_string())
            throw ConfigError("批量清单每项均须指定 file");
        for (const auto &field : row.items())
            if (field.key() != "file" && field.key() != "unit" && field.key() != "sheet" &&
                field.key() != "encoding" && field.key() != "replicates" && field.key() != "columns")
                throw ConfigError("未知批量清单字段：" + field.key());
        for (const auto *field : {"unit", "sheet", "encoding", "columns"}) {
            if (!row.contains(field)) continue;
            const auto &value = row.at(field);
            if (!value.is_string() || value.get_ref<const std::string &>().find('\0') != std::string::npos)
                throw ConfigError("批量清单第 " + std::to_string(entries.size()+1) + " 项的 " + field +
                                  " 须为有效的字符串");
        }
        BatchInput item;
        const auto file = row.at("file").get<std::string>();
        if (file.empty() || file.find('\0') != file.npos) throw ConfigError("请填写有效的测量文件名");
        item.path = (path.parent_path() / std::filesystem::u8path(file)).lexically_normal();
        item.unit = row.value("unit", "");
        check_unit(item.unit);
        item.options.sheet = row.value("sheet", "");
        item.options.encoding = row.value("encoding", "auto");
        if (item.options.encoding != "auto" && item.options.encoding != "utf-8" &&
            item.options.encoding != "ansi")
            throw ConfigError("批量清单 encoding 须为 auto、utf-8 或 ansi");
        if (row.contains("replicates")) {
            if (!row.at("replicates").is_number_integer() ||
                (row.at("replicates") != 2 && row.at("replicates") != 3))
                throw ConfigError("批量清单 replicates 须为 2 或 3");
            item.options.replicates = row.at("replicates").get<int>();
        }
        if (row.contains("columns"))
            item.options.columns = parse_mapping(row.at("columns").get<std::string>());
        entries.push_back(std::move(item));
    }
    return entries;
}

Json analyze_batch(const std::vector<BatchInput> &items, const Json &config,
                   const std::atomic<bool> *cancel, const std::function<void(std::size_t)> &progress,
                   const Json &resume) {
    if (items.empty() || items.size() > batch_limit) throw ConfigError("请选择 1～256 个文件");
    // MLS limits depend on the operator count of each input, not the design in the form.
    const auto &cfg = config;
    Json report{{"schema", "MsaGen.batch/1"}, {"version", version}, {"items", Json::array()},
                {"list_sha256", list_key(items)}, {"analysis", cfg.at("analysis")},
                {"specification", cfg.at("specification")}};
    const bool retry = !resume.is_null();
    if (retry && (resume.at("schema") != report.at("schema") || resume.at("version") != version ||
                  resume.at("list_sha256") != report.at("list_sha256") || resume.at("analysis") != cfg.at("analysis") ||
                  resume.at("specification") != cfg.at("specification") ||
                  resume.at("items").size() != items.size()))
        throw ConfigError("复核设置或清单已改变，请开始新的批量分析。");
#ifdef _WIN32
    std::optional<xlsx::Apartment> workbookSession;
#endif
    auto &rows = report.at("items").get_ref<Json::array_t &>();
    rows.reserve(items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        const auto &in = items[i];
        check_unit(in.unit);
        Json row{{"file", in.path.filename().u8string()}, {"index", i + 1}, {"unit", in.unit}};
        if (retry && resume.at("items").at(i).at("status") == "completed") {
            row = resume.at("items").at(i);
        } else if (cancel && cancel->load()) {
            row["status"] = "pending";
        } else {
            try {
#ifdef _WIN32
                if (!workbookSession && data_file_type(in.path) == "xlsx") workbookSession.emplace();
#endif
                auto result = analyze(in, cfg);
                for (auto &field : result.items()) row[field.key()] = std::move(field.value());
            } catch (const std::exception &e) {
                row["status"] = "failed";
                std::string reason = e.what();
                const auto path = in.path.u8string();
                const auto pos = reason.find(path);
                if (!path.empty() && pos != reason.npos)
                    reason.replace(pos, path.size(), in.path.filename().u8string());
                row["reason"] = reason;
            }
        }
        rows.push_back(std::move(row));
        if (progress && (!cancel || !cancel->load())) progress(i+1);
    }
    summarize(report);
    return report;
}
void save_batch(const std::filesystem::path &path, const Json &report,
                const std::vector<BatchInput> &items) {
    if (is_config_file(path)) throw ConfigError("批量报告不能覆盖配置");
    for (const auto &input : items)
        if (same_file_path(input.path, path)) throw ConfigError("批量报告不能覆盖测量文件");
    atomic_text(path, report.dump(2) + '\n', ExistingFile::Preserve);
}
} // namespace msa
