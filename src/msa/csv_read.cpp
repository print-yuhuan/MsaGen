#include "core.hpp"
#include "csv_encoding.hpp"
#include "csv_fields.hpp"
#include "import.hpp"
#include <algorithm>
#include <map>
#include <string_view>
#include <utility>

namespace msa {
namespace {
std::string excerpt(const std::string &text) {
    std::size_t end = 80;
    if (text.size() <= end) return text;
    while (end && (static_cast<unsigned char>(text[end]) & 0xc0) == 0x80)
        --end;
    return text.substr(0, end) + "…";
}
std::string location(std::size_t row, std::size_t column) {
    return "数据第 " + std::to_string(row) + " 行，第 " + std::to_string(column + 1) + " 列";
}
std::string_view trim_field(std::string_view value) {
    const auto start = value.find_first_not_of(" \t");
    return start == value.npos ? ""
                               : value.substr(start, value.find_last_not_of(" \t") - start + 1);
}
} // namespace
bool CsvReader::next() {
    if (offset == text.size())
        return false;
    ++record;
    row = line;
    cells.clear();
    for (;;) {
        if (offset < text.size() && text[offset] == '"') {
            std::string cell;
            ++offset;
            for (;;) {
                if (offset == text.size())
                    throw ConfigError(location(row, cells.size()) + "：引号未闭合");
                char c = text[offset++];
                if (c == '"') {
                    if (offset == text.size() || text[offset] != '"')
                        break;
                    ++offset;
                }
                if (c == '\n' || (c == '\r' && (offset == text.size() || text[offset] != '\n')))
                    ++line;
                cell += c;
            }
            while (offset < text.size() && (text[offset] == ' ' || text[offset] == '\t'))
                ++offset;
            const auto field = trim_field(cell);
            if (field.size() == cell.size())
                cells.push_back(std::move(cell));
            else
                cells.emplace_back(field);
        } else {
            const auto start = offset;
            while (offset < text.size() && text[offset] != ',' && text[offset] != '\n' &&
                   text[offset] != '\r' && text[offset] != '"')
                ++offset;
            cells.emplace_back(trim_field(text.substr(start, offset - start)));
        }
        if (offset == text.size())
            return true;
        const auto separator = text[offset++];
        if (separator == ',')
            continue;
        if (separator != '\n' && separator != '\r')
            throw ConfigError(location(row, cells.size() - 1) + "：字段引号或分隔符无效");
        if (separator == '\r' && offset < text.size() && text[offset] == '\n')
            ++offset;
        ++line;
        return true;
    }
}
double CsvReader::measurement(std::size_t column) const {
    if (source) source->check_measurement(record, column);
    try {
        return parse_number(cells[column]);
    } catch (const ConfigError &) {
        throw ConfigError(location(row, column) + "：测量值必须是有限数字，收到「" +
                          excerpt(cells[column]) + "」");
    }
}

int CsvReader::index(std::size_t column, int maximum, const std::string &name) const {
    std::int64_t value = 0;
    try {
        value = parse_integer(cells[column]);
    } catch (const ConfigError &) {
        // The field-specific diagnostic below includes the expected range.
    }
    if (value < 1 || value > maximum)
        throw ConfigError(location(row, column) + "：" + name + " 须为 1～" +
                          std::to_string(maximum) + " 的整数，收到「" +
                          excerpt(cells[column]) + "」");
    return static_cast<int>(value);
}
namespace {
void check_width(const CsvReader &reader, std::size_t expected) {
    if (reader.cells.size() != expected)
        throw ConfigError(location(reader.row, std::min(expected, reader.cells.size())) +
                          "：应有 " + std::to_string(expected) + " 列，实际 " +
                          std::to_string(reader.cells.size()) + " 列");
}
Matrix wide(CsvReader &reader, const Json *design, std::vector<std::string> *file_names = nullptr) {
    const bool labeled = reader.cells.front().empty();
    const auto parts = labeled ? reader.cells.size() - 1 : reader.cells.size();
    std::map<std::string, std::size_t> group_sizes;
    std::string previous_label;
    const auto configured = design ? operator_names(*design) : default_operator_names;
    Matrix matrix;
    const auto expected_rows = design ? design->at("operators").get<std::size_t>() *
                                            design->at("replicates").get<std::size_t>()
                                      : 0;
    if (design && parts != design->at("parts").get<std::size_t>())
        throw ConfigError("数据第 1 行：实际 " + std::to_string(parts) + " 个部件，研究设计要求 " +
                          design->at("parts").dump() + " 个");
    if (file_names && (parts < 5 || parts > 10))
        throw ConfigError("数据第 1 行：宽表须包含 5～10 个部件列");
    if (labeled) {
        for (std::size_t col = 1; col < reader.cells.size(); ++col)
            if (reader.cells[col] != std::to_string(col))
                throw ConfigError(location(reader.row, col) + "：宽表列号须从 1 开始连续排列");
        if (!reader.next())
            throw ConfigError("宽表缺少测量记录");
    }
    do {
        if (design && matrix.size() >= expected_rows)
            throw ConfigError("数据第 " + std::to_string(reader.row) + " 行：已有 " +
                              std::to_string(matrix.size() + 1) + " 行数据，研究设计要求 " +
                              std::to_string(expected_rows) + " 行");
        if (file_names && matrix.size() == 9)
            throw ConfigError(location(reader.row, 0) + "：宽表最多支持 3 人各重复测量 3 次");
        check_width(reader, parts + (labeled ? 1 : 0));
        if (labeled) {
            const auto &label = reader.cells.front();
            if (design) {
                const auto op = matrix.size() / design->at("replicates").get<std::size_t>();
                if (label != configured[op])
                    throw ConfigError(location(reader.row, 0) + "：实际操作员为「" + label +
                                      "」，与研究设计的操作员顺序不符");
            } else {
                if (label.empty() || (label != previous_label && group_sizes.count(label)))
                    throw ConfigError(location(reader.row, 0) + "：操作员名称须非空且分组连续排列");
                if (file_names && label != previous_label)
                    file_names->push_back(label);
                ++group_sizes[label];
                previous_label = label;
            }
        }
        std::vector<double> values;
        values.reserve(parts);
        for (std::size_t col = labeled ? 1 : 0; col < reader.cells.size(); ++col)
            values.push_back(reader.measurement(col));
        matrix.push_back(std::move(values));
    } while (reader.next());
    if (!std::all_of(group_sizes.begin(), group_sizes.end(),
                     [&](const auto &group) { return group.second == group_sizes.begin()->second; }))
        throw ConfigError("宽表各操作员的重复测量次数不一致");
    if (design && matrix.size() != expected_rows)
        throw ConfigError("宽表共 " + std::to_string(matrix.size()) +
                          " 行数据，研究设计要求 " + std::to_string(expected_rows) + " 行");
    return matrix;
}
constexpr std::array<std::string_view, 5> names{"Operator", "Part", "Trial", "Measurement",
                                                "StdOrder"};
bool is_long_header(const CsvReader &reader) {
    return std::any_of(reader.cells.begin(), reader.cells.end(), [](const auto &name) {
        return std::find(names.begin(), names.end(), name) != names.end();
    });
}
using Columns = std::array<std::size_t, 5>;
Columns long_columns(const CsvReader &reader) {
    const auto width = reader.cells.size();
    Columns columns;
    columns.fill(width);
    for (std::size_t col = 0; col < width; ++col) {
        const auto found = std::find(names.begin(), names.end(), reader.cells[col]);
        if (found == names.end())
            continue;
        auto &index = columns[found - names.begin()];
        if (index != width)
            throw ConfigError(location(reader.row, col) + "：重复列名 " + reader.cells[col]);
        index = col;
    }
    for (std::size_t key = 0; key < 4; ++key)
        if (columns[key] == width)
            throw ConfigError("数据第 1 行缺少必需列 " + std::string(names[key]));
    return columns;
}
Matrix long_table(CsvReader &reader, const Json &design, const Columns &columns,
                  std::vector<InputRow> *sample = nullptr) {
    const auto width = reader.cells.size();
    const int ops = design.at("operators"), trials = design.at("replicates"),
              parts = design.at("parts");
    const auto configured = operator_names(design);
    const int total = ops * trials * parts;
    Matrix matrix(ops * trials, std::vector<double>(parts));
    std::vector<std::size_t> seen(total);
    while (reader.next()) {
        check_width(reader, width);
        const auto &label = reader.cells[columns[0]];
        const int op = static_cast<int>(
            std::find(configured.begin(), configured.begin() + ops, label) - configured.begin());
        if (op == ops)
            throw ConfigError(location(reader.row, columns[0]) +
                              "：Operator 与研究设计中的操作员名称不符，收到「" + excerpt(label) + "」");
        const int part = reader.index(columns[1], parts, "Part") - 1;
        const int trial = reader.index(columns[2], trials, "Trial") - 1;
        const int index = (trial * parts + part) * ops + op;
        if (columns[4] != width && reader.index(columns[4], total, "StdOrder") != index + 1)
            throw ConfigError(location(reader.row, columns[4]) + "：StdOrder 与测量记录不对应");
        if (seen[index])
            throw ConfigError(location(reader.row, columns[0]) +
                              "：重复的 Operator/Part/Trial 组合，首次出现于第 " +
                              std::to_string(seen[index]) + " 行。操作员「" + excerpt(label) +
                              "」，部件 " + std::to_string(part + 1) + "，轮次 " + std::to_string(trial + 1));
        seen[index] = reader.row;
        const auto value = reader.measurement(columns[3]);
        matrix[op * trials + trial][part] = value;
        if (sample && sample->size() < 5)
            sample->push_back({label, part + 1, trial + 1, value});
    }
    const auto missing = std::find(seen.begin(), seen.end(), std::size_t{0});
    if (missing != seen.end()) {
        const auto index = missing - seen.begin();
        throw ConfigError("长表缺少记录：Operator=" + configured[index % ops] +
                          "，Part=" + std::to_string(index / ops % parts + 1) +
                          "，Trial=" + std::to_string(index / ops / parts + 1));
    }
    return matrix;
}
struct FileDesign {
    std::vector<std::string> operators;
    int parts = 0, trials = 0;
};
FileDesign detect_long_design(CsvReader &reader, const Columns &columns) {
    FileDesign result;
    const auto width = reader.cells.size();
    std::array<int, 3> first_orders{};
    std::size_t records = 0;
    while (reader.next()) {
        check_width(reader, width);
        if (++records > 90)
            throw ConfigError(location(reader.row, columns[0]) + "：长表最多支持 90 次测量");
        const auto &label = reader.cells[columns[0]];
        if (label.empty())
            throw ConfigError(location(reader.row, columns[0]) + "：Operator 名称不能为空");
        const auto known = std::find(result.operators.begin(), result.operators.end(), label);
        if (known == result.operators.end()) {
            if (result.operators.size() == 3)
                throw ConfigError(location(reader.row, columns[0]) + "：长表最多支持 3 名操作员");
            if (columns[4] < width)
                first_orders[result.operators.size()] = reader.index(columns[4], 90, "StdOrder") - 1;
            result.operators.push_back(label);
        }
        result.parts = std::max(result.parts, reader.index(columns[1], 10, "Part"));
        result.trials = std::max(result.trials, reader.index(columns[2], 3, "Trial"));
    }
    if (result.operators.size() < 2 || result.parts < 5 || result.trials < 2)
        throw ConfigError("长表须包含 2～3 名操作员、5～10 个部件和每组 2～3 次重复测量");
    if (columns[4] < width) {
        // Once the operator count is known, the remainder of each zero-based StdOrder
        // identifies the operator slot. The matrix parser checks every record against it.
        const auto count = result.operators.size();
        std::vector<std::string> ordered(count);
        for (std::size_t i = 0; i < count; ++i) {
            auto &slot = ordered[first_orders[i] % count];
            if (!slot.empty())
                throw ConfigError("长表 StdOrder 将不同操作员分配到同一人员编号");
            slot = result.operators[i];
        }
        result.operators = std::move(ordered);
    }
    return result;
}
int numeric_wide_trials(std::size_t rows, const std::optional<int> &trials) {
    if (rows == 4) return 2;
    if (rows == 9) return 3;
    if (rows != 6)
        throw ConfigError("纯数值宽表须有 4、6 或 9 行，才能组成两人或三人的平衡研究");
    if (!trials)
        throw DesignChoice("6 行无标签宽表有两种研究设计。请指定 --replicates 3（2 人各测 3 次）"
                           "或 --replicates 2（3 人各测 2 次）。");
    if (*trials != 2 && *trials != 3)
        throw ConfigError("6 行纯数值宽表的重复测量次数须为 2 或 3");
    return *trials;
}
Columns mapped_columns(const ColumnMapping &mapping, std::size_t width) {
    Columns columns;
    columns.fill(width);
    for (std::size_t i = 0; i < mapping.size(); ++i) {
        if (i == 4 && !mapping[i]) break;
        if (mapping[i] < 1 || static_cast<std::size_t>(mapping[i]) > width)
            throw ConfigError(std::string(names[i]) + " 的映射列不在表头范围内");
        const auto index = static_cast<std::size_t>(mapping[i] - 1);
        if (std::find(columns.begin(), columns.end(), index) != columns.end())
            throw ConfigError("同一列不能用于多个字段，请检查 " + std::string(names[i]));
        columns[i] = index;
    }
    return columns;
}
Matrix parse_known_design(const std::string &text, const Json &design) {
    CsvReader reader(text);
    if (!reader.next())
        throw ConfigError("数据文件为空");
    if (is_long_header(reader))
        return long_table(reader, design, long_columns(reader));
    return wide(reader, &design);
}
} // namespace
Matrix parse_export_csv(const std::string &bytes, const Json &design) {
    const auto text = decode_csv(bytes);
    try {
        return parse_known_design(text, design);
    } catch (const ConfigError &) {
        // Some unmarked ANSI names are also valid UTF-8. Only a known design can
        // resolve this ambiguity by checking every operator and record.
        if (text != bytes)
            throw;
        const auto ansi = decode_ansi_csv(bytes);
        if (!ansi || *ansi == text)
            throw;
        try {
            return parse_known_design(*ansi, design);
        } catch (const ConfigError &) {
            // Neither interpretation matches. Report the original diagnostic.
        }
        throw;
    }
}
std::vector<std::string> header_cells(const std::string &text) {
    CsvReader reader(text);
    if (!reader.next()) throw ConfigError("数据文件为空");
    if (reader.cells.size() > 512) throw ConfigError("列映射最多支持 512 列");
    return reader.cells;
}

ImportedData parse_table(const std::string &text, const Json &raw, const ImportOptions &options,
                         const SheetData *cells) {
    CsvReader reader(text, cells);
    if (!reader.next())
        throw ConfigError("数据文件为空");
    // A named first column followed by part numbers is also a labeled wide table.
    if ((reader.cells.front() == "Operator" || reader.cells.front() == "操作员") &&
        reader.cells.size() > 1) {
        std::size_t col = 1;
        while (col < reader.cells.size() && reader.cells[col] == std::to_string(col))
            ++col;
        if (col == reader.cells.size())
            reader.cells.front().clear();
    }
    Json config = raw;
    auto &design = config.at("design");
    FileDesign file;
    Matrix matrix;
    const bool is_long = options.columns.has_value() || is_long_header(reader);
    const auto width = reader.cells.size();
    Columns columns{};
    if (is_long) {
        if (width > 512) throw ConfigError("列映射最多支持 512 列");
        columns = options.columns ? mapped_columns(*options.columns, width) : long_columns(reader);
        // 保留表头之后的读取位置，设计识别和矩阵填充共用已解析的列映射。
        auto scan = reader;
        file = detect_long_design(scan, columns);
    } else {
        matrix = wide(reader, nullptr, &file.operators);
        file.parts = static_cast<int>(matrix.front().size());
        if (file.operators.empty()) {
            file.trials = numeric_wide_trials(matrix.size(), options.replicates);
            const auto count = matrix.size() / file.trials;
            file.operators.assign(default_operator_names.begin(), default_operator_names.begin() + count);
        } else {
            if (file.operators.size() < 2 || file.operators.size() > 3)
                throw ConfigError("宽表须包含 2～3 名不同的操作员");
            file.trials = static_cast<int>(matrix.size() / file.operators.size());
            if (file.trials < 2 || file.trials > 3)
                throw ConfigError("宽表每名操作员须有 2～3 行重复测量");
        }
    }
    design["operators"] = file.operators.size();
    design["parts"] = file.parts;
    design["replicates"] = file.trials;
    file.operators.resize(3);
    design["operator_names"] = file.operators;
    config = normalize_config(std::move(config));
    std::vector<InputRow> sample;
    sample.reserve(5);
    if (is_long) {
        matrix = long_table(reader, config.at("design"), columns, &sample);
    } else {
        for (int part = 0; part < std::min(5, file.parts); ++part)
            sample.push_back({file.operators.front(), part + 1, 1, matrix.front()[part]});
    }
    Json info{{"kind", "imported"}, {"layout", is_long ? "long" : "wide"},
              {"design", config.at("design")}};
    if (is_long) {
        for (std::size_t i = 0; i < columns.size(); ++i)
            if (columns[i] != width) info["columns"][std::string(names[i])] = columns[i] + 1;
    }
    return {std::move(matrix), std::move(config), std::move(info), std::move(sample)};
}
} // namespace msa
