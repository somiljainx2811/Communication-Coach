#include "coach/session.h"

#include <algorithm>
#include <cctype>

#include "llm/json_partial.h"

namespace coach::coach {

namespace {
// Lower-case, strip punctuation and spaces: what counts as "the same answer" when typing.
std::string Normalize(const std::string& s) {
    std::string out;
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        size_t len = 1;
        if (c >= 0xF0) len = 4; else if (c >= 0xE0) len = 3; else if (c >= 0xC0) len = 2;
        std::string ch = s.substr(i, len);
        i += len;
        if (len == 1) {
            if (std::isalnum(c)) out.push_back(static_cast<char>(std::tolower(c)));
            continue;
        }
        // Skip CJK / full-width punctuation and space characters.
        if (ch == "\xE3\x80\x82" || ch == "\xE3\x80\x81" || ch == "\xEF\xBC\x8C" || ch == "\xEF\xBC\x9F" ||
            ch == "\xEF\xBC\x81" || ch == "\xE3\x80\x80" || ch == "\xC2\xBF" || ch == "\xC2\xA1")
            continue;
        out += ch;
    }
    return out;
}
}  // namespace

SessionView::SessionView(Services* services, data::SessionRow r) : row(std::move(r)), svc_(services) {
    cfg = SessionConfig::FromJson(row.config);
    prog = Progress::FromJson(row.progress);
    input.active = false;
    custom_scenario.single_line = true;
    llm_.SetEndpoint(svc_->host, svc_->port);

    for (data::MessageRow& m : svc_->db->Messages(row.id)) {
        Entry e;
        e.id = m.id; e.role = m.role; e.kind = m.kind; e.content = m.content; e.meta = m.meta; e.time = m.created_at;
        e.hidden = m.role == "request";
        entries.push_back(std::move(e));
    }
    for (size_t i = 0; i < entries.size(); ++i) RebuildBlocks(i);
    ReseedHistory();
    // Restore which scenario the setup form had selected.
    for (size_t i = 0; i < Scenarios().size(); ++i) if (cfg.scenario_id == Scenarios()[i].id) scenario_choice = static_cast<int>(i);
    BuildFormFields();
    if (cfg.scenario_id == "custom") custom_scenario.SetText(cfg.setting);
}

// ---- helpers -------------------------------------------------------------------------------

std::string SessionView::PreviousUserText(size_t index) const {
    for (size_t i = index; i-- > 0;) {
        if (entries[i].role == "user") return entries[i].content;
        if (entries[i].role == "coach") break;
    }
    return "";
}

void SessionView::RebuildBlocks(size_t index) {
    Entry& e = entries[index];
    if (e.role != "coach") return;
    e.blocks = BuildBlocks(e.kind, e.content, PreviousUserText(index), cfg.personas, e.meta);
    e.dirty = true;
}

void SessionView::AddEntry(Entry e) {
    entries.push_back(std::move(e));
    stick_to_bottom = true;
}

void SessionView::ReseedHistory() {
    std::vector<llm::ChatMsg> h;
    for (const Entry& e : entries) {
        if (e.streaming || e.content.empty()) continue;
        h.push_back({e.role == "coach" ? "assistant" : "user", e.content});
    }
    llm_.SetHistory(std::move(h));
}

PromptContext SessionView::Context(int cast_count) const {
    PromptContext c;
    c.lang = &lang();
    c.level_index = row.level_index;
    c.dialect = row.dialect;
    c.cfg = cfg;
    c.kind = kind();
    c.topic = cfg.topic;
    c.cast_count = cast_count;
    if (kind() == Kind::Learn) {
        std::vector<Unit> u = units();
        c.unit_count = static_cast<int>(u.size());
        c.unit_index = std::clamp(prog.unit, 0, std::max(0, c.unit_count - 1));
        if (!u.empty()) c.unit = u[static_cast<size_t>(c.unit_index)];
        LevelProfile lp = level();
        c.unit_grammar = lp.new_grammar.empty() ? std::string("whatever is natural for this theme at this level")
                                               : std::string(lp.new_grammar[static_cast<size_t>(c.unit_index) % lp.new_grammar.size()]);
        // Phrases of the lesson on screen, so follow-up questions can refer to them.
        for (size_t i = entries.size(); i-- > 0;) {
            if (entries[i].role == "coach" && entries[i].kind == "lesson") {
                json j = llm::ParsePartial(entries[i].content);
                std::string ps;
                for (const json& p : detail::Arr(j, "phrases")) {
                    if (!ps.empty()) ps += "; ";
                    ps += detail::S(p, "text") + " = " + detail::S(p, "meaning");
                }
                c.lesson_phrases = ps;
                break;
            }
        }
    }
    return c;
}

void SessionView::Save() {
    row.config = cfg.ToJson().dump();
    row.progress = prog.ToJson().dump();
    svc_->db->UpdateSession(row);
}

// ---- turns ------------------------------------------------------------------------------------

void SessionView::StartTurn(Task task, const std::string& text, Mode mode) {
    if (llm_.IsGenerating()) return;
    error.clear();
    const std::string model = svc_->model_for ? svc_->model_for(row.language) : "";
    if (model.empty()) {
        error = "No model is available. Start Ollama and install one (see Settings), then press Retry.";
        retry_ = {true, task, text};
        return;
    }
    llm_.SetEndpoint(svc_->host, svc_->port);
    llm_.UseModel(model);

    PromptContext ctx = Context(std::max<int>(1, static_cast<int>(cfg.personas.size())));
    std::string sent = text;
    if (mode != Mode::Retry) {
        const bool hidden = mode == Mode::NewHidden;
        if (hidden) sent = RequestText(task, ctx);
        Entry u;
        u.role = hidden ? "request" : "user";
        u.kind = hidden ? TaskKey(task) : "";
        u.content = sent;
        u.hidden = hidden;
        u.time = static_cast<int64_t>(std::time(nullptr));
        if (task != Task::Casting) u.id = svc_->db->AddMessage(row.id, u.role, u.kind, u.content);
        AddEntry(std::move(u));
    }
    retry_ = {true, task, text};

    Built b = BuildPrompt(task, ctx);
    Entry reply;
    reply.role = "coach";
    reply.kind = TaskKey(task);
    reply.streaming = true;
    reply.time = static_cast<int64_t>(std::time(nullptr));
    AddEntry(std::move(reply));

    current_ = task;
    casting_ = task == Task::Casting;
    llm::TurnOptions opt;
    opt.schema_json = b.schema;
    opt.temperature = b.temperature;
    opt.num_predict = b.num_predict;
    llm_.SendTurn(b.system, mode == Mode::Retry && text.empty() ? RequestText(task, ctx) : sent, opt);
}

void SessionView::Retry() {
    if (!retry_.valid || llm_.IsGenerating()) return;
    // A failed turn left a "…" placeholder behind; the user message is already saved.
    while (!entries.empty() && entries.back().streaming) entries.pop_back();
    Retrying r = retry_;
    const bool hidden = r.task == Task::ChatOpen || r.task == Task::Lesson || r.task == Task::QuizSet || r.task == Task::SceneOpen ||
                        r.task == Task::Review || r.task == Task::Casting;
    const bool saved = !entries.empty() && ((hidden && entries.back().role == "request") || (!hidden && entries.back().role == "user"));
    StartTurn(r.task, r.text, saved ? Mode::Retry : (hidden ? Mode::NewHidden : Mode::NewUser));
}

void SessionView::SendUser(const std::string& text) {
    std::string t = text;
    while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back()))) t.pop_back();
    size_t s = 0;
    while (s < t.size() && std::isspace(static_cast<unsigned char>(t[s]))) ++s;
    t = t.substr(s);
    if (t.empty() || llm_.IsGenerating()) return;
    if (HasPendingTyped() && SubmitTyped(t)) return;  // a typed quiz question is waiting: Enter answers it
    switch (kind()) {
        case Kind::Quiz:
            cfg.topic = t;
            Save();
            StartTurn(Task::QuizSet, t, Mode::NewHidden);
            return;
        case Kind::Ask: StartTurn(Task::Answer, t, Mode::NewUser); return;
        case Kind::Roleplay: StartTurn(Task::Scene, t, Mode::NewUser); return;
        default: StartTurn(Task::Chat, t, Mode::NewUser); return;
    }
}

void SessionView::Update(float dt) {
    (void)dt;
    bool done = false;
    std::string delta = llm_.PollDelta(&done);
    if (!entries.empty() && entries.back().streaming && !delta.empty()) {
        Entry& e = entries.back();
        e.content += delta;
        RebuildBlocks(entries.size() - 1);
        if (scroll.NearBottom(80.0f)) stick_to_bottom = true;
    }
    if (done) Finish();
}

void SessionView::Finish() {
    if (entries.empty() || !entries.back().streaming) return;
    Entry& e = entries.back();
    const std::string err = llm_.LastError();
    e.streaming = false;
    if (e.content.empty()) {
        entries.pop_back();  // nothing arrived
        casting_ = false;
        error = err.empty() ? "The model returned nothing. Try again." : err;
        return;
    }
    if (!err.empty()) error = err;  // partial reply is kept, but say why it stopped
    const size_t index = entries.size() - 1;
    if (current_ == Task::Casting) {
        ApplyCasting(e.content);
        entries.pop_back();
        casting_ = false;
        llm_.ResetConversation();
        retry_.valid = false;
        return;
    }
    e.id = svc_->db->AddMessage(row.id, "coach", e.kind, e.content);
    RebuildBlocks(index);
    retry_.valid = err.empty() ? false : retry_.valid;
    if (current_ == Task::Lesson) { prog.lesson_shown = true; Save(); }
    if (current_ == Task::Review) { cfg.ended = true; Save(); }
    stick_to_bottom = true;
}

// ---- Learn ----------------------------------------------------------------------------------------

void SessionView::StartLesson() {
    prog.lesson_shown = false;
    Save();
    StartTurn(Task::Lesson, "", Mode::NewHidden);
}

void SessionView::SetUnit(int unit) {
    const int n = static_cast<int>(units().size());
    prog.unit = std::clamp(unit, 0, std::max(0, n - 1));
    prog.lesson_shown = false;
    Save();
    StartLesson();
}

void SessionView::NextUnit() {
    if (!prog.IsDone(prog.unit)) prog.done.push_back(prog.unit);
    const int n = static_cast<int>(units().size());
    if (prog.unit + 1 >= n) {
        Save();
        if (svc_->toast) svc_->toast("You finished every unit at this level. Raise the level to keep going.");
        return;
    }
    SetUnit(prog.unit + 1);
}

void SessionView::StartPractice() {
    PromptContext c = Context();
    cfg.topic = "the unit \"" + c.unit.title + "\" (" + c.unit.theme + ")" +
                (c.lesson_phrases.empty() ? "" : "; use these phrases: " + c.lesson_phrases);
    Save();
    StartTurn(Task::QuizSet, "", Mode::NewHidden);
}

void SessionView::StartChat(const std::string& topic) {
    cfg.topic = topic;
    Save();
    StartTurn(Task::ChatOpen, "", Mode::NewHidden);
}

void SessionView::StartQuiz(const std::string& topic) {
    cfg.topic = topic;
    Save();
    StartTurn(Task::QuizSet, topic, Mode::NewHidden);
}

// ---- Role-play -----------------------------------------------------------------------------------------

void SessionView::BuildFormFields() {
    name_fields.clear();
    role_fields.clear();
    for (const Persona& p : cfg.personas) {
        auto n = std::make_unique<widgets::TextEditSession>();
        auto r = std::make_unique<widgets::TextEditSession>();
        n->single_line = r->single_line = true;
        n->SetText(p.name);
        r->SetText(p.role);
        n->active = r->active = false;
        name_fields.push_back(std::move(n));
        role_fields.push_back(std::move(r));
    }
}

void SessionView::SyncFormToConfig() {
    for (size_t i = 0; i < cfg.personas.size() && i < name_fields.size(); ++i) {
        cfg.personas[i].name = name_fields[i]->buffer;
        cfg.personas[i].role = role_fields[i]->buffer;
    }
}

void SessionView::ApplyScenario(int idx, int count) {
    const auto& all = Scenarios();
    scenario_choice = idx;
    cfg.personas.clear();
    if (idx >= 0 && idx < static_cast<int>(all.size())) {
        const Scenario& s = all[static_cast<size_t>(idx)];
        cfg.scenario_id = s.id;
        cfg.scenario_title = s.title;
        cfg.setting = s.setting;
        cfg.your_role = s.your_role;
        count = std::clamp(count, 1, static_cast<int>(s.cast.size()));
        int used_f = 0, used_m = 0;
        for (int i = 0; i < count; ++i) {
            const CastTemplate& t = s.cast[static_cast<size_t>(i)];
            Persona p;
            p.role = t.role; p.personality = t.personality; p.gender = t.gender; p.formality = t.formality;
            const auto& pool = NamePool(row.language, t.gender);
            p.name = pool[static_cast<size_t>(t.gender == 'f' ? used_f++ : used_m++) % pool.size()];
            cfg.personas.push_back(std::move(p));
        }
    } else {  // custom scenario: generic cast, filled in by the model on request
        cfg.scenario_id = "custom";
        cfg.scenario_title = "Custom scene";
        cfg.setting = custom_scenario.buffer;
        cfg.your_role = "yourself";
        count = std::clamp(count, 1, 5);
        int used_f = 0, used_m = 0;
        for (int i = 0; i < count; ++i) {
            Persona p;
            p.gender = i % 2 == 0 ? 'f' : 'm';
            p.role = "Person " + std::string(1, static_cast<char>('A' + i));
            p.personality = "friendly";
            const auto& pool = NamePool(row.language, p.gender);
            p.name = pool[static_cast<size_t>(p.gender == 'f' ? used_f++ : used_m++) % pool.size()];
            cfg.personas.push_back(std::move(p));
        }
    }
    BuildFormFields();
    Save();
}

void SessionView::SetCastCount(int count) {
    SyncFormToConfig();
    count = std::clamp(count, 1, 5);
    const auto& all = Scenarios();
    const bool preset = scenario_choice >= 0 && scenario_choice < static_cast<int>(all.size());
    if (preset) count = std::min<int>(count, static_cast<int>(all[static_cast<size_t>(scenario_choice)].cast.size()));
    while (static_cast<int>(cfg.personas.size()) > count) cfg.personas.pop_back();
    while (static_cast<int>(cfg.personas.size()) < count) {
        const size_t i = cfg.personas.size();
        Persona p;
        if (preset) {
            const CastTemplate& t = all[static_cast<size_t>(scenario_choice)].cast[i];
            p.role = t.role; p.personality = t.personality; p.gender = t.gender; p.formality = t.formality;
        } else {
            p.gender = i % 2 == 0 ? 'f' : 'm';
            p.role = "Person " + std::string(1, static_cast<char>('A' + i));
            p.personality = "friendly";
        }
        int same = 0;
        for (const Persona& q : cfg.personas) if (q.gender == p.gender) ++same;
        const auto& pool = NamePool(row.language, p.gender);
        p.name = pool[static_cast<size_t>(same) % pool.size()];
        cfg.personas.push_back(std::move(p));
    }
    BuildFormFields();
    Save();
}

void SessionView::AutoCast() {
    SyncFormToConfig();
    if (cfg.scenario_id == "custom") { cfg.setting = custom_scenario.buffer; if (cfg.setting.empty()) { error = "Describe the scene first (one sentence)."; return; } }
    Save();
    StartTurn(Task::Casting, "", Mode::NewHidden);
}

void SessionView::ApplyCasting(const std::string& content) {
    json j = llm::ParsePartial(content);
    if (!j.is_object()) { error = "The model could not invent a cast. Try again, or edit the names yourself."; return; }
    const std::string setting = detail::S(j, "setting"), role = detail::S(j, "your_role");
    if (!setting.empty()) cfg.setting = setting;
    if (!role.empty()) cfg.your_role = role;
    const json& ps = detail::Arr(j, "personas");
    for (size_t i = 0; i < cfg.personas.size() && i < ps.size(); ++i) {
        Persona& p = cfg.personas[i];
        std::string n = detail::S(ps[i], "name");
        if (!n.empty()) p.name = n;
        std::string r = detail::S(ps[i], "role");
        if (!r.empty()) p.role = r;
        std::string pe = detail::S(ps[i], "personality");
        if (!pe.empty()) p.personality = pe;
        p.gender = detail::S(ps[i], "gender") == "m" ? 'm' : 'f';
        std::string fo = detail::S(ps[i], "formality");
        if (!fo.empty()) p.formality = fo;
    }
    BuildFormFields();
    Save();
}

bool SessionView::StartScene(std::string* why_not) {
    SyncFormToConfig();
    for (size_t i = 0; i < cfg.personas.size(); ++i) {
        Persona& p = cfg.personas[i];
        while (!p.name.empty() && p.name.back() == ' ') p.name.pop_back();
        if (p.name.empty()) { if (why_not) *why_not = "Every person needs a name."; return false; }
        if (p.role.empty()) p.role = "a person in the scene";
        for (size_t k = 0; k < i; ++k)
            if (cfg.personas[k].name == p.name) { if (why_not) *why_not = "Two people have the same name: " + p.name; return false; }
    }
    if (cfg.personas.empty()) { if (why_not) *why_not = "Add at least one person."; return false; }
    if (cfg.scenario_id == "custom") {
        cfg.setting = custom_scenario.buffer;
        if (cfg.setting.empty()) { if (why_not) *why_not = "Describe the scene first."; return false; }
    }
    cfg.started = true;
    cfg.ended = false;
    Save();
    StartTurn(Task::SceneOpen, "", Mode::NewHidden);
    return true;
}

void SessionView::EndScene() { StartTurn(Task::Review, "", Mode::NewHidden); }

// ---- Quiz ------------------------------------------------------------------------------------------------

int SessionView::LastQuizEntry() const {
    for (size_t i = entries.size(); i-- > 0;)
        if (entries[i].role == "coach" && entries[i].kind == "quiz" && !entries[i].streaming) return static_cast<int>(i);
    return -1;
}

void SessionView::SaveQuizMeta(size_t entry_index) {
    Entry& e = entries[entry_index];
    json a = json::array();
    for (const Block& b : e.blocks) {
        if (b.type != BlockType::Quiz) continue;
        for (const QuizItemData& q : b.items) {
            if (!q.answered) { a.push_back(nullptr); continue; }
            a.push_back({{"p", q.picked}, {"t", q.typed}, {"c", q.correct}});
        }
    }
    e.meta = json{{"a", a}}.dump();
    svc_->db->UpdateMessage(e.id, e.content, e.meta);
    e.dirty = true;
}

void SessionView::PickQuizOption(int entry_index, int item, int option) {
    if (entry_index < 0 || entry_index >= static_cast<int>(entries.size())) return;
    Entry& e = entries[static_cast<size_t>(entry_index)];
    for (Block& b : e.blocks) {
        if (b.type != BlockType::Quiz || item < 0 || item >= static_cast<int>(b.items.size())) continue;
        QuizItemData& q = b.items[static_cast<size_t>(item)];
        if (q.answered) return;
        q.answered = true; q.picked = option; q.correct = option == q.answer;
        ++prog.quiz_total;
        if (q.correct) ++prog.quiz_correct;
        Save();
        SaveQuizMeta(static_cast<size_t>(entry_index));
        stick_to_bottom = false;
        return;
    }
}

bool SessionView::HasPendingTyped() const {
    int qi = LastQuizEntry();
    if (qi < 0) return false;
    for (const Block& b : entries[static_cast<size_t>(qi)].blocks)
        if (b.type == BlockType::Quiz)
            for (const QuizItemData& q : b.items) if (!q.choice && !q.answered) return true;
    return false;
}

bool SessionView::SubmitTyped(const std::string& text) {
    int qi = LastQuizEntry();
    if (qi < 0) return false;
    for (Block& b : entries[static_cast<size_t>(qi)].blocks) {
        if (b.type != BlockType::Quiz) continue;
        for (QuizItemData& q : b.items) {
            if (q.choice || q.answered) continue;
            q.answered = true;
            q.typed = text;
            const std::string n = Normalize(text);
            q.correct = false;
            for (const std::string& acc : q.accepted) if (!n.empty() && Normalize(acc) == n) q.correct = true;
            ++prog.quiz_total;
            if (q.correct) ++prog.quiz_correct;
            Save();
            SaveQuizMeta(static_cast<size_t>(qi));
            return true;
        }
    }
    return false;
}

// ---- Listening ----------------------------------------------------------------------------------------------

std::string SessionView::VoiceFor(int persona) const {
    speech::VoiceService& v = *svc_->voice;
    if (persona >= 0 && persona < static_cast<int>(cfg.personas.size())) {
        const Persona& p = cfg.personas[static_cast<size_t>(persona)];
        if (!p.voice.empty() && v.HasVoice(p.voice)) return p.voice;
        int same = 0;  // rotate through voices among people of the same gender
        for (int i = 0; i < persona; ++i) if (cfg.personas[static_cast<size_t>(i)].gender == p.gender) ++same;
        return v.ChooseVoice(row.language, row.dialect, p.gender, same);
    }
    const std::string saved = svc_->db->GetSetting("voice:" + row.language + ":" + row.dialect, "");
    if (!saved.empty() && v.HasVoice(saved)) return saved;
    return v.ChooseVoice(row.language, row.dialect, 'f', 0);
}

void SessionView::SpeakText(const std::string& text, const std::string& reading, bool slow, int persona) {
    speech::SpeakRequest r;
    r.lang = row.language;
    r.text = text;
    r.reading = reading;
    r.slow = slow;
    r.voice_id = VoiceFor(persona);
    svc_->voice->Speak(r);
}

void SessionView::Speak(const Event& ev) { SpeakText(ev.text, ev.reading, ev.type == Event::SpeakSlow, ev.b); }

// ---- Settings -------------------------------------------------------------------------------------------------

void SessionView::SetLevel(int level_index) {
    row.level_index = std::clamp(level_index, 0, static_cast<int>(lang().levels.size()) - 1);
    prog.unit = 0;
    prog.lesson_shown = false;
    Save();
    ReseedHistory();
}

void SessionView::SetDialect(const std::string& id) { row.dialect = id; Save(); }
void SessionView::Rename(const std::string& title) { if (!title.empty()) { row.title = title; Save(); } }
void SessionView::CycleStyle() { cfg.style = NextStyle(cfg.style); Save(); }

bool SessionView::EnvReading() const {
    if (reading_off) return false;
    if (show_reading_override) return true;
    return level().show_reading || *lang().reading_name;  // ja / zh readings stay on by default
}

std::vector<Suggestion> SessionView::LastSuggestions() const {
    std::vector<Suggestion> out;
    for (size_t i = entries.size(); i-- > 0;) {
        const Entry& e = entries[i];
        if (e.role != "coach") continue;
        if (e.streaming) return out;
        json j = llm::ParsePartial(e.content);
        if (e.kind == "answer") {
            for (const json& f : detail::Arr(j, "follow_ups")) if (f.is_string()) out.push_back({f.get<std::string>(), "", ""});
        } else if (e.kind == "chat" || e.kind == "scene") {
            for (const json& s : detail::Arr(j, "suggestions")) {
                Suggestion g{detail::S(s, "text"), detail::S(s, "reading"), detail::S(s, "meaning")};
                if (!g.text.empty()) out.push_back(std::move(g));
            }
        }
        return out;
    }
    return out;
}

}  // namespace coach::coach
