#pragma once

// Leave room for the card insets and the bottom of the scroll view.
float emptyCardHeight(float viewport) {
    return std::clamp(viewport - 40 - sectionGap, 180.f, 300.f);
}

// Reuse the same composition for a missing data source and a filter with no matches.
// Keep the illustration on a few fixed sizes so resizing doesn't churn the SVG cache.
void emptyState(Ui &u, const std::string &id, float w, float height, const std::string &illustration,
                const std::string &title, const std::string &hint, const std::function<void()> &actions = {}) {
    const bool compact = height < 190;
    const float size = height >= 276 ? 112.f : height >= 220 ? 74.f : height >= 180 ? 56.f : 34.f;
    const float copyWidth = std::min(w - 24, 640.f);
    u.column(id)
        .width(w)
        .minHeight(height)
        .gap(compact ? 4.f : 8.f)
        .alignItems(eui::Align::CENTER)
        .justifyContent(eui::Align::CENTER)
        .content([&] {
            platform::icons::draw(u, id + ".icon", illustration, size, state.pixelScale);
            const auto caption = [&](const char *suffix, const std::string &value, float fontSize,
                                     const char *color) {
                u.text(id + suffix).width(copyWidth).text(value).fontSize(fontSize).lineHeight(fontSize * 1.35f)
                    .wrap().maxWidth(copyWidth).color(color)
                    .horizontalAlign(eui::HorizontalAlign::Center).build();
            };
            caption(".title", title, 22, ink);
            caption(".hint", hint, labelFont, muted);
            if (actions)
                u.row(id + ".actions").gap(10).content(actions).build();
        }).build();
}

void pendingGeneration(Ui &u, const std::string &id, float w, float height,
                       const std::string &illustration, const char *hint) {
    const bool cancelling = state.status == Status::Cancelling;
    emptyState(u, id, w, height, illustration, cancelling ? "正在取消生成" : "正在生成测量记录",
               cancelling ? "取消后可调整设置，再次生成数据。" : hint);
}

const std::string &sheetIllustration() {
    // 仅用空白工作表与导入箭头提示下一步，不在预览区模拟测量结果。
    static const std::string illustration = R"svg(
<svg width="144" height="144" viewBox="0 0 144 144" xmlns="http://www.w3.org/2000/svg">
  <circle cx="72" cy="72" r="62" fill="#EFF4FF"/>
  <path d="M13 54h8m-4-4v8m100-27h10m-5-5v10M24 112h6m-3-3v6"
        fill="none" stroke="#94AFE9" stroke-width="2" stroke-linecap="round"/>
  <circle cx="114" cy="116" r="2.6" fill="#7BCAC2"/>
  <circle cx="37" cy="25" r="2.4" fill="#7BCAC2"/>
  <rect x="47" y="30" width="63" height="76" rx="9" fill="#D7E4FF" stroke="#9DB5F1" stroke-width="2"/>
  <rect x="31" y="41" width="66" height="75" rx="9" fill="#FFFFFF" stroke="#315BD7" stroke-width="2.6"/>
  <path d="M32 60V50q0-8 8-8h48q8 0 8 8v10Z" fill="#315BD7"/>
  <path d="M42 51h12m6 0h4" fill="none" stroke="#FFFFFF" stroke-width="3" stroke-linecap="round"/>
  <g fill="none" stroke="#ADC4F2" stroke-width="1.8">
    <rect x="42" y="71" width="44" height="34" rx="3"/>
    <path d="M42 82h44M42 94h44M56 71v34M71 71v34"/>
  </g>
  <circle cx="102" cy="86" r="24" fill="#0E9485" stroke="#FFFFFF" stroke-width="4"/>
  <path d="M102 75v16m-7-7 7 7 7-7m-16 13h18" fill="none" stroke="#FFFFFF"
        stroke-width="3.2" stroke-linecap="round" stroke-linejoin="round"/>
</svg>)svg";
    return illustration;
}

const std::string &searchIllustration() {
    static const std::string illustration = R"svg(
<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 128 128">
  <circle cx="64" cy="64" r="57" fill="#F0F5FF"/>
  <g fill="none" stroke-linecap="round" stroke-linejoin="round">
    <path d="M17 45h10m-5-5v10M93 31h12m-6-6v12M21 93h9" stroke="#94AFE9" stroke-width="2.4"/>
    <rect x="34" y="25" width="57" height="75" rx="8" fill="#D7E4FF" stroke="#9DB5F1" stroke-width="2"/>
    <rect x="28" y="31" width="57" height="74" rx="8" fill="#FFFFFF" stroke="#315BD7" stroke-width="3"/>
    <path d="M41 46h22m-22 11h30M41 69h12m-12 11h9" stroke="#93AFE9" stroke-width="3.4"/>
    <path d="M41 46h18" stroke="#315BD7" stroke-width="3.4"/>
    <path d="m94 91 13 13" stroke="#315BD7" stroke-width="8"/>
    <circle cx="80" cy="77" r="23" fill="#C1F2E7" stroke="#FFFFFF" stroke-width="6"/>
    <circle cx="80" cy="77" r="20" stroke="#0E9485" stroke-width="4"/>
    <path d="M69 77q1-10 11-11" stroke="#FFFFFF" stroke-width="4"/>
  </g>
</svg>)svg";
    return illustration;
}
