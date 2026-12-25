#include "import.hpp"
#include "csv_encoding.hpp"
#include <charconv>
#include <exception>

namespace msa {
ColumnMapping parse_mapping(std::string_view spec) {
    ColumnMapping map{};
    std::size_t count = 0;
    for (;;) {
        const auto pos = spec.find(',');
        const auto token = spec.substr(0, pos);
        int col = 0;
        const auto end = token.data() + token.size();
        const auto r = std::from_chars(token.data(), end, col);
        if (count == map.size() || r.ec != std::errc{} || r.ptr != end || col < 1 || col > 512)
            throw ConfigError("--columns 请按操作员、部件、轮次、读数、可选标准序号指定列号，例如 3,1,2,4");
        map[count++] = col;
        if (pos == spec.npos) break;
        spec.remove_prefix(pos + 1);
    }
    if (count < 4) throw ConfigError("--columns 缺少必填列，请提供四或五个列号");
    return map;
}

InputDocument::InputDocument(const std::filesystem::path &path) : name(path.filename().u8string()) {
    const bool xlsx = data_file_type(path) == "xlsx";
    bytes = read_file_bytes(path, xlsx ? xlsx_read_limit : csv_read_limit);
    digest = sha256(bytes);
    if (xlsx) book = std::make_unique<XlsxWorkbook>(std::move(bytes));
}
void InputDocument::select(const std::string &sheet) {
    const auto idx = book->choose(sheet);
    if (selected != idx) {
        auto next = book->sheet(idx);
        table = std::move(next);
        selected = idx;
    }
}
std::vector<std::string> InputDocument::headers(const ImportOptions &options) {
    if (book) {
        select(options.sheet);
        return header_cells(table.csv);
    }
    return header_cells(decode_candidates(bytes, options.encoding).front().text);
}
ImportedData InputDocument::parse(const Json &cfg, const ImportOptions &options) {
    ImportedData data;
    if (book) {
        if (options.encoding != "auto") throw ConfigError("指定输入编码仅适用于 CSV");
        const auto index = book->choose(options.sheet);
        const auto &label = book->sheet_names()[index];
        try {
            select(label);
            data = parse_table(table.csv, cfg, options, &table);
        } catch (const DesignChoice &) {
            throw;
        } catch (const std::invalid_argument &e) {
            throw ConfigError("工作表「" + label + "」：" + e.what());
        }
        data.source["sheet"] = label;
        data.source["visibility"] = book->sheet_states()[index];
        data.source["cached_formulas"] = table.formulas;
        data.source["encoding"] = "xlsx";
    } else {
        if (!options.sheet.empty()) throw ConfigError("只有 XLSX 工作簿可以指定工作表");
        std::exception_ptr firstError;
        bool accepted = false;
        for (const auto &candidate : decode_candidates(bytes, options.encoding)) {
            ImportedData study;
            try {
                study = parse_table(candidate.text, cfg, options, nullptr);
            } catch (const ConfigError &) {
                if (!firstError) firstError = std::current_exception();
                continue;
            }
            if (accepted) {
                const auto &a = data.config.at("design").at("operator_names");
                const auto &b = study.config.at("design").at("operator_names");
                if (a != b || study.matrix != data.matrix)
                    throw EncodingChoice("CSV 编码有歧义。UTF-8 对应 " + a.dump() +
                                         "，ANSI 对应 " + b.dump() +
                                         "。请选择输入编码或用 --input-encoding utf-8 / ansi 指定。");
                break;
            }
            data = std::move(study);
            data.source["encoding"] = candidate.encoding;
            accepted = true;
        }
        if (!accepted) {
            if (firstError) std::rethrow_exception(firstError);
            throw ConfigError("CSV 没有可识别的数据");
        }
    }
    data.source["file"] = name;
    data.source["sha256"] = digest;
    return data;
}
Result ImportedData::analyze() && {
    Result r;
    r.matrix = std::move(matrix);
    r.config = std::move(config);
    r.source = std::move(source);
    r.metrics = calculate(r.matrix, r.config);
    return r;
}
ImportedData read_study_data(const std::filesystem::path &path, const Json &cfg,
                             const ImportOptions &options) {
    return InputDocument(path).parse(cfg, options);
}
} // namespace msa
