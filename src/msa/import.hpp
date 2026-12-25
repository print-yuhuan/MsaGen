#pragma once
#include "core.hpp"
#include "xlsx.hpp"
#include <string_view>

namespace msa {
// Physical column numbers start at 1. A zero fifth entry means no StdOrder.
using ColumnMapping = std::array<int, 5>;
struct ImportOptions {
    std::optional<int> replicates;
    std::string sheet, encoding = "auto";
    std::optional<ColumnMapping> columns;
};
struct EncodingChoice : ConfigError {
    using ConfigError::ConfigError;
};
struct DesignChoice : ConfigError {
    using ConfigError::ConfigError;
};
struct InputRow {
    std::string name;
    int part, trial;
    double measurement;
};
struct ImportedData {
    Matrix matrix;
    Json config, source;
    std::vector<InputRow> sample;
    Result analyze() &&;
};
ColumnMapping parse_mapping(std::string_view spec);
std::vector<std::string> header_cells(const std::string &text);
ImportedData parse_table(const std::string &utf8, const Json &config, const ImportOptions &options,
                         const SheetData *cells);

// One read per file. A pending dialog retains the bytes even if the disk file is changed.
class InputDocument {
  public:
    explicit InputDocument(const std::filesystem::path &path);
    const XlsxWorkbook *workbook() const { return book.get(); }
    std::vector<std::string> headers(const ImportOptions &options);
    ImportedData parse(const Json &config, const ImportOptions &options);
  private:
    std::string name, bytes, digest;
    std::unique_ptr<XlsxWorkbook> book;
    std::optional<std::size_t> selected;
    SheetData table;
    void select(const std::string &sheet);
};
ImportedData read_study_data(const std::filesystem::path &path, const Json &config,
                             const ImportOptions &options = {});
} // namespace msa
