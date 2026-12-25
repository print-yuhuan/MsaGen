#pragma once

// White strokes allow active, resting and disabled states to reuse the same texture.
namespace symbols {
enum class Mark {
    Data, Chart, Log, Options, Help, About, Limits, Target, Review, Study, Files,
    Save, Import, Export, Play, Cancel, Refresh, History, Order, Sample, Layout, Edit
};
// Draw the header's six marks directly on a 20-unit grid. Two-unit strokes
// centered on integers have sharp horizontal and vertical edges at 100% DPI.
inline const std::string &navigationSource(Mark mark) {
    static const auto paths = [] {
        const auto svg = [](const char *shape) {
            return std::string(R"(<svg width="20" height="20" viewBox="0 0 20 20" xmlns="http://www.w3.org/2000/svg"><g fill="none" stroke="#FFFFFF" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">)") +
                   shape + "</g></svg>";
        };
        return std::array{
            svg(R"(<rect x="2" y="3" width="16" height="14" rx="2.5"/><path d="M2 8h16M2 12h16M8 8v9"/>)"),
            svg(R"(<path d="M2 3v12a2 2 0 0 0 2 2h14M6 12l4-4 3 2 5-7M13 3h5v5"/>)"),
            svg(R"(<rect x="3" y="2" width="14" height="16" rx="2.5"/><path d="M7 6h6M7 10h6M7 14h3"/>)"),
            svg(R"(<path d="M2 6h2M10 6h8M2 14h8M16 14h2"/><circle cx="7" cy="6" r="3"/><circle cx="13" cy="14" r="3"/>)"),
            svg(R"(<circle cx="10" cy="10" r="8"/><path d="M7.6 7.6C7.6 4.4 12.4 4.4 12.4 7.6C12.4 9.4 10 9.4 10 11"/><circle cx="10" cy="14" r="1.1" fill="#FFFFFF" stroke="none"/>)"),
            svg(R"(<circle cx="10" cy="10" r="8"/><circle cx="10" cy="6" r="1.1" fill="#FFFFFF" stroke="none"/><path d="M9 10h1v4M9 14h2"/>)")
        };
    }();
    return paths.at(static_cast<std::size_t>(mark));
}

inline const std::string &source(Mark mark) {
    static const auto paths = [] {
        const auto svg = [](const char *shape) {
            return std::string(R"(<svg width="24" height="24" viewBox="0 0 24 24" xmlns="http://www.w3.org/2000/svg"><g fill="none" stroke="#FFFFFF" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round">)") +
                   shape + "</g></svg>";
        };
        return std::array{
            svg(R"(<rect x="3" y="4" width="18" height="16" rx="3"/><path d="M3 10h18M9 10v10M3 15h18"/>)"),
            svg(R"(<path d="M3 4v14a2 2 0 0 0 2 2h16M7 15l4-5 4 2 6-8M16 4h5v5"/>)"),
            svg(R"(<rect x="4" y="3" width="16" height="18" rx="3"/><path d="M8 8h8M8 12h8M8 16h4"/>)"),
            svg(R"(<path d="M3 7h4m5 0h9M3 17h9m5 0h4"/><circle cx="9.5" cy="7" r="2.5"/><circle cx="14.5" cy="17" r="2.5"/>)"),
            svg(R"(<circle cx="12" cy="12" r="9"/><path d="M9 9a3 3 0 1 1 4.5 2.6c-1 .6-1.5 1.1-1.5 2.4M12 17h.01"/>)"),
            svg(R"(<circle cx="12" cy="12" r="9"/><path d="M12 7h.01M10.5 11H12v6M10 17h4"/>)"),
            svg(R"(<path d="M4 5v14M20 5v14M4 12h16M8 8l-4 4 4 4M16 8l4 4-4 4"/>)"),
            svg(R"(<circle cx="12" cy="12" r="7.4"/><circle cx="12" cy="12" r="2.4"/><path d="M12 2v4m0 12v4M2 12h4m12 0h4"/>)"),
            svg(R"(<path d="M19 10V6a2 2 0 0 0-2-2H6a2 2 0 0 0-2 2v12a2 2 0 0 0 2 2h6M8 9h7M8 13h3m2 4 2.5 2.5L21 14"/>)"),
            svg(R"(<circle cx="10" cy="8" r="3.6"/><path d="M3 20v-1c0-3 3-5 7-5s7 2 7 5v1M16 5a3.5 3.5 0 0 1 0 6.5M18 14q3 1 3 5"/>)"),
            svg(R"(<path d="M3 18V6a2 2 0 0 1 2-2h5l2 3h7a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2ZM3 10h18"/>)"),
            svg(R"(<path d="M5 3h11l5 5v11a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2ZM7 3v6h9V3M7 21v-7h10v7"/>)"),
            svg(R"(<path d="M12 3v12m-5-5 5 5 5-5M4 15v3a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-3"/>)"),
            svg(R"(<path d="M12 15V3m-5 5 5-5 5 5M4 15v3a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-3"/>)"),
            svg(R"(<path d="M7 4.8q0-1.6 1.5-.7l12 7q1.5.9 0 1.8l-12 7q-1.5.9-1.5-.7Z" fill="#FFFFFF" stroke="none"/>)"),
            svg(R"(<rect x="5" y="5" width="14" height="14" rx="3"/>)"),
            svg(R"(<path d="M20 9a8.3 8.3 0 1 0 0 6M20 4v5h-5"/>)"),
            svg(R"(<path d="M4 9a8 8 0 1 1 .4 7M3 4v5h5M12 7v5l3 2"/>)"),
            svg(R"(<path d="M7 20V4m-4 4 4-4 4 4M17 4v16m-4-4 4 4 4-4"/>)"),
            svg(R"(<path d="M8 3h8M10 3v6L4 18a2 2 0 0 0 1.7 3h12.6a2 2 0 0 0 1.7-3l-6-9V3M7 14h10"/>)"),
            svg(R"(<rect x="3" y="4" width="18" height="16" rx="3"/><path d="M3 9h18M11 9v11"/>)"),
            svg(R"(<path d="m4 16 12-12a2 2 0 0 1 3 0l1 1a2 2 0 0 1 0 3L8 20l-5 1ZM14 6l4 4"/>)")
        };
    }();
    return paths.at(static_cast<std::size_t>(mark));
}
inline void draw(Ui &u, const std::string &id, Mark mark, float size, const char *color = accentInk) {
    u.stack(id).size(size, size).content([&] {
        platform::icons::draw(u, id + ".ink", source(mark), 0, 0, size, state.pixelScale, eui::Color(color));
    }).build();
}
inline Mark heading(const std::string &id) {
    if (id == "rules" || id == "analysis.evaluation") return Mark::Limits;
    if (id == "targets" || id == "analysis.statistics") return Mark::Target;
    if (id == "results") return Mark::Review;
    if (id == "design") return Mark::Study;
    if (id == "output.files" || id == "configpath") return Mark::Files;
    if (id == "export.preferences" || id == "chart.output") return Mark::Export;
    if (id == "generation.rules") return Mark::Sample;
    if (id == "runorder") return Mark::Order;
    if (id == "output" || id == "about.environment") return Mark::Layout;
    if (id == "analysis.process") return Mark::History;
    if (id == "analysis" || id == "chart.styles") return Mark::Chart;
    if (id == "chart.editor") return Mark::Edit;
    if (id.rfind("help.", 0) == 0) return Mark::Help;
    if (id == "about.project") return Mark::About;
    if (id == "about.dependencies") return Mark::Log;
    return Mark::Options;
}
} // namespace symbols
