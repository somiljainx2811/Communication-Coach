// panes_session.cpp - what a session looks like inside a pane.

#include <algorithm>
#include <cmath>

#include "coach/app.h"
#include "coach/export.h"

namespace coach::coach {

namespace {
int HidBase(const SessionView& v) { return 500000 + static_cast<int>(v.row.id % 400) * 1000; }

// Flow of chips; returns the height used and, if one was clicked, its index in *clicked.
float ChipFlow(const Frame& f, int hid, const std::vector<std::string>& labels, float x, float y, float w, const ::coach::UiInput& in,
               int* clicked, bool draw = true) {
    float cx = 0.0f, cy = 0.0f;
    const float h = 30.0f, gap = 8.0f;
    for (size_t i = 0; i < labels.size(); ++i) {
        std::string lab = text::Ellipsize(*f.ui, labels[i], w - 24.0f, type::kSm, Face::Bold);
        float cw = f.ui->MeasureText(lab, type::kSm, Face::Bold) + 22.0f;
        if (cx > 0.0f && cx + cw > w) { cx = 0.0f; cy += h + gap; }
        if (draw) {
            float outw = 0;
            if (DrawChip(f, hid + static_cast<int>(i), x + cx, y + cy, h, lab, false, in, &outw) && clicked) *clicked = static_cast<int>(i);
        }
        cx += cw + gap;
    }
    return labels.empty() ? 0.0f : cy + h;
}
}  // namespace

bool AppCore::DrawField(const Frame& f, widgets::TextEditSession& s, float x, float y, float w, float h, const std::string& placeholder,
                        const ::coach::UiInput& in) {
    const theme::Palette& pal = *f.pal;
    const bool focused = focus_ == &s;
    f.ui->DrawRoundedRect(x, y, w, h, 8.0f, pal.surface_alt);
    f.ui->DrawRoundedRectOutline(x, y, w, h, 8.0f, 1.0f, focused ? pal.accent : pal.border_soft);
    const bool inside = Over(in, x, y, w, h);
    if (in.pressed && inside) press_focus_ = &s;
    widgets::DrawTextArea(*f.ui, pal, x, y - 4.0f, w, h + 8.0f, s, placeholder, in, f.dt);
    return inside;
}

void AppCore::RunAgain(SessionView& v) {
    int64_t id = CreateSession(v.row.language, Kind::Roleplay, v.row.level_index, v.row.dialect, v.row.title + " (again)");
    SessionView* n = View(id);
    if (!n) return;
    n->cfg = v.cfg;
    n->cfg.started = false;
    n->cfg.ended = false;
    n->scenario_choice = v.scenario_choice;
    n->Save();
    n->ApplyScenario(-2, 0);  // placeholder replaced below
    n->cfg = v.cfg;
    n->cfg.started = false;
    n->cfg.ended = false;
    n->SetCastCount(static_cast<int>(v.cfg.personas.size()));
    n->cfg.personas = v.cfg.personas;
    n->Save();
    OpenSession(id, SessionTargetLeaf());
    std::string why;
    if (!n->StartScene(&why)) Toast(why);
}

void AppCore::SessionHeaderMenus(SessionView& v, float x, float y) {
    (void)v; (void)x; (void)y;
}

// ---- one transcript entry ---------------------------------------------------------------------------

float AppCore::DrawEntry(const Frame& f, SessionView& v, size_t index, float x, float y, float w, bool draw, const ::coach::UiInput& in,
                         float view_top, float view_bottom) {
    ::coach::UiRenderer& ui = *f.ui;
    const theme::Palette& pal = *f.pal;
    Entry& e = v.entries[index];
    if (e.hidden) return 0.0f;
    const LevelProfile lp = v.level();

    if (e.role == "user") {
        const float maxw = std::min(w * 0.8f, 620.0f);
        if (e.rich_w != maxw) { e.rich = text::LayoutRich(ui, e.content, maxw - 28.0f, type::kBody, false); e.rich_w = maxw; }
        const float bw = std::min(maxw, e.rich.max_line_width + 28.0f);
        const float bh = e.rich.height + 20.0f;
        if (draw && y + bh >= view_top && y <= view_bottom) {
            ui.DrawRoundedRect(x + w - bw, y, bw, bh, 14.0f, pal.accent);
            DrawRich(ui, pal, e.rich, x + w - bw + 14.0f, y + 10.0f, bw - 28.0f, pal.on_accent);
        }
        return bh;
    }

    // coach
    const float bw = std::min(w, 780.0f);
    BlockEnv env;
    env.f = &f;
    env.lang = &v.lang();
    env.show_reading = v.EnvReading();
    env.reveal_meaning = lp.reveal_meaning;
    env.cast = &v.cfg.personas;
    env.id_base = HidBase(v) + static_cast<int>(index % 90) * 10;
    env.in = in;
    env.dirty = &e.dirty;
    std::vector<Event> events;
    env.events = &events;

    const bool show_label = e.kind != "scene" && !e.streaming;
    float label_h = show_label ? 18.0f : 0.0f;

    if (e.blocks.empty() && e.streaming) {  // waiting for the first tokens
        const float bh = 40.0f;
        if (draw) {
            ui.DrawRoundedRect(x, y, 74.0f, bh, 14.0f, pal.surface);
            for (int i = 0; i < 3; ++i) {
                float a = 0.35f + 0.55f * (0.5f + 0.5f * std::sin(static_cast<float>(clock_) * 5.0f - static_cast<float>(i) * 0.9f));
                ui.DrawCircle(x + 22.0f + static_cast<float>(i) * 15.0f, y + bh * 0.5f, 3.6f, Alpha(pal.text_muted, a));
            }
        }
        return bh;
    }

    if (e.dirty || e.w != bw) {
        float h = label_h;
        for (size_t bi = 0; bi < e.blocks.size(); ++bi) h += Run(env, e.blocks[bi], 0, 0, bw, false, static_cast<int>(bi)) + 8.0f;
        e.h = h + (e.streaming ? 14.0f : 0.0f);
        e.w = bw;
        e.dirty = false;
    }
    if (!draw || y + e.h < view_top || y > view_bottom) return e.h;

    float cy = y;
    if (show_label) {
        ui.DrawText(x + 2.0f, cy, "Coach", pal.text_faint, type::kXs, Face::Bold);
        cy += label_h;
    }
    for (size_t bi = 0; bi < e.blocks.size(); ++bi) {
        float bh = Run(env, e.blocks[bi], x, cy, bw, true, static_cast<int>(bi));
        cy += bh + 8.0f;
    }
    if (e.streaming) ui.DrawText(x + 4.0f, cy - 2.0f, "\xE2\x80\xA6", pal.text_faint, type::kBody);
    ProcessEvents(v, static_cast<int>(index), events);
    return e.h;
}

// ---- start screens ------------------------------------------------------------------------------------

float AppCore::DrawStart(const Frame& f, SessionView& v, float x, float y, float w, bool /*draw*/, const ::coach::UiInput& in) {
    ::coach::UiRenderer& ui = *f.ui;
    const theme::Palette& pal = *f.pal;
    const Language& L = v.lang();
    const LevelProfile lp = v.level();
    const int hid = HidBase(v) + 900;
    float cy = y;
    auto line = [&](const std::string& s, ::coach::UiColor c, float size, Face face = Face::Regular, float gap = 8.0f) {
        cy += DrawWrapped(ui, x, cy, w, s, c, size, face) + gap;
    };
    auto level_card = [&]() {
        std::string t = "You are at " + lp.label + " (" + lp.title + "). This learner " + lp.can_do + " Vocabulary: " + lp.vocab + ".";
        line(t, pal.text_muted, type::kSm, Face::Regular, 12.0f);
    };

    switch (v.kind()) {
        case Kind::Learn: {
            std::vector<Unit> units = v.units();
            const int ui_idx = std::clamp(v.prog.unit, 0, static_cast<int>(units.size()) - 1);
            line("UNIT " + std::to_string(ui_idx + 1) + " OF " + std::to_string(units.size()), pal.accent_text, type::kXs, Face::Bold, 4.0f);
            line(units[static_cast<size_t>(ui_idx)].title, pal.text_primary, type::kXl, Face::Bold, 6.0f);
            line("By the end you will be able to " + units[static_cast<size_t>(ui_idx)].goal + ".", pal.text_muted, type::kBody, Face::Regular, 14.0f);
            if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid, x, cy, 180, 42, "Start lesson", widgets::ButtonStyle::Primary), in, f.dt)) v.StartLesson();
            cy += 56.0f;
            level_card();
            const auto& book = Phrasebook(L.code);
            if (!book.empty() && v.row.level_index == 0) {
                if (!v.starter_built) {
                    v.starter_built = true;
                    for (const LevelPhrase& p : book) {
                        Block b; b.type = BlockType::Phrase;
                        b.phrase.text = p.text; b.phrase.reading = p.reading; b.phrase.meaning = p.meaning;
                        v.starter.push_back(std::move(b));
                    }
                }
                cy += 6.0f;
                line("Survival phrases - listen, then say them out loud", pal.accent_text, type::kSm, Face::Bold, 8.0f);
                BlockEnv env;
                env.f = &f; env.lang = &L; env.show_reading = v.EnvReading(); env.show_meaning = true;
                env.id_base = hid + 20; env.in = in;
                std::vector<Event> evs;
                env.events = &evs;
                for (size_t i = 0; i < v.starter.size(); ++i) cy += Run(env, v.starter[i], x, cy, w, true, static_cast<int>(i)) + 6.0f;
                for (const Event& ev : evs) v.Speak(ev);
            }
            break;
        }
        case Kind::Chat: {
            line("Let's talk", pal.text_primary, type::kXl, Face::Bold, 6.0f);
            line(std::string("A relaxed conversation in ") + L.name + " at your level. Everything you write is checked, and you always get suggested replies, so you are never stuck.", pal.text_muted, type::kBody, Face::Regular, 14.0f);
            line("Pick a topic to begin", pal.accent_text, type::kSm, Face::Bold, 8.0f);
            std::vector<std::string> topics = {"Introduce yourself", "My daily routine", "Food and restaurants", "Travel and holidays", "Hobbies and free time", "Work or study", "Family and friends", "Anything - you choose"};
            int clicked = -1;
            cy += ChipFlow(f, hid, topics, x, cy, w, in, &clicked) + 14.0f;
            if (clicked >= 0) v.StartChat(clicked == 7 ? "" : topics[static_cast<size_t>(clicked)]);
            line(std::string("Or just type below. Write in ") + L.name + ", or in English and the coach will show you how to say it.", pal.text_muted, type::kSm);
            level_card();
            break;
        }
        case Kind::Quiz: {
            line("Quiz", pal.text_primary, type::kXl, Face::Bold, 6.0f);
            line("Five questions at a time, marked as you go, with the reason for each answer. What should we practise?", pal.text_muted, type::kBody, Face::Regular, 14.0f);
            std::vector<std::string> topics = {"Mixed review"};
            std::vector<std::string> values = {""};
            for (const char* g : lp.new_grammar) { topics.push_back(text::Ellipsize(ui, g, 300.0f, type::kSm, Face::Bold)); values.push_back(std::string("grammar: ") + g); }
            for (const Unit& u : v.units()) { if (topics.size() >= 10) break; topics.push_back(u.title); values.push_back("vocabulary: " + u.theme); }
            int clicked = -1;
            cy += ChipFlow(f, hid, topics, x, cy, w, in, &clicked) + 14.0f;
            if (clicked >= 0) v.StartQuiz(values[static_cast<size_t>(clicked)]);
            line("Or type any topic below (for example: food vocabulary, or the past tense).", pal.text_muted, type::kSm, Face::Regular, 12.0f);
            level_card();
            break;
        }
        case Kind::Ask: {
            line("Ask anything", pal.text_primary, type::kXl, Face::Bold, 6.0f);
            line(std::string("Grammar, vocabulary, the difference between two words, how to say something politely. Answers are short, with examples you can listen to."), pal.text_muted, type::kBody, Face::Regular, 14.0f);
            line("Try one of these", pal.accent_text, type::kSm, Face::Bold, 8.0f);
            std::vector<std::string> qs = {"How do I introduce myself?", "What are the most useful phrases for travelling?", "How do I ask for directions politely?"};
            for (const char* g : lp.new_grammar) { if (qs.size() >= 7) break; qs.push_back(std::string("Explain: ") + g); }
            int clicked = -1;
            cy += ChipFlow(f, hid, qs, x, cy, w, in, &clicked) + 14.0f;
            if (clicked >= 0) v.SendUser(qs[static_cast<size_t>(clicked)]);
            level_card();
            break;
        }
        case Kind::Roleplay: break;
    }
    return cy - y;
}

// ---- role-play setup --------------------------------------------------------------------------------------------

float AppCore::DrawRoleplaySetup(const Frame& f, SessionView& v, float x, float y, float w, bool /*draw*/, const ::coach::UiInput& in) {
    ::coach::UiRenderer& ui = *f.ui;
    const theme::Palette& pal = *f.pal;
    const int hid = HidBase(v) + 100;
    float cy = y;
    ui.DrawText(x, cy, "Set the scene", pal.text_primary, type::kXl, Face::Bold);
    cy += 38.0f;
    cy += DrawWrapped(ui, x, cy, w, "You play yourself. The AI plays everyone else, each with their own personality, and they can talk to you and to each other. Pick a situation and how many people are in it.", pal.text_muted, type::kBody) + 14.0f;

    // scenario
    ui.DrawText(x, cy, "SITUATION", pal.text_faint, type::kXs, Face::Bold);
    cy += 20.0f;
    std::vector<std::string> names;
    for (const Scenario& s : Scenarios()) names.push_back(s.title);
    names.push_back("Your own scene...");
    const int custom_index = static_cast<int>(Scenarios().size());
    float fx = 0.0f, fy = 0.0f;
    for (size_t i = 0; i < names.size(); ++i) {
        float cw = ui.MeasureText(names[i], type::kSm, Face::Bold) + 22.0f;
        if (fx > 0 && fx + cw > w) { fx = 0; fy += 38.0f; }
        const bool sel = (v.cfg.scenario_id == "custom") ? static_cast<int>(i) == custom_index : (static_cast<int>(i) == v.scenario_choice && v.cfg.scenario_id != "custom");
        float ow = 0;
        if (DrawChip(f, hid + static_cast<int>(i), x + fx, cy + fy, 30.0f, names[i], sel, in, &ow)) {
            int count = std::max<int>(1, static_cast<int>(v.cfg.personas.size()));
            v.ApplyScenario(static_cast<int>(i) == custom_index ? -1 : static_cast<int>(i), static_cast<int>(i) == custom_index ? count : std::min(count, static_cast<int>(Scenarios()[i].cast.size())));
        }
        fx += cw + 8.0f;
    }
    cy += fy + 46.0f;

    if (v.cfg.scenario_id == "custom") {
        ui.DrawText(x, cy, "DESCRIBE THE SCENE (one sentence)", pal.text_faint, type::kXs, Face::Bold);
        cy += 20.0f;
        DrawField(f, v.custom_scenario, x, cy, w, 38.0f, "e.g. A family dinner where the grandparents ask about my new job", in);
        cy += 50.0f;
    } else {
        cy += DrawWrapped(ui, x, cy, w, v.cfg.setting + "  You are " + v.cfg.your_role + ".", pal.text_muted, type::kSm) + 14.0f;
    }

    // count stepper
    ui.DrawText(x, cy + 8.0f, "OTHER PEOPLE", pal.text_faint, type::kXs, Face::Bold);
    const int maxn = v.cfg.scenario_id == "custom" ? 5 : static_cast<int>(Scenarios()[static_cast<size_t>(std::clamp(v.scenario_choice, 0, custom_index - 1))].cast.size());
    const int n = static_cast<int>(v.cfg.personas.size());
    if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 40, x + 130, cy, 34, 30, "-"), in, f.dt) && n > 1) v.SetCastCount(n - 1);
    std::string ns = std::to_string(n);
    ui.DrawText(x + 176.0f, cy + 7.0f, ns, pal.text_primary, type::kMd, Face::Bold);
    if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 41, x + 204, cy, 34, 30, "+"), in, f.dt) && n < maxn) v.SetCastCount(n + 1);
    ui.DrawText(x + 252.0f, cy + 9.0f, "(" + std::to_string(n + 1) + " people in the scene, counting you)", pal.text_muted, type::kSm);
    cy += 46.0f;

    // cast
    ui.DrawText(x, cy, "THE CAST  -  edit names and roles freely", pal.text_faint, type::kXs, Face::Bold);
    cy += 22.0f;
    for (size_t i = 0; i < v.cfg.personas.size() && i < v.name_fields.size(); ++i) {
        Persona& p = v.cfg.personas[i];
        const float rh = 84.0f;
        ui.DrawRoundedRect(x, cy, w, rh, 12.0f, pal.surface);
        ui.DrawRoundedRectOutline(x, cy, w, rh, 12.0f, 1.0f, pal.border_soft);
        ui.DrawRoundedRect(x, cy + 8.0f, 3.0f, rh - 16.0f, 1.5f, PersonaColor(static_cast<int>(i)));
        ui.DrawCircle(x + 32.0f, cy + 30.0f, 16.0f, Alpha(PersonaColor(static_cast<int>(i)), 0.9f));
        std::string initial = p.name.empty() ? "?" : p.name.substr(0, static_cast<size_t>(text::NextBoundary(p.name, 0)));
        ui.DrawText(x + 32.0f - ui.MeasureText(initial, type::kBody, Face::Bold) * 0.5f, cy + 21.0f, initial, pal.on_accent, type::kBody, Face::Bold);
        const float fxn = x + 60.0f;
        const float nw = std::min(150.0f, w * 0.28f);
        DrawField(f, *v.name_fields[i], fxn, cy + 10.0f, nw, 34.0f, "Name", in);
        DrawField(f, *v.role_fields[i], fxn + nw + 8.0f, cy + 10.0f, w - (fxn - x) - nw - 8.0f - 100.0f, 34.0f, "Role in the scene", in);
        if (DrawChip(f, hid + 50 + static_cast<int>(i), x + w - 88.0f, cy + 13.0f, 28.0f, p.gender == 'f' ? "Woman" : "Man", false, in)) p.gender = p.gender == 'f' ? 'm' : 'f';
        std::string meta = p.personality + "  ·  speaks " + p.formality;
        ui.DrawText(fxn, cy + 54.0f, text::Ellipsize(ui, meta, w - 80.0f, type::kSm), pal.text_muted, type::kSm);
        cy += rh + 10.0f;
    }
    cy += 6.0f;

    const bool casting = v.Busy();
    if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 70, x, cy, 196, 40, casting ? "Casting..." : "Invent the cast with AI", widgets::ButtonStyle::Secondary), in, f.dt) && !casting) v.AutoCast();
    if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 71, x + 208, cy, 170, 40, "Start the scene", widgets::ButtonStyle::Primary), in, f.dt) && !casting) {
        std::string why;
        if (!v.StartScene(&why)) Toast(why);
    }
    cy += 52.0f;
    cy += DrawWrapped(ui, x, cy, w, "Tip: pick \"Invent the cast with AI\" for names, roles and personalities that fit the scene; then edit anything you like.", pal.text_faint, type::kXs) + 8.0f;
    return cy - y;
}

// ---- action bar (suggested replies and contextual buttons) -----------------------------------------------------------

float AppCore::DrawActionBar(const Frame& f, SessionView& v, float x, float y, float w, bool draw, const ::coach::UiInput& in) {
    ::coach::UiRenderer& ui = *f.ui;
    const theme::Palette& pal = *f.pal;
    const int hid = HidBase(v) + 300;
    if (v.Busy()) return 0.0f;
    float cy = y;
    float total = 0.0f;

    // Buttons for this kind of session
    std::vector<std::pair<std::string, int>> buttons;  // label, action code
    bool style_primary_first = true;
    int last_quiz = v.LastQuizEntry();
    bool lesson_exists = false;
    for (const Entry& e : v.entries) if (e.role == "coach" && e.kind == "lesson") lesson_exists = true;
    switch (v.kind()) {
        case Kind::Learn:
            if (lesson_exists) { buttons = {{"Practice with a quiz", 1}, {"Next unit  \xE2\x86\x92", 2}, {"Teach it again", 3}}; }
            break;
        case Kind::Quiz:
            if (last_quiz >= 0) {
                bool all = true;
                for (const Block& b : v.entries[static_cast<size_t>(last_quiz)].blocks)
                    if (b.type == BlockType::Quiz) for (const QuizItemData& q : b.items) if (!q.answered) all = false;
                if (all && static_cast<size_t>(last_quiz) + 1 >= v.entries.size()) buttons = {{"Five more questions", 4}};
            }
            break;
        case Kind::Roleplay:
            if (v.cfg.started && !v.cfg.ended) buttons = {{"End scene and get feedback", 5}};
            else if (v.cfg.ended) { buttons = {{"Run this scene again", 6}}; }
            break;
        default: break;
    }
    if (!buttons.empty()) {
        float bx = x;
        for (size_t i = 0; i < buttons.size(); ++i) {
            float bw = ui.MeasureText(buttons[i].first, type::kSm, Face::Bold) + 34.0f;
            if (draw) {
                widgets::ButtonStyle st = (i == 0 && style_primary_first && v.kind() != Kind::Roleplay) ? widgets::ButtonStyle::Primary : widgets::ButtonStyle::Secondary;
                if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + static_cast<int>(i), bx, cy, bw, 34, buttons[i].first, st), in, f.dt)) {
                    switch (buttons[i].second) {
                        case 1: v.StartPractice(); break;
                        case 2: v.NextUnit(); break;
                        case 3: v.StartLesson(); break;
                        case 4: v.StartQuiz(v.cfg.topic); break;
                        case 5: v.EndScene(); break;
                        case 6: RunAgain(v); break;
                    }
                }
            }
            bx += bw + 8.0f;
        }
        cy += 42.0f;
        total += 42.0f;
    }

    // Suggested replies
    std::vector<Suggestion> sug = v.LastSuggestions();
    if (!sug.empty() && !(v.kind() == Kind::Roleplay && v.cfg.ended)) {
        const bool followups = v.kind() == Kind::Ask;
        const bool show_reading = v.EnvReading();
        const bool hide_meaning = v.level().reveal_meaning;
        if (!followups) {
            if (draw) ui.DrawText(x, cy, "YOU COULD SAY", pal.text_faint, type::kXs, Face::Bold);
            cy += 18.0f; total += 18.0f;
        }
        float fx = 0.0f, row_h = 0.0f, fy = 0.0f;
        const float maxw = std::min(300.0f, w);
        for (size_t i = 0; i < sug.size(); ++i) {
            const Suggestion& s = sug[i];
            const float cw = followups ? std::min(maxw + 60.0f, ui.MeasureText(s.text, type::kSm, Face::Bold) + 36.0f) : maxw;
            float inner = cw - 24.0f - (followups ? 0.0f : 30.0f);
            float h = 12.0f;
            h += DrawWrapped(ui, 0, 0, inner, s.text, pal.text_primary, type::kSm, Face::Bold, false);
            if (!followups && show_reading && !s.reading.empty() && s.reading != s.text) h += DrawWrapped(ui, 0, 0, inner, s.reading, pal.text_muted, type::kXs, Face::Regular, false);
            if (!followups && !s.meaning.empty() && !hide_meaning) h += DrawWrapped(ui, 0, 0, inner, s.meaning, pal.text_muted, type::kXs, Face::Regular, false);
            h += 10.0f + (followups ? 0.0f : 18.0f);
            if (fx > 0 && fx + cw > w) { fx = 0; fy += row_h + 8.0f; row_h = 0; }
            if (draw) {
                const int id = hid + 20 + static_cast<int>(i);
                bool hov = Over(in, x + fx, cy + fy, cw, h);
                float t = f.hover->Track(id, hov, f.dt);
                ui.DrawRoundedRect(x + fx, cy + fy, cw, h, 10.0f, ::coach::LerpColor(pal.surface, pal.surface_hover, t));
                ui.DrawRoundedRectOutline(x + fx, cy + fy, cw, h, 10.0f, 1.0f, ::coach::LerpColor(pal.border_soft, pal.accent, t));
                float ty = cy + fy + 8.0f;
                ty += DrawWrapped(ui, x + fx + 12.0f, ty, inner, s.text, pal.text_primary, type::kSm, Face::Bold, true);
                if (!followups && show_reading && !s.reading.empty() && s.reading != s.text) ty += DrawWrapped(ui, x + fx + 12.0f, ty, inner, s.reading, pal.accent_text, type::kXs, Face::Regular, true);
                if (!followups && !s.meaning.empty() && !hide_meaning) ty += DrawWrapped(ui, x + fx + 12.0f, ty, inner, s.meaning, pal.text_muted, type::kXs, Face::Regular, true);
                bool on_listen = false, on_send = false;
                if (!followups) {
                    const float lx = x + fx + cw - 30.0f;
                    on_listen = DrawIconButton(f, id + 100, lx, cy + fy + 6.0f, 24.0f, "\xE2\x96\xB6", in, false, 10.0f);
                    if (on_listen) v.SpeakText(s.text, s.reading, false, -1);
                    // "Say it" sends straight away; clicking elsewhere on the card fills the box so you can edit
                    float sw = ui.MeasureText("Say it  \xE2\x86\x92", type::kXs, Face::Bold) + 14.0f;
                    float sx = x + fx + cw - sw - 8.0f, sy = cy + fy + h - 24.0f;
                    bool hs = Over(in, sx, sy, sw, 20.0f);
                    ui.DrawRoundedRect(sx, sy, sw, 20.0f, 10.0f, hs ? pal.accent : pal.accent_soft);
                    ui.DrawText(sx + 7.0f, sy + 4.0f, "Say it  \xE2\x86\x92", hs ? pal.on_accent : pal.accent_text, type::kXs, Face::Bold);
                    on_send = hs && in.clicked;
                }
                if (on_send) { v.SendUser(s.text); }
                else if (!on_listen && hov && in.clicked) {
                    if (followups) v.SendUser(s.text);
                    else { v.input.SetText(s.text); focus_ = &v.input; }
                }
            }
            row_h = std::max(row_h, h);
            fx += cw + 8.0f;
        }
        const float used = fy + row_h;
        cy += used; total += used;
    }
    return total > 0.0f ? total + 10.0f : 0.0f;
}

// ---- the pane -------------------------------------------------------------------------------------------------------------

void AppCore::DrawSessionPane(const Frame& f, SessionView& v, DockNode* leaf, float x, float y, float w, float h, bool interact) {
    ::coach::UiRenderer& ui = *f.ui;
    const theme::Palette& pal = *f.pal;
    const bool pane_hot = interact && Over(raw_in_, x, y, w, h);
    const ::coach::UiInput in = Masked(raw_in_, pane_hot);
    if (pane_hot && raw_in_.pressed) pane_focus_ = &v.input;

    const Language& L = v.lang();
    const LevelProfile lp = v.level();
    const Kind kind = v.kind();
    const int hid = HidBase(v);
    const float pad = 18.0f;
    const float cw = std::min(w - pad * 2.0f, 880.0f);
    const float cx = x + (w - cw) * 0.5f;
    const bool narrow = w < 560.0f;

    // ---- header ----  (short, wide panes get a one-row header so the transcript keeps its room)
    const bool compact = h < 600.0f && w >= 700.0f;
    const float hdr_h = compact ? 50.0f : 82.0f;
    {
        const float exp_w = 96.0f;
        const float tw_max = compact ? std::min(cw * 0.28f, 260.0f) : cw - exp_w - 12.0f;
        std::string title = text::Ellipsize(ui, v.row.title, tw_max, type::kMd, Face::Bold);
        const bool hov = Over(in, cx, y + 10.0f, std::min(tw_max, ui.MeasureText(title, type::kMd, Face::Bold)), 26.0f);
        ui.DrawText(cx, y + 13.0f, title, hov ? pal.accent_text : pal.text_primary, type::kMd, Face::Bold);
        if (hov && in.clicked) {
            modal_ = ModalKind::Rename; modal_session_ = v.row.id;
            rename_field_.SetText(v.row.title);
            focus_ = &rename_field_;
        }
        if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 1, cx + cw - exp_w, y + 10.0f, exp_w, 30, "Export  \xE2\x96\xBC"), in, f.dt)) {
            const int64_t sid = v.row.id;
            ShowMenu(cx + cw - 250.0f, y + 44.0f,
                     {{"Export as JSON", "structured, complete", true, false, [this, sid] { if (SessionView* s = View(sid)) { std::string e; std::string p = WriteExport(*s, false, data_dir_, &e); Toast(p.empty() ? e : "Exported to " + p); } }},
                      {"Export as Markdown", "readable transcript", true, false, [this, sid] { if (SessionView* s = View(sid)) { std::string e; std::string p = WriteExport(*s, true, data_dir_, &e); Toast(p.empty() ? e : "Exported to " + p); } }},
                      {"", "", true, true, nullptr},
                      {"Folder: " + ExportFolder(data_dir_), "", false, false, nullptr}},
                     330.0f);
        }

        // chips
        float px = compact ? cx + std::min(tw_max, ui.MeasureText(title, type::kMd, Face::Bold)) + 16.0f : cx;
        const float py = compact ? y + 13.0f : y + 48.0f;
        const float chip_limit = compact ? cx + cw - exp_w - 12.0f : cx + cw;
        auto pill = [&](const std::string& s, ::coach::UiColor fill, ::coach::UiColor tc) {
            float pw = ui.MeasureText(s, type::kXs, Face::Bold) + 18.0f;
            if (px + pw > chip_limit) return;
            widgets::DrawPill(ui, px, py, 24.0f, s, fill, tc, type::kXs, Face::Bold, 9.0f);
            px += pw + 6.0f;
        };
        pill(InfoFor(kind).label, pal.accent_soft, pal.accent_text);
        pill(L.native, pal.surface_alt, pal.text_primary);
        auto chip = [&](int id, const std::string& s) {
            float pw = ui.MeasureText(s, type::kXs, Face::Bold) + 22.0f;
            if (px + pw > chip_limit) return false;
            float ow = 0;
            bool clicked = DrawChip(f, hid + id, px, py, 24.0f, s, false, in, &ow, type::kXs);
            px += ow + 6.0f;
            return clicked;
        };
        if (chip(2, "Level: " + lp.label + " \xE2\x96\xBC")) {
            std::vector<MenuItem> items;
            const int64_t sid = v.row.id;
            for (size_t i = 0; i < L.levels.size(); ++i) {
                LevelProfile p = ProfileFor(L, static_cast<int>(i));
                items.push_back({std::string(L.levels[i]) + "  -  " + p.title, static_cast<int>(i) == v.row.level_index ? "current" : "", true, false,
                                 [this, sid, i] { if (SessionView* s = View(sid)) { s->SetLevel(static_cast<int>(i)); RefreshSessions(); } }});
            }
            ShowMenu(px - 140.0f, py + 30.0f, items, 300.0f);
        }
        if (L.dialects.size() > 1) {
            if (chip(3, std::string(FindDialect(L, v.row.dialect).label) + " \xE2\x96\xBC")) {
                std::vector<MenuItem> items;
                const int64_t sid = v.row.id;
                for (const Dialect& d : L.dialects) {
                    std::string did = d.id;
                    items.push_back({d.label, did == FindDialect(L, v.row.dialect).id ? "current" : "", true, false, [this, sid, did] { if (SessionView* s = View(sid)) s->SetDialect(did); }});
                }
                ShowMenu(px - 120.0f, py + 30.0f, items, 240.0f);
            }
        }
        if (kind != Kind::Quiz && chip(4, std::string("Tone: ") + StyleLabel(v.cfg.style))) v.CycleStyle();
        if (*L.reading_name && !narrow && !compact && chip(5, std::string(L.reading_name) + ": " + (v.EnvReading() ? "on" : "off"))) { v.reading_off = v.EnvReading(); v.show_reading_override = !v.reading_off; }
        ui.DrawRect(x, y + hdr_h, w, 1.0f, pal.border_soft);
    }

    // ---- progress strip ----
    float strip_y = y + hdr_h + 8.0f, strip_h = 0.0f;
    if (kind == Kind::Learn) {
        std::vector<Unit> units = v.units();
        const int n = static_cast<int>(units.size());
        const int u = std::clamp(v.prog.unit, 0, std::max(0, n - 1));
        ui.DrawText(cx, strip_y + 2.0f, text::Ellipsize(ui, "Unit " + std::to_string(u + 1) + " of " + std::to_string(n) + "  ·  " + units[static_cast<size_t>(u)].title, cw - 110.0f, type::kSm, Face::Bold), pal.text_primary, type::kSm, Face::Bold);
        const float bw = cw - 100.0f;
        ui.DrawRoundedRect(cx, strip_y + 26.0f, bw, 6.0f, 3.0f, pal.surface_alt);
        float frac = n ? static_cast<float>(v.prog.done.size()) / static_cast<float>(n) : 0.0f;
        if (frac > 0.0f) ui.DrawRoundedRect(cx, strip_y + 26.0f, std::max(6.0f, bw * frac), 6.0f, 3.0f, pal.success);
        if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 10, cx + cw - 90.0f, strip_y, 90.0f, 28, "Units \xE2\x96\xBC"), in, f.dt)) {
            std::vector<MenuItem> items;
            const int64_t sid = v.row.id;
            for (int i = 0; i < n; ++i) {
                items.push_back({std::to_string(i + 1) + ". " + units[static_cast<size_t>(i)].title, v.prog.IsDone(i) ? "done" : (i == u ? "current" : ""), true, false,
                                 [this, sid, i] { if (SessionView* s = View(sid)) { s->SetUnit(i); RefreshSessions(); } }});
            }
            ShowMenu(cx + cw - 300.0f, strip_y + 32.0f, items, 300.0f);
        }
        strip_h = 44.0f;
    } else if (kind == Kind::Quiz && v.prog.quiz_total > 0) {
        char buf[96];
        std::snprintf(buf, sizeof(buf), "Score: %d / %d  (%d%%)", v.prog.quiz_correct, v.prog.quiz_total, v.prog.quiz_correct * 100 / std::max(1, v.prog.quiz_total));
        ui.DrawText(cx, strip_y + 4.0f, buf, pal.text_primary, type::kSm, Face::Bold);
        strip_h = 28.0f;
    } else if (kind == Kind::Roleplay && v.cfg.started) {
        float px = cx;
        ui.DrawText(px, strip_y + 5.0f, text::Ellipsize(ui, v.cfg.scenario_title, 160.0f, type::kSm, Face::Bold), pal.text_muted, type::kSm, Face::Bold);
        px += std::min(170.0f, ui.MeasureText(v.cfg.scenario_title, type::kSm, Face::Bold) + 16.0f);
        for (size_t i = 0; i < v.cfg.personas.size(); ++i) {
            const Persona& p = v.cfg.personas[i];
            float pw = ui.MeasureText(p.name, type::kXs, Face::Bold) + 36.0f;
            if (px + pw > cx + cw) break;
            ui.DrawRoundedRect(px, strip_y, pw, 26.0f, 13.0f, Alpha(PersonaColor(static_cast<int>(i)), 0.16f));
            ui.DrawCircle(px + 13.0f, strip_y + 13.0f, 6.0f, PersonaColor(static_cast<int>(i)));
            ui.DrawText(px + 26.0f, strip_y + 7.0f, p.name, pal.text_primary, type::kXs, Face::Bold);
            px += pw + 6.0f;
        }
        strip_h = 34.0f;
    }

    // ---- bottom stack: banner, action bar, composer ----
    std::string issue = v.error;
    bool can_retry = v.CanRetry();
    if (issue.empty() && !ollama_ok_) issue = "Can't reach Ollama at " + svc_.host + ":" + std::to_string(svc_.port) + ". Start it with:  ollama serve    - the app reconnects by itself.";
    else if (issue.empty() && models_.empty()) issue = "Ollama is running but has no models. Install one:  ollama pull llama3.2:3b";
    const bool conn_issue = v.error.empty() && !issue.empty();
    float banner_h = 0.0f;
    if (!issue.empty()) banner_h = DrawWrapped(ui, 0, 0, cw - 150.0f, issue, pal.text_primary, type::kSm, Face::Regular, false) + 22.0f;

    const bool composer = [&] {
        if (kind == Kind::Roleplay) return v.cfg.started;
        if (kind == Kind::Quiz) return v.HasPendingTyped() || v.LastQuizEntry() < 0 || [&] {
            for (const Block& b : v.entries[static_cast<size_t>(v.LastQuizEntry())].blocks)
                if (b.type == BlockType::Quiz) for (const QuizItemData& q : b.items) if (!q.answered) return false;
            return true; }();
        return true;
    }();
    const float comp_w = cw - 92.0f;
    float comp_h = composer ? std::max(52.0f, widgets::MeasureTextAreaHeight(ui, v.input, comp_w, 1, 6)) : 0.0f;
    const float act_h = DrawActionBar(f, v, cx, 0, cw, false, in);
    const float bottom_h = 12.0f + (composer ? comp_h + 6.0f : 0.0f) + (act_h > 0 ? act_h + 6.0f : 0.0f) + (banner_h > 0 ? banner_h + 8.0f : 0.0f);
    const float view_top = strip_y + strip_h + 2.0f;
    const float view_bottom = y + h - bottom_h;

    // ---- transcript ----
    const float vh = std::max(40.0f, view_bottom - view_top);
    if (pane_hot && f.wheel != 0.0 && Over(in, x, view_top, w, vh)) v.stick_to_bottom = false;
    scroller_.Begin(ui, v.scroll, x, view_top, w, vh, in, f.wheel);
    const float offset = v.scroll.offset.value;
    float cy = view_top - offset + 10.0f;
    const ::coach::UiInput tin = Masked(in, Over(in, x, view_top, w, vh));
    bool any_visible = false;
    for (const Entry& e : v.entries) if (!e.hidden) any_visible = true;

    if (kind == Kind::Roleplay && !v.cfg.started) {
        cy += DrawRoleplaySetup(f, v, cx, cy, cw, true, tin);
    } else if (!any_visible && !v.Busy()) {
        cy += DrawStart(f, v, cx, cy, cw, true, tin);
    } else {
        for (size_t i = 0; i < v.entries.size(); ++i) {
            if (v.entries[i].hidden) continue;
            cy += DrawEntry(f, v, i, cx, cy, cw, true, tin, view_top, view_bottom) + 16.0f;
        }
    }
    const float content_h = (cy - (view_top - offset)) + 20.0f;
    scroller_.End(ui, pal, v.scroll, content_h, f.dt);
    if (v.stick_to_bottom && any_visible) {
        v.scroll.ScrollToBottom(false);
        if (!v.Busy()) v.stick_to_bottom = false;
    }

    // ---- bottom ----
    float by = y + h - bottom_h + 6.0f;
    if (banner_h > 0.0f) {
        ui.DrawRoundedRect(cx, by, cw, banner_h, 10.0f, conn_issue ? Alpha(pal.warning, 0.14f) : pal.danger_soft);
        ui.DrawRoundedRectOutline(cx, by, cw, banner_h, 10.0f, 1.0f, Alpha(conn_issue ? pal.warning : pal.danger, 0.5f));
        DrawWrapped(ui, cx + 14.0f, by + 11.0f, cw - 150.0f, issue, pal.text_primary, type::kSm);
        if (conn_issue) {
            if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 20, cx + cw - 108.0f, by + banner_h * 0.5f - 14.0f, 96, 28, "Retry now"), in, f.dt)) Reconnect();
        } else {
            if (can_retry && widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 21, cx + cw - 164.0f, by + banner_h * 0.5f - 14.0f, 80, 28, "Retry", widgets::ButtonStyle::Primary), in, f.dt)) { Reconnect(); v.Retry(); }
            if (widgets::DrawButton(ui, *f.hover, pal, Btn(hid + 22, cx + cw - 78.0f, by + banner_h * 0.5f - 14.0f, 68, 28, "Dismiss", widgets::ButtonStyle::Ghost), in, f.dt)) v.error.clear();
        }
        by += banner_h + 8.0f;
    }
    if (act_h > 0.0f) {
        DrawActionBar(f, v, cx, by, cw, true, in);
        by += act_h + 6.0f;
    }
    if (composer) {
        const bool focused = focus_ == &v.input;
        ui.DrawShadow(cx, by, cw, comp_h, 14.0f, 14.0f, 0.0f, 4.0f, Alpha(pal.shadow, 0.5f));
        ui.DrawRoundedRect(cx, by, cw, comp_h, 14.0f, pal.surface);
        ui.DrawRoundedRectOutline(cx, by, cw, comp_h, 14.0f, 1.0f, focused ? pal.accent : pal.border);
        std::string ph;
        switch (kind) {
            case Kind::Learn: ph = "Ask a question about the lesson, or try saying something..."; break;
            case Kind::Chat: ph = std::string(L.code) == "en" ? std::string("Write a message in English...") : std::string("Write in ") + L.name + " - or in English, and I'll show you how to say it"; break;
            case Kind::Roleplay: ph = "Say something as " + v.cfg.your_role + "..."; break;
            case Kind::Quiz: ph = v.HasPendingTyped() ? "Type your answer, then press Enter" : "Type a topic for a new quiz..."; break;
            case Kind::Ask: ph = "Ask a question about " + std::string(L.name) + "..."; break;
        }
        if (in.pressed && Over(in, cx, by, cw, comp_h)) press_focus_ = &v.input;
        widgets::DrawTextArea(ui, pal, cx, by, comp_w, comp_h, v.input, ph, in, f.dt);
        const bool busy = v.Busy();
        const bool can_send = !v.input.buffer.empty() && !busy;
        widgets::ButtonSpec b = Btn(hid + 30, cx + cw - 82.0f, by + comp_h - 44.0f, 72, 34, busy ? "Stop" : "Send", busy ? widgets::ButtonStyle::Danger : widgets::ButtonStyle::Primary);
        b.enabled = busy || can_send;
        if (widgets::DrawButton(ui, *f.hover, pal, b, in, f.dt)) {
            if (busy) v.Stop();
            else { std::string t = v.input.buffer; v.input.Clear(); v.SendUser(t); }
        }
    }
    (void)leaf;
}

}  // namespace coach::coach
