// Compile the desktop view into a headless host. The embedded font, EUI layout,
// callbacks and statistical workers are identical to the windowed application.
#include <iostream>
#include <set>
#include "gui/desktop.hpp"
#include "core/app/app_runner.h"
#include "core/dsl_runtime.h"
#include "core/window/window_backend.h"
#include "core/render/render_backend.h"
#include "workspace.hpp"

namespace {
std::optional<fs::path> selectedImportFile;
int importDialogs = 0;
std::atomic<int> wakes{0};
}
std::optional<fs::path> platform::chooseImportData(const fs::path &, const std::string &) {
    ++importDialogs;
    return selectedImportFile;
}
namespace app {
void requestUpdate() { ++wakes; }
}
namespace desktop_checks {
using namespace gui;
int frames = 0;
void require(bool value, const std::string &reason) {
    if (!value) throw std::runtime_error(reason);
}
template <typename Poll> void waitFor(Poll poll) {
    const auto end = Clock::now() + std::chrono::seconds(30);
    while (!poll()) {
        require(Clock::now() < end, "Worker timeout");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
void waitStudy() {
    waitFor([] { studyFiles.poll(); return !studyFiles.busy(); });
    require(studyFiles.error.empty(), studyFiles.error);
}
void waitImport() {
    waitFor([] {pollImport(); return !importJob.busy();});
}
void finishSearch() {
    waitFor([] { state.poll(); return !state.busy(); });
}
void inputFixture() {
    state.draft = Draft{};
    state.draft.seed = "123";
    state.draft.lsl = "9";
    state.draft.usl = "11";
    state.draft.analysisMethod = 1;
    state.draft.confidenceEnabled = true;
    state.draft.misclassification = true;
    state.draft.silentCsv = true;
    state.draft.operatorNames = {"张工", "欧阳工", "张三"};
    state.draft.csvFormat = 1;
    state.draft.runMode = 2;
    state.draft.runSeed = "935";
    state.draft.storeStandardOrder = true;
    state.draft.directory = scratch.u8string();
    state.changed();
    state.start();
    finishSearch();
    require(state.validResult(), "generation: " + state.message);
}
using Element = core::dsl::Element;
void checkTree(const Element &e, float width, std::set<std::string> &ids, bool inputViewport=false) {
    const auto r = e.frame;
    require(std::isfinite(r.x+r.y+r.width+r.height) && r.width>=0 && r.height>=0, "geometry " + e.id);
    if (!e.id.empty()) require(ids.insert(e.id).second, "duplicate " + e.id);
    if (!inputViewport && e.kind == core::dsl::ElementKind::Text && !e.text.empty() && !e.wrap && r.width > 1 &&
        e.text.find('\n') == std::string::npos) {
        require(r.x >= -1 && r.x+r.width <= width+1, "offscreen " + e.id + " " + e.text);
        const auto measured = measuredWidth(e.text,e.fontSize,e.fontWeight);
        require(measured <= r.width + 2, "clipped " + e.id + " " + e.text + " " +
                std::to_string(measured) + " > " + std::to_string(r.width));
    }
    // The text inside a scrollable input can exceed the field. Its clip rectangle must fit.
    const bool viewport = e.clip && e.id.size()>=13 && e.id.compare(e.id.size()-13,13,".textViewport")==0;
    if (viewport) require(r.x>=-1 && r.x+r.width<=width+1, "input viewport " + e.id);
    for (const auto &child : e.children) checkTree(*child,width,ids,viewport);
}
void frame(Ui &u,float w=1024,float h=680,float scale=1,bool inspect=true) {
    ++frames;
    u.begin("desktop");
    gui::compose(u,{w,h,scale});
    u.end();
    u.layout(w,h);
    if (!inspect) return;
    try {
        std::set<std::string> ids;
        for (const auto &root:u.roots()) checkTree(*root,w,ids);
        const auto *footerNode = u.find("footer");
        require(footerNode && footerNode->frame.y + footerNode->frame.height <= h+.5f,"footer position");
        const auto *body = u.find("body");
        require(body && body->frame.y + body->frame.height <= footerNode->frame.y+.5f,"content under footer");
        for (const char *rowId : {"options.study.definition", "options.study.generation",
                                  "options.analysis.method", "options.analysis.evaluation",
                                  "options.output", "about.details"}) {
            const auto *row = u.find(rowId);
            if (!row) continue;
            require(row->children.size()==2, std::string("card pair ")+rowId);
            const auto &a = row->children[0]->frame, &b = row->children[1]->frame;
            require(std::abs(a.height-b.height)<.1f && std::abs(a.y-b.y)<.1f &&
                    std::abs(a.x+a.width+20-b.x)<.1f, std::string("aligned card pair ")+rowId);
        }
        require(u.find("pages.hit.5") && u.find("header.status.text"), "navigation and status");
        if (state.page==Page::Data && state.validResult() && state.oneColumn)
            require(u.find("data.review.bg"),"single-column jump");
    } catch(const std::exception &e) {
        throw std::runtime_error(std::to_string(int(w))+"x"+std::to_string(int(h))+" scale "+
            std::to_string(scale)+" page "+std::to_string(int(state.page))+" tab "+
            std::to_string(state.optionsTab)+" frame "+std::to_string(frames)+" "+e.what());
    }
}
void click(Ui &u,const std::string &id) {
    auto *e=u.find(id);
    require(e && e->onClick && !e->disabled,"action " + id);
    auto run=e->onClick;
    run();
}
void clicks(Ui &u, const std::string &id) {
    auto *e=u.find(id);
    require(e && e->onClick,"missing " + id);
    const auto action=e->onClick;
    action();
    action();
}
std::string sampleCsv() {
    std::string text="data,custom,emp,round\n";
    for(int i=1;i<=5;++i) for(int j=1;j<=2;++j) for(const char *name:{"A","B"})
        text+=std::to_string(i*1.1+j)+","+std::to_string(i)+","+name+","+std::to_string(j)+"\n";
    return text;
}
#include "desktop_empty.hpp"
#include "desktop_motion.hpp"
#include "desktop_render.hpp"

void workflow() {
    state.loadInitial();
    const auto initial = msa::read_config();
    require(!state.configDirty, "fresh load");
    inputFixture();
    const auto identity=state.result->export_study;
    state.draft.usl="12";
    state.changed();
    require(!state.validResult(),"stale results");
    state.draft.usl="11.0";
    state.changed();
    require(state.validResult() && state.result->export_study==identity,"undo result");
    state.draft.reference="123";
    state.changed();
    require(state.validResult(),"inactive reference");
    state.draft.usl="invalid";
    state.changed();
    require(!state.validResult(),"invalid draft");
    state.draft.usl="11";
    state.changed();
    state.draft.dataFileType=1;
    state.outputChanged();
    require(state.validResult(),"file settings");
    Ui preview;
    frame(preview,620,500);
    clicks(preview,"study.sample.bg");
    require(state.undoDraft.has_value() && !state.validResult(),"load example only once");
    frame(preview,620,500);
    clicks(preview,"study.sample.bg");
    require(!state.undoDraft && state.validResult(),"restore example only once");
    exportData();
    exportData();
    waitFor([] { pollDataWrite(); return !dataWrite.busy(); });
    require(state.lastReceipt.is_object() && state.dataExportError.empty(), "export: "+state.dataExportError);
    const auto saved=state.lastExportPath;
    const auto study=scratch/"saved.json",restored=scratch/"restored.xlsx";
    saveStudyFile(study);
    waitStudy();
    state.page=Page::Charts;
    readStudyFile(study);
    waitStudy();
    const auto firstRecord=visual.imported->export_study;
    readStudyFile(study);
    selectWorkspace(0);
    waitStudy();
    require(visual.workspace==0 && visual.imported->export_study==firstRecord,"ignore late record");
    require(canReplay() && visual.readOnly && !reanalyzeInsightData(),"record read only");
    require(visual.originalStatus.find("一致")!=std::string::npos, "original status");
    replayStudyFile(restored);
    waitStudy();
    require(msa::read_file_bytes(saved,1000000)==msa::read_file_bytes(restored,1000000),"restore bytes");
    require(msa::read_config()==initial,"read only does not change shared configuration");
    fs::remove(saved);
    readStudyFile(study);
    waitStudy();
    require(visual.originalStatus.find("未找到")!=std::string::npos,"missing original");
    loadInsightData(restored);
    waitImport();
    require(pendingImport && pendingImport->step==ImportStep::Preview && pendingImport->sample.size()==5,"preview");
    mapStudyColumns();
    waitImport();
    require(pendingImport && pendingImport->step==ImportStep::Mapping,"background XLSX headers");
    confirmStudyImport();
    waitImport();
    require(confirmStudyImport(),"import");
    const auto imported=visual.imported->export_study;
    state.draft.analysisTolerance="1.5";
    state.changed();
    require(needsImportDecision() && visual.difference.find("1.5")!=std::string::npos,"show changes");
    visual.keepSnapshot=true;
    require(!needsImportDecision() && insightResult()->config.at("analysis").at("tolerance").is_null(),"keep snapshot");
    state.draft.analysisTolerance="-1";
    state.changed();
    require(needsImportDecision() && !reanalyzeInsightData() && imported==visual.imported->export_study,"failed reanalysis");
    state.draft.analysisTolerance="1.5";
    state.changed();
    require(reanalyzeInsightData() && !needsImportDecision() && imported!=visual.imported->export_study,"reanalyze");
    const auto review=scratch/"imported.json";
    saveStudyFile(review);
    waitStudy();
    readStudyFile(review);
    waitStudy();
    require(recordSelected() && !canReplay(),"analyzed data is never generated");
    const auto csv=scratch/"custom.csv";
    msa::atomic_text(csv,sampleCsv());
    loadInsightData(csv);
    waitImport();
    require(pendingImport && pendingImport->step==ImportStep::Error,"manual mapping offered");
    mapStudyColumns();
    waitImport();
    pendingImport->mapping={3,2,4,1,0};
    msa::atomic_text(csv,"bad");
    confirmStudyImport();
    waitImport();
    require(pendingImport && pendingImport->step==ImportStep::Preview,"import file snapshot");
    require(confirmStudyImport() && visual.imported->matrix.size()==4, "mapping");
    const auto unchanged=visual.imported->export_study;
    loadInsightData(csv);
    waitImport();
    cancelStudyImport();
    require(visual.imported->export_study==unchanged,"failed import preserves data");
    batch.replace({{restored,"mm",{}},{csv,"mm",{}}}, true);
    batch.start(false);
    waitFor([]{batch.poll();return !batch.busy();});
    require(batch.report.at("failed")==1 && batch.report.at("completed")==1,"partial batch");
    fs::remove(restored);
    msa::atomic_text(csv,"1,2,3,4,5\n2,3,4,5,6\n1,2,3,4,5\n2,3,4,5,6\n");
    batch.start(true);
    waitFor([]{batch.poll();return !batch.busy();});
    require(batch.report.at("completed")==2 && batch.report.at("groups").size()==2,"resume keeps finished files");
    state.page=Page::Options;
    const auto submitted=native_ui::to_config(state.draft);
    saveSettings();
    state.draft.seed="749";
    state.changed();
    waitFor([] {pollSettings();return !saveJob.busy();});
    require(msa::read_config()==submitted && state.configDirty && state.draft.seed=="749","concurrent edit retained");
    auto other=submitted;
    other["generation"]["seed"]=200;
    msa::save_config(other,submitted);
    saveSettings();
    waitFor([] {pollSettings();return !saveJob.busy();});
    require(!state.saveError.empty() && msa::read_config()==other,"config conflict");
    reloadSettings();
    require(state.draft.seed=="749" && state.showChanges && !state.changes.lines.empty(),"draft retained on reload");
    useSavedSettings();
    require(!state.configDirty && state.draft.seed=="200","adopt disk");
    state.restoreDraft();
    require(state.draft.seed=="749","undo replace");
    for (const auto &file : {csv,study,review,msa::config_path()}) fs::remove(file);
}
void layouts() {
    inputFixture();
    state.advanced=true;
    std::set<std::string> errors;
    auto capture=[&](float width,float height,float dpi) {
        Ui u;
        try { frame(u,width,height,dpi); }
        catch (const std::exception &e) {
            std::string error=e.what();
            const auto pos=error.find(" frame ");
            if (pos!=std::string::npos) error=error.substr(error.find(' ',pos+7)+1);
            if (errors.insert(error).second && errors.size()<50) std::cerr<<e.what()<<'\n';
        }
    };
    const std::array<std::pair<float,float>,8> sizes{{{480.f,288.f},{504.f,315.f},{534.f,345.f},{620.f,500.f},
                                                     {890.f,570.f},{1024.f,680.f},{1280.f,820.f},{1600.f,910.f}}};
    auto pages = [&](float w, float h, float scale) {
        auto show=[&] { capture(w,h,scale); };
        state.page=Page::Data;
        for(int i=0;i<3;++i) { state.resultTab=i; show(); }
        state.page=Page::Options;
        state.draft.charts.scope=1;
        state.draft.charts.included.fill(true);
        for(int i=0;i<4;++i) { state.optionsTab=i; show(); }
        state.draft.charts.scope=0;
        state.draft.charts.format=3;
        state.optionsTab=2;
        show();
        state.draft.csvFormat=0;
        state.optionsTab=3;
        show();
        state.draft.csvFormat=1;
        state.page=Page::Charts;
        selectWorkspace(0);
        visual.editing=true;
        for(int j=0;j<7;++j) { selectChart(j); show(); }
        selectWorkspace(1);
        show();
        visual.comparison.expanded=true;
        visual.exportInfo=true;
        show();
        visual.exportInfo=false;
        selectWorkspace(2);
        show();
        selectWorkspace(3);
        show();
        state.page=Page::Help;
        for (int j=0;j<6;++j) {state.helpTopic=j; show();}
        guidance::nav.search();
        guidance::nav.query="ndc";
        show();
        guidance::nav.back();
        state.page=Page::About;
        show();
        state.page=Page::Logs;
        show();
    };
    // Also exercise the actual initial-size formula on representative work areas.
    // The taskbar and non-client border are scaled physical pixels.
    constexpr std::array<std::pair<int, int>,6> displays{{{1024,768},{1280,720},{1366,768},
                                                         {1920,1080},{2560,1440},{3840,2160}}};
    app::DslAppConfig desktop;
    desktop.minLayoutSize(native_ui::layoutWidth, native_ui::layoutHeight);
    for (float scale : {1.f,1.25f,1.5f,1.75f,2.f,2.25f,2.5f,3.f}) {
        for (const auto &[w,h] : sizes) pages(w,h,scale);
        for (const auto &[width,height] : displays) {
            const auto [w,h] = native_ui::initial_window_size(width, height-int(48*scale), scale,
                                                               int(16*scale), int(39*scale));
            const float render = desktop.layoutScale(w, h, scale);
            require(render <= scale && w/render >= native_ui::layoutWidth - .01f &&
                    h/render >= native_ui::layoutHeight - .01f, "usable viewport");
            if (w >= native_ui::layoutWidth * scale && h >= native_ui::layoutHeight * scale)
                require(render == scale, "native DPI when the work area fits");
            pages(w/render,h/render,render);
        }
    }
    state.page=Page::Data;
    state.draft.targets[0]={1,"10","","0.1"};
    state.draft.targets[1]={3,"11","",""};
    state.changed();
    for (const auto scale : {1.f,1.25f,1.5f,1.75f,2.f}) {
        Ui sample;
        frame(sample,1280,820,scale);
        const auto *divider=sample.find("target0.divider"), *label=sample.find("target1.first.label");
        require(divider && label && label->frame.y>=divider->frame.y+divider->frame.height,
                "target label must not overlap the divider");
    }
    state.draft.targets[0]=state.draft.targets[1]={};
    state.changed();
    const auto csv=scratch/"custom.csv";
    msa::atomic_text(csv, sampleCsv());
    state.page=Page::Charts;
    selectWorkspace(0);
    loadInsightData(csv);
    waitImport();
    capture(620,500,1.25f);
    mapStudyColumns();
    waitImport();
    capture(620,500,1.5f);
    mappingField(0);
    capture(620,500,1.75f);
    pendingImport->mapping={3,2,4,1,0};
    confirmStudyImport();
    waitImport();
    capture(620,500,2);
    capture(534,345,2);
    capture(651,281,2);
    confirmStudyImport();
    waitImport();
    state.draft.analysisTolerance="1.5";
    state.changed();
    visual.showDifference=true;
    capture(620,500,1);
    selectWorkspace(2);
    capture(620,500,2);
    selectWorkspace(3);
    batch.replace({{csv,"mm",{}},{csv,"in",{}}}, true);
    batch.start(false);
    waitFor([]{batch.poll(); return !batch.busy();});
    for(int i=0;i<3;++i) {batch.tab=i;capture(620,500,1.75f);}
    state.page=Page::Data;
    state.draft.targets[2]={2,"10.000000000001","10.000000000002",""};
    state.changed();
    state.resultTab=0;
    for (auto w : {534.f,620.f,1024.f,1152.f,1280.f,1600.f}) {
        Ui reviewUi;
        frame(reviewUi,w,680,1.5f);
        const auto *conditionLabel=reviewUi.find("condition2");
        require(conditionLabel && conditionLabel->wrap && conditionLabel->text.find("10.000000000001")!=std::string::npos &&
                conditionLabel->text.find("10.000000000002")!=std::string::npos, "precise range");
    }
    state.draft.targets[2]={};
    state.changed();
    state.message=std::string(120,'a')+" 数字无效";
    capture(620,500,1.25f);
    state.detailExpanded=true;
    capture(620,500,1.75f);
    state.page=Page::Options;
    state.showChanges=true;
    capture(620,500,1.25f);
    state.loadedConfig.reset();
    state.rebuildDigest="invalid";
    capture(620,500,1.25f);
    fs::remove(csv);
    require(errors.empty(),std::to_string(errors.size())+" layout issues");
}
void reuse() {
    inputFixture();
    require(state.task.poll().status == msa::TaskStatus::Ready, "deliver terminal result only once");
    Ui retained;
    const auto compareHeight = [&](const char *id, float w, float h, float scale) {
        // Layout reuse must match a fresh measurement after every transition.
        frame(retained, w, h, scale);
        frame(retained, w, h, scale);
        Ui fresh;
        frame(fresh, w, h, scale);
        const auto *actual = retained.find(id);
        const auto *expected = fresh.find(id);
        require(actual && expected && std::abs(actual->scrollMaxOffset - expected->scrollMaxOffset) < .01f,
                std::string("content height changed: ") + id);
        return actual->scrollMaxOffset;
    };
    state.page = Page::Data;
    for (int tab : {0, 1, 2, 0}) {
        state.resultTab = tab;
        compareHeight("result.scroll", 1280, 720, 1.25f);
        compareHeight("generatescroll", 620, 500, 1.5f);
    }
    state.draft.targets[0] = {2, "0", "10"};
    state.changed();
    require(!state.displayedResult(), "hide stale measurements");
    compareHeight("generatescroll", 620, 500, 1.5f);
    state.message = std::string(256, 'x');
    state.detailExpanded = true;
    compareHeight("generatescroll", 620, 500, 1.5f);
    state.draft.targets[0] = {};
    state.changed();
    require(state.validResult(), "restore matching result");
    state.page = Page::Options;
    state.optionsTab = 0;
    for (bool expanded : {false, true, false}) {
        state.advanced = expanded;
        compareHeight("configscroll", 1280, 660, 1.25f);
        compareHeight("configscroll", 1280, 660, 2.f);
    }
    state.optionsTab = 3;
    state.showChanges = true;
    compareHeight("configscroll", 890, 570, 1.5f);
    state.showChanges = false;
    state.draft.csvFormat = 0;
    state.outputChanged();
    compareHeight("configscroll", 890, 570, 1.5f);
    state.page = Page::Help;
    guidance::nav.search();
    const auto all = compareHeight("helpscroll", 890, 510, 1.25f);
    guidance::nav.query = "NoMatchingChapter";
    require(all > compareHeight("helpscroll", 890, 510, 1.25f), "shorter help result list");
    guidance::nav.query = "ndc";
    compareHeight("helpscroll", 890, 510, 2.f);
    guidance::nav.query.clear();
    require(all == compareHeight("helpscroll", 890, 510, 1.25f), "reset help results");
    guidance::nav.back();

    state.page = Page::Charts;
    selectWorkspace(0);
    selectChart(1);
    state.draft.chartDirectory = scratch.u8string();
    state.draft.chartFilename = "图表";
    state.draft.charts.scope = state.draft.charts.resolution = 0;
    state.draft.silentCharts = true;
    std::weak_ptr<const platform::ChartGraphics> previous;
    for (auto format : {platform::ChartFormat::Svg, platform::ChartFormat::Png,
                        platform::ChartFormat::Jpeg, platform::ChartFormat::Pdf}) {
        state.draft.charts.format = static_cast<int>(format);
        state.outputChanged();
        frame(retained, 1024, 680, 1.25f);
        require(chartGraphics == previous.lock(), "browsing must not create the export session");
        exportVisuals();
        require(visual.exporting.busy(), "start chart worker: " + visual.errorText);
        exportVisuals();
        waitFor([] { pollVisuals(); return !visual.exporting.busy(); });
        require(visual.errorText.empty(), visual.errorText);
        const auto &path = visual.lastExportPath;
        require(path.parent_path() == scratch && path.extension() == platform::chart_extension(format)
                && fs::file_size(path) > 100 && fs::remove(path), "chart output");
        if (format == platform::ChartFormat::Svg)
            require(!chartGraphics, "SVG is independent of raster graphics");
        else if (format == platform::ChartFormat::Png) {
            require(bool(chartGraphics), "graphics initialized lazily");
            previous = chartGraphics;
        } else {
            require(!previous.expired() && previous.lock() == chartGraphics, "reused graphics session");
        }
    }
    stopVisuals();
    require(previous.expired() && fs::is_empty(scratch), "no duplicate exports or retained runtime");
    for (int i : {0, 3, 1}) {
        selectChart(i);
        compareHeight("charts.scroll", 1024, 580, 1.25f);
    }
    selectWorkspace(1);
    for (int filter : {0, 1, 2}) {
        visual.comparison.expanded = true;
        visual.comparison.filter = filter;
        compareHeight("charts.scroll", 1024, 580, 1.25f);
    }
    state.page = Page::Logs;
    for (int i = 0; i < 105; ++i)
        state.log("设备编号 " + std::to_string(i) + (i % 5 ? "" : std::string(168, 'A')),
                  i % 7 == 0 ? Level::Error : i % 4 ? Level::Info : Level::Warning,
                  i % 19 ? LogAction::None : LogAction::Settings);
    for (int filter : {0, 1, 2, 0}) {
        state.logFilter = filter;
        const float scale = filter == 0 ? 1.25f : 2.f;
        Ui reference;
        frame(reference, 890, 16000, scale);
        const auto *full = reference.find("logscroll.content");
        require(full && full->frame.height > 0, "full log layout");
        for (float fraction : {0.f, .48f, 1.f}) {
            state.logOffset = full->frame.height * fraction;
            frame(retained, 890, 570, scale);
            const auto *viewport = retained.find("logscroll");
            const auto *part = retained.find("logscroll.content");
            require(viewport && part && std::abs(part->frame.height - full->frame.height) < .1f,
                    "log extent after scrolling");
            for (const auto &entry : state.logs) {
                const auto id = "log." + std::to_string(entry.sequence) + ".wrap";
                const auto *row = reference.find(id);
                if (!row) continue;
                const float top = row->frame.y - full->frame.y;
                if (entry.action == LogAction::None &&
                    (top + row->frame.height < viewport->scrollOffset ||
                     top > viewport->scrollOffset + viewport->frame.height))
                    continue;
                const auto *shown = retained.find(id);
                require(shown && std::abs(shown->frame.y - part->frame.y - top) < .1f,
                        "visible log and focusable actions: " + id);
            }
        }
    }
}
void interactions() {
    state.loadInitial();
    inputFixture();
    Ui u;
    state.navigate(Page::Options);
    frame(u,480,320);
    require(!u.find("footer.status") && u.find("header.status.text")->text=="有未保存的更改",
            "narrow configuration status");
    state.hint("已保留草稿");
    frame(u,480,320);
    require(u.find("header.status.text")->text=="已保留草稿","compact feedback");
    state.saveError="无法写入配置";
    frame(u,480,320);
    require(u.find("header.status.text")->text=="配置保存失败","save failure takes priority");
    state.saveError.clear();
    state.footerEntered-=footerHintDuration;
    frame(u,480,320);
    require(u.find("header.status.text")->text=="有未保存的更改","restore persistent status");
    state.navigate(Page::Data);
    state.hint("已复制读数");
    frame(u,480,320);
    require(u.find("header.status.text")->text=="已复制读数","compact copy feedback");
    frame(u,1280,820);
    require(u.find("footer.status")->text=="已复制读数" &&
            u.find("header.status.text")->text=="模拟数据已生成","wide feedback");
    state.footerMessage.clear();
    state.navigate(Page::Options);
    state.optionsTab=fileOptionsTab;
    const auto names = state.draft;
    state.draft.chartFilename="测量.png";
    state.draft.reportFilename="报告.html";
    state.draft.filename.clear();
    state.draft.importFilename.clear();
    state.outputChanged();
    frame(u);
    require(u.find("import.filename.preview")->text=="导入时浏览文件" &&
            u.find("filename.preview")->text.find("导出名称")!=std::string::npos &&
            u.find("chart.filename.preview")->text.find("扩展名")!=std::string::npos &&
            u.find("report.filename.preview")->text.find("扩展名")!=std::string::npos,
            "filename validation follows the selected destination");
    state.draft=names;
    state.outputChanged();
    state.optionsTab=0;
    state.navigate(Page::Data);
    state.generateOffset=104;
    frame(u,620,500);
    click(u,"data.review.bg");
    require(state.resultVisible && state.generateOffset>400 && state.resultTab==0,"one click review");
    frame(u,620,500);
    click(u,"data.review.bg");
    require(!state.resultVisible && state.generateOffset==104,"return from review");
    frame(u,1280,820);
    require(!u.find("data.review.bg"),"wide layout already has results");
    click(u,"result.compare.bg");
    frame(u);
    require(state.page==Page::Charts && visual.comparing && visual.comparison.data,"compare directly");
    visual.comparison.expanded=true;
    visual.comparison.filter=2;
    visual.offset=615;
    frame(u);
    require(u.find("compare.locate.0"), "outside subgroup");
    click(u,"compare.locate.0");
    frame(u);
    require(!visual.comparing && visual.returnToDetail && visual.preview.inspection.pinned>=0,"linked point");
    click(u,"charts.back.detail.bg");
    frame(u);
    require(visual.comparing && visual.comparison.expanded && visual.comparison.filter==2 &&
        visual.offset==615 && visual.comparison.focusCell==0,"restore filter and offset");
    selectWorkspace(0);
    const auto matrix=state.result->matrix;
    selectChart(1);
    auto &edits=chartEdits();
    edits.lower[1]="10";
    edits.editDirty[1]=edits.editDirty[2]=true;
    edits.lower[2]="invalid";
    require(!applyAllChartEdits() && !edits.editors[1].y_min,"atomic editors");
    edits.lower[2]="9.2";
    require(applyAllChartEdits(),"apply drafts");
    selectChart(1);
    frame(u);
    require(visual.preview.scene->omitted>0,"omitted readings");
    click(u,"chart.auto.bg");
    frame(u);
    require(visual.preview.scene->omitted==0 && edits.editors[1].y_min==10,"temporary range");
    undoChartAction();
    require(!edits.editors[1].y_min && edits.editDirty[1],"undo editor group");
    require(matrix==state.result->matrix,"immutable readings");
    selectChart(6);
    frame(u);
    require(visual.preview.scene->histogram_mean.has_value(),"exact mean");
    const auto generation=visual.preview.generation;
    frame(u);
    require(visual.preview.generation==generation,"unchanged scene cache");
    eui::KeyEvent key{};
    key.key=eui::InputKey::Right;
    require(inspectByKey(generation,key) && visual.preview.inspection.pinned==0,"keyboard readings");
    key.key=eui::InputKey::Escape;
    require(inspectByKey(generation,key) && visual.preview.inspection.active()<0,"escape reading");
    state.page=Page::Help;
    key.key=eui::InputKey::F;
    key.modifiers.control=true;
    appKeyEvent(key);
    frame(u);
    require(guidance::nav.searching && !guidance::matches("GRR").empty() &&
            !guidance::matches("编码").empty() && !guidance::matches("约束冲突").empty(),"help search");
    guidance::nav.visit(5,"help.charts");
    guidance::nav.back();
    require(guidance::nav.searching,"search return");
    frame(u);
    key.key=eui::InputKey::Escape;
    key.modifiers.control=false;
    auto *inputHit=u.find("help.search.hit");
    require(inputHit && inputHit->onKeyEvent,"search input key handler");
    auto &editorState=u.state<components::input_detail::InputModel::InputState>("help.search");
    editorState.compositionText="jian";
    inputHit->onKeyEvent(key);
    require(guidance::nav.searching,"IME keeps search panel");
    editorState.compositionText.clear();
    require(inputHit->onKeyEvent(key) && !guidance::nav.searching,"escape from search input");
    frame(u);
    key.modifiers.control=true;
    state.page=Page::Options;
    state.motion=true;
    const auto t=Clock::now();
    state.toggleSearchBudget(t);
    const float mid=state.searchBudgetProgress(t+std::chrono::milliseconds(63));
    state.toggleSearchBudget(t+std::chrono::milliseconds(63));
    require(mid>0 && mid<1 && state.searchBudgetProgress(t+std::chrono::milliseconds(63))==mid &&
        state.searchBudgetProgress(t+std::chrono::milliseconds(400))==0,"continuous reversal");
    applyMotionPreference(false);
    frame(u);
    key.key=eui::InputKey::S;
    appKeyEvent(key);
    appKeyEvent(key);
    waitFor([] {pollSettings();return !saveJob.busy();});
    require(state.saveError.empty() && !state.configDirty,"single save: "+state.saveError);
    fs::remove(msa::config_path());
    auto actionCount=0;
    auto once=fileCommand(u,[&]{++actionCount;},"one");
    once();once();
    require(actionCount==1,"file dialog latch");
    const auto csv=scratch/"six.csv";
    msa::atomic_text(csv,"1,2,3,4,5\n2,3,4,5,6\n1,2,3,4,5\n2,3,4,5,6\n1,2,3,4,5\n2,3,4,5,6\n");
    loadInsightData(csv);
    waitImport();
    frame(u);
    require(pendingImport && pendingImport->step==ImportStep::Design,"six row choice");
    click(u,"import.panel.design.0");
    frame(u);
    clicks(u,"import.panel.confirm.bg");
    waitImport();
    require(pendingImport && pendingImport->step==ImportStep::Preview,"no double accept");
    key.key=eui::InputKey::Escape;
    key.modifiers.control=false;
    appKeyEvent(key);
    frame(u);
    require(!pendingImport && !u.find("import.panel.backdrop"),"no motion mask");
    loadInsightData(csv);
    cancelStudyImport();
    waitImport();
    require(!pendingImport, "cancelled read cannot reopen the panel");
    fs::remove(csv);
    state.page=Page::Data;
    state.draft.usl="8";
    state.changed();
    state.start();
    locateIssue();
    require(state.focusRequest=="usl.hit","field location");
    const auto verifyFocus = [&](std::string label, const std::string &target) {
        openIssue(findIssueTarget(label, {}));
        frame(u,651,281,2);
        auto *hit = u.find(target);
        require(hit && hit->focusable && !hit->disabled && hit->onFrame,"focus target " + target);
        hit->onFrame(0.f);
        const auto *view = u.find(state.page==Page::Options ? "configscroll" : "generatescroll");
        require(view!=nullptr,"scroll container");
        const float offset = state.page==Page::Options ? state.configOffset : state.generateOffset;
        const float y = hit->frame.y-view->frame.y-offset;
        require(y>=-.5f && y + hit->frame.height <= view->frame.height+.5f,"reveal " + target);
    };
    state.inputFocus="usl.hit";
    verifyFocus("usl","usl.hit");
    verifyFocus("最低部件跨度","part.span.hit");
    verifyFocus("置信水平","analysis.confidence.level.hit");
    verifyFocus("显著性水平","analysis.alpha.hit");
    verifyFocus("搜索次数","attempts.hit");
    verifyFocus("搜索秒数","timeout.hit");
    verifyFocus("部件数","parts.minus.bg");
    verifyFocus("操作员数","operators.hit.1");
    verifyFocus("operator.name.3","operator.name.3.hit");
    verifyFocus("正态","normality.hit");
    verifyFocus("运行顺序随机数种子","runorder.seed.hit");
    verifyFocus("图表导出目录","chart.directory.hit");
    verifyFocus("测量数据导出名称","filename.hit");
    verifyFocus("方法对比报告导出目录","report.directory.hit");
    verifyFocus("GRR_pct","target2.mode");
    state.draft.usl="11";
    state.changed();
    state.start();
    state.draft.usl="12";
    state.changed();
    finishSearch();
    require(!state.validResult() && state.status==Status::Ready,"ignore late result");
    state.draft.usl="11";
    state.changed();
    state.draft.targets[2]={1,"3.1415926535","","0"};
    state.draft.attempts="2";
    state.changed();
    state.start();
    finishSearch();
    require(state.status==Status::SearchFailed && primaryRejection(),"structured search error");
    state.draft.attempts="1000000";
    state.changed();
    state.start();
    state.requestCancel();
    finishSearch();
    require(state.status==Status::Cancelled && state.diagnostics.is_null(),"cancel");
    state.start();
    state.stop();
    state.status=Status::Ready;
    require(wakes.load()>0,"worker notifications");
    std::promise<void> release;
    auto gate=release.get_future();
    dataWrite.start([token=std::move(gate)]() mutable {
        if (token.wait_for(std::chrono::seconds(5))!=std::future_status::ready)
            throw std::runtime_error("close blocked");
        return DataWrite{};
    });
    require(deferClose() && deferClose() && closing,"close deferred");
    frame(u,620,500,1.25f);
    require(u.find("closing.status") && dataWrite.busy(),"responsive close");
    release.set_value();
    waitFor([]{pollDataWrite();return !dataWrite.busy();});
    frame(u,620,500,1.25f);
    require(!closing && !deferClose(),"close after write");
}
}
int main(int argc,char **argv) {
    using namespace desktop_checks;
    try {
        if (argc!=2) return 2;
        TestWorkspace workspace;
        gui::initializeFont();
        state.motion=false;
        state.loadedConfig=msa::default_config();
        const std::string group=argv[1];
        if (group=="desktop_workflow") workflow();
        else if(group=="desktop_empty") emptyStates();
        else if(group=="desktop_layout") layouts();
        else if(group=="desktop_reuse") reuse();
        else if(group=="desktop_interaction") interactions();
        else if(group=="desktop_motion") motionChecks();
        else if(group=="desktop_render") renderedMotion();
        else return 2;
        stopVisuals();
        state.stop();
        require(fs::is_empty(scratch), "unexpected files in test directory");
        std::cout<<group<<" passed, frames="<<frames<<" wakes="<<wakes.load()<<'\n';
        return 0;
    } catch(const std::exception &e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
