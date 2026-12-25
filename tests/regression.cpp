#include "workspace.hpp"
#include "msa/batch.hpp"
#include "msa/study.hpp"
#include "msa/analysis_detail.hpp"
#include "msa/comparison_report.hpp"
#include "ui_changes.hpp"
#include "msa/csv_fields.hpp"
#include <future>
#include <cmath>
#include <iostream>

namespace {
using namespace msa;
void require(bool ok, const std::string &name) {
    if (!ok) throw std::runtime_error(name);
}
template<class Fn> void reject(const char *name, Fn fn) {
    try { fn(); }
    catch (const std::invalid_argument &) { return; }
    throw std::runtime_error(std::string("Unexpected success: ") + name);
}
Json sample() {
    auto cfg = default_config();
    cfg["specification"]["lsl"] = 9;
    cfg["specification"]["usl"] = 11;
    cfg["generation"]["seed"] = 123;
    return cfg;
}
void statistics() {
    for (int o : {2, 3}) for (int r : {2, 3}) for (int p = 5; p <= 10; ++p) {
        auto cfg = sample();
        auto &design = cfg["design"];
        design["operators"] = o;
        design["replicates"] = r;
        design["parts"] = p;
        Matrix matrix(o * r, std::vector<double>(p, 10.));
        for (auto method : {"crossed_xbarr", "crossed_anova"}) {
            cfg["analysis"]["method"] = method;
            auto zero = calculate(matrix, cfg);
            require(zero["GRR_pct"].is_null() && zero["ndc"].is_null(), "zero variance");
        }
        for (int i = 0; i < o*r; ++i)
            for (int j = 0; j < p; ++j)
                matrix[i][j] += (j * 70 + i * 5 + i*j % 3) / 1000.;
        for (auto method : {"crossed_xbarr", "crossed_anova"}) {
            cfg["analysis"]["method"] = method;
            auto m = calculate(matrix, cfg);
            const double ev = m.at("EV"), av = m.at("AV"), pv = m.at("PV");
            const double grr = std::hypot(ev, av), tv = std::hypot(grr, pv);
            require(std::abs(m["GRR_pct"].get<double>() - 100*grr/tv) < 1e-10, "study ratio");
            require(std::abs(m["PT_pct"].get<double>() - 300*grr) < 1e-10, "tolerance");
            require(m["ndc"] == std::max(1., std::floor(1.41 * pv / grr)), "ndc");
        }
    }
    for (int k : {15, 33}) {
        auto cfg = sample();
        cfg["design"].update(Json{{"operators",2},{"parts",5},{"replicates",2}});
        cfg["analysis"]["method"] = k == 15 ? "crossed_xbarr" : "crossed_anova";
        cfg["analysis"]["interaction"] = "include";
        cfg["targets"]["GRR_pct"] = {{"mode","at_most"},{"value",100}};
        Matrix rows(4, std::vector<double>(5, 0.));
        rows[1] = rows[3] = std::vector<double>(5, k);
        const auto metrics = calculate(rows, cfg);
        require(metrics["GRR_pct"] == 100 && checks(metrics, cfg)["GRR_pct"] == true, "inclusive 100");
        require(metrics["PT_pct"] > 100, "P/T must not be capped");
    }
    require(detail::study_percent(std::nextafter(1.,0.),1.) < 100., "adjacent value");
}
// 筛选和完整分析必须给出一致的点估计与判定结果。
void precision() {
    for (int count : {1, 30, 31, 64}) {
        std::vector<double> values;
        for (int i = 0; i < count; ++i)
            values.insert(values.end(), {1e18, 1., -1e18});
        require(accurate_sum(values) == count, "partial sum cancellation");
    }
    const auto check_rounding = [](double v, int dp) {
        const double expected = parse_number(fixed(v, dp));
        const double rounded = detail::round_reading(v, dp);
        require(rounded == expected && std::signbit(rounded) == std::signbit(expected),
                "decimal rounding at grid boundary");
    };
    std::mt19937_64 rng(718);
    double scale = 1;
    for (int dp = 0; dp <= 14; ++dp, scale *= 10) {
        for (double v : {0., -0., 0.005, -2.675, 1e-18, 1e12, 0x1p52, -0x1p53})
            check_rounding(v, dp);
        for (int k = -48; k <= 48; ++k) {
            const double halfway = (k + .5) / scale;
            check_rounding(halfway, dp);
            check_rounding(std::nextafter(halfway, -INFINITY), dp);
            check_rounding(std::nextafter(halfway, INFINITY), dp);
        }
        for (int i = 0; i < 200; ++i) {
            const double v = static_cast<double>(rng() >> 12) - 0x1p51;
            check_rounding(v / scale, dp);
            check_rounding(std::ldexp(v, -46), dp);
        }
    }

    auto c = sample();
    c["design"].update(Json{{"operators", 2}, {"replicates", 2}, {"parts", 5}});
    c["generation"]["center"] = 10.;
    c["targets"]["GRR_pct"] = {{"mode", "between"}, {"min", 1}, {"max", 90}};
    const Matrix m{{9.3, 9.6, 9.8, 10.2, 10.4}, {9.4, 9.5, 9.9, 10.1, 10.3},
                   {9.5, 9.5, 10., 10.2, 10.5}, {9.4, 9.6, 9.9, 10.3, 10.6}};
    const auto verify = [&](const Matrix &matrix) {
        const auto light = detail::evaluate(matrix, c, detail::Evaluation::Screen);
        const auto full = calculate(matrix, c);
        for (const auto &kv : full.items())
            if (!kv.value().is_object())
                require(light.at(kv.key()) == kv.value(), "screening point estimates");
        require(light.at("study").at("sample_tv") == full.at("study").at("sample_tv") &&
                checks(light, c) == checks(full, c) && qualified(light, c) == qualified(full, c),
                "screening qualification");
        require(!light.at("study").contains("components") && !light.contains("confidence") &&
                !light.contains("misclassification"), "no reports in screening");
        return full;
    };
    verify(m);
    verify(Matrix(4, std::vector<double>(5, 10.)));
    auto &a = c["analysis"];
    a["method"] = "crossed_anova";
    a["interaction"] = "auto";
    verify(Matrix(4, std::vector<double>(5, 10.)));
    const double p = verify(m).at("anova").at("interaction_p");
    a["interaction_alpha"] = p;
    require(verify(m).at("anova").at("interaction_included") == false, "p equals alpha");
    a["interaction_alpha"] = std::nextafter(p, 1.);
    require(verify(m).at("anova").at("interaction_included") == true, "p below alpha");
    a["confidence"]["enabled"] = a["misclassification"] = true;
    a["historical_mean"] = 9.95;
    a["historical_sd"] = .35;
    for (const auto *mode : {"include", "exclude"}) {
        a["interaction"] = mode;
        c["specification"]["lsl"] = nullptr;
        const auto full = verify(m);
        require(full.contains("confidence") && full.contains("misclassification"),
                "reports present after screening");
        c["specification"]["lsl"] = 9;
        c["specification"]["usl"] = nullptr;
        verify(m);
        c["specification"]["usl"] = 11;
    }
    const auto result = generate(c);
    require(result.metrics == calculate(result.matrix, result.config) &&
            qualified(result.metrics, result.config), "winner uses full metrics");
    require(default_config().at("generation").at("seed").is_null(), "isolated defaults");

    std::vector<std::future<Json>> pending;
    std::vector<Json> expected;
    for (int i = 0; i < 6; ++i) {
        auto cfg = c;
        auto &analysis = cfg["analysis"];
        analysis["interaction"] = i % 2 ? "include" : "exclude";
        analysis["confidence"]["level"] = 90.5 + (i / 2);
        analysis["confidence"]["bound"] = i < 2 ? "lower" : "both";
        analysis["misclassification"] = false;
        expected.push_back(calculate(m, cfg));
        pending.emplace_back(std::async(std::launch::async, [cfg, m] { return calculate(m, cfg); }));
    }
    for (std::size_t i = 0; i < pending.size(); ++i)
        require(pending[i].get() == expected[i], "shared confidence factors across workers");
}
void io_boundaries() {
    const auto base = sample();
    auto draft = native_ui::from_config(base);
    draft.runMode = 2;
    draft.runSeed = "55";
    auto change = native_ui::describe_changes(draft, base);
    require(change.scope == "未启用的文件偏好" && !change.lines.empty(), "inactive file settings");
    draft.csvFormat = 1;
    require(native_ui::describe_changes(draft, base).scope == "文件与图表", "active file settings");
    draft.runSeed = "-1";
    require(!native_ui::describe_changes(draft, base).invalid.empty(), "invalid run seed");
    for (const auto *key : {"charts", "comparison_report", "run_order"}) {
        auto wrong = base.at("output");
        wrong.at(key)["unknown"] = 1;
        reject("unknown nested option", [&] { normalize_output(wrong); });
    }
    const std::string input = "  a ,\" b  \",\"multi\r\nline\",\"c,\"\"d\"\"\",,\r\n";
    CsvReader reader(input);
    require(reader.next() && reader.cells == std::vector<std::string>{
        "a", "b", "multi\r\nline", "c,\"d\"", "", ""} && !reader.next(), "quoted CSV fields");

    for (const auto name : {"NUL", "aux.txt", "lpt²", "COM1", "test/1", "a.", "[invalid]", "[SEED",
                            "x]", "record.CSV", "book.XLSX", " "})
        reject("invalid data filename", [&] { normalize_basename(name, FilenameKind::Data); });
    const auto now = std::chrono::system_clock::now();
    const auto fixture = generate(sample());
    auto preview = [&](const std::string &value, FilenameKind kind) {
        return render_basename(value, kind, fixture.config, &fixture, StudySource::Generated, now);
    };
    require(preview("  ", FilenameKind::Import).empty(), "optional import name");
    for (auto kind : {FilenameKind::Data, FilenameKind::ComparisonReport, FilenameKind::Chart})
        reject("empty export name", [&] { preview("", kind); });
    for (auto name : {"a.jpeg", "b.JPG", "图表.png", "d.svg", "e.PDF"})
        reject("duplicate chart extension", [&] { preview(name, FilenameKind::Chart); });
    for (auto name : {"报告.pdf", "b.HTM", "c.html"})
        reject("duplicate report extension", [&] { preview(name, FilenameKind::ComparisonReport); });
    for (const auto &variable : filename_variables()) {
        const auto token = std::string("[") + variable.name + "]";
        const auto value = preview(token, FilenameKind::Data);
        require(!value.empty() && value == render_study_basename(token, FilenameKind::Data,
            fixture, StudySource::Generated, now, ".csv"), "preview matches export: " + token);
        if (*variable.alias)
            require(value == preview(std::string("[") + variable.alias + "]", FilenameKind::Data),
                    "filename alias: " + token);
    }
    require(preview("[GRR_PCT]", FilenameKind::Chart) == fixed(fixture.metrics.at("GRR_pct"), 2),
            "basename uses the displayed result");
    require(render_basename("[SEED]", FilenameKind::Chart, fixture.config, &fixture,
                           StudySource::ImportedData, now) == "NA", "imported data has no seed");
    auto name = std::string(248, 'a') + "🔧";
    require(normalize_basename(name, FilenameKind::Data, ".xlsx") == name, "255 UTF-16 units");
    reject("256 UTF-16 units", [&] { normalize_basename(name + "b", FilenameKind::Data, ".xlsx"); });
    auto config = base;
    config["output"]["charts"]["included"] = {"mean_chart", "mean_chart"};
    reject("duplicate chart", [&] { normalize_config(config); });
    config = base;
    config["generation"]["seed"] = std::uint64_t(INT64_MAX) + 1;
    reject("unsigned seed outside signed range", [&] { normalize_config(config); });
    const auto path = scratch / "read.json";
    atomic_text(path, R"({"rows":[{"a":1},{"a":2}]})");
    require(read_json(path).at("rows").size() == 2, "same key in distinct objects");
    for (const auto &s : {std::string(R"({"rows":[{"a":1,"\u0061":2}]})"),
                          std::string(70, '[') + "1" + std::string(70, ']')}) {
        atomic_text(path, s);
        reject("invalid JSON structure", [&] { read_json(path); });
        require(read_text(path) == s, "rejected input stays intact");
    }
    fs::remove(path);
    auto cfg = base;
    cfg["generation"]["seed"] = INT64_MIN;
    const auto job = generate(cfg);
    require(job.seed == INT64_MIN, "minimum signed seed");
    const auto data = scratch / "table.csv";
    const auto record = scratch / "study.json";
    Json receipt;
    export_data(job, data, cfg.at("output"), ExistingFile::Preserve, &receipt);
    save_record(record, job, receipt, ExistingFile::Preserve);
    const auto study = open_record(record);
    require(study.result.seed == INT64_MIN, "seed readback");
    reject("record cannot overwrite data", [&] { save_record(data, job, receipt, ExistingFile::Replace); });
    reject("replay requires the confirmed record", [&] {
        replay_data(record, data, ExistingFile::Replace, std::string(64, '0'));
    });
    require(sha256(read_text(data)) == receipt.at("sha256"), "original bytes preserved");
    fs::remove(data);
    fs::remove(record);
}
void config() {
    require(!fs::exists(config_path()) && read_config()==default_config() &&
            !fs::exists(config_path()), "read only");
    auto first=load_config(), cfg=sample();
    require(first==default_config() && read_config()==first, "initial config");
    require(native_ui::to_config(native_ui::Draft{})==first, "UI defaults");
    cfg["design"]["operators"]=2;
    cfg["design"]["operator_names"]={"甲","乙","丙"};
    cfg["analysis"]["historical_sd"]=0.123;
    cfg["output"]["format"]="long";
    save_config(cfg,first);
    require(read_config()==cfg && native_ui::to_config(native_ui::from_config(cfg))==cfg,"roundtrip");
    reject("concurrent edit",[&]{save_config(first,first);});
    reject("invalid baseline",[&]{save_config(first,std::nullopt);});
    require(read_config()==cfg,"preserve disk");
    for (auto key : {"schema","unknown","missing"}) {
        auto bad=cfg;
        if (key==std::string("missing")) bad.erase("analysis");
        else bad[key]="invalid";
        reject(key,[&]{save_config(bad,cfg);});
        require(read_config()==cfg,"no partial save");
    }
    for (auto invalid : {R"({"a":0,"a":1})",R"({"a":0,"\u0061":1})",R"({"x":)"}) {
        atomic_text(config_path(),invalid);
        reject("invalid JSON",[]{load_config();});
        require(read_text(config_path())==invalid,"preserve invalid config");
    }
    const auto invalid = read_file_bytes(config_path(),config_read_limit);
    const auto digest = invalid_config_digest();
    require(!digest.empty(),"invalid config identified");
    atomic_text(config_path(),"{");
    reject("stale confirmation",[&]{rebuild_config(digest);});
    require(read_text(config_path())=="{","preserve changed file");
    atomic_text(config_path(),invalid);
    auto backup = rebuild_config(digest);
    require(read_config()==default_config() && read_file_bytes(backup,config_read_limit)==invalid,
            "explicit recreation keeps exact original");
    reject("never replace valid settings",[&]{rebuild_config(digest);});
    fs::remove(backup);
    fs::remove(config_path());
    require(!fs::exists(scratch/".MsaGen.lock"),"lock release");
}
void files() {
    for (const auto *ext : {"csv","xlsx"}) {
        auto cfg = sample();
        auto &out = cfg["output"];
        out["file_type"] = ext;
        out["format"] = "long";
        out["run_order"]["store_standard_order"] = true;
        auto r = generate(cfg);
        Json receipt;
        const auto file = scratch/(std::string("sample.")+ext);
        const auto copy = scratch/(std::string("restored.")+ext);
        export_data(r,file,out,ExistingFile::Preserve,&receipt);
        auto imported = read_study_data(file,cfg);
        require(imported.matrix == r.matrix,"records");
        auto doc = r.as_json(receipt);
        auto report = scratch/"result.json";
        atomic_text(report,doc.dump());
        require(replay_data(report,copy,ExistingFile::Preserve) == receipt["sha256"],"replay");
        require(read_file_bytes(file,1000000) == read_file_bytes(copy,1000000),"byte equality");
        auto malformed = [&](const char *reason, auto corrupt) {
            auto edited = doc;
            corrupt(edited);
            edited.erase("record_sha256");
            edited["record_sha256"] = sha256(edited.dump());
            atomic_text(report,edited.dump());
            reject(reason,[&] { open_record(report); });
        };
        malformed("extra field", [](Json &j) { j["other"] = 1; });
        malformed("missing record metadata", [](Json &j) { j.erase("version"); });
        malformed("relative path", [](Json &j) { j["export"]["data_path"] = "../data.csv"; });
        malformed("malformed digest", [](Json &j) { j["export"]["sha256"] = std::string(64,'z'); });
        malformed("missing receipt field", [](Json &j) { j["export"].erase("run_order"); });
        malformed("sorting seed", [](Json &j) { j["export"]["effective_run_seed"] = 3; });
        malformed("count", [](Json &j) { j["search"]["accepted"] = 0; });
        malformed("unknown stop condition", [](Json &j) { j["search"]["stop_reason"] = "invalid"; });
        malformed("misreported span", [](Json &j) { j["search"]["part_mean_span"] = 0; });
        malformed("incorrect diagnostic", [](Json &j) { j["search"]["anderson_darling"]["required"] = true; });
        malformed("extra diagnostic", [](Json &j) { j["search"]["extra"] = true; });
        malformed("mismatched rejection", [](Json &j) { j["search"]["primary_rejection"] = "unknown"; });
        malformed("unexpected matrix cell", [](Json &j) { j["matrix"][0][0] = true; });
        malformed("incomplete matrix", [](Json &j) { j["matrix"][0].erase(0); });
        malformed("metrics", [](Json &j) { j["metrics"]["GRR_pct"] = 150; });
        doc = std::move(imported).analyze().as_json();
        atomic_text(report,doc.dump());
        require(imported_study(open_record(report).result),"analyzed record");
        malformed("analysis receipt", [&](Json &j) { j["export"] = receipt; });
        malformed("duplicate column", [](Json &j) {
            j["source"]["columns"]["Trial"] = j["source"]["columns"]["Part"];
        });
        malformed("invalid source", [](Json &j) { j["source"]["file"] = "private/location.csv"; });

        std::atomic<bool> cancel{false};
        std::vector<BatchInput> list{{file,"mm",{}},{copy,"mm",{}},{report,"mm",{}}};
        auto interrupted = analyze_batch(list,cfg,&cancel,[&](auto n){ if (n == 1) cancel = true; });
        require(interrupted["completed"]==1 && interrupted["cancelled"]==true &&
                interrupted["pending"]==Json::array({2,3}),"cancel batch");
        auto completed = analyze_batch(list,cfg,nullptr,{},interrupted);
        require(completed["completed"]==2 && completed["failed"]==1 &&
                completed["groups"][0]["trend"].size()==2 &&
                completed["items"][0]["metrics"]==doc["metrics"],"resume and match single");
        std::swap(list[0],list[1]);
        reject("changed list",[&]{ analyze_batch(list,cfg,nullptr,{},interrupted); });
        list[0].unit = "";
        require(analyze_batch(list,cfg)["groups"].size()==2,"do not infer unit");
        fs::remove(report);
        fs::remove(copy);
        fs::remove(file);
    }
    reject("report suffix",[]{comparison_is_pdf("report.docx");});
}
} // namespace

int main(int argc,char **argv) {
    try {
        if (argc!=2) return 2;
        const std::string group=argv[1];
        TestWorkspace workspace;
        if (group=="statistics") statistics();
        else if (group=="precision") precision();
        else if (group=="io_boundaries") io_boundaries();
        else if (group=="config") config();
        else if (group=="files") files();
        else throw std::runtime_error("unknown group");
        require(fs::is_empty(scratch), "unexpected files in test directory");
        std::cout<<group<<" passed\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
