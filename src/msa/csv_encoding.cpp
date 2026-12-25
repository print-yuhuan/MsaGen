#include "csv_encoding.hpp"
#include "core.hpp"
#include <algorithm>
#include <climits>
#include <cstring>
#include <string_view>
#include <utility>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <iconv.h>
#endif

namespace msa {
namespace {
using Encoding = CsvCharset;

#ifdef _WIN32
UINT ansi_page() {
    // The app manifest sets the process ACP to UTF-8. Ask for the system locale's ANSI page.
    DWORD page = 0;
    if (!GetLocaleInfoEx(LOCALE_NAME_SYSTEM_DEFAULT,
                         LOCALE_IDEFAULTANSICODEPAGE | LOCALE_RETURN_NUMBER,
                         reinterpret_cast<LPWSTR>(&page), sizeof(page) / sizeof(wchar_t)) ||
        !page)
        return GetACP();
    return page;
}
void swap_bytes(std::wstring &text) {
    for (auto &c : text)
        c = static_cast<wchar_t>((c << 8) | (c >> 8));
}
std::optional<std::string> convert(std::string_view input, Encoding from, Encoding to) {
    if (input.empty())
        return std::string{};
    if (input.size() > INT_MAX)
        throw ConfigError("CSV 文本过长");
    std::wstring wide;
    if (from == Encoding::Utf16BE || from == Encoding::Utf16LE) {
        if (input.size() % 2)
            return std::nullopt;
        wide.resize(input.size() / 2);
        std::memcpy(wide.data(), input.data(), input.size());
        if (from == Encoding::Utf16BE)
            swap_bytes(wide);
    } else {
        const UINT page = from == Encoding::Ansi ? ansi_page() : CP_UTF8;
        const auto size = static_cast<int>(input.size());
        const int count =
            MultiByteToWideChar(page, MB_ERR_INVALID_CHARS, input.data(), size, nullptr, 0);
        if (!count)
            return std::nullopt;
        if (from == to)
            return std::string(input);
        wide.resize(count);
        if (MultiByteToWideChar(page, MB_ERR_INVALID_CHARS, input.data(), size, wide.data(),
                                count) != count)
            return std::nullopt;
    }
    if (to == Encoding::Utf16BE || to == Encoding::Utf16LE) {
        if (to == Encoding::Utf16BE)
            swap_bytes(wide);
        return std::string(reinterpret_cast<const char *>(wide.data()), wide.size() * 2);
    }
    const UINT page = to == Encoding::Ansi ? ansi_page() : CP_UTF8;
    const DWORD flags = page == CP_UTF8 ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS;
    BOOL replaced = FALSE;
    auto used_default = page == CP_UTF8 ? nullptr : &replaced;
    const auto size = static_cast<int>(wide.size());
    const int count =
        WideCharToMultiByte(page, flags, wide.data(), size, nullptr, 0, nullptr, used_default);
    if (!count || replaced)
        return std::nullopt;
    std::string out(count, '\0');
    if (WideCharToMultiByte(page, flags, wide.data(), size, out.data(), count, nullptr,
                            used_default) != count ||
        replaced)
        return std::nullopt;
    return out;
}
#else
const char *charset(Encoding encoding) {
    switch (encoding) {
    case Encoding::Utf16LE:
        return "UTF-16LE";
    case Encoding::Utf16BE:
        return "UTF-16BE";
    case Encoding::Ansi:
        return "GB18030";
    default:
        return "UTF-8";
    }
}
std::optional<std::string> convert(std::string_view input, Encoding from, Encoding to) {
    if (input.empty())
        return std::string{};
    // A UTF-16 destination enforces the Unicode range even on permissive UTF-8 iconv builds.
    std::string out(input.size() * 4, '\0');
    auto codec = iconv_open(charset(from == to ? Encoding::Utf16LE : to), charset(from));
    if (codec == (iconv_t)-1)
        throw ConfigError("系统缺少所需的 CSV 编码转换器");
    char *src = const_cast<char *>(input.data()), *dst = out.data();
    std::size_t remaining = input.size(), available = out.size();
    const auto status = iconv(codec, &src, &remaining, &dst, &available);
    iconv_close(codec);
    if (status != 0 || remaining != 0)
        return std::nullopt;
    if (from == to)
        return std::string(input);
    out.resize(out.size() - available);
    return out;
}
#endif
} // namespace

std::string encode_csv(const std::string &utf8, const std::string &encoding) {
    for (const auto &item : csv_encodings) {
        if (item.key != encoding)
            continue;
        auto bytes = convert(utf8, Encoding::Utf8, item.charset);
        if (!bytes) {
            if (item.charset == Encoding::Ansi)
                throw ConfigError("ANSI 无法表示部分字符，请改用 UTF-8 或 UTF-16 导出");
            throw ConfigError("CSV 内容含无效的 UTF-8 字符");
        }
        return std::string(item.bom) + std::move(*bytes);
    }
    throw ConfigError("不支持的 CSV 编码");
}

std::optional<std::string> decode_ansi_csv(std::string_view bytes) {
    return convert(bytes, Encoding::Ansi, Encoding::Utf8);
}

std::vector<DecodedTable> decode_candidates(const std::string &bytes, const std::string &encoding) {
    std::vector<DecodedTable> out;
    auto add = [&](const char *key, Encoding charset, std::string_view data) {
        auto text = convert(data, charset, Encoding::Utf8);
        if (!text || text->find('\0') != text->npos || (!out.empty() && *text == out.front().text))
            return;
        out.push_back({key, std::move(*text)});
    };
    const std::string_view input(bytes);
    for (const auto &item : csv_encodings) {
        if (item.bom.empty() || input.substr(0, item.bom.size()) != item.bom) continue;
        if (encoding != "auto" && encoding != item.key &&
            !(encoding == "utf-8" && item.charset == Encoding::Utf8))
            throw ConfigError("指定的输入编码与文件 BOM 不一致，请用 auto 或核对文件。");
        add(item.key, item.charset, input.substr(item.bom.size()));
        if (out.empty()) throw ConfigError("CSV 数据与 BOM 声明的编码不一致");
        return out;
    }
    if (encoding == "auto" || encoding == "utf-8") add("utf-8", Encoding::Utf8, input);
    if (encoding == "ansi" || (encoding == "auto" && (out.empty() ||
            std::any_of(bytes.begin(), bytes.end(), [](unsigned char c) { return c >= 128; }))))
        add("ansi", Encoding::Ansi, input);
    if (out.empty())
        throw ConfigError("CSV 编码无效或内容损坏，请指定 --input-encoding 或另存为 UTF-8 BOM。");
    return out;
}
std::string decode_csv(const std::string &bytes) {
    auto candidates = decode_candidates(bytes, "auto");
    return std::move(candidates.front().text);
}
} // namespace msa
