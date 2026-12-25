#pragma once
#include <cstddef>
#include <memory>
#include <map>
#include <utility>
#include <string>
#include <vector>

namespace msa {
inline constexpr std::size_t xlsx_read_limit = 16 * 1024 * 1024;
struct SheetData {
    struct Cell {
        unsigned style = 0;
        std::string type;
        bool formula = false, date = false;
    };
    std::string csv;
    std::map<std::pair<std::size_t, std::size_t>, Cell> cells;
    std::size_t formulas = 0;
    void check_measurement(std::size_t record, std::size_t column) const;
};

class XlsxWorkbook {
  public:
    explicit XlsxWorkbook(std::string bytes);
    ~XlsxWorkbook();
    const std::vector<std::string> &sheet_names() const;
    const std::vector<std::string> &sheet_states() const;
    std::size_t choose(const std::string &name) const;
    SheetData sheet(std::size_t index);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
std::string xlsx_from_csv(const std::string &canonicalCsv, int decimalPlaces);
std::string csv_from_xlsx(const std::string &bytes);
} // namespace msa
