#pragma once
#include "charts.hpp"
#include <ostream>

namespace msa::charts {
std::string xml_text(const std::string &value);
// 多图文件的文字裁剪路径各自独立。只有报告内的控制图链接到对应明细表。
void write_svg_items(std::ostream &out, const Scene &scene, const std::string &prefix,
                     bool link_subgroups = false);
} // namespace msa::charts
