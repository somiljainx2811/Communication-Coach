#include "coach/app.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdio>

#include "coach/export.h"

namespace coach::coach {

namespace {
const char* kRecommended[] = {"llama3.2:3b", "qwen2.5:7b", "gemma3:4b", "llama3.1:8b", "qwen2.5:3b", "mistral:7b"};
}

AppCore::AppCore() {
    rename_field_.single_line = true;
    form_.title.single_line = true;
}
AppCore::~AppCore() { Shutdown(); }

bool AppCore::Init(const std::string& data_dir, const std::string& exe_dir) {
    data_dir_ = data_dir;
    exe_dir_ = exe_dir;
    if (!db_.Open(data_dir + "/coach.db")) {
        std::fprintf(stderr, "Could not open the database: %s\n", db_.LastError().c_str());
        return false;
    }
    svc_.db = &db_;
    svc_.voice = &voice_;
    svc_.model_for = [this](const std::string& lang) { return ModelFor(lang); };
    svc_.toast = [this](const std::string& t) { Toast(t); };

    const std::string saved = db_.GetSetting("ollama_host", "127.0.0.1");
    svc_.host = saved;
    svc_.port = std::atoi(db_.GetSetting("ollama_port", "11434").c_str());
    if (svc_.port <= 0) svc_.port = 11434;
    // OLLAMA_HOST (e.g. 192.168.1.20:11434 or http://host:11434) overrides the saved address.
    if (const char* oh = std::getenv("OLLAMA_HOST"); oh && *oh) {
        std::string h = oh;
        for (const char* pre : {"http://", "https://"}) if (h.rfind(pre, 0) == 0) h = h.substr(std::string(pre).size());
        while (!h.empty() && h.back() == '/') h.pop_back();
        size_t colon = h.rfind(':');
        if (colon != std::string::npos) {
            svc_.port = std::atoi(h.c_str() + colon + 1);
            h = h.substr(0, colon);
        }
        if (!h.empty()) svc_.host = h;
        if (svc_.port <= 0) svc_.port = 11434;
    }
    conn_.SetEndpoint(svc_.host, svc_.port);

    if (db_.GetSetting("theme", "dark") == "light") theme_.SetMode(theme::Mode::Light, false);

    voice_.Init(data_dir, exe_dir, db_.GetSetting("voice_online", "0") == "1");
    Reconnect();
    RefreshSessions();

    // Restore the window layout; a first run (or a broken layout) gets: Sessions list | empty pane.
    bool restored = false;
    nlohmann::json layout = nlohmann::json::parse(db_.GetSetting("layout", ""), nullptr, false);
    if (layout.is_object()) restored = dock_.Load(layout);
    // Drop tabs for sessions that no longer exist.
    std::vector<int> stale;
    dock_.ForEachPanel([&](Panel& p) {
        if (p.kind == PanelKind::Session && !std::any_of(sessions_.begin(), sessions_.end(), [&](const data::SessionRow& r) { return r.id == p.session_id; }))
            stale.push_back(p.id);
    });
    for (int id : stale) dock_.Close(id);
    if (!restored || dock_.PanelCount() == 0) {
        dock_.ResetDefault();
        dock_.Open(PanelKind::Sessions);
        DockNode* right = dock_.Split(dock_.root(), Side::Right);
        dock_.root()->ratio = 0.27f;
        dock_.Focus(right);
        if (!sessions_.empty()) OpenSession(sessions_.front().id, right);
    }
    return true;
}

void AppCore::Shutdown() {
    SaveLayout();
    views_.clear();
    voice_.Shutdown();
}

// ---- connection ---------------------------------------------------------------------------------------

void AppCore::Reconnect() {
    conn_.SetEndpoint(svc_.host, svc_.port);
    ollama_ok_ = conn_.Probe();
    models_ = conn_.AvailableModels();
    ollama_error_ = ollama_ok_ ? "" : conn_.LastError();
}

std::string AppCore::ModelFor(const std::string& lang) {
    if (!ollama_ok_ || models_.empty()) return "";
    auto installed = [&](const std::string& m) { return std::find(models_.begin(), models_.end(), m) != models_.end(); };
    if (const char* env = std::getenv("COACH_MODEL"); env && *env && installed(env)) return env;
    std::string pref = db_.GetSetting("model:" + lang, "");
    if (!pref.empty() && installed(pref)) return pref;
    pref = db_.GetSetting("model", "");
    if (!pref.empty() && installed(pref)) return pref;
    if (lang == "ja" || lang == "zh")  // Qwen is markedly better at Japanese and Chinese
        for (const std::string& m : models_) if (m.rfind("qwen", 0) == 0) return m;
    for (const char* r : kRecommended) if (installed(r)) return r;
    return models_.front();
}

// ---- sessions -----------------------------------------------------------------------------------------

void AppCore::RefreshSessions() { sessions_ = db_.ListSessions(); }

SessionView* AppCore::View(int64_t id) {
    auto it = views_.find(id);
    if (it != views_.end()) return it->second.get();
    data::SessionRow row;
    if (!db_.GetSession(id, &row)) return nullptr;
    auto v = std::make_unique<SessionView>(&svc_, std::move(row));
    SessionView* p = v.get();
    views_[id] = std::move(v);
    return p;
}

SessionView* AppCore::ActiveView() {
    DockNode* leaf = dock_.focused();
    if (!leaf || leaf->active < 0) return nullptr;
    Panel* p = dock_.Find(leaf->active);
    return p && p->kind == PanelKind::Session ? View(p->session_id) : nullptr;
}

int64_t AppCore::CreateSession(const std::string& lang, Kind kind, int level, const std::string& dialect, const std::string& title) {
    const Language& L = FindLanguage(lang);
    data::SessionRow r;
    r.language = lang;
    r.kind = InfoFor(kind).key;
    r.level_index = std::clamp(level, 0, static_cast<int>(L.levels.size()) - 1);
    r.dialect = dialect.empty() ? L.dialects.front().id : dialect;
    r.title = title.empty() ? std::string(L.name) + " · " + InfoFor(kind).label : title;
    r.created_at = static_cast<int64_t>(std::time(nullptr));
    SessionConfig cfg;
    if (kind == Kind::Roleplay) cfg.scenario_id = "cafe";
    r.config = cfg.ToJson().dump();
    int64_t id = db_.CreateSession(r);
    RefreshSessions();
    if (SessionView* v = View(id)) {
        if (kind == Kind::Roleplay) v->ApplyScenario(0, 2);
    }
    voice_.WarmUp(lang);
    return id;
}

void AppCore::OpenSession(int64_t id, DockNode* into) {
    if (!View(id)) return;
    dock_.Open(PanelKind::Session, id, into);
    dock_dirty_ = true;
    if (SessionView* v = View(id)) voice_.WarmUp(v->row.language);
}

void AppCore::DeleteSession(int64_t id) {
    dock_.CloseSession(id);
    views_.erase(id);
    db_.DeleteSession(id);
    RefreshSessions();
    dock_dirty_ = true;
    Toast("Session deleted");
}

void AppCore::Toast(const std::string& text) { toast_ = text; toast_time_ = 4.0f; }

void AppCore::SaveLayout() {
    if (!db_.IsOpen()) return;
    db_.SetSetting("layout", dock_.Save().dump());
    dock_dirty_ = false;
}

void AppCore::ShowMenu(float x, float y, std::vector<MenuItem> items, float w) {
    menu_.open = true;
    menu_.just_opened = true;
    menu_.x = x; menu_.y = y; menu_.w = w;
    menu_.items = std::move(items);
}

// ---- events from drawn blocks ---------------------------------------------------------------------------------

void AppCore::ProcessEvents(SessionView& v, int entry_index, std::vector<Event>& events) {
    for (const Event& ev : events) {
        switch (ev.type) {
            case Event::Speak:
            case Event::SpeakSlow: v.Speak(ev); break;
            case Event::QuizPick: v.PickQuizOption(entry_index, ev.a, ev.b); break;
        }
    }
    events.clear();
}

// ---- input -----------------------------------------------------------------------------------------------------

void AppCore::Submit() {
    if (modal_ == ModalKind::Rename) {
        SessionView* v = View(modal_session_);
        if (v) { v->Rename(rename_field_.buffer); RefreshSessions(); }
        modal_ = ModalKind::None;
        return;
    }
    if (modal_ == ModalKind::NewSession) {
        const Language& L = AllLanguages()[static_cast<size_t>(form_.lang)];
        int64_t id = CreateSession(L.code, AllKinds()[static_cast<size_t>(form_.kind)].kind, form_.level, L.dialects[static_cast<size_t>(form_.dialect)].id, form_.title.buffer);
        modal_ = ModalKind::None;
        OpenSession(id, SessionTargetLeaf());
        return;
    }
    if (!focus_) return;
    for (auto& [id, v] : views_) {
        if (&v->input != focus_) continue;
        std::string text = v->input.buffer;
        if (text.empty() || v->Busy()) return;
        if (v->kind() == Kind::Roleplay && !v->cfg.started) return;
        v->input.Clear();
        v->SendUser(text);
        return;
    }
}

bool AppCore::RecallLastMessage() {
    if (!focus_ || !focus_->buffer.empty()) return false;
    for (auto& [id, v] : views_) {
        if (&v->input != focus_) continue;
        for (size_t i = v->entries.size(); i-- > 0;)
            if (v->entries[i].role == "user") { v->input.SetText(v->entries[i].content); return true; }
    }
    return false;
}

void AppCore::Escape() {
    if (menu_.open) { menu_.open = false; return; }
    if (modal_ != ModalKind::None) { modal_ = ModalKind::None; return; }
    if (drag_.active || drag_.pending) { drag_ = DragState{}; return; }
    if (SessionView* v = ActiveView()) if (v->Busy()) v->Stop();
}

void AppCore::ToggleTheme() {
    theme_.Toggle();
    db_.SetSetting("theme", theme_.mode() == theme::Mode::Dark ? "dark" : "light");
}

void AppCore::OpenNewSessionDialog() {
    form_ = NewSessionForm{};
    form_.title.single_line = true;
    // Default to the language of the session you are looking at.
    if (SessionView* v = ActiveView()) form_.lang = LanguageIndex(v->row.language);
    form_.kind = 0;  // Learn: the right door for a newcomer
    form_.level = 0;
    modal_ = ModalKind::NewSession;
    focus_ = &form_.title;
}

void AppCore::CloseActiveTab() {
    DockNode* leaf = dock_.focused();
    if (leaf && leaf->active >= 0) { dock_.Close(leaf->active); dock_dirty_ = true; }
}

void AppCore::ExportActive(bool markdown) {
    SessionView* v = ActiveView();
    if (!v) { Toast("Open a session first"); return; }
    std::string err;
    std::string path = WriteExport(*v, markdown, data_dir_, &err);
    Toast(path.empty() ? err : "Exported to " + path);
}

// ---- frame -------------------------------------------------------------------------------------------------------

void AppCore::RunFrame(::coach::UiRenderer& ui, const ::coach::UiInput& in, double wheel, float dt) {
    clock_ += dt;
    theme_.Update(dt);
    voice_.Update();
    for (auto& [id, v] : views_) v->Update(dt);
    if (toast_time_ > 0.0f) toast_time_ -= dt;
    if (clock_ >= next_refresh_) { next_refresh_ = clock_ + 1.5; RefreshSessions(); }  // message counts, titles, activity order

    // While Ollama is unreachable, keep checking quietly so starting it needs no restart.
    if (!ollama_ok_ && clock_ >= next_probe_) {
        next_probe_ = clock_ + 5.0;
        Reconnect();
    }

    Frame f;
    f.ui = &ui;
    f.hover = &hover_;
    f.pal = &theme_.Current();
    f.dt = dt;
    f.wheel = wheel;
    f.in = in;
    raw_in_ = in;
    wheel_ = wheel;

    // Which text box has the caret this frame.
    for (auto& [id, v] : views_) {
        v->input.active = focus_ == &v->input;
        for (auto& n : v->name_fields) n->active = focus_ == n.get();
        for (auto& r : v->role_fields) r->active = focus_ == r.get();
        v->custom_scenario.active = focus_ == &v->custom_scenario;
    }
    form_.title.active = focus_ == &form_.title;
    rename_field_.active = focus_ == &rename_field_;

    press_focus_ = nullptr;
    pane_focus_ = nullptr;
    DrawAll(f, ui.width(), ui.height());
    if (in.pressed) {
        if (press_focus_) focus_ = press_focus_;
        else if (pane_focus_) focus_ = pane_focus_;
    }
    if (dock_dirty_ && !raw_in_.mouse_down) SaveLayout();
}

}  // namespace coach::coach
