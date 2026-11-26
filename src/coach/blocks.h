// blocks.h - turns the model's structured JSON reply into native UI.
//
// A coach message is a list of Blocks (phrase rows you can listen to,
// correction cards, grammar callouts, quiz questions...). Blocks are
// built from the JSON - which may still be arriving, see
// llm/json_partial.h - and drawn by Run(), which both measures and draws
// so the two can never disagree.
//
// Anything older that is not structured (history from before this
// version) is shown as Markdown through the same path.

#ifndef COACH_COACH_BLOCKS_H
#define COACH_COACH_BLOCKS_H

#include <algorithm>
#include <string>
#include <vector>

#include "coach/config.h"
#include "coach/languages.h"
#include "coach/levels.h"
#include "coach/ui_common.h"
#include "json.hpp"
#include "llm/json_partial.h"

namespace coach::coach {

using nlohmann::json;

struct PhraseData {
    std::string text, reading, meaning, note, speaker;
    int persona = -1;  // index into the role-play cast, -1 = none
};
struct MistakeData {
    std::string wrong, right, why;
};
struct QuizItemData {
    bool choice = true;
    std::string prompt, reading, explanation, typed;
    std::vector<std::string> options, accepted;
    int answer = -1;
    int picked = -1;  // chosen option (choice items)
    bool answered = false;
    bool correct = false;
};

enum class BlockType { Heading, Para, Phrase, Check, Callout, Quiz };
enum class Mood { Neutral, Good, Warn, Info, Accent };

struct Block {
    BlockType type = BlockType::Para;
    std::string text, title;
    Mood mood = Mood::Neutral;
    PhraseData phrase;
    // Check
    std::string status, original, corrected, corrected_reading, meaning, tip;
    std::vector<MistakeData> mistakes;
    // Quiz
    std::vector<QuizItemData> items;
    // State and caches
    bool revealed = false;
    text::RichLayout rich;
    float rich_w = -1.0f;
    text::DiffLayout diff;
    float diff_w = -1.0f;
};

struct Event {
    enum Type { Speak, SpeakSlow, QuizPick } type = Speak;
    std::string text, reading;
    int a = 0, b = -1;  // Speak: b = persona index.  QuizPick: a = item, b = option
};

// ---- Building blocks from JSON -----------------------------------------------------------
namespace detail {

inline std::string S(const json& j, const char* key) {
    if (j.is_object() && j.contains(key) && j[key].is_string()) return j[key].get<std::string>();
    return "";
}
inline PhraseData PhraseFrom(const json& j) {
    PhraseData p;
    p.text = S(j, "text"); p.reading = S(j, "reading"); p.meaning = S(j, "meaning"); p.note = S(j, "note");
    return p;
}
inline Block PhraseBlock(PhraseData p) {
    Block b; b.type = BlockType::Phrase; b.phrase = std::move(p); return b;
}
inline Block CalloutBlock(const std::string& title, const std::string& text, Mood m) {
    Block b; b.type = BlockType::Callout; b.title = title; b.text = text; b.mood = m; return b;
}
inline Block ParaBlock(const std::string& text) { Block b; b.type = BlockType::Para; b.text = text; return b; }
inline Block HeadingBlock(const std::string& text) { Block b; b.type = BlockType::Heading; b.text = text; return b; }

inline int PersonaIndex(const std::vector<Persona>& cast, const std::string& name) {
    for (size_t i = 0; i < cast.size(); ++i) if (cast[i].name == name) return static_cast<int>(i);
    return -1;
}
inline const json& Arr(const json& j, const char* key) {
    static const json empty = json::array();
    return (j.is_object() && j.contains(key) && j[key].is_array()) ? j[key] : empty;
}

inline void AddCheck(std::vector<Block>& out, const json& c, const std::string& user_text) {
    if (!c.is_object()) return;
    std::string status = S(c, "status");
    if (status.empty() || status == "none") return;
    Block b;
    b.type = BlockType::Check;
    b.status = status;
    b.original = user_text;
    b.corrected = S(c, "corrected"); b.corrected_reading = S(c, "corrected_reading");
    b.meaning = S(c, "meaning"); b.tip = S(c, "tip");
    for (const json& m : Arr(c, "mistakes")) {
        MistakeData d{S(m, "wrong"), S(m, "right"), S(m, "why")};
        if (!d.wrong.empty() || !d.right.empty()) b.mistakes.push_back(std::move(d));
    }
    out.push_back(std::move(b));
}

}  // namespace detail

// `kind` is the stored message kind; `content` the raw text (JSON for structured kinds, possibly partial).
inline std::vector<Block> BuildBlocks(const std::string& kind, const std::string& content, const std::string& user_text,
                                      const std::vector<Persona>& cast, const std::string& meta_text) {
    using namespace detail;
    std::vector<Block> out;
    if (content.empty()) return out;
    json j = llm::ParsePartial(content);
    if (kind.empty() || !j.is_object()) {  // legacy Markdown, or a reply that never became JSON
        out.push_back(ParaBlock(content));
        return out;
    }
    if (kind == "chat") {
        if (j.contains("check")) AddCheck(out, j["check"], user_text);
        if (j.contains("reply") && j["reply"].is_object() && !S(j["reply"], "text").empty())
            out.push_back(PhraseBlock(PhraseFrom(j["reply"])));
    } else if (kind == "scene") {
        if (j.contains("check")) AddCheck(out, j["check"], user_text);
        for (const json& t : Arr(j, "turns")) {
            PhraseData p = PhraseFrom(t);
            if (p.text.empty()) continue;
            p.speaker = S(t, "speaker");
            p.persona = PersonaIndex(cast, p.speaker);
            out.push_back(PhraseBlock(std::move(p)));
        }
    } else if (kind == "lesson") {
        if (!S(j, "intro").empty()) out.push_back(ParaBlock(S(j, "intro")));
        const json& ph = Arr(j, "phrases");
        if (!ph.empty()) out.push_back(HeadingBlock("Say it"));
        for (const json& p : ph) if (!S(p, "text").empty()) out.push_back(PhraseBlock(PhraseFrom(p)));
        if (!S(j, "sound_tip").empty()) out.push_back(CalloutBlock("Sound tip", S(j, "sound_tip"), Mood::Info));
        if (j.contains("grammar") && j["grammar"].is_object() && !S(j["grammar"], "explanation").empty()) {
            const json& g = j["grammar"];
            out.push_back(CalloutBlock("Grammar: " + S(g, "title"), S(g, "explanation"), Mood::Accent));
            for (const json& e : Arr(g, "examples")) if (!S(e, "text").empty()) out.push_back(PhraseBlock(PhraseFrom(e)));
        }
        const json& dl = Arr(j, "dialogue");
        if (!dl.empty()) out.push_back(HeadingBlock("Mini dialogue"));
        for (const json& l : dl) {
            PhraseData p = PhraseFrom(l);
            if (p.text.empty()) continue;
            p.speaker = S(l, "speaker");
            p.persona = (p.speaker == "B" || p.speaker == "b") ? 1 : 0;
            out.push_back(PhraseBlock(std::move(p)));
        }
        if (!S(j, "try_it").empty()) out.push_back(CalloutBlock("Your turn", S(j, "try_it"), Mood::Good));
    } else if (kind == "quiz") {
        Block b;
        b.type = BlockType::Quiz;
        b.title = S(j, "topic");
        json meta = json::parse(meta_text.empty() ? "{}" : meta_text, nullptr, false);
        const json& saved = Arr(meta.is_object() ? meta : json::object(), "a");
        size_t idx = 0;
        for (const json& it : Arr(j, "items")) {
            if (!it.is_object() || !it.contains("explanation")) continue;  // item still streaming
            QuizItemData q;
            q.choice = S(it, "type") != "type";
            q.prompt = S(it, "prompt"); q.reading = S(it, "reading"); q.explanation = S(it, "explanation");
            for (const json& o : Arr(it, "options")) if (o.is_string()) q.options.push_back(o.get<std::string>());
            for (const json& o : Arr(it, "accepted")) if (o.is_string()) q.accepted.push_back(o.get<std::string>());
            q.answer = it.contains("answer") && it["answer"].is_number_integer() ? it["answer"].get<int>() : -1;
            if (q.choice && (q.options.size() < 2 || q.answer < 0 || q.answer >= static_cast<int>(q.options.size()))) continue;  // unusable
            if (!q.choice && q.accepted.empty()) continue;
            if (idx < saved.size() && saved[idx].is_object()) {
                q.answered = true;
                q.picked = saved[idx].value("p", -1);
                q.typed = saved[idx].value("t", "");
                q.correct = saved[idx].value("c", false);
            }
            ++idx;
            b.items.push_back(std::move(q));
        }
        if (!b.items.empty()) out.push_back(std::move(b));
    } else if (kind == "answer") {
        if (!S(j, "answer").empty()) out.push_back(ParaBlock(S(j, "answer")));
        for (const json& e : Arr(j, "examples")) if (!S(e, "text").empty()) out.push_back(PhraseBlock(PhraseFrom(e)));
        if (!S(j, "watch_out").empty()) out.push_back(CalloutBlock("Watch out", S(j, "watch_out"), Mood::Warn));
    } else if (kind == "review") {
        if (!S(j, "summary").empty()) out.push_back(ParaBlock(S(j, "summary")));
        std::string well;
        for (const json& w : Arr(j, "went_well")) if (w.is_string()) well += "- " + w.get<std::string>() + "\n";
        if (!well.empty()) out.push_back(CalloutBlock("What went well", well, Mood::Good));
        Block fix;
        fix.type = BlockType::Check;
        fix.status = "review";
        for (const json& m : Arr(j, "to_improve")) {
            MistakeData d{S(m, "wrong"), S(m, "right"), S(m, "why")};
            if (!d.wrong.empty() || !d.right.empty()) fix.mistakes.push_back(std::move(d));
        }
        if (!fix.mistakes.empty()) out.push_back(std::move(fix));
        const json& up = Arr(j, "useful_phrases");
        if (!up.empty()) out.push_back(HeadingBlock("Worth remembering"));
        for (const json& p : up) if (!S(p, "text").empty()) out.push_back(PhraseBlock(PhraseFrom(p)));
        if (!S(j, "next_step").empty()) out.push_back(CalloutBlock("Next step", S(j, "next_step"), Mood::Accent));
    } else {
        out.push_back(ParaBlock(content));
    }
    return out;
}

// ---- Layout + drawing -------------------------------------------------------------------------

struct BlockEnv {
    const Frame* f = nullptr;
    const Language* lang = nullptr;
    bool show_reading = true;
    bool show_meaning = true;
    bool reveal_meaning = false;  // meanings stay hidden until the card is tapped
    const std::vector<Persona>* cast = nullptr;
    int id_base = 0;              // unique hover ids for this entry
    std::vector<Event>* events = nullptr;
    ::coach::UiInput in;          // already masked to the visible transcript
    bool* dirty = nullptr;        // set when a click changes a block's height
};

inline bool HasScript(const std::string& code, const std::string& s) {
    size_t pos = 0;
    while (pos < s.size()) {
        size_t len = 1;
        uint32_t cp = text::CodepointAt(s, pos, &len);
        if (code == "ja" && ((cp >= 0x3040 && cp <= 0x30FF) || (cp >= 0x4E00 && cp <= 0x9FFF))) return true;
        if (code == "zh" && cp >= 0x4E00 && cp <= 0x9FFF) return true;
        if (code == "ru" && cp >= 0x400 && cp <= 0x4FF) return true;
        pos += len ? len : 1;
    }
    return false;
}

// A phrase is worth a Listen button only when it is in the target language
// (the coach's English explanations are not).
inline bool Speakable(const Language& lang, const PhraseData& p) {
    if (p.text.empty()) return false;
    const std::string code = lang.code;
    if (code == "en") return true;
    if (code == "ja" || code == "zh" || code == "ru") return HasScript(code, p.text);
    return !p.meaning.empty();
}

inline ::coach::UiColor MoodColor(const theme::Palette& pal, Mood m) {
    switch (m) {
        case Mood::Good: return pal.success;
        case Mood::Warn: return pal.warning;
        case Mood::Info: return pal.accent_text;
        case Mood::Accent: return pal.accent;
        default: return pal.text_muted;
    }
}

namespace detail {

inline const text::RichLayout& Rich(const BlockEnv& e, Block& b, const std::string& s, float w, float size) {
    if (b.rich_w != w) {
        b.rich = text::LayoutRich(*e.f->ui, s, w, size, true);
        b.rich_w = w;
    }
    return b.rich;
}

inline void PushSpeak(const BlockEnv& e, const std::string& text, const std::string& reading, bool slow, int persona) {
    if (!e.events) return;
    Event ev;
    ev.type = slow ? Event::SpeakSlow : Event::Speak;
    ev.text = text; ev.reading = reading; ev.b = persona;
    e.events->push_back(std::move(ev));
}

// Listen + Slow buttons; returns the width they use.
inline float ListenButtons(const BlockEnv& e, int id, float right, float y, const std::string& text, const std::string& reading,
                           int persona) {
    const Frame& f = *e.f;
    const float bw = 44.0f, s = 28.0f, gap = 4.0f;
    float x1 = right - bw, x0 = x1 - gap - s;
    if (DrawIconButton(f, id, x0, y, s, "\xE2\x96\xB6", e.in, false, 11.0f)) PushSpeak(e, text, reading, false, persona);
    widgets::ButtonSpec slow = Btn(id + 1, x1, y, bw, s, "Slow", widgets::ButtonStyle::Ghost);
    slow.size = type::kXs;
    if (widgets::DrawButton(*f.ui, *f.hover, *f.pal, slow, e.in, f.dt)) PushSpeak(e, text, reading, true, persona);
    return s + gap + bw;
}

}  // namespace detail

// Measures (draw=false) or draws one block with its top-left at (x, y) and width w. Returns its height.
inline float Run(BlockEnv& e, Block& b, float x, float y, float w, bool draw, int bi) {
    using namespace detail;
    const Frame& f = *e.f;
    ::coach::UiRenderer& ui = *f.ui;
    const theme::Palette& pal = *f.pal;
    const int id = e.id_base + bi * 64;

    switch (b.type) {
        case BlockType::Heading: {
            if (draw) ui.DrawText(x, y + 8.0f, b.text, pal.accent_text, type::kSm, Face::Bold);
            return 28.0f;
        }
        case BlockType::Para: {
            const text::RichLayout& L = Rich(e, b, b.text, w, type::kBody);
            if (draw) DrawRich(ui, pal, L, x, y, w, pal.text_primary);
            return L.height + 2.0f;
        }
        case BlockType::Callout: {
            const float pad = 12.0f;
            ::coach::UiColor c = MoodColor(pal, b.mood);
            const text::RichLayout& L = Rich(e, b, b.text, w - pad * 2 - 6.0f, type::kBody - 1.0f);
            float title_h = b.title.empty() ? 0.0f : 20.0f;
            float h = pad * 2 + title_h + L.height;
            if (draw) {
                ui.DrawRoundedRect(x, y, w, h, 10.0f, Alpha(c, 0.10f));
                ui.DrawRoundedRect(x, y + 6.0f, 3.0f, h - 12.0f, 1.5f, c);
                if (!b.title.empty()) ui.DrawText(x + pad + 6.0f, y + pad, text::Ellipsize(ui, b.title, w - pad * 2 - 6.0f, type::kXs, Face::Bold), c, type::kXs, Face::Bold);
                DrawRich(ui, pal, L, x + pad + 6.0f, y + pad + title_h, w - pad * 2 - 6.0f, pal.text_primary);
            }
            return h;
        }
        case BlockType::Phrase: {
            const PhraseData& p = b.phrase;
            const float pad = 12.0f, sz = type::kBody + 1.0f;
            const bool speak = Speakable(*e.lang, p);
            const float btn_w = speak ? 28.0f + 4.0f + 44.0f + 8.0f : 0.0f;
            const float tw = std::max(60.0f, w - pad * 2 - btn_w - 6.0f);
            const bool has_reading = e.show_reading && !p.reading.empty() && p.reading != p.text;
            const bool has_meaning = e.show_meaning && !p.meaning.empty();
            const bool hidden_meaning = has_meaning && e.reveal_meaning && !b.revealed;
            float h = pad;
            if (!p.speaker.empty()) h += 17.0f;
            h += DrawWrapped(ui, 0, 0, tw, p.text, pal.text_primary, sz, Face::Regular, false, 1.4f);
            if (has_reading) h += 2.0f + DrawWrapped(ui, 0, 0, tw, p.reading, pal.text_muted, type::kSm, Face::Regular, false);
            if (has_meaning) h += 2.0f + (hidden_meaning ? 17.0f : DrawWrapped(ui, 0, 0, tw, p.meaning, pal.text_muted, type::kSm, Face::Regular, false));
            if (!p.note.empty()) h += 4.0f + DrawWrapped(ui, 0, 0, tw, p.note, pal.text_faint, type::kXs, Face::Regular, false);
            h += pad;
            if (draw) {
                ::coach::UiColor stripe = p.persona >= 0 ? PersonaColor(p.persona) : pal.accent;
                bool hovered = Over(e.in, x, y, w, h);
                float t = f.hover->Track(id + 3, hovered && hidden_meaning, f.dt);
                ui.DrawRoundedRect(x, y, w, h, 10.0f, ::coach::LerpColor(pal.surface_alt, pal.surface_hover, t));
                if (!p.speaker.empty() || p.persona >= 0) ui.DrawRoundedRect(x, y + 6.0f, 3.0f, h - 12.0f, 1.5f, stripe);
                float cy = y + pad, tx = x + pad + 2.0f;
                if (!p.speaker.empty()) {
                    ui.DrawText(tx, cy, p.speaker, p.persona >= 0 ? stripe : pal.text_muted, type::kXs, Face::Bold);
                    cy += 17.0f;
                }
                cy += DrawWrapped(ui, tx, cy, tw, p.text, pal.text_primary, sz, Face::Regular, true, 1.4f);
                if (has_reading) cy += 2.0f + DrawWrapped(ui, tx, cy + 2.0f, tw, p.reading, pal.accent_text, type::kSm, Face::Regular, true) - 0.0f;
                if (has_meaning) {
                    cy += 2.0f;
                    if (hidden_meaning) {
                        ui.DrawText(tx, cy + 1.0f, "Tap to show the meaning", pal.text_faint, type::kXs);
                        cy += 17.0f;
                    } else {
                        cy += DrawWrapped(ui, tx, cy, tw, p.meaning, pal.text_muted, type::kSm, Face::Regular, true);
                    }
                }
                if (!p.note.empty()) DrawWrapped(ui, tx, cy + 4.0f, tw, p.note, pal.text_faint, type::kXs, Face::Regular, true);
                if (speak) ListenButtons(e, id + 1, x + w - pad + 2.0f, y + pad - 2.0f, p.text, p.reading, p.persona);
                bool over_buttons = Over(e.in, x + w - pad - btn_w, y, btn_w + pad, 44.0f);
                if (hidden_meaning && hovered && !over_buttons && e.in.clicked) {
                    b.revealed = true;
                    if (e.dirty) *e.dirty = true;
                }
            }
            return h;
        }
        case BlockType::Check: {
            const float pad = 12.0f;
            const bool ok = b.status == "ok";
            const bool translated = b.status == "translated";
            if (ok) {
                float h = 24.0f + (b.tip.empty() ? 0.0f : DrawWrapped(ui, 0, 0, w - 8.0f, b.tip, pal.text_muted, type::kSm, Face::Regular, false) + 2.0f);
                if (draw) {
                    ui.DrawText(x + 2.0f, y + 4.0f, "\xE2\x9C\x93  That's correct", pal.success, type::kSm, Face::Bold);
                    if (!b.tip.empty()) DrawWrapped(ui, x + 2.0f, y + 26.0f, w - 8.0f, b.tip, pal.text_muted, type::kSm, Face::Regular, true);
                }
                return h + 4.0f;
            }
            const float tw = w - pad * 2;
            float h = pad + 20.0f;
            const bool diff = b.status == "fixed" && !b.corrected.empty() && !b.original.empty();
            if (diff) {
                if (b.diff_w != tw) {
                    b.diff = text::LayoutDiff(ui, text::DiffText(b.original, b.corrected), tw - 70.0f, type::kBody);
                    b.diff_w = tw;
                }
                h += b.diff.height + 6.0f;
            } else if (!b.corrected.empty()) {
                h += DrawWrapped(ui, 0, 0, tw - 80.0f, b.corrected, pal.text_primary, type::kBody + 1.0f, Face::Regular, false, 1.4f) + 4.0f;
            }
            if (!b.corrected_reading.empty() && e.show_reading) h += DrawWrapped(ui, 0, 0, tw - 80.0f, b.corrected_reading, pal.accent_text, type::kSm, Face::Regular, false) + 2.0f;
            if (translated && !b.meaning.empty() && e.show_meaning) h += DrawWrapped(ui, 0, 0, tw - 80.0f, b.meaning, pal.text_muted, type::kSm, Face::Regular, false) + 2.0f;
            for (const MistakeData& m : b.mistakes) {
                h += 6.0f + 20.0f;
                if (!m.why.empty()) h += DrawWrapped(ui, 0, 0, tw - 12.0f, m.why, pal.text_muted, type::kSm, Face::Regular, false);
            }
            if (!b.tip.empty()) h += 8.0f + DrawWrapped(ui, 0, 0, tw, b.tip, pal.accent_text, type::kSm, Face::Regular, false);
            h += pad;
            if (draw) {
                ::coach::UiColor c = b.status == "review" ? pal.warning : (translated ? pal.accent : pal.warning);
                ui.DrawRoundedRect(x, y, w, h, 10.0f, pal.surface);
                ui.DrawRoundedRectOutline(x, y, w, h, 10.0f, 1.0f, Alpha(c, 0.55f));
                float cy = y + pad;
                const char* label = b.status == "review" ? "TO IMPROVE" : translated ? "HOW TO SAY IT" : "CORRECTION";
                ui.DrawText(x + pad, cy, label, c, type::kXs, Face::Bold);
                if (!b.corrected.empty() && Speakable(*e.lang, PhraseData{b.corrected, b.corrected_reading, "x", "", "", -1}))
                    ListenButtons(e, id + 1, x + w - pad + 2.0f, y + pad - 4.0f, b.corrected, b.corrected_reading, -1);
                cy += 22.0f;
                if (diff) {
                    for (size_t li = 0; li < b.diff.lines.size(); ++li) {
                        float ly = cy + static_cast<float>(li) * b.diff.line_height;
                        for (const text::DiffItem& it : b.diff.lines[li]) {
                            ::coach::UiColor col = pal.text_primary;
                            if (it.kind == text::DiffKind::Removed) {
                                col = pal.danger;
                                ui.DrawRect(x + pad + it.x, ly + b.diff.line_height * 0.52f, it.width, 1.5f, Alpha(pal.danger, 0.8f));
                            } else if (it.kind == text::DiffKind::Added) {
                                col = pal.success;
                                ui.DrawRoundedRect(x + pad + it.x - 2.0f, ly + 1.0f, it.width + 4.0f, b.diff.line_height - 2.0f, 4.0f, Alpha(pal.success, 0.14f));
                            }
                            ui.DrawText(x + pad + it.x, ly + (b.diff.line_height - type::kBody) * 0.5f, it.text, col, type::kBody);
                        }
                    }
                    cy += b.diff.height + 6.0f;
                } else if (!b.corrected.empty()) {
                    cy += DrawWrapped(ui, x + pad, cy, tw - 80.0f, b.corrected, pal.text_primary, type::kBody + 1.0f, Face::Regular, true, 1.4f) + 4.0f;
                }
                if (!b.corrected_reading.empty() && e.show_reading) cy += DrawWrapped(ui, x + pad, cy, tw - 80.0f, b.corrected_reading, pal.accent_text, type::kSm, Face::Regular, true) + 2.0f;
                if (translated && !b.meaning.empty() && e.show_meaning) cy += DrawWrapped(ui, x + pad, cy, tw - 80.0f, b.meaning, pal.text_muted, type::kSm, Face::Regular, true) + 2.0f;
                for (const MistakeData& m : b.mistakes) {
                    cy += 6.0f;
                    float ww = ui.MeasureText(m.wrong, type::kBody, Face::Bold);
                    ui.DrawText(x + pad, cy + 1.0f, m.wrong, pal.danger, type::kBody, Face::Bold);
                    ui.DrawText(x + pad + ww + 8.0f, cy + 1.0f, "\xE2\x86\x92", pal.text_faint, type::kBody);
                    ui.DrawText(x + pad + ww + 30.0f, cy + 1.0f, m.right, pal.success, type::kBody, Face::Bold);
                    cy += 20.0f;
                    if (!m.why.empty()) cy += DrawWrapped(ui, x + pad + 12.0f, cy, tw - 12.0f, m.why, pal.text_muted, type::kSm, Face::Regular, true);
                }
                if (!b.tip.empty()) DrawWrapped(ui, x + pad, cy + 8.0f, tw, b.tip, pal.accent_text, type::kSm, Face::Regular, true);
            }
            return h;
        }
        case BlockType::Quiz: {
            const float pad = 14.0f;
            float total = 0.0f;
            int answered = 0, right = 0;
            for (const QuizItemData& q : b.items) { if (q.answered) { ++answered; if (q.correct) ++right; } }
            const bool finished = answered == static_cast<int>(b.items.size()) && !b.items.empty();
            for (size_t qi = 0; qi < b.items.size(); ++qi) {
                QuizItemData& q = b.items[qi];
                const float tw = w - pad * 2;
                float h = pad + 18.0f;
                h += DrawWrapped(ui, 0, 0, tw, q.prompt, pal.text_primary, type::kBody, Face::Bold, false);
                if (!q.reading.empty() && e.show_reading) h += DrawWrapped(ui, 0, 0, tw, q.reading, pal.accent_text, type::kSm, Face::Regular, false);
                h += 8.0f;
                std::vector<float> oh;
                if (q.choice) {
                    for (const std::string& o : q.options) {
                        float t = DrawWrapped(ui, 0, 0, tw - 54.0f, o, pal.text_primary, type::kBody, Face::Regular, false);
                        oh.push_back(std::max(36.0f, t + 16.0f));
                        h += oh.back() + 6.0f;
                    }
                } else {
                    h += q.answered ? 22.0f + DrawWrapped(ui, 0, 0, tw, "Accepted: " + q.accepted[0], pal.text_muted, type::kSm, Face::Regular, false) : 22.0f;
                }
                if (q.answered) h += 4.0f + DrawWrapped(ui, 0, 0, tw, q.explanation, pal.text_muted, type::kSm, Face::Regular, false);
                h += pad - 4.0f;
                if (draw) {
                    ui.DrawRoundedRect(x, y + total, w, h, 12.0f, pal.surface);
                    ui.DrawRoundedRectOutline(x, y + total, w, h, 12.0f, 1.0f, q.answered ? Alpha(q.correct ? pal.success : pal.danger, 0.5f) : pal.border_soft);
                    float cy = y + total + pad;
                    ui.DrawText(x + pad, cy, "QUESTION " + std::to_string(qi + 1) + " OF " + std::to_string(b.items.size()), pal.text_faint, type::kXs, Face::Bold);
                    if (q.answered) {
                        std::string tag = q.correct ? "\xE2\x9C\x93 Correct" : "\xE2\x9C\x97 Not quite";
                        float tgw = ui.MeasureText(tag, type::kXs, Face::Bold);
                        ui.DrawText(x + w - pad - tgw, cy, tag, q.correct ? pal.success : pal.danger, type::kXs, Face::Bold);
                    }
                    cy += 18.0f;
                    cy += DrawWrapped(ui, x + pad, cy, tw, q.prompt, pal.text_primary, type::kBody, Face::Bold, true);
                    if (!q.reading.empty() && e.show_reading) cy += DrawWrapped(ui, x + pad, cy, tw, q.reading, pal.accent_text, type::kSm, Face::Regular, true);
                    cy += 8.0f;
                    if (q.choice) {
                        for (size_t oi = 0; oi < q.options.size(); ++oi) {
                            const bool is_answer = static_cast<int>(oi) == q.answer;
                            const bool is_pick = static_cast<int>(oi) == q.picked;
                            bool hovered = !q.answered && Over(e.in, x + pad, cy, tw, oh[oi]);
                            float t = f.hover->Track(id + 8 + static_cast<int>(qi) * 5 + static_cast<int>(oi) % 5 + 1, hovered, f.dt);
                            ::coach::UiColor fill = ::coach::LerpColor(pal.surface_alt, pal.surface_hover, t);
                            ::coach::UiColor ring = pal.border_soft;
                            if (q.answered && is_answer) { fill = Alpha(pal.success, 0.16f); ring = pal.success; }
                            else if (q.answered && is_pick) { fill = Alpha(pal.danger, 0.16f); ring = pal.danger; }
                            ui.DrawRoundedRect(x + pad, cy, tw, oh[oi], 8.0f, fill);
                            ui.DrawRoundedRectOutline(x + pad, cy, tw, oh[oi], 8.0f, 1.0f, ring);
                            char letter[2] = {static_cast<char>('A' + oi), 0};
                            ui.DrawCircle(x + pad + 18.0f, cy + oh[oi] * 0.5f, 10.0f, Alpha(pal.text_muted, 0.18f));
                            ui.DrawText(x + pad + 14.0f, cy + oh[oi] * 0.5f - 6.5f, letter, pal.text_muted, type::kXs, Face::Bold);
                            DrawWrapped(ui, x + pad + 38.0f, cy + 8.0f, tw - 54.0f, q.options[oi], pal.text_primary, type::kBody, Face::Regular, true);
                            if (q.answered && is_answer) ui.DrawText(x + pad + tw - 22.0f, cy + oh[oi] * 0.5f - 7.5f, "\xE2\x9C\x93", pal.success, type::kBody, Face::Bold);
                            if (hovered && e.in.clicked && e.events) {
                                Event ev; ev.type = Event::QuizPick; ev.a = static_cast<int>(qi); ev.b = static_cast<int>(oi);
                                e.events->push_back(ev);
                            }
                            cy += oh[oi] + 6.0f;
                        }
                    } else if (q.answered) {
                        ui.DrawText(x + pad, cy, "You wrote: " + text::Ellipsize(ui, q.typed, tw - 80.0f, type::kSm), q.correct ? pal.success : pal.danger, type::kSm, Face::Bold);
                        cy += 22.0f;
                        cy += DrawWrapped(ui, x + pad, cy, tw, "Accepted: " + q.accepted[0], pal.text_muted, type::kSm, Face::Regular, true);
                    } else {
                        ui.DrawText(x + pad, cy, "Type your answer in the box below, then press Enter.", pal.accent_text, type::kSm, Face::Bold);
                    }
                    if (q.answered) DrawWrapped(ui, x + pad, cy + 4.0f, tw, q.explanation, pal.text_muted, type::kSm, Face::Regular, true);
                }
                total += h + 10.0f;
            }
            if (finished) {
                const float h = 54.0f;
                if (draw) {
                    ::coach::UiColor c = right * 5 >= static_cast<int>(b.items.size()) * 4 ? pal.success : (right * 2 >= static_cast<int>(b.items.size()) ? pal.accent : pal.warning);
                    ui.DrawRoundedRect(x, y + total, w, h, 12.0f, Alpha(c, 0.12f));
                    ui.DrawText(x + pad, y + total + 10.0f, "Score: " + std::to_string(right) + " / " + std::to_string(b.items.size()), c, type::kMd, Face::Bold);
                    const char* msg = right == static_cast<int>(b.items.size()) ? "Perfect." : right * 5 >= static_cast<int>(b.items.size()) * 4 ? "Very good." : right * 2 >= static_cast<int>(b.items.size()) ? "Getting there - review the ones you missed." : "Worth another go after a lesson on this.";
                    ui.DrawText(x + pad, y + total + 33.0f, msg, pal.text_muted, type::kSm);
                }
                total += h + 6.0f;
            }
            return std::max(0.0f, total - 10.0f + (finished ? 10.0f : 0.0f));
        }
    }
    return 0.0f;
}

}  // namespace coach::coach

#endif  // COACH_COACH_BLOCKS_H
