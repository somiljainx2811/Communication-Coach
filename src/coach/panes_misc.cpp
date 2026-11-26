// panes_misc.cpp - the session list, settings page, dialogs, menus, toasts.

#include <algorithm>
#include <cmath>

#include "coach/app.h"
#include "coach/export.h"

namespace coach::coach {

namespace {
std::string Progressive(const data::SessionRow& r) {
    json p = json::parse(r.progress, nullptr, false);
    const Kind k = KindFromKey(r.kind);
    if (k == Kind::Learn && p.is_object()) {
        int done = p.contains("done") && p["done"].is_array() ? static_cast<int>(p["done"].size()) : 0;
        return "Unit " + std::to_string(p.value("unit", 0) + 1) + "  ·  " + std::to_string(done) + " done";
    }
    if (k == Kind::Quiz && p.is_object() && p.value("quiz_total", 0) > 0)
        return std::to_string(p.value("quiz_correct", 0)) + " / " + std::to_string(p.value("quiz_total", 0)) + " correct";
    return std::to_string(r.message_count) + (r.message_count == 1 ? " message" : " messages");
}
}  // namespace

// ---- sessions list -------------------------------------------------------------------------------------------

void AppCore::DrawSessionsPanel(const Frame& f, float x, float y, float w, float h, bool interact) {
    ::coach::UiRenderer& ui = *f.ui;
    const theme::Palette& pal = *f.pal;
    const bool hot = interact && Over(raw_in_, x, y, w, h);
    const ::coach::UiInput in = Masked(raw_in_, hot);
    const float pad = 14.0f, cw = w - pad * 2.0f, cx = x + pad;
    const int hid = 400000;
    const int64_t now = static_cast<int64_t>(std::time(nullptr));

    ui.DrawText(cx, y + 16.0f, "Sessions", pal.text_primary, type::kMd, Face::Bold);
    if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid, cx + cw - 92.0f, y + 10.0f, 92, 32, "+ New", widgets::ButtonStyle::Primary), in, f.dt)) OpenNewSessionDialog();

    // language filter
    std::vector<std::string> codes;
    for (const data::SessionRow& r : sessions_) if (std::find(codes.begin(), codes.end(), r.language) == codes.end()) codes.push_back(r.language);
    float fx = 0.0f, fy = 0.0f;
    float list_top = y + 52.0f;
    if (codes.size() > 1) {
        std::vector<std::string> labels = {"All"};
        for (const std::string& c : codes) labels.push_back(FindLanguage(c).name);
        for (size_t i = 0; i < labels.size(); ++i) {
            float chw = ui.MeasureText(labels[i], type::kXs, Face::Bold) + 22.0f;
            if (fx > 0 && fx + chw > cw) { fx = 0; fy += 30.0f; }
            const bool sel = i == 0 ? list_filter_.empty() : list_filter_ == codes[i - 1];
            float ow = 0;
            if (DrawChip(f, hid + 10 + static_cast<int>(i), cx + fx, y + 52.0f + fy, 24.0f, labels[i], sel, in, &ow, type::kXs)) list_filter_ = i == 0 ? "" : codes[i - 1];
            fx += chw + 6.0f;
        }
        list_top += fy + 32.0f;
    }

    const float footer_h = 92.0f;
    const float list_h = std::max(60.0f, y + h - footer_h - list_top);
    widgets::ScrollState& sc = panel_scroll_[1];
    scroller_.Begin(ui, sc, x, list_top, w, list_h, in, f.wheel);
    float cy = list_top - sc.offset.value + 4.0f;
    int shown = 0;
    for (const data::SessionRow& r : sessions_) {
        if (!list_filter_.empty() && r.language != list_filter_) continue;
        ++shown;
        const float rh = 70.0f;
        const Language& L = FindLanguage(r.language);
        const int open_id = dock_.FindPanel(PanelKind::Session, r.id);
        const bool is_open = open_id != 0;
        DockNode* leaf = is_open ? dock_.LeafOf(open_id) : nullptr;
        const bool active = leaf && leaf->active == open_id;
        const bool visible = cy + rh >= list_top && cy <= list_top + list_h;
        const bool row_hot = visible && Over(in, cx, cy, cw, rh) && Over(in, x, list_top, w, list_h);
        const bool del_hot = row_hot && Over(in, cx + cw - 30.0f, cy + 6.0f, 24.0f, 24.0f);
        float t = f.hover->Track(hid + 100 + static_cast<int>(r.id % 5000), row_hot, f.dt);
        ui.DrawRoundedRect(cx, cy, cw, rh, 12.0f, ::coach::LerpColor(active ? pal.accent_soft : pal.surface, pal.surface_hover, t * 0.8f));
        if (is_open) ui.DrawRoundedRect(cx, cy + 10.0f, 3.0f, rh - 20.0f, 1.5f, active ? pal.accent : pal.text_faint);
        ui.DrawText(cx + 14.0f, cy + 10.0f, text::Ellipsize(ui, r.title, cw - 70.0f, type::kSm, Face::Bold), pal.text_primary, type::kSm, Face::Bold);
        const int li = std::clamp(r.level_index, 0, static_cast<int>(L.levels.size()) - 1);
        ui.DrawText(cx + 14.0f, cy + 29.0f, text::Ellipsize(ui, std::string(L.name) + "  ·  " + L.levels[static_cast<size_t>(li)] + "  ·  " + InfoFor(KindFromKey(r.kind)).label, cw - 28.0f, type::kXs), pal.text_muted, type::kXs);
        ui.DrawText(cx + 14.0f, cy + 47.0f, Progressive(r), pal.text_faint, type::kXs);
        std::string when = RelativeTime(r.updated_at, now);
        if (row_hot) ui.DrawText(cx + cw - 22.0f, cy + 9.0f, "\xC3\x97", del_hot ? pal.danger : pal.text_muted, type::kMd);
        else ui.DrawText(cx + cw - 14.0f - ui.MeasureText(when, type::kXs), cy + 10.0f, when, pal.text_faint, type::kXs);
        if (row_hot && in.clicked) {
            if (del_hot) { modal_ = ModalKind::ConfirmDelete; modal_session_ = r.id; }
            else OpenSession(r.id, is_open ? nullptr : SessionTargetLeaf());
        }
        cy += rh + 8.0f;
    }
    if (sessions_.empty()) {
        float ty = cy + 20.0f;
        ty += DrawWrapped(ui, cx, ty, cw, "No sessions yet.", pal.text_primary, type::kBody, Face::Bold) + 6.0f;
        ty += DrawWrapped(ui, cx, ty, cw, "A session is one thing you are working on - a course, a conversation, a scene. Each keeps its own progress, and you can have as many as you like.", pal.text_muted, type::kSm) + 14.0f;
        if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 1, cx, ty, cw, 40, "Start your first session", widgets::ButtonStyle::Primary), in, f.dt)) OpenNewSessionDialog();
        cy = ty + 50.0f;
    } else if (shown == 0) {
        cy += DrawWrapped(ui, cx, cy + 10.0f, cw, "No sessions in this language.", pal.text_muted, type::kSm);
    }
    scroller_.End(ui, pal, sc, cy - (list_top - sc.offset.value) + 10.0f, f.dt);

    // footer: practice stats, connection, voice
    const float fy0 = y + h - footer_h;
    ui.DrawRect(x, fy0, w, 1.0f, pal.border_soft);
    const int streak = db_.StreakDays(), today = db_.UserMessagesToday();
    ui.DrawText(cx, fy0 + 12.0f, std::to_string(streak) + (streak == 1 ? " day streak" : " day streak") + "  ·  " + std::to_string(today) + " sent today", pal.text_muted, type::kXs);
    ui.DrawCircle(cx + 5.0f, fy0 + 40.0f, 4.0f, ollama_ok_ ? pal.success : pal.danger);
    std::string st = ollama_ok_ ? "Ollama connected  ·  " + std::to_string(models_.size()) + (models_.size() == 1 ? " model" : " models") : "Ollama offline";
    ui.DrawText(cx + 16.0f, fy0 + 33.0f, st, pal.text_primary, type::kXs);
    if (!ollama_ok_ && widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 2, cx + cw - 64.0f, fy0 + 28.0f, 64, 22, "Retry", widgets::ButtonStyle::Secondary), in, f.dt)) Reconnect();
    ui.DrawCircle(cx + 5.0f, fy0 + 62.0f, 4.0f, voice_.state() == speech::VoiceService::State::Neural ? pal.success : (voice_.state() == speech::VoiceService::State::Starting ? pal.warning : pal.text_faint));
    ui.DrawText(cx + 16.0f, fy0 + 55.0f, text::Ellipsize(ui, voice_.StatusText(), cw - 20.0f, type::kXs), pal.text_muted, type::kXs);
}

// ---- settings --------------------------------------------------------------------------------------------------------

void AppCore::DrawSettingsPanel(const Frame& f, float x, float y, float w, float h, bool interact) {
    ::coach::UiRenderer& ui = *f.ui;
    const theme::Palette& pal = *f.pal;
    const bool hot = interact && Over(raw_in_, x, y, w, h);
    const ::coach::UiInput in = Masked(raw_in_, hot);
    const float cw = std::min(w - 36.0f, 680.0f), cx = x + (w - cw) * 0.5f;
    const int hid = 410000;
    widgets::ScrollState& sc = panel_scroll_[2];
    scroller_.Begin(ui, sc, x, y, w, h, in, f.wheel);
    float cy = y - sc.offset.value + 18.0f;
    auto heading = [&](const std::string& s) { ui.DrawText(cx, cy, s, pal.accent_text, type::kXs, Face::Bold); cy += 22.0f; };
    auto para = [&](const std::string& s, ::coach::UiColor c = {0, 0, 0, -1}) {
        if (c.a < 0) c = pal.text_muted;
        cy += DrawWrapped(ui, cx, cy, cw, s, c, type::kSm) + 8.0f;
    };

    ui.DrawText(cx, cy, "Settings", pal.text_primary, type::kXl, Face::Bold);
    cy += 46.0f;

    heading("APPEARANCE");
    if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid, cx, cy, 190, 34, dark() ? "Switch to light theme" : "Switch to dark theme"), in, f.dt)) ToggleTheme();
    cy += 56.0f;

    heading("MODEL (OLLAMA)");
    para(ollama_ok_ ? "Connected to " + svc_.host + ":" + std::to_string(svc_.port) + ". Click a model to use it by default." : "Not connected: " + ollama_error_ + "  Start it with `ollama serve`.", ollama_ok_ ? pal.text_muted : pal.warning);
    if (!ollama_ok_ && widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 1, cx, cy, 110, 30, "Retry now"), in, f.dt)) Reconnect();
    if (!ollama_ok_) cy += 42.0f;
    const std::string chosen = ModelFor("en");
    for (size_t i = 0; i < models_.size(); ++i) {
        bool hov = Over(in, cx, cy, cw, 34.0f);
        float t = f.hover->Track(hid + 20 + static_cast<int>(i), hov, f.dt);
        const bool sel = models_[i] == db_.GetSetting("model", chosen);
        ui.DrawRoundedRect(cx, cy, cw, 34.0f, 9.0f, ::coach::LerpColor(sel ? pal.accent_soft : pal.surface, pal.surface_hover, t * 0.7f));
        ui.DrawText(cx + 14.0f, cy + 10.0f, models_[i], pal.text_primary, type::kSm, sel ? Face::Bold : Face::Regular);
        if (sel) ui.DrawText(cx + cw - 70.0f, cy + 11.0f, "\xE2\x9C\x93 default", pal.accent_text, type::kXs, Face::Bold);
        if (hov && in.clicked) { db_.SetSetting("model", models_[i]); Toast("Default model: " + models_[i]); }
        cy += 38.0f;
    }
    if (ollama_ok_ && models_.empty()) para("No models installed yet. Run:  ollama pull llama3.2:3b", pal.warning);
    cy += 4.0f;
    para("Tip: small models (3B) are fine for English and European languages. For Japanese and Chinese use a larger Qwen model (for example `ollama pull qwen2.5:7b`) - it is chosen automatically for those languages when installed.");
    cy += 8.0f;

    heading("LISTENING (VOICES)");
    para(voice_.StatusText());
    if (voice_.state() != speech::VoiceService::State::Neural)
        para("For natural voices (and correct Japanese and Chinese), run scripts/setup-voices.sh once, then restart the app. It installs local neural voices (Kokoro for most languages, Piper for German and Russian).", pal.text_muted);
    {
        const bool online = voice_.online();
        if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 2, cx, cy, 320, 32, online ? "Online voices: ON (click to turn off)" : "Online voices: off (click to turn on)", online ? widgets::ButtonStyle::Primary : widgets::ButtonStyle::Secondary), in, f.dt)) {
            db_.SetSetting("voice_online", online ? "0" : "1");
            voice_.Restart(!online);
            Toast(online ? "Online voices off" : "Online voices on (needs `pip install edge-tts` in the voice environment)");
        }
        cy += 40.0f;
        para("Online voices use Microsoft's speech service: the text you listen to is sent to it. Everything else stays on this computer.", pal.text_faint);
    }
    // per-language voice choice with preview
    {
        float fx = 0.0f, fy = 0.0f;
        for (const Language& L : AllLanguages()) {
            float chw = ui.MeasureText(L.name, type::kXs, Face::Bold) + 22.0f;
            if (fx > 0 && fx + chw > cw) { fx = 0; fy += 30.0f; }
            float ow = 0;
            if (DrawChip(f, hid + 40 + LanguageIndex(L.code), cx + fx, cy + fy, 24.0f, L.name, settings_voice_lang_ == L.code, in, &ow, type::kXs)) settings_voice_lang_ = L.code;
            fx += chw + 6.0f;
        }
        cy += fy + 36.0f;
        std::vector<speech::VoiceInfo> vs = voice_.Voices(settings_voice_lang_);
        bool has_neural = std::any_of(vs.begin(), vs.end(), [](const speech::VoiceInfo& v) { return v.engine != "espeak"; });
        const Language& SL = FindLanguage(settings_voice_lang_);
        int shown = 0;
        for (const speech::VoiceInfo& v : vs) {
            if (has_neural && v.engine == "espeak") continue;
            const Dialect* dia = nullptr;
            for (const Dialect& d : SL.dialects) if (d.id == v.dialect) dia = &d;
            const std::string key = "voice:" + v.lang + ":" + v.dialect;
            const bool sel = db_.GetSetting(key, "") == v.id;
            const float rh = 40.0f;
            ui.DrawRoundedRect(cx, cy, cw, rh, 9.0f, sel ? pal.accent_soft : pal.surface);
            ui.DrawText(cx + 14.0f, cy + 6.0f, v.label, pal.text_primary, type::kSm, Face::Bold);
            ui.DrawText(cx + 14.0f, cy + 23.0f, std::string(dia ? dia->label : "") + "  ·  " + v.engine, pal.text_faint, type::kXs);
            if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 100 + shown * 2, cx + cw - 150.0f, cy + 7.0f, 66, 26, "Preview", widgets::ButtonStyle::Secondary), in, f.dt)) {
                speech::SpeakRequest rq;
                rq.lang = v.lang; rq.voice_id = v.id;
                const auto& book = Phrasebook(v.lang);
                rq.text = book.empty() ? "Hello, how are you today?" : book[0].text;
                rq.reading = book.empty() ? "" : book[0].reading;
                if (!book.empty()) rq.text = std::string(book[0].text) + ". " + book[std::min<size_t>(3, book.size() - 1)].text;
                voice_.Speak(rq);
            }
            if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 101 + shown * 2, cx + cw - 76.0f, cy + 7.0f, 62, 26, sel ? "In use" : "Use", sel ? widgets::ButtonStyle::Ghost : widgets::ButtonStyle::Primary), in, f.dt) && !sel) {
                db_.SetSetting(key, v.id);
                Toast("Voice set");
            }
            cy += rh + 6.0f;
            if (++shown >= 14) break;
        }
        if (vs.empty()) para("No voice is available for " + std::string(SL.name) + " yet.", pal.text_muted);
    }
    cy += 10.0f;

    heading("EXPORTS");
    para("Sessions are exported to:  " + ExportFolder(data_dir_) + "\nUse the Export button at the top of any session (JSON or Markdown).");
    cy += 6.0f;

    heading("WINDOW");
    if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 3, cx, cy, 190, 34, "Reset window layout"), in, f.dt)) {
        pending_reset_keep_ = 0;
        if (SessionView* v = ActiveView()) pending_reset_keep_ = v->row.id;
        pending_reset_ = true;  // applied after the frame is drawn
    }
    cy += 52.0f;
    para("Drag a tab onto another pane's edge to split the window, or onto its tab strip to merge. Drag the thin lines between panes to resize. Use the buttons at the right of each tab strip to split.", pal.text_faint);
    para("Shortcuts:  Ctrl+N new session  ·  Ctrl+W close tab  ·  Ctrl+E export  ·  Ctrl+D theme  ·  Esc stop / close  ·  Enter send  ·  Shift+Enter new line", pal.text_faint);
    cy += 20.0f;
    scroller_.End(ui, pal, sc, cy - (y - sc.offset.value), f.dt);
}

// ---- menus, toast, dialogs ---------------------------------------------------------------------------------------------

void AppCore::DrawMenu(const Frame& f, float W, float H) {
    if (!menu_.open) return;
    ::coach::UiRenderer& ui = *f.ui;
    const theme::Palette& pal = *f.pal;
    float mh = 8.0f;
    for (const MenuItem& it : menu_.items) mh += it.separator ? 9.0f : 36.0f;
    const float mw = std::min(menu_.w, W - 16.0f);
    const float mx = std::clamp(menu_.x, 8.0f, std::max(8.0f, W - mw - 8.0f));
    const float my = std::clamp(menu_.y, 8.0f, std::max(8.0f, H - mh - 8.0f));
    ui.DrawShadow(mx, my, mw, mh, 12.0f, 22.0f, 0.0f, 8.0f, pal.shadow);
    ui.DrawRoundedRect(mx, my, mw, mh, 12.0f, pal.surface);
    ui.DrawRoundedRectOutline(mx, my, mw, mh, 12.0f, 1.0f, pal.border);
    float cy = my + 4.0f;
    int i = 0;
    std::function<void()> to_run;
    for (const MenuItem& it : menu_.items) {
        if (it.separator) { ui.DrawRect(mx + 10.0f, cy + 4.0f, mw - 20.0f, 1.0f, pal.border_soft); cy += 9.0f; ++i; continue; }
        const bool hov = it.enabled && Over(raw_in_, mx + 4.0f, cy, mw - 8.0f, 36.0f);
        float t = f.hover->Track(300000 + i, hov, f.dt);
        ui.DrawRoundedRect(mx + 4.0f, cy, mw - 8.0f, 36.0f, 8.0f, ::coach::LerpColor(Alpha(pal.surface_hover, 0.0f), pal.surface_hover, t));
        float hw = it.hint.empty() ? 0.0f : ui.MeasureText(it.hint, type::kXs) + 12.0f;
        ui.DrawText(mx + 14.0f, cy + 10.0f, text::Ellipsize(ui, it.label, mw - 28.0f - hw, type::kSm), it.enabled ? pal.text_primary : pal.text_muted, type::kSm);
        if (!it.hint.empty()) ui.DrawText(mx + mw - 14.0f - ui.MeasureText(it.hint, type::kXs), cy + 12.0f, it.hint, pal.text_faint, type::kXs);
        if (hov && raw_in_.clicked && !menu_.just_opened) to_run = it.action;
        cy += 36.0f;
        ++i;
    }
    const bool outside = !Over(raw_in_, mx, my, mw, mh);
    if (raw_in_.clicked && !menu_.just_opened && (outside || to_run)) {
        menu_.open = false;
        if (to_run) to_run();
    }
    menu_.just_opened = false;
}

void AppCore::DrawToast(const Frame& f, float W, float H) {
    if (toast_time_ <= 0.0f || toast_.empty()) return;
    ::coach::UiRenderer& ui = *f.ui;
    const theme::Palette& pal = *f.pal;
    const float a = std::min(1.0f, toast_time_ * 2.0f);
    const float maxw = std::min(W - 40.0f, 620.0f);
    const float tw = std::min(maxw, ui.MeasureText(toast_, type::kSm, Face::Bold) + 40.0f);
    const float th = DrawWrapped(ui, 0, 0, tw - 36.0f, toast_, pal.text_primary, type::kSm, Face::Bold, false) + 24.0f;
    const float x = (W - tw) * 0.5f, y = H - th - 28.0f;
    ui.DrawShadow(x, y, tw, th, 12.0f, 18.0f, 0.0f, 6.0f, Alpha(pal.shadow, a));
    ui.DrawRoundedRect(x, y, tw, th, 12.0f, Alpha(pal.surface, a));
    ui.DrawRoundedRectOutline(x, y, tw, th, 12.0f, 1.0f, Alpha(pal.accent, a));
    DrawWrapped(ui, x + 18.0f, y + 12.0f, tw - 36.0f, toast_, Alpha(pal.text_primary, a), type::kSm, Face::Bold);
}

void AppCore::DrawModal(const Frame& f, float W, float H) {
    if (modal_ == ModalKind::None) { last_modal_ = ModalKind::None; return; }
    // The click that opened a dialog is delivered in the same frame; it must not count as "click outside".
    const bool fresh = modal_ != last_modal_;
    last_modal_ = modal_;
    ::coach::UiRenderer& ui = *f.ui;
    const theme::Palette& pal = *f.pal;
    ui.SetCjkPreference(true);
    ui.DrawRect(0, 0, W, H, {0.0f, 0.0f, 0.0f, 0.55f});
    const ::coach::UiInput in = (menu_.open || fresh) ? Blocked(raw_in_) : raw_in_;

    if (modal_ == ModalKind::Rename || modal_ == ModalKind::ConfirmDelete) {
        const float mw = std::min(440.0f, W - 32.0f), mh = modal_ == ModalKind::Rename ? 168.0f : 176.0f;
        const float mx = (W - mw) * 0.5f, my = std::max(24.0f, H * 0.3f);
        ui.DrawShadow(mx, my, mw, mh, 16.0f, 30.0f, 0.0f, 10.0f, pal.shadow);
        ui.DrawRoundedRect(mx, my, mw, mh, 16.0f, pal.surface);
        ui.DrawRoundedRectOutline(mx, my, mw, mh, 16.0f, 1.0f, pal.border);
        if (modal_ == ModalKind::Rename) {
            ui.DrawText(mx + 22.0f, my + 20.0f, "Rename session", pal.text_primary, type::kMd, Face::Bold);
            DrawField(f, rename_field_, mx + 22.0f, my + 58.0f, mw - 44.0f, 40.0f, "Session name", in);
            if (widgets::DrawButton(ui, *f.hover, pal, Btn(200100, mx + mw - 22.0f - 200.0f, my + mh - 56.0f, 90, 36, "Cancel", widgets::ButtonStyle::Ghost), in, f.dt)) modal_ = ModalKind::None;
            if (widgets::DrawButton(ui, *f.hover, pal, Btn(200101, mx + mw - 22.0f - 100.0f, my + mh - 56.0f, 100, 36, "Save", widgets::ButtonStyle::Primary), in, f.dt)) Submit();
        } else {
            std::string title = "this session";
            for (const data::SessionRow& r : sessions_) if (r.id == modal_session_) title = "\"" + r.title + "\"";
            ui.DrawText(mx + 22.0f, my + 20.0f, "Delete session?", pal.text_primary, type::kMd, Face::Bold);
            DrawWrapped(ui, mx + 22.0f, my + 54.0f, mw - 44.0f, "Delete " + title + " and all of its messages and progress? This cannot be undone. Tip: export it first.", pal.text_muted, type::kSm);
            if (widgets::DrawButton(ui, *f.hover, pal, Btn(200110, mx + mw - 22.0f - 220.0f, my + mh - 56.0f, 100, 36, "Cancel", widgets::ButtonStyle::Ghost), in, f.dt)) modal_ = ModalKind::None;
            if (widgets::DrawButton(ui, *f.hover, pal, Btn(200111, mx + mw - 22.0f - 110.0f, my + mh - 56.0f, 110, 36, "Delete", widgets::ButtonStyle::Danger), in, f.dt)) {
                int64_t id = modal_session_;
                modal_ = ModalKind::None;
                DeleteSession(id);
            }
        }
        if (raw_in_.clicked && !fresh && !Over(raw_in_, mx, my, mw, mh) && !menu_.open) modal_ = ModalKind::None;
        return;
    }

    // ---- New session ----
    const float mw = std::min(720.0f, W - 24.0f), mh = std::min(H - 32.0f, 680.0f);
    const float mx = (W - mw) * 0.5f, my = (H - mh) * 0.5f;
    ui.DrawShadow(mx, my, mw, mh, 18.0f, 36.0f, 0.0f, 12.0f, pal.shadow);
    ui.DrawRoundedRect(mx, my, mw, mh, 18.0f, pal.surface);
    ui.DrawRoundedRectOutline(mx, my, mw, mh, 18.0f, 1.0f, pal.border);
    const float pad = 24.0f, cw = mw - pad * 2;
    ui.DrawText(mx + pad, my + 20.0f, "New session", pal.text_primary, type::kLg, Face::Bold);
    const float foot = 70.0f;
    const float top = my + 62.0f, vh = mh - 62.0f - foot;
    scroller_.Begin(ui, form_.scroll, mx, top, mw, vh, in, f.wheel);
    float cy = top - form_.scroll.offset.value + 4.0f;
    const int hid = 200200;
    const ::coach::UiInput sin = Masked(in, Over(in, mx, top, mw, vh));
    auto label = [&](const std::string& s) { ui.DrawText(mx + pad, cy, s, pal.text_faint, type::kXs, Face::Bold); cy += 22.0f; };

    label("1   LANGUAGE");
    {
        float fx = 0, fy = 0;
        for (size_t i = 0; i < AllLanguages().size(); ++i) {
            const Language& L = AllLanguages()[i];
            std::string lab = std::string(L.name);
            float chw = ui.MeasureText(lab, type::kSm, Face::Bold) + 22.0f;
            if (fx > 0 && fx + chw > cw) { fx = 0; fy += 38.0f; }
            float ow = 0;
            if (DrawChip(f, hid + static_cast<int>(i), mx + pad + fx, cy + fy, 30.0f, lab, form_.lang == static_cast<int>(i), sin, &ow)) {
                form_.lang = static_cast<int>(i);
                form_.level = std::min(form_.level, static_cast<int>(L.levels.size()) - 1);
                form_.dialect = 0;
            }
            fx += chw + 8.0f;
        }
        cy += fy + 38.0f;
    }
    const Language& L = AllLanguages()[static_cast<size_t>(form_.lang)];
    cy += 10.0f;

    label("2   WHAT DO YOU WANT TO DO?");
    for (size_t i = 0; i < AllKinds().size(); ++i) {
        const KindInfo& k = AllKinds()[i];
        const bool sel = form_.kind == static_cast<int>(i);
        const float detail_h = sel ? DrawWrapped(ui, 0, 0, cw - 36.0f, k.detail, pal.text_muted, type::kSm, Face::Regular, false) + 6.0f : 0.0f;
        const float rh = (sel ? 50.0f : 38.0f) + detail_h;
        const bool hov = Over(sin, mx + pad, cy, cw, rh);
        float t = f.hover->Track(hid + 20 + static_cast<int>(i), hov, f.dt);
        ui.DrawRoundedRect(mx + pad, cy, cw, rh, 12.0f, sel ? pal.accent_soft : ::coach::LerpColor(pal.surface_alt, pal.surface_hover, t));
        ui.DrawRoundedRectOutline(mx + pad, cy, cw, rh, 12.0f, sel ? 1.5f : 1.0f, sel ? pal.accent : pal.border_soft);
        ui.DrawText(mx + pad + 18.0f, cy + 9.0f, k.label, pal.text_primary, type::kBody, Face::Bold);
        ui.DrawText(mx + pad + 18.0f + ui.MeasureText(k.label, type::kBody, Face::Bold) + 12.0f, cy + 11.0f, k.tagline, pal.text_muted, type::kSm);
        if (sel) DrawWrapped(ui, mx + pad + 18.0f, cy + 34.0f, cw - 36.0f, k.detail, pal.text_muted, type::kSm);
        if (hov && sin.clicked) form_.kind = static_cast<int>(i);
        cy += rh + 8.0f;
    }
    cy += 10.0f;

    label("3   YOUR LEVEL  (" + std::string(L.scale) + ")");
    {
        float fx = 0;
        for (size_t i = 0; i < L.levels.size(); ++i) {
            float chw = ui.MeasureText(L.levels[i], type::kSm, Face::Bold) + 22.0f;
            float ow = 0;
            if (DrawChip(f, hid + 40 + static_cast<int>(i), mx + pad + fx, cy, 30.0f, L.levels[i], form_.level == static_cast<int>(i), sin, &ow)) form_.level = static_cast<int>(i);
            fx += chw + 8.0f;
        }
        cy += 40.0f;
        LevelProfile lp = ProfileFor(L, form_.level);
        ui.DrawText(mx + pad, cy, lp.title + "  -  " + lp.vocab, pal.text_primary, type::kSm, Face::Bold);
        cy += 22.0f;
        cy += DrawWrapped(ui, mx + pad, cy, cw, "At this level you " + lp.can_do, pal.text_muted, type::kSm) + 4.0f;
        cy += DrawWrapped(ui, mx + pad, cy, cw, "Example: " + std::string(lp.example.text) + (*lp.example.meaning ? "  -  " + std::string(lp.example.meaning) : ""), pal.text_faint, type::kSm) + 4.0f;
        if (form_.level == 0) cy += DrawWrapped(ui, mx + pad, cy, cw, "Never studied it? You are in the right place: Starter assumes nothing.", pal.accent_text, type::kSm, Face::Bold) + 4.0f;
        cy += 14.0f;
    }

    if (L.dialects.size() > 1) {
        label("4   VARIETY  (spelling, words and the voice)");
        float fx = 0;
        for (size_t i = 0; i < L.dialects.size(); ++i) {
            float chw = ui.MeasureText(L.dialects[i].label, type::kSm, Face::Bold) + 22.0f;
            float ow = 0;
            if (DrawChip(f, hid + 60 + static_cast<int>(i), mx + pad + fx, cy, 30.0f, L.dialects[i].label, form_.dialect == static_cast<int>(i), sin, &ow)) form_.dialect = static_cast<int>(i);
            fx += chw + 8.0f;
        }
        cy += 50.0f;
    }

    label(std::string(L.dialects.size() > 1 ? "5" : "4") + "   NAME  (optional)");
    DrawField(f, form_.title, mx + pad, cy, cw, 40.0f, std::string(L.name) + " · " + AllKinds()[static_cast<size_t>(form_.kind)].label, sin);
    cy += 56.0f;
    scroller_.End(ui, pal, form_.scroll, cy - (top - form_.scroll.offset.value), f.dt);

    ui.DrawRect(mx, my + mh - foot, mw, 1.0f, pal.border_soft);
    if (widgets::DrawButton(ui, *f.hover, pal, Btn(200090, mx + mw - pad - 280.0f, my + mh - foot + 17.0f, 110, 38, "Cancel", widgets::ButtonStyle::Ghost), in, f.dt)) modal_ = ModalKind::None;
    if (widgets::DrawButton(ui, *f.hover, pal, Btn(200091, mx + mw - pad - 160.0f, my + mh - foot + 17.0f, 160, 38, "Create session", widgets::ButtonStyle::Primary), in, f.dt)) Submit();
    if (raw_in_.clicked && !fresh && !Over(raw_in_, mx, my, mw, mh) && !menu_.open) modal_ = ModalKind::None;
}

}  // namespace coach::coach
