#pragma once
void appMark(Ui &u, const std::string &id, float size) {
    // The toolbar and About view share the master SVG, rasterized at the current DPI.
    static const std::string source = msa::app_icon_svg;
    platform::icons::draw(u, id, source, size, state.pixelScale);
}
#include "icons.hpp"

struct AboutAccessory {
    std::string label;
    std::function<void()> action{};
    bool disabled = false;
};
void aboutRow(Ui &u, const std::string &id, const aboutIcons::Icon &icon, const std::string &title,
              const std::string &value, const std::string &valueId, float w, bool divider,
              const AboutAccessory &accessory) {
    if (divider)
        u.rect(id + ".divider").size(w, 1).color(line).build();
    constexpr float iconSize = 40, gap = 12, accessoryWidth = 104;
    const float detailWidth = w - iconSize - accessoryWidth - 2 * gap;
    u.row(id)
        .width(w)
        .minHeight(78)
        .padding(0, 8)
        .gap(gap)
        .alignItems(eui::Align::CENTER)
        .content([&] {
            aboutIcons::draw(u, id + ".icon", icon, iconSize);
            u.column(id + ".details")
                .width(detailWidth)
                .gap(4)
                .content([&] {
                    paragraph(u, id + ".title", title, detailWidth, ink, 19);
                    paragraph(u, valueId, value, detailWidth, muted, 16);
                })
                .build();
            if (accessory.action)
                button(u, id + ".open", accessory.label, accessoryWidth, accessory.action, false,
                       accessory.disabled, 36);
            else
                badge(u, id + ".license", accessory.label, accessoryWidth, accentInk, blueWash);
        })
        .build();
}
void aboutGroup(Ui &u, const std::string &id, const std::string &title, float w,
                const std::function<void(float)> &content) {
    section(u, id, title, w,
            [&](float c) { u.column(id + ".rows").width(c).content([&] { content(c); }).build(); });
}
std::string diagnosticVersion() {
    return std::string("MsaGen ") + msa::version + "\r\nWindows x64 · C++17 · EUI-NEO " MSA_EUI_VERSION
        "\r\nOpenGL 3.3 · DPI " + std::to_string(state.systemDpi) + " · " +
        msa::fixed(state.pixelScale * 100, 0) + "%";
}
void aboutIdentity(Ui &u, float w) {
    section(u, "about.hero", "", w, [&](float c) {
        const bool inlineAction = c >= 460;
        const float mark = inlineAction ? 68.f : 48.f;
        constexpr float gap = 16, actionWidth = 140;
        const float titleWidth = c - mark - gap - (inlineAction ? actionWidth + gap : 0.f);
        const auto copyButton = [&] {
            button(u, "copyversion", state.versionCopied ? "已复制版本信息" : "复制版本信息",
                   actionWidth, [] {
                       safe([] {
                           platform::clipboard(platform::wide(diagnosticVersion()));
                           state.versionCopied = true;
                           state.hint("已复制版本信息");
                       });
                   });
        };
        u.row("about.identity")
            .width(c)
            .gap(gap)
            .alignItems(eui::Align::CENTER)
            .content([&] {
                appMark(u, "about.mark", mark);
                u.column("about.hero.copy")
                    .width(titleWidth)
                    .gap(5)
                    .content([&] {
                        text(u, "about.title", "MsaGen", titleWidth, 38, 25);
                        paragraph(u, "about.purpose", "交叉量具 R&R 模拟数据生成与统计复核",
                                  titleWidth, muted, 17);
                        u.flow("about.hero.meta")
                            .width(titleWidth)
                            .gap(8)
                            .lineGap(6)
                            .margin(0, 3, 0, 0)
                            .content([&] {
                                badge(u, "about.version", msa::version, 82,
                                      accentInk, blueWashActive);
                                badge(u, "about.platform", "Windows x64", 112, muted,
                                      surfaceDisabled);
                            })
                            .build();
                    })
                    .build();
                if (inlineAction)
                    copyButton();
            })
            .build();
        if (!inlineAction)
            u.row("about.hero.action")
                .width(c)
                .justifyContent(eui::Align::END)
                .content(copyButton)
                .build();
    });
}
void aboutEnvironment(Ui &u, float w) {
    section(u, "about.environment", "运行环境", w, [&](float c) {
        const std::array<const char *, 4> ids{"about.build", "about.graphics", "about.dpi",
                                              "about.scale"};
        const std::array<const char *, 4> labels{"构建标准", "图形接口", "窗口 DPI", "界面缩放"};
        const std::array<std::string, 4> values{"C++17", "OpenGL 3.3",
                                                std::to_string(state.systemDpi),
                                                msa::fixed(state.pixelScale * 100, 0) + "%"};
        const int columns = c >= 456 ? 4 : 2;
        constexpr float gap = 12;
        const float cell = (c - (columns - 1) * gap) / columns;
        for (int start = 0; start < int(ids.size()); start += columns)
            u.row("about.environment.row." + std::to_string(start))
                .width(c)
                .gap(gap)
                .content([&] {
                    for (int i = start; i < start + columns; ++i)
                        u.stack(std::string(ids[i]) + ".tile")
                            .size(cell, 64)
                            .content([&] {
                                if (i != start)
                                    u.rect(std::string(ids[i]) + ".divider")
                                        .position(0, 10).size(1, 44).color(line).build();
                                u.column(std::string(ids[i]) + ".caption")
                                    .width(cell)
                                    .padding(12, 8)
                                    .gap(2)
                                    .content([&] {
                                        text(u, std::string(ids[i]) + ".label", labels[i],
                                             cell - 24, 19, 11, muted);
                                        text(u, ids[i], values[i], cell - 24, 27, 15);
                                    })
                                    .build();
                            })
                            .build();
                })
                .build();
    });
}
void aboutPage(Ui &u, float w, float h) {
    const auto licenseDir = platform::executableDirectory() / "licenses";
    std::error_code licenseError;
    const bool licenseAvailable = std::filesystem::is_directory(licenseDir, licenseError);
    const float viewportWidth =
        std::min(w, 1100.f + tokens().metrics.control.scrollbar + scrollGutter);
    u.row("about.center")
        .size(w, h)
        .justifyContent(eui::Align::CENTER)
        .content([&] {
            components::scrollView(u, "aboutscroll")
                .size(viewportWidth, h)
                .offset(state.aboutOffset)
                .contentKey(std::to_string(state.pixelScale) +
                            (licenseAvailable ? "/packaged" : "/standalone"))
                .theme(tokens())
                .scrollbarGap(scrollGutter)
                .reserveScrollbar()
                .onChange([](float offset) {
                    state.aboutOffset = offset;
                    menu.id.clear();
                })
                .content([licenseDir, licenseAvailable](Ui &v, float cw, float) {
                    const auto project = [&](Ui &v, float width) {
                        aboutGroup(v, "about.project", "项目信息", width, [&](float c) {
                            aboutRow(v, "about.author.row", aboutIcons::author, "作者", msa::project_author,
                                     "about.author", c, false,
                                     {"访问主页", [] {
                                          safe([] {
                                              platform::openWebsite(
                                                  L"https://github.com/print-yuhuan");
                                              state.hint("已打开作者主页");
                                          });
                                      }});
                            aboutRow(v, "about.repository.row", aboutIcons::repository, "项目仓库",
                                     msa::project_repository, "about.repository", c, true,
                                     {"访问仓库", [] {
                                          safe([] {
                                              platform::openWebsite(
                                                  platform::wide(msa::project_repository));
                                              state.hint("已打开项目仓库");
                                          });
                                      }});
                            std::string description =
                                "允许商业使用、修改和分发。\n"
                                "分发副本或实质部分时须保留版权声明与许可声明。";
                            if (!licenseAvailable)
                                description += "\n许可全文随便携运行包提供。";
                            aboutRow(v, "about.license.row", aboutIcons::license, msa::project_license, description,
                                     "about.projectlicense", c, true,
                                     {"许可目录",
                                      [licenseDir] {
                                          safe([licenseDir] {
                                              platform::openDirectory(licenseDir);
                                              state.hint("已打开许可目录");
                                          });
                                      },
                                      !licenseAvailable});
                        });
                    };
                    const auto dependencies = [](Ui &v, float width) {
                        aboutGroup(v, "about.dependencies", "第三方组件", width, [&](float c) {
                            aboutRow(v, "about.framework", aboutIcons::framework, "EUI-NEO", "界面框架 · " MSA_EUI_VERSION,
                                     "about.euiversion", c, false, {"Apache-2.0"});
                            aboutRow(v, "about.font", aboutIcons::font, "Noto Sans CJK SC", "中文字体 · 2.004",
                                     "about.fontlicense", c, true, {"OFL-1.1"});
                            aboutRow(v, "about.json", aboutIcons::json, "nlohmann/json", "配置与报告 · 3.12.0",
                                     "about.jsonlicense", c, true, {"MIT"});
                        });
                    };
                    v.column("about.page")
                        .width(cw)
                        .gap(16)
                        .padding(0, 0, 0, 12)
                        .content([&] {
                            aboutIdentity(v, cw);
                            aboutEnvironment(v, cw);
                            pairedCards(v, "about.details", cw, project, dependencies, 860);
                        })
                        .build();
                })
                .build();
        })
        .build();
}
