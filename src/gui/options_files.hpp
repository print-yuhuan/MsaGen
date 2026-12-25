#pragma once
void exportSettings(Ui &u, float w) {
    section(u, "output", "数据布局", w, [&](float c) {
        const bool wideFormat = state.draft.csvFormat == 0;
        optionField(u, "csvformat.field", "csvformat.label", "导出布局", c, [&] {
            combo(u, "csvformat", {"宽表", "长表"},
                  state.draft.csvFormat, c, [](int i) {
                      if (state.busy() || state.draft.csvFormat == i)
                          return;
                      state.draft.csvFormat = i;
                      state.outputChanged();
                  });
        });
        paragraph(u, "outputformat",
                  wideFormat
                      ? "宽表按部件分列。每行包含一位操作员在同一轮测得的全部数值。"
                      : "长表每行记录一次测量，按实际运行顺序排列。五种软件共用此布局。",
                  c, muted, labelFont);
        const std::string columns = std::string(state.draft.storeStandardOrder ? "StdOrder  ·  " : "") +
                                    "Operator  ·  Part  ·  Trial  ·  Measurement";
        paragraph(u, "output.columnNames",
                  wideFormat ? "操作员  ·  部件 1  ·  …  ·  部件 " + state.draft.parts : columns,
                  c, ink, labelFont);
        if (wideFormat) return;
        u.rect("output.divider").size(c, 1).color(line).build();
        runOrderChoice(u, "runorder.standard", "保留标准运行序号（StdOrder）",
                       state.draft.storeStandardOrder, false, wideFormat, c, [](bool checked) {
                           if (state.busy() || state.draft.csvFormat == 0 ||
                               state.draft.storeStandardOrder == checked)
                               return;
                           state.draft.storeStandardOrder = checked;
                           state.outputChanged();
                       });
        paragraph(u, "runorder.standard.note",
                  wideFormat ? "选择长表后可添加 StdOrder。"
                             : "StdOrder 记录随机化前的序号，Trial 记录实际重复测量轮次。",
                  c, muted, labelFont);
    });
}
void fileSettings(Ui &u, float w, bool visuals) {
    static const auto encodingNames = [] {
        std::vector<std::string> names;
        for (const auto &encoding : msa::csv_encodings)
            names.emplace_back(encoding.label);
        return names;
    }();
    const auto silent = [&](const char *id, const char *label, bool Draft::*member, float width) {
        toggle(u, id, label, state.draft.*member, width, [member](bool enabled) {
            if (state.busy() || state.draft.*member == enabled) return;
            state.draft.*member = enabled;
            state.outputChanged();
        });
    };
    const auto when = std::chrono::system_clock::now();
    Json parameters;
    auto fields = [&](float c, msa::FilenameKind kind, const char *dir, const char *dirLabel, std::string Draft::*path,
                      const char *nameId, const char *label, std::string &value, const char *hint,
                      const std::string &extension) {
        const auto directory = [&](const std::string &id, const std::string &label,
                                   std::string Draft::*member, float width) {
            u.column(id + ".field")
                .width(width)
                .gap(labelGap)
                .content([&] {
                    fieldLabel(u, id + ".label", label, width);
                    u.row(id + ".row")
                        .width(width)
                        .gap(12)
                        .content([&] {
                            input(u, id, state.draft.*member, width - 108, "留空使用系统桌面",
                                  true, label);
                            const auto browse = [member] {
                                if (state.optionsTab != fileOptionsTab)
                                    return;
                                safe([member] {
                                    const auto initial = msa::resolve_output_directory(
                                        native_ui::trim(state.draft.*member));
                                    if (const auto p = platform::chooseDirectory(initial)) {
                                        if (state.draft.*member == p->u8string())
                                            return;
                                        state.draft.*member = p->u8string();
                                        state.outputChanged();
                                    }
                                });
                            };
                            button(u, id + ".browse", "选择目录", 96,
                                   fileCommand(u, browse, id + ".browse.command"), false,
                                   state.busy());
                        })
                        .build();
                })
                .build();
        };
        const auto output = [&](const std::string &directoryId, const char *directoryLabel,
                                std::string Draft::*directoryMember, const char *nameId,
                                const char *nameLabel, std::string &name, const char *hint) {
            if (c >= 760) {
                u.row(directoryId + ".filename.row")
                    .width(c)
                    .gap(12)
                    .content([&] {
                        directory(directoryId, directoryLabel, directoryMember, (c - 12) * .6f);
                        field(u, nameId, nameLabel, name, (c - 12) * .4f, hint, true);
                    })
                    .build();
            } else {
                directory(directoryId, directoryLabel, directoryMember, c);
                field(u, nameId, nameLabel, name, c, hint, true);
            }
        };
        output(dir, dirLabel, path, nameId, label, value, hint);
        const auto *study = state.displayedResult() ? &*state.result : nullptr;
        try {
            if (parameters.is_null() && value.find('[') != value.npos)
                parameters = native_ui::filename_options(state.draft);
            const auto example = msa::render_basename(value, kind, parameters,
                study, msa::StudySource::Generated, when, extension);
            const std::string shown = example.empty() ? "导入时浏览文件" : "名称预览    " + example + extension;
            paragraph(u, std::string(nameId) + ".preview", shown, c, muted, 16.5f);
        } catch (const std::exception &e) {
            paragraph(u, std::string(nameId) + ".preview", e.what(), c, levelColor(Level::Warning), 16.5f);
        }
    };
    if (visuals) {
        section(u, "output.charts", "图表导出", w, [&](float c) {
            constexpr const char *extensions[]{".png", ".jpg", ".pdf", ".svg"};
            fields(c, msa::FilenameKind::Chart, "chart.directory", "保存目录", &Draft::chartDirectory, "chart.filename",
                   "图表名称", state.draft.chartFilename, msa::default_chart_basename,
                   extensions[state.draft.charts.format]);
            u.row("chart.file.links").width(c).gap(12).content([&] {
                silent("silent.charts", "静默导出图表", &Draft::silentCharts, c - 166);
                button(u, "files.chart.settings", "格式与排版", 154, [] {
                    state.optionsTab = chartOptionsTab;
                    state.configOffset = 0;
                });
            }).build();
            paragraph(u, "chart.files.note", "静默导出会为同名文件追加序号。", c, muted, labelFont);
        });
        section(u, "output.reports", "方法对比报告", w, [&](float c) {
            fields(c, msa::FilenameKind::ComparisonReport, "report.directory", "保存目录", &Draft::reportDirectory, "report.filename",
                   "报告名称", state.draft.reportFilename, msa::default_report_basename,
                   state.draft.reportFormat ? ".html" : ".pdf");
            const auto width = (c - 12) / 2;
            u.row("files.report.choice").gap(12).alignItems(eui::Align::END).content([&] {
                optionField(u, "report.format.field", "report.format.label", "报告格式", width, [&] {
                    segments(u, "report.format", {"PDF", "HTML"}, state.draft.reportFormat, width, [](int i) {
                        if (state.busy() || state.draft.reportFormat == i) return;
                        state.draft.reportFormat = i;
                        state.outputChanged();
                    });
                });
                silent("silent.report", "静默导出报告", &Draft::silentReport, width);
            }).build();
            paragraph(u, "files.report.note", "报告使用标准坐标。静默保存遇到同名文件时会追加序号。", c, muted, labelFont);
        });
        return;
    }
    section(u, "input.files", "测量数据导入", w, [&](float c) {
        paragraph(u, "files.desktop", "目录留空时使用系统桌面。相对目录从桌面开始，名称无需填写扩展名。", c, muted, labelFont);
        fields(c, msa::FilenameKind::Import, "import.directory", "默认打开目录", &Draft::importDirectory, "import.filename",
               "导入名称", state.draft.importFilename, "留空直接浏览文件", "");
        u.row("files.naming")
            .width(c)
            .gap(12)
            .alignItems(eui::Align::CENTER)
            .content([&] {
                paragraph(u, "files.extensions",
                          "名称可使用变量，例如「测量_[YYYY]」会自动带上年份。", c - 140,
                          muted, labelFont);
                button(u, "files.variables", "名称变量", 128, [] {
                    state.helpTopic = 3;
                    state.helpOffset = 0;
                    state.navigate(Page::Help);
                });
            })
            .build();
    });
    section(u, "output.files", "测量数据导出", w, [&](float c) {
        fields(c, msa::FilenameKind::Data, "directory", "保存目录", &Draft::directory, "filename",
               "数据名称", state.draft.filename, msa::default_data_basename,
               state.draft.dataFileType == 0 ? ".csv" : ".xlsx");
        const float fieldWidth = (c - 12) / 2;
        const auto formatField = [&](const std::string &id, const char *label,
                                     const std::vector<std::string> &formats, int Draft::*setting) {
            optionField(u, id + ".field", id + ".label", label, fieldWidth, [&] {
                segments(u, id, formats, state.draft.*setting, fieldWidth, [setting](int i) {
                    if (state.busy() || state.draft.*setting == i)
                        return;
                    state.draft.*setting = i;
                    state.outputChanged();
                });
            });
        };
        const auto encodingField = [&] {
            optionField(u, "data.encoding.field", "data.encoding.label", "文件导出编码", fieldWidth,
                        [&] {
                combo(u, "data.encoding", encodingNames, state.draft.csvEncoding, fieldWidth,
                      [](int i) {
                          if (state.busy() || state.draft.csvEncoding == i)
                              return;
                          state.draft.csvEncoding = i;
                          state.outputChanged();
                      });
            });
        };
        u.row("export.formats").gap(12).content([&] {
            formatField("data.filetype", "文件类型", {"CSV", "XLSX"}, &Draft::dataFileType);
            if (state.draft.dataFileType == 0) encodingField();
            else paragraph(u, "data.encoding.note", "XLSX 无需设置字符编码。CSV 的选择会保留。", fieldWidth, muted, labelFont);
        }).build();
        silent("silent.csv", "静默保存到设定目录", &Draft::silentCsv, std::min(c, 340.f));
        const auto collision = [&](float width) {
            u.column("output.collision.field")
                .width(width)
                .gap(labelGap)
                .content([&] {
                    fieldLabel(u, "collision.label", "测量数据同名文件处理", width);
                    segments(u, "collision", {"追加序号", "覆盖文件"}, state.draft.existingFile,
                             width, [](int i) {
                                 if (state.busy() || state.draft.existingFile == i)
                                     return;
                                 state.draft.existingFile = i;
                                 state.outputChanged();
                             });
                })
                .build();
        };
        const auto note = [&](float width) {
            paragraph(u, "silentoutput",
                      !state.draft.silentCsv
                          ? "另存为会预填目录和文件名。所选文件已存在时由保存窗口确认覆盖。"
                      : state.draft.existingFile == 0
                          ? "静默导出测量数据时，同名文件追加序号。"
                          : "静默导出测量数据时，同名文件将被替换。",
                      width, state.draft.silentCsv && state.draft.existingFile != 0
                                 ? levelColor(Level::Warning) : muted, labelFont);
        };
        if (c >= 760) {
            u.row("output.files.policy")
                .width(c)
                .gap(12)
                .alignItems(eui::Align::CENTER)
                .content([&] {
                    collision((c - 12) * .6f);
                    note((c - 12) * .4f);
                })
                .build();
        } else {
            collision(c);
            note(c);
        }
    });
}
void runOrderSettings(Ui &u, float w) {
    section(u, "runorder", "运行顺序", w, [&](float c) {
        const bool disabled = state.draft.csvFormat == 0;
        const std::array<std::string, 3> names{"标准顺序", "全部随机化", "操作员内随机化"};
        const std::array<float, 3> widths{c * .27f, c * .31f, c - 16 - c * .58f};
        u.row("runorder.modes")
            .width(c)
            .gap(8)
            .content([&] {
                for (int i = 0; i < 3; ++i)
                    runOrderChoice(u, "runorder.mode." + std::to_string(i), names[i],
                                   state.draft.runMode == i, true, disabled, widths[i],
                                   [i](bool selected) {
                                       if (!selected || state.busy() || state.draft.csvFormat == 0 ||
                                           state.draft.runMode == i)
                                           return;
                                       state.draft.runMode = i;
                                       state.outputChanged();
                                   });
            })
            .build();
        paragraph(u, "runorder.explanation",
                  disabled ? "请选择长表，以设置逐条测量的运行顺序。"
                  : state.draft.runMode == 0 ? "依次按重复测量轮次、部件、操作员排列。"
                  : state.draft.runMode == 1 ? "打乱所有测量记录，可跨轮次和操作员排列。"
                                              : "每轮按操作员分组，各组独立打乱部件顺序。",
                  c, muted, labelFont);
        u.rect("runorder.divider").size(c, 1).color(line).build();
        u.row("runorder.values")
            .width(c)
            .gap(12)
            .alignItems(eui::Align::END)
            .content([&] {
                const float operatorsWidth = (c - 12) / 2;
                runOrderChoice(u, "runorder.operators", "随机化操作员顺序", state.draft.randomOperators,
                               false, disabled || state.draft.runMode != 2, operatorsWidth,
                               [](bool checked) {
                                   if (state.busy() || state.draft.csvFormat == 0 ||
                                       state.draft.runMode != 2 || state.draft.randomOperators == checked)
                                       return;
                                   state.draft.randomOperators = checked;
                                   state.outputChanged();
                               });
                const float seedWidth = c - operatorsWidth - 12;
                const bool seedDisabled = disabled || state.draft.runMode == 0;
                u.column("runorder.seed.control")
                    .width(seedWidth)
                    .disabled(seedDisabled)
                    .content([&] {
                        field(u, "runorder.seed", "运行顺序种子", state.draft.runSeed, seedWidth,
                              seedDisabled ? "随机化时可用" : "正整数，留空自动选取", true,
                              seedDisabled);
                    })
                    .build();
            })
            .build();
        paragraph(u, "runorder.availability",
                  disabled ? "切回长表会恢复已设置的顺序和随机种子。"
                  : state.draft.runMode == 0 ? "选择随机化后可填写种子，复现相同的运行顺序。"
                  : state.draft.runMode == 1 ? "选择「操作员内随机化」后可单独打乱操作员顺序。"
                                             : "勾选后随机确定一次操作员顺序，各轮次沿用。",
                  c, muted, labelFont);
    });
}
void pathSettings(Ui &u, float w) {
    section(u, "configpath", "配置管理", w, [&](float c) {
        std::filesystem::path configPath;
        try {
            configPath = msa::config_path();
        } catch (const std::exception &error) {
            paragraph(u, "configpath.unavailable", error.what(), c, levelColor(Level::Error), labelFont);
            return;
        }
        std::error_code directoryError;
        const bool directoryExists = std::filesystem::is_directory(configPath.parent_path(),
                                                                    directoryError);
        const auto location = [&](float width) {
            u.column("configpath.location")
                .width(width)
                .gap(6)
                .content([&] {
                    paragraph(u, "configpathhint", "配置固定保存在公共文档中，供本机用户共用。", width,
                              muted, labelFont);
                    u.stack("configpath.file")
                        .width(width)
                        .content([&] {
                            u.rect("configpath.file.bg")
                                .width(eui::SizeValue::fill())
                                .height(eui::SizeValue::fill())
                                .ignoreLayout()
                                .color(surfaceSoft)
                                .border(1, line)
                                .radius(controlRadius)
                                .build();
                            u.column("configpath.file.body")
                                .width(width)
                                .padding(10, 8)
                                .content([&] {
                                    paragraph(u, "path", configPath.u8string(), width - 20, ink,
                                              labelFont);
                                })
                                .build();
                        })
                        .build();
                })
                .build();
        };
        const auto actions = [&](float width) {
            u.row("pathbuttons")
                .width(width)
                .gap(12)
                .content([&] {
                    const float bw = std::min(140.f, (width - 12) / 2);
                    button(u, "copypath", "复制路径", bw, [configPath] {
                        safe([&] {
                            platform::clipboard(configPath.wstring());
                            state.feedback("配置文件路径已复制");
                        });
                    });
                    button(
                        u, "opendir", "打开目录", bw,
                        fileCommand(u, [configPath] {
                            safe([&] { platform::openDirectory(configPath.parent_path()); });
                        }, "opendir.command"),
                        false, !directoryExists);
                })
                .build();
        };
        if (c >= 824) {
            u.row("configpath.row")
                .width(c)
                .gap(12)
                .alignItems(eui::Align::CENTER)
                .content([&] {
                    location(c - 304);
                    actions(292);
                })
                .build();
        } else {
            location(c);
            actions(c);
        }
        if (directoryError && directoryError != std::errc::no_such_file_or_directory)
            paragraph(u, "configpath.unavailable", "无法访问公共配置目录，请检查访问权限。", c,
                      levelColor(Level::Warning), labelFont);
        else if (!directoryExists)
            paragraph(u, "configpath.unavailable", "首次启动时会创建公共配置目录。若目录缺失，请检查访问权限后重新启动 MsaGen。",
                      c, levelColor(Level::Warning), labelFont);
    });
}
