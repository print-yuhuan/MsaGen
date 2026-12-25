#pragma once
#include "core.hpp"
#include <string_view>

namespace msa {
struct SheetData;
class CsvReader {
  public:
    explicit CsvReader(std::string_view utf8, const SheetData *sheet = nullptr) : text(utf8), source(sheet) {}
    bool next();
    double measurement(std::size_t column) const;
    int index(std::size_t column, int maximum, const std::string &name) const;
    std::size_t row = 1;
    std::vector<std::string> cells;
  private:
    std::string_view text;
    const SheetData *source;
    std::size_t offset = 0, line = 1, record = 0;
};
std::string csv_cell(const std::string &s);
// Both writers use normalized settings and the same BOM-free UTF-8 table.
std::string format_csv(const Result &result, const Json &output);
Matrix parse_export_csv(const std::string &bytes, const Json &design);
} // namespace msa
