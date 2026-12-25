#pragma once
#include <array>
#include <vector>
#include <optional>
#include <string>
#include <string_view>

namespace msa {
enum class CsvCharset { Utf8, Utf16BE, Utf16LE, Ansi };
struct CsvEncoding {
    const char *key, *label;
    std::string_view bom;
    CsvCharset charset;
};
inline constexpr std::array<CsvEncoding, 5> csv_encodings{{
    {"ansi", "ANSI", "", CsvCharset::Ansi},
    {"utf-8", "UTF-8", "", CsvCharset::Utf8},
    {"utf-8-sig", "UTF-8 BOM", "\xef\xbb\xbf", CsvCharset::Utf8},
    {"utf-16-be-bom", "UTF-16 BE BOM", "\xfe\xff", CsvCharset::Utf16BE},
    {"utf-16-le-bom", "UTF-16 LE BOM", "\xff\xfe", CsvCharset::Utf16LE},
}};
inline constexpr int default_csv_encoding = 1; // UTF-8 without BOM

// CSV parsing and formatting use UTF-8 without a byte-order mark internally.
std::string encode_csv(const std::string &utf8, const std::string &encoding);
struct DecodedTable {
    std::string encoding, text;
};
std::vector<DecodedTable> decode_candidates(const std::string &bytes, const std::string &encoding);
std::string decode_csv(const std::string &bytes);
std::optional<std::string> decode_ansi_csv(std::string_view bytes);
} // namespace msa
