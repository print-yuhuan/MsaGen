#pragma once
#include "core.hpp"

namespace msa::charts {
enum class Kind {
    VarianceComponents,
    MeasurementByPart,
    MeasurementByOperator,
    RangeChart,
    MeanChart,
    Interaction,
    Histogram
};
enum class LegendPosition { Top, Bottom };
enum class MarkerShape { BySeries, Circle, Square, Diamond, Triangle };
enum class Style { Default, Origin };
const char *default_primary_color(Style style);
struct Editor {
    std::string title, x_label, y_label, primary_color = default_primary_color(Style::Default);
    float line_width = 2, point_radius = 3;
    bool show_grid = true, show_legend = true, show_limits = true;
    std::optional<double> y_min, y_max;
    LegendPosition legend_position = LegendPosition::Top;
    MarkerShape marker_shape = MarkerShape::BySeries;
    // 0 为自动。目标刻度数仍受画布高度及整数频数约束。
    int y_tick_intervals = 0, histogram_bins = 0;
    Style style = Style::Default;
};
// 图例、数据系列和选项页色样共用同一色序，第一项为编辑器的当前主色。
std::vector<std::string> series_colors(const Editor &editor);
// 使用逻辑像素和不透明 RGB 颜色；所有绘制后端共享同一图形场景。
struct Primitive {
    enum class Type { Line, Rect, Circle, Text };
    enum class Align { Left, Center, Right };
    Type type = Type::Line;
    // Line: 两端点；Rect/Text: 左上角与宽高；Circle: 圆心与 x2 半径。
    float x = 0, y = 0, x2 = 0, y2 = 0;
    std::string color = "#20334B";
    float stroke_width = 1, font_size = 12;
    std::string text;
    Align align = Align::Left;
    bool dashed = false, emphasis = false;
};
// 检视范围与绘图使用相同的逻辑坐标。点的宽高为零，柱形使用实际可见范围。
struct Reading {
    float x, y, width, height;
    std::string title, value, color;
    // 按操作员和部件排列，不依赖裁剪后剩余图元的顺序。
    int subgroup = -1;
};
struct Scene {
    float width = 0, height = 0;
    std::vector<Primitive> items;
    std::vector<Reading> readings;
    std::string title, summary;
    std::size_t omitted = 0, cropped_bars = 0;
    std::optional<double> histogram_mean;
};
enum class LimitSide { Below, Within, Above };
struct ControlLimits {
    double lower, center, upper;
    LimitSide classify(double value) const {
        return value < lower ? LimitSide::Below : value > upper ? LimitSide::Above : LimitSide::Within;
    }
};
struct Subgroup {
    int operator_index, part_index;
    double average, range, mean_coordinate;
    LimitSide range_side, mean_side;
};
struct ControlSummary {
    // 均值图、明细表、界外判定都使用同一坐标。原始均值始终保留在 average。
    ControlLimits ranges, mean_axis;
    double mean_origin = 0;
    std::vector<Subgroup> groups;
    int range_count = 0, mean_count = 0;
};
ControlSummary control_summary(const Result &result);
struct InteractionLabels {
    std::string p, alpha;
};
InteractionLabels interaction_labels(const Json &model);
const std::vector<Kind> &all_kinds();
const char *label(Kind kind);
const char *description(Kind kind);
Editor default_editor(Kind kind, Style style = Style::Default);
// 编辑只改变图形表达，不修改测量数据、分析配置或统计结果。
Scene make_scene(const Result &result, Kind kind, const Editor &editor, float width, float height);
} // namespace msa::charts
