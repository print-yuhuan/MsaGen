#pragma once
namespace guidance {
using Article = void (*)(Ui &, float);
constexpr std::array<Article, 6> articles{
    helpQuickStart, helpAnalysis, helpDataExport, helpFilename, helpCli, helpCharts};
const std::vector<std::string> topics{"快速入门", "分析指标", "数据文件", "名称变量", "命令操作", "结果图表"};
struct Location {
    int topic = 0;
    float offset = 0;
    bool search = false;
};
struct Navigation {
    bool searching = false, focus = false;
    std::string query, section;
    std::vector<Location> history;
    void remember() {
        if (history.size() >= 20) history.erase(history.begin());
        history.push_back({state.helpTopic, state.helpOffset, searching});
    }
    void visit(int topic, std::string anchor = "") {
        remember();
        state.helpTopic = topic;
        state.helpOffset = 0;
        section = std::move(anchor);
        focus = searching = false;
        menu = {};
    }
    void search() {
        if (!searching) {
            remember();
            state.helpOffset = 0;
        }
        searching = focus = true;
        section.clear();
    }
    void back() {
        const bool wasSearching = searching;
        if (history.empty()) {
            searching = false;
            return;
        }
        const auto old = history.back();
        history.pop_back();
        state.helpTopic = old.topic;
        state.helpOffset = old.offset;
        searching = old.search;
        focus = searching || wasSearching;
        section.clear();
        menu = {};
    }
} nav;

std::string fold(std::string word) {
    for (auto &ch : word)
        if (ch >= 'A' && ch <= 'Z') ch = char(ch + 'a' - 'A');
    return word;
}
struct Entry {
    int topic;
    std::string id, title, terms;
};
const std::vector<Entry> &index() {
    // Index the same help content rendered in the app. Never index the user's form or event log.
    static const auto entries = [] {
        std::vector<Entry> result;
        for (int i = 0; i < int(articles.size()); ++i) {
            Ui page;
            // The real page supplies its own scope when resolving a result's section ID.
            page.begin();
            articles.at(i)(page, 780);
            page.end();
            for (const auto &root : page.roots()) {
                const auto &id = root->id;
                if (id.size() < 6 || id.substr(id.size()-5) != ".card") continue;
                const auto base = id.substr(0, id.size()-5);
                const auto *header = page.find(base + ".title");
                if (!header) continue;
                Entry entry{i, base, header->text, topics.at(i)};
                const auto collect = [&](const auto &self, const core::dsl::Element &node) -> void {
                    if (!node.text.empty()) entry.terms += " " + node.text;
                    for (const auto &child : node.children) self(self, *child);
                };
                collect(collect, *root);
                entry.terms = fold(entry.terms);
                result.push_back(std::move(entry));
            }
        }
        return result;
    }();
    return entries;
}
std::vector<const Entry *> matches(const std::string &query) {
    std::istringstream words(fold(query));
    std::vector<std::string> criteria;
    std::string word;
    while (words >> word) criteria.push_back(word);
    std::vector<const Entry *> matches;
    for (const auto &entry : index())
        if (std::all_of(criteria.begin(), criteria.end(), [&](const auto &text) {
            return entry.terms.find(text) != std::string::npos;
        })) matches.push_back(&entry);
    return matches;
}
void shortcuts(Ui &u, float w) {
    section(u, "help.paths", "选择要完成的任务", w, [&](float c) {
        const float width = (c - 24) / 4;
        u.row("help.paths.actions").gap(8).content([&] {
            button(u, "help.goto.generate", "生成数据", width, []{ nav.visit(0,"help.workflow"); }, true);
            button(u, "help.goto.import", "导入复核", width, []{ nav.visit(2,"help.import"); });
            button(u, "help.goto.compare", "比较方法", width, []{ nav.visit(5,"help.charts.report"); });
            button(u, "help.goto.replay", "还原文件", width, []{ nav.visit(2,"help.records"); });
        }).build();
        helpText(u, "help.paths.hint", "模拟数据用于教学与算法验证。导入只说明文件来源，不能据此认定数据来自实际测量。", c);
    });
}
void showResults(Ui &u, float w, float viewport) {
    const auto hits = matches(nav.query);
    const auto heading = hits.empty() ? "" : "匹配章节  ·  " + std::to_string(hits.size());
    section(u, "help.found", heading, w, [&](float c) {
        if (hits.empty()) {
            emptyState(u, "help.none", c, emptyCardHeight(viewport), searchIllustration(), "未找到匹配章节",
                       "试试更短的关键词，如 GRR、重复、规格限、编码或种子。", [&] {
                button(u, "help.none.clear", "清空搜索", 124, [] {
                    nav.query.clear();
                    nav.focus = true;
                    state.helpOffset = 0;
                }, true);
            });
            return;
        }
        for (const auto *entry : hits) {
            const auto caption = topics.at(entry->topic) + "    /    " + entry->title;
            button(u, "help.search." + entry->id, labelThatFits(caption, c - 28, controlFont),
                   c, [entry] { nav.visit(entry->topic, entry->id); });
        }
    });
}
void toolbar(Ui &u, float c) {
    const float backWidth = nav.history.empty() ? 0.f : 72.f + secondaryNavGap;
    if (backWidth)
        button(u, "help.back", "返回", 72, [] { nav.back(); }, false, false, 38);
    if (nav.searching) {
        inputControl(u, "help.search", nav.query, c - backWidth - 92 - secondaryNavGap, "查找指标、操作或错误关键词",
                     [] { state.helpOffset = 0; }, "搜索帮助");
        // The input component consumes Esc before the window handler runs.
        auto *field = u.find("help.search.hit");
        auto &input = u.state<components::input_detail::InputModel::InputState>("help.search");
        field->onKeyEvent = [&input, edit = std::move(field->onKeyEvent)](const core::KeyEvent &event) {
            if (event.action == core::KeyAction::Press && event.key == eui::InputKey::Escape &&
                input.compositionText.empty() && nav.searching) {
                nav.back();
                app::requestUpdate();
                return true;
            }
            return edit && edit(event);
        };
        button(u, "help.end", "结束", 92, [] { nav.back(); }, false, false, 38);
        if (nav.focus) {
            u.requestFocus("help.search.hit");
            nav.focus = false;
        }
    } else {
        const float width = c - backWidth - 102 - secondaryNavGap;
        const auto change = [](int i) { if (i != state.helpTopic) nav.visit(i); };
        if (width < 590)
            combo(u, "help.topics", topics, state.helpTopic, width, change);
        else
            tabs(u, "help.topics", topics, state.helpTopic, width, change, 38);
        button(u, "help.find", "搜索帮助", 102, [] { nav.search(); }, false, false, 38);
        if (nav.focus) {
            u.requestFocus("help.find.bg");
            nav.focus = false;
        }
    }
}
void reveal(Ui &u) {
    if (nav.section.empty()) return;
    const auto anchor = std::exchange(nav.section, {});
    if (auto *target = u.find(anchor + ".card"))
        target->onFrame = [&u, anchor](float) {
            const auto *base = u.find("help.page"), *card = u.find(anchor + ".card");
            if (!base || !card || state.page != Page::Help) return;
            state.helpOffset = std::max(0.f, card->frame.y - base->frame.y);
            app::requestUpdate();
        };
}
} // namespace guidance
