#pragma once
void safe(std::function<void()> fn) {
    try {
        fn();
    } catch (const std::exception &e) {
        state.message = e.what();
        state.feedback("操作失败，请查看日志", state.message, Level::Error);
    }
}
#include "config_actions.hpp"
void protectExportSources(const std::filesystem::path &path);
void writeFailed(const std::exception &e) {
    state.dataExportError = std::string("导出失败：") + e.what();
    state.feedback("测量数据导出失败", state.dataExportError, Level::Error);
}
void pollDataWrite() {
    if (!dataWrite.ready()) return;
    try {
        auto saved = dataWrite.take();
        if (state.result && state.result->export_study == saved.identity) {
            state.lastReceipt = std::move(saved.receipt);
            state.lastOutput = std::move(saved.settings);
            state.lastExportPath = saved.path;
            state.dataExportError.clear();
        }
        state.saved("测量数据已导出并复验", saved.path);
    } catch (const std::exception &e) { writeFailed(e); }
}
void exportData() {
    if (!state.validResult() || dataWrite.busy())
        return;
    try {
        const auto &snapshot = *state.result;
        auto settings = native_ui::data_output_config(state.draft);
        const auto now = std::chrono::system_clock::now();
        std::optional<platform::SaveTarget> target;
        if (state.draft.silentCsv) {
            if (settings.at("existing_file") == "overwrite")
                protectExportSources(msa::configured_data_path(snapshot, settings, now));
        } else {
            target = platform::chooseExportPath(msa::configured_data_path(snapshot, settings, now),
                state.draft.dataFileType == 1 ? platform::ExportKind::Xlsx : platform::ExportKind::Csv);
            if (!target) return;
            protectExportSources(target->path);
            settings["file_type"] = target->format == platform::ExportKind::Xlsx ? "xlsx" : "csv";
        }
        dataWrite.start([snapshot, settings, target, now] {
            DataWrite saved;
            saved.identity = snapshot.export_study;
            saved.settings = settings;
            if (target) {
                msa::export_data(snapshot, target->path, settings, target->policy, &saved.receipt);
                saved.path = target->path;
            } else {
                saved.path = msa::export_configured_data(snapshot, settings, now, {}, {}, &saved.receipt);
            }
            return saved;
        });
        state.hint("正在导出并复验测量数据…");
    } catch (const std::exception &e) { writeFailed(e); }
}
