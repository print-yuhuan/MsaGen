#pragma once
#include "msa/charts.hpp"
#include <filesystem>
#include <memory>

namespace platform {
// Keep the graphics runtime alive between raster exports. Worker-owned
// bitmaps and font faces are never shared between render requests.
struct ChartGraphics;
std::shared_ptr<const ChartGraphics> start_chart_graphics();

enum class ChartFormat { Png, Jpeg, Pdf, Svg };
struct ChartExportOptions {
    ChartFormat format = ChartFormat::Png;
    int columns = 2;
    // 每幅图的输出宽度；按 Scene 的长宽比计算高度，不拉伸图形。
    int panel_width = 1600;
    int dpi = 192;
    int jpeg_quality = 95;
    std::shared_ptr<const ChartGraphics> graphics;
};
const char *chart_extension(ChartFormat format);
// 多幅图按输入顺序组合为一个文件。SVG 保留矢量图元，PDF 使用高分辨率图像。
// 未指定扩展名时自动补齐，已有扩展名必须与格式匹配。默认原子写入且不覆盖。
std::filesystem::path export_charts(const std::vector<msa::charts::Scene> &scenes,
                                    const std::filesystem::path &path,
                                    const ChartExportOptions &options = {},
                                    msa::ExistingFile policy = msa::ExistingFile::Preserve);
} // namespace platform
