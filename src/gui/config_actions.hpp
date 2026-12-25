#pragma once
BackgroundJob<Json> saveJob;
void saveFailed(const std::exception &e) {
    state.saveError = e.what();
    state.saveField.clear();
    if (const auto *validation = dynamic_cast<const msa::ConfigError *>(&e))
        state.saveField = validation->field;
    state.configOffset = 0;
    state.detailExpanded = false;
    state.feedback("配置未保存", state.saveError, Level::Error, LogAction::Settings);
}
void saveSettings() {
    if (state.busy() || !state.configDirty || !state.loadedConfig || saveJob.busy()) return;
    try {
        const auto cfg = native_ui::to_config(state.draft);
        saveJob.start([cfg, before = state.loadedConfig] {
            msa::save_config(cfg, before);
            return cfg;
        });
        state.hint("正在保存公共配置…");
    } catch (const std::exception &e) { saveFailed(e); }
}
void pollSettings() {
    if (!saveJob.ready()) return;
    try {
        auto saved = saveJob.take();
        // A user can keep typing while a slow filesystem is committing the snapshot.
        state.loadedConfig = saved;
        state.syncDirty();
        if (!state.configDirty) {
            state.draft.operatorNames = saved.at("design").at("operator_names").get<decltype(state.draft.operatorNames)>();
            state.draft.importFilename = saved.at("input").at("filename");
            const auto &output = saved.at("output");
            state.draft.filename = output.at("filename");
            state.draft.chartFilename = output.at("charts").at("filename");
            state.draft.reportFilename = output.at("comparison_report").at("filename");
            state.undoDraft.reset();
            state.showChanges = false;
        }
        state.saveError.clear();
        state.feedback(state.configDirty ? "已保存，后续编辑尚未保存" : "配置已保存",
                       "配置已保存至 " + msa::config_path().u8string());
    } catch (const std::exception &e) { saveFailed(e); }
}
void reloadSettings() {
    if (state.busy() || saveJob.busy()) return;
    try {
        const bool dirty = state.configDirty;
        const auto disk = msa::load_config();
        state.loadedConfig = disk;
        state.rebuildDigest.clear();
        state.saveError.clear();
        state.message.clear();
        if (!dirty) {
            state.draft = native_ui::from_config(disk);
            state.changed();
        } else state.syncDirty();
        state.showChanges = state.configDirty;
        state.configOffset = 0;
        state.feedback(state.configDirty ? "已重读磁盘，草稿已保留" : "已重新载入配置");
    } catch (const std::exception &e) {
        state.loadedConfig.reset();
        state.configDirty = true;
        state.rebuildDigest.clear();
        saveFailed(e);
    }
}
void useSavedSettings() {
    if (!state.loadedConfig || !state.configDirty || saveJob.busy() || state.busy()) return;
    state.undoDraft = state.draft;
    state.draft = native_ui::from_config(*state.loadedConfig);
    state.changed();
    state.showChanges = false;
    state.feedback("已采用磁盘配置，可撤销");
}
void requestRebuild() {
    if (state.loadedConfig || state.busy() || saveJob.busy()) return;
    try {
        if (state.rebuildDigest.empty()) {
            state.rebuildDigest = msa::invalid_config_digest();
            if (state.rebuildDigest.empty()) reloadSettings();
            return;
        }
        const auto digest = std::exchange(state.rebuildDigest, {});
        const auto backup = msa::rebuild_config(digest);
        reloadSettings();
        state.feedback("已重建默认配置，草稿已保留", "原文件完整备份至 " + backup.u8string());
    } catch (const std::exception &e) {
        state.rebuildDigest.clear();
        saveFailed(e);
    }
}
void configActions(Ui &u, float w) {
    if (!state.loadedConfig) {
        section(u, "config.recovery", "公共配置无法读取", w, [&](float c) {
            const bool confirm = !state.rebuildDigest.empty();
            paragraph(u, "config.recovery.info", confirm
                  ? "确认重建会在同一目录完整备份无法读取的文件，再写入默认配置。本次表单继续保留。"
                  : "原文件已保留。可在外部修正后重新载入，或备份后重建默认配置。", c, fieldInk, 18);
            u.row("config.recovery.actions").gap(10).content([&] {
                button(u, "config.reload", "重新载入", 112, reloadSettings, true);
                if (confirm) button(u, "config.rebuild.cancel", "取消", 78, [] { state.rebuildDigest.clear(); });
                button(u, confirm ? "config.rebuild.confirm" : "config.rebuild",
                       confirm ? "确认备份并重建" : "重建默认配置", 158, requestRebuild);
            }).build();
        });
        return;
    }
    if (state.saveError.empty() && !state.showChanges) return;
    section(u, "config.changes", "配置核对", w, [&](float c) {
        if (state.saveError.empty() && !state.configDirty) {
            emptyState(u, "config.unmodified", c, 204, searchIllustration(), "没有配置差异",
                       "当前设置与已载入的配置一致。", [&] {
                button(u, "config.close", "收起差异", 124, [] {
                    state.showChanges = false;
                    state.configOffset = 0;
                });
                button(u, "config.reload", "重新载入", 124, reloadSettings, false, saveJob.busy());
                if (state.undoDraft)
                    button(u, "config.undo", "撤销替换", 124, [] { state.restoreDraft(); }, false, saveJob.busy());
            });
            return;
        }
        u.row("config.actions").gap(8).content([&] {
            const float bw = std::min(145.f, (c - 16) / 3);
            button(u, "config.reload", "重新载入", bw, reloadSettings, false, saveJob.busy());
            button(u, "config.use.saved", "采用磁盘值", bw, useSavedSettings, false, saveJob.busy() || !state.configDirty);
            if (state.undoDraft)
                button(u, "config.undo", "撤销替换", bw, [] { state.restoreDraft(); }, false, saveJob.busy());
        }).build();
        if (state.showChanges) {
            if (!state.changes.invalid.empty())
                paragraph(u, "config.changes.invalid", state.changes.invalid, c, levelColor(Level::Error), 17);
            else if (!state.changes.lines.empty()) {
                paragraph(u, "config.changes.caption", "已载入值  →  当前草稿。重新载入会保留未保存的草稿。", c, accentInk, 17);
                int i = 0;
                for (const auto &difference : state.changes.lines)
                    paragraph(u, "config.change." + std::to_string(++i), difference, c, ink, 17);
            }
        }
    });
}
