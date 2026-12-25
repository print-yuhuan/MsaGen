#pragma once
// The overlay keeps labels and five formatted rows while its exit animation finishes.
struct ImportReview {
    ImportStep step = ImportStep::Preview;
    std::string info, note, diagnostic;
    std::vector<std::string> headers;
    std::vector<std::array<std::string, 4>> rows;
    msa::ColumnMapping map{};
    int field = -1, first = 0;
    bool changeSheet = false, csv = false, six = false, canMap = false;
    void fill(const PendingStudyImport &p) {
        step = p.step;
        map = p.mapping;
        field = p.field;
        first = p.first;
        diagnostic = p.diagnostic;
        changeSheet = p.sheetNames.size() > 1;
        csv = p.sheetNames.empty();
        canMap = bool(p.document);
        six = p.options.replicates.has_value();
        headers = p.headers;
        if (step != ImportStep::Preview || !p.candidate) return;
        const auto &d = p.candidate->config.at("design"), &s = p.candidate->source;
        info = d.at("operators").dump() + " 名操作员  ×  " + d.at("parts").dump() +
            " 个部件  ×  " + d.at("replicates").dump() + " 轮    ·    " +
            (s.at("layout") == "long" ? "长表" : "宽表");
        if (csv)
            info += "  /  " + s.at("encoding").get<std::string>();
        else {
            info += "  /  " + p.sheetNames.at(p.sheetIndex);
            if (s.at("cached_formulas").get<int>() > 0)
                note = "工作表包含 " + s.at("cached_formulas").dump() +
                       " 个公式。仅读取缓存值，请确认源表已重算并保存。";
        }
        for (const auto &r : p.sample)
            rows.push_back({r.name, std::to_string(r.part), std::to_string(r.trial),
                            Json(r.measurement).dump()});
    }
};
constexpr std::array<const char *, 5> mappingLabels{"操作员", "部件", "轮次", "测量值", "标准序号（可选）"};
void mappingField(int i) {
    auto &p = *pendingImport;
    p.field = i;
    p.first = i < 0 ? 0 : (std::max(1, p.mapping.at(i)) - 1) / 6 * 6;
    importStep(ImportStep::Mapping);
}
void reviewImport(Ui &u, const eui::Screen &screen, OverlayFade &fade, ImportReview &data,
                  const std::string &file, unsigned generation, float &offset, bool &focus) {
    const bool open = pendingImport.has_value();
    const bool preview = data.step == ImportStep::Preview, mapping = data.step == ImportStep::Mapping;
    const bool encoding = data.step == ImportStep::Encoding, reading = data.step == ImportStep::Reading;
    const bool picking = mapping && data.field >= 0;
    const std::string title = reading ? "正在读取测量数据" : preview ? "核对导入数据" : picking ? "选择列 · " + std::string(mappingLabels[data.field])
                          : mapping ? "映射长表字段" : encoding ? "确认 CSV 编码" : "暂时无法导入";
    const auto act = [generation](auto fn) {
        return [generation, fn] {
            if (pendingImport && pendingImport->generation == generation) fn();
        };
    };
    const float w = std::min(658.f, screen.width - 24), inset = w < 480 ? 14.f : 22.f;
    const float h = std::min(screen.height - 24, picking ? 562.f : mapping ? 504.f :
                             preview ? (data.note.empty() ? 462.f : 518.f) : reading ? 248.f : 368.f);
    const float body = w - inset * 2;
    u.rect("import.panel.backdrop").size(screen.width, screen.height).color("#0C1E3B62")
        .zIndex(1010).preserveFocusOnPress().blockPointer(open).build();
    if (!open)
        u.rect("import.panel.exit").position((screen.width - w) / 2, (screen.height - h) / 2)
            .size(w, h).color("#00000000").zIndex(1010).preserveFocusOnPress().blockPointer().build();
    u.stack("import.panel.dialog").position((screen.width - w) / 2, (screen.height - h) / 2)
        .accessible(core::AccessibleRole::Dialog, title).size(w, h).zIndex(1011).content([&] {
            u.rect("import.panel.surface").size(w, h).radius(16).border(1, line)
                .color(surface).shadow(32, 0, 9, "#0C1E3B38").build();
            importPanelText(u, "import.panel.title", title, inset, 15, body, 34, 25, ink);
            importPanelText(u, "import.panel.file", labelThatFits(file, body, 17), inset, 52, body, 24, 17, muted);
            const auto sid = "import.panel.review." + std::to_string(generation);
            components::scrollView(u, sid).position(inset, 87).size(body, h - 160)
                .theme(tokens()).scrollbarWidth(6).scrollbarGap(6).reserveScrollbar(true)
                .transition(transition()).offset(offset).step(42)
                .onChange([&offset](float v) { offset = v; })
                .content([&](Ui &v, float c, float) {
                    v.column(sid + ".body").width(c).gap(8).content([&] {
                        if (preview) {
                            paragraph(v, sid + ".info", data.info, c, accentInk, 18);
                            if (!data.note.empty())
                                paragraph(v, sid + ".warnings", data.note, c, levelColor(Level::Warning), 17);
                            auto row = [&](int i, const std::array<std::string, 4> &values) {
                                const auto id = sid + ".row." + std::to_string(i);
                                v.stack(id).size(c, 30).content([&] {
                                    v.rect(id + ".bg").size(c, 30).color(!i ? tableHeader :
                                        i % 2 == 0 ? tableStripe : surface).radius(4).build();
                                    float x = 8;
                                    for (int k = 0; k < 4; ++k) {
                                        const auto width = (c - 16) * (k == 0 ? .31f : k == 3 ? .37f : .16f);
                                        importPanelText(v, id + "." + std::to_string(k),
                                            labelThatFits(values[k], width - 6, 17), x, 0, width - 6, 30,
                                            17, !i ? muted : ink);
                                        x += width;
                                    }
                                }).build();
                            };
                            row(0, {"操作员", "部件", "轮次", "测量值 · 前 5 条"});
                            int i = 0;
                            for (const auto &r : data.rows) row(++i, r);
                        } else if (picking) {
                            const int count = int(data.headers.size());
                            const auto choose = [](int col) {
                                auto &p = *pendingImport;
                                p.mapping.at(p.field) = col;
                                mappingField(-1);
                            };
                            if (data.field == 4)
                                button(v, sid + ".none", "不使用标准序号", c, act([choose]{ choose(0); }));
                            for (int i = data.first; i < std::min(count, data.first + 6); ++i) {
                                const auto name = std::to_string(i + 1) + "   ·   " +
                                    (data.headers[i].empty() ? "（空列名）" : data.headers[i]);
                                button(v, sid + ".col." + std::to_string(i), labelThatFits(name, c - 28, controlFont),
                                       c, act([choose, i] { choose(i + 1); }), data.map[data.field] == i + 1);
                            }
                            if (count > 6)
                                v.row(sid + ".more").gap(8).content([&] {
                                    const auto page = [](int delta) {
                                        pendingImport->first += delta;
                                        importStep(ImportStep::Mapping);
                                    };
                                    button(v, sid + ".prev", "上一组", 98, act([page]{ page(-6); }), false, !data.first);
                                    button(v, sid + ".next", "下一组", 98, act([page]{ page(6); }), false, data.first + 6 >= count);
                                }).build();
                        } else if (mapping) {
                            paragraph(v, sid + ".hint", "首行作为表头。每个字段选择一列，不补齐缺失记录。", c, muted, 17);
                            for (int i = 0; i < 5; ++i) {
                                const auto id = "import.panel.mapping." + std::to_string(i);
                                v.row(id + ".row").width(c).gap(8).alignItems(eui::Align::CENTER).content([&] {
                                    const float lw = c < 375 ? 98.f : 152.f, bw = c - lw - 8;
                                    text(v, id + ".name", i == 4 && lw < 120 ? "标准序号" : mappingLabels[i], lw, 40, 13, fieldInk);
                                    const int col = data.map[i];
                                    const std::string name = col ? std::to_string(col) + "  ·  " + data.headers.at(col - 1)
                                                                : i == 4 ? "不使用" : "选择列";
                                    button(v, id, labelThatFits(name, bw - 22, controlFont), bw, act([i]{ mappingField(i); }));
                                }).build();
                            }
                        } else if (reading) {
                            paragraph(v, sid + ".pending", "正在核对文件、研究设计和读数。取消将保留当前研究。", c, muted, 17);
                        } else {
                            paragraph(v, sid + ".diag", data.diagnostic, c, encoding ? ink : levelColor(Level::Error), 18);
                            if (!encoding) {
                                paragraph(v, sid + ".safe", data.canMap ?
                                    "当前研究和图表编辑均已保留。非标准长表可手动指定字段。" :
                                    "当前研究和图表编辑均已保留。请核对文件内容及访问权限。", c, muted, 17);
                                button(v, "import.panel.copy", "复制完整错误", 148, act([] {
                                    const auto &p = *pendingImport;
                                    platform::clipboard(platform::wide(p.path.filename().u8string() + " · " + p.diagnostic));
                                }));
                            }
                        }
                    }).build();
                }).build();
            const float btn = body >= 475 ? 104.f : (body - 24) / 4;
            u.rect("import.panel.divider").position(0, h - 64).size(w, 1).color(line).build();
            u.row("import.panel.actions").position(inset, h - 52).size(body, 40)
                .justifyContent(eui::Align::END).gap(8).content([&] {
                    if ((preview || data.step == ImportStep::Error) && (data.changeSheet || data.six))
                        button(u, "import.panel.back", data.six ? "改设计" : "换表", btn, act([six = data.six] {
                            if (six) importStep(ImportStep::Design);
                            else backStudyImport();
                        }));
                    if (preview)
                        button(u, "import.panel.remap", "映射列", btn, act(mapStudyColumns));
                    if (mapping)
                        button(u, "import.panel.back", "返回", btn, act([picking] {
                            if (picking) mappingField(-1);
                            else advanceStudyImport();
                        }));
                    button(u, "import.panel.cancel", "取消", btn, act(cancelStudyImport));
                    if (encoding) {
                        button(u, "import.panel.ansi", "ANSI", btn, act([] { selectImportEncoding("ansi"); }));
                        button(u, "import.panel.utf8", "UTF-8", btn, act([] { selectImportEncoding("utf-8"); }));
                    } else if (data.step == ImportStep::Error && data.canMap)
                        button(u, "import.panel.remap", "映射列", btn, act(mapStudyColumns), true);
                    else if (!picking && !reading && data.step != ImportStep::Error)
                        button(u, "import.panel.confirm", preview ? "导入" : "预览", btn,
                               act(confirmStudyImport), true, mapping && std::find(data.map.begin(), data.map.begin()+4, 0)
                                                                            != data.map.begin()+4);
                }).build();
        }).build();
    fade.apply(*u.find("import.panel.backdrop"), open, false);
    fade.apply(*u.find("import.panel.dialog"), open);
    if (open && focus) {
        u.requestFocus(preview ? "import.panel.confirm.bg" : mapping && !picking ?
                       "import.panel.mapping.0.bg" : "import.panel.cancel.bg");
        focus = false;
    }
}
