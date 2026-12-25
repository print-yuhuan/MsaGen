#pragma once
#include "core.hpp"
#include <charconv>
#include <cmath>

namespace msa::display {
inline std::string significant(double value, int digits = 7) {
    if (!std::isfinite(value)) return "—";
    char buffer[64]{};
    const auto r = std::to_chars(buffer, buffer + sizeof(buffer), value == 0 ? 0. : value,
                                 std::chars_format::general, digits);
    return r.ec == std::errc{} ? std::string(buffer, r.ptr) : "—";
}
inline std::string value(double v, int decimals) {
    if (!std::isfinite(v)) return "—";
    if ((v != 0 && std::abs(v) < std::pow(10., -decimals)) || std::abs(v) >= 1e9)
        return significant(v);
    return fixed(v == 0 ? 0. : v, decimals);
}
// Never round a target or a boundary to a different value to fit a column.
inline std::string boundary(double v, int places) {
    if (!std::isfinite(v)) return std::isinf(v) ? (v < 0 ? "−∞" : "∞") : "—";
    const auto short_label = fixed(v == 0 ? 0. : v, places);
    if (short_label.size() < 20 && parse_number(short_label) == v) return short_label;
    char s[48]{};
    const auto end = std::to_chars(s, s + sizeof(s), v, std::chars_format::general);
    return end.ec == std::errc{} ? std::string(s, end.ptr) : Json(v).dump();
}
inline std::string probability(const Json &p) {
    return p.is_number() ? value(100. * p.get<double>(), 6) + "%" : "—";
}
} // namespace msa::display
