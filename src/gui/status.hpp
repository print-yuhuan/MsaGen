// 顶栏优先显示正在执行的任务和当前页面的异常。
enum class HeaderStatusTone { Neutral, Working, Success, Warning, Error };

struct HeaderStatusPresentation {
    std::string label;
    HeaderStatusTone tone;
    const char *foreground;
    const char *background;
    bool active = false;
};

inline HeaderStatusPresentation headerStatusValue(std::string label, HeaderStatusTone tone,
                                                 bool active = false) {
    switch (tone) {
    case HeaderStatusTone::Working:
        return {std::move(label), tone, accentInk, blueWashActive, active};
    case HeaderStatusTone::Success:
        return {std::move(label), tone, green, greenWash, active};
    case HeaderStatusTone::Warning:
        return {std::move(label), tone, levelColor(Level::Warning), levelSurface(Level::Warning),
                active};
    case HeaderStatusTone::Error:
        return {std::move(label), tone, levelColor(Level::Error), levelSurface(Level::Error),
                active};
    default:
        return {std::move(label), HeaderStatusTone::Neutral, fieldInk, tableHeader, active};
    }
}

inline HeaderStatusPresentation headerStatusPresentation(const State &business = state,
                                                        const VisualState &charts = visual) {
    // 正在执行的任务优先于已有结果和上次错误，避免任务进行中显示为成功。
    if (business.status == Status::Cancelling)
        return headerStatusValue("正在取消", HeaderStatusTone::Warning, true);
    if (business.status == Status::Running)
        return headerStatusValue("正在生成", HeaderStatusTone::Working, true);
    if (dataWrite.busy())
        return headerStatusValue("数据导出中", HeaderStatusTone::Working, true);
    if (charts.busy())
        return headerStatusValue(charts.exportingReport ? "报告导出中" : "图表导出中",
                                 HeaderStatusTone::Working, true);

    // 图表错误及导入数据只描述当前图表页，离开后恢复数据生成状态。
    if (business.page == Page::Charts) {
        if (charts.workspace && studyFiles.busy())
            return headerStatusValue("正在处理文件", HeaderStatusTone::Working, true);
        if (charts.workspace == 3) {
            if (batch.busy()) return headerStatusValue("批量分析中", HeaderStatusTone::Working, true);
            if (!batch.error.empty() || !studyFiles.error.empty())
                return headerStatusValue("请检查批量任务", HeaderStatusTone::Warning);
            if (batch.report.is_object())
                return headerStatusValue(batch.report.at("cancelled") == true ? "批量已取消" :
                                         !batch.report.at("failures").empty() ? "部分文件失败" : "批量已完成",
                    batch.report.at("cancelled") == true || !batch.report.at("failures").empty() ?
                        HeaderStatusTone::Warning : HeaderStatusTone::Success);
            return headerStatusValue("批量待分析", HeaderStatusTone::Neutral);
        }
        if (charts.importedSelected && charts.readOnly)
            return headerStatusValue("只读研究记录", HeaderStatusTone::Neutral);
        if (charts.importedSelected && !charts.difference.empty() && !charts.keepSnapshot)
            return headerStatusValue("分析设置已变更", HeaderStatusTone::Warning);
        if (!charts.errorText.empty()) {
            if (charts.errorKind == "export")
                return headerStatusValue("图表导出失败", HeaderStatusTone::Error);
            if (charts.errorKind == "render")
                return headerStatusValue("图表渲染异常", HeaderStatusTone::Error);
            if (charts.errorKind == "import")
                return headerStatusValue("测量数据导入失败", HeaderStatusTone::Error);
            if (charts.errorKind == "reanalysis")
                return headerStatusValue("数据重算失败", HeaderStatusTone::Error);
            if (charts.errorKind == "report")
                return headerStatusValue("报告导出失败", HeaderStatusTone::Error);
            if (charts.errorKind == "edit")
                return headerStatusValue("图表设置待调整", HeaderStatusTone::Warning);
            if (charts.errorKind == "directory")
                return headerStatusValue("导出目录待检查", HeaderStatusTone::Warning);
            return headerStatusValue("图表操作异常", HeaderStatusTone::Error);
        }
        if (charts.importedSelected)
            return charts.imported
                       ? headerStatusValue("数据已载入", HeaderStatusTone::Success)
                       : headerStatusValue("待导入数据", HeaderStatusTone::Neutral);
    }

    if (business.page == Page::Options) {
        if (saveJob.busy())
            return headerStatusValue("正在保存配置", HeaderStatusTone::Working, true);
        if (!business.loadedConfig)
            return headerStatusValue("配置读取失败", HeaderStatusTone::Error);
        if (!business.saveError.empty())
            return headerStatusValue("配置保存失败", HeaderStatusTone::Error);
        return business.configDirty ? headerStatusValue("有未保存的更改", HeaderStatusTone::Warning)
                                    : headerStatusValue("配置已保存", HeaderStatusTone::Success);
    }
    const bool retained = business.retainedResult();
    if (!business.dataExportError.empty())
        return headerStatusValue("测量数据导出失败", HeaderStatusTone::Error);
    switch (business.status) {
    case Status::Infeasible:
        return headerStatusValue(retained ? "冲突 · 结果保留" : "约束冲突",
                                 HeaderStatusTone::Warning);
    case Status::SearchFailed:
        return headerStatusValue(retained ? "未找到 · 结果保留" : "未找到可行数据",
                                 HeaderStatusTone::Warning);
    case Status::Error:
        return headerStatusValue(retained ? "异常 · 结果保留" : "操作异常",
                                 HeaderStatusTone::Error);
    default:
        break;
    }
    // 通用文件/目录操作失败不一定改变任务枚举，但不能被有效结果覆盖为绿色。
    if (!business.message.empty())
        return headerStatusValue("操作异常", HeaderStatusTone::Error);
    if (business.status == Status::Cancelled)
        return headerStatusValue(retained ? "取消 · 结果保留" : "已取消生成",
                                 retained ? HeaderStatusTone::Warning : HeaderStatusTone::Neutral);
    if (business.validResult())
        return headerStatusValue("模拟数据已生成", HeaderStatusTone::Success);
    if (business.result)
        return headerStatusValue("待重新生成", HeaderStatusTone::Warning);
    return headerStatusValue("待生成数据", HeaderStatusTone::Neutral);
}

inline void headerStatusIndicator(Ui &u, float contentWidth) {
    auto status = headerStatusPresentation();
    // 窄窗口的底栏优先保留操作按钮。短反馈在顶栏显示，计时结束后恢复页面状态。
    if (contentWidth < 620 && !status.active && status.tone != HeaderStatusTone::Error &&
        state.visibleHint() && (state.page == Page::Data || state.page == Page::Options ||
                               (state.page == Page::Charts && !visual.workspace))) {
        const auto tone = state.footerLevel == Level::Error ? HeaderStatusTone::Error :
                          state.footerLevel == Level::Warning ? HeaderStatusTone::Warning :
                          state.page == Page::Options && state.configDirty ? HeaderStatusTone::Warning :
                          HeaderStatusTone::Success;
        status = headerStatusValue(state.footerMessage, tone);
    }
    constexpr float width = 176, height = 32, inset = 10, dotSize = 8, textGap = 7;
    constexpr float labelX = inset + dotSize + textGap;
    u.stack("header.status")
        .size(width, height)
        .content([&] {
            u.rect("header.status.bg")
                .size(width, height)
                .color(status.background)
                .radius(8)
                .transition(transition())
                .animate(eui::AnimProperty::Color)
                .build();
            u.rect("header.status.dot")
                .position(inset, (height - dotSize) / 2)
                .size(dotSize, dotSize)
                .pixelAligned()
                .radius(dotSize / 2)
                .color(status.foreground)
                .transition(transition())
                .animate(eui::AnimProperty::Color)
                .build();
            // 固定文字区域，不对字形位置、字号或透明度做补间。
            u.text("header.status.text")
                .position(labelX, 0)
                .size(width - labelX - inset, height)
                .text(labelThatFits(status.label, width - labelX - inset, 18))
                .accessibleName(status.label)
                .fontSize(18)
                .color(status.foreground)
                .verticalAlign(eui::VerticalAlign::Center)
                .clip()
                .build();
        })
        .build();
}
