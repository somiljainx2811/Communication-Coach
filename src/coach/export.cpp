#include "coach/export.h"

#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>

#include "llm/json_partial.h"

namespace coach::coach {

namespace fs = std::filesystem;

namespace {
std::string Iso(int64_t t) {
    char buf[40];
    std::time_t tt = static_cast<std::time_t>(t);
    std::tm tmv{};
    gmtime_r(&tt, &tmv);
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tmv);
    return buf;
}

std::string Slug(const std::string& s) {
    // Keep letters and digits of any script; everything else (spaces, "·", punctuation) becomes one dash.
    std::string out;
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        size_t len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        if (i + len > s.size()) break;
        bool keep;
        if (len == 1) keep = std::isalnum(c) != 0;
        else {
            uint32_t cp = 0;
            if (len == 2) cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3Fu);
            else if (len == 3) cp = ((c & 0x0Fu) << 12) | ((static_cast<unsigned char>(s[i + 1]) & 0x3Fu) << 6) | (static_cast<unsigned char>(s[i + 2]) & 0x3Fu);
            else cp = 0x10000;
            keep = (cp >= 0xC0 && cp != 0xD7 && cp != 0xF7 && !(cp >= 0x2000 && cp <= 0x206F) && !(cp >= 0x3000 && cp <= 0x303F) && !(cp >= 0xFF00 && cp <= 0xFF0F));
        }
        if (keep) {
            if (len == 1) out.push_back(static_cast<char>(std::tolower(c)));
            else out.append(s, i, len);
        } else if (!out.empty() && out.back() != '-') out.push_back('-');
        i += len;
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    if (out.size() > 48) { out.resize(48); while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80) out.pop_back(); }
    return out.empty() ? "session" : out;
}

json PersonaJson(const Persona& p) {
    return {{"name", p.name}, {"role", p.role}, {"personality", p.personality}, {"formality", p.formality}, {"gender", std::string(1, p.gender)}};
}
}  // namespace

std::string ExportJson(const SessionView& s) {
    const Language& L = s.lang();
    json root;
    root["format"] = "communication-coach.session";
    root["version"] = 1;
    root["exported_at"] = Iso(static_cast<int64_t>(std::time(nullptr)));

    json ses;
    ses["id"] = s.row.id;
    ses["title"] = s.row.title;
    ses["kind"] = s.row.kind;
    ses["language"] = {{"code", L.code}, {"name", L.name}, {"native", L.native}};
    ses["level"] = {{"label", L.levels[static_cast<size_t>(s.row.level_index)]}, {"scale", L.scale}, {"index", s.row.level_index}};
    ses["dialect"] = {{"id", FindDialect(L, s.row.dialect).id}, {"label", FindDialect(L, s.row.dialect).label}};
    ses["style"] = StyleLabel(s.cfg.style);
    ses["created_at"] = Iso(s.row.created_at);
    ses["updated_at"] = Iso(s.row.updated_at);
    if (s.kind() == Kind::Roleplay) {
        json rp;
        rp["scenario"] = s.cfg.scenario_title;
        rp["setting"] = s.cfg.setting;
        rp["your_role"] = s.cfg.your_role;
        rp["personas"] = json::array();
        for (const Persona& p : s.cfg.personas) rp["personas"].push_back(PersonaJson(p));
        ses["roleplay"] = rp;
    }
    if (s.kind() == Kind::Learn) {
        json c;
        c["current_unit"] = s.prog.unit + 1;
        c["units_total"] = s.units().size();
        c["completed_units"] = json::array();
        for (int d : s.prog.done) c["completed_units"].push_back(d + 1);
        ses["course"] = c;
    }
    ses["progress"] = s.prog.ToJson();
    root["session"] = ses;

    json msgs = json::array();
    int learner = 0;
    for (const Entry& e : s.entries) {
        if (e.streaming || e.content.empty()) continue;
        json m;
        m["id"] = e.id;
        m["time"] = Iso(e.time);
        if (e.role == "user") {
            ++learner;
            m["role"] = "learner";
            m["text"] = e.content;
        } else if (e.role == "request") {
            m["role"] = "request";
            m["type"] = e.kind;
            m["text"] = e.content;
        } else {
            m["role"] = "coach";
            m["type"] = e.kind.empty() ? "markdown" : e.kind;
            json parsed = e.kind.empty() ? json() : json::parse(e.content, nullptr, false);
            if (!e.kind.empty() && !parsed.is_discarded()) m["content"] = parsed;
            else m["text"] = e.content;
            if (!e.meta.empty()) {
                json meta = json::parse(e.meta, nullptr, false);
                if (!meta.is_discarded()) m["state"] = meta;
            }
        }
        msgs.push_back(std::move(m));
    }
    root["messages"] = msgs;
    root["summary"] = {{"learner_messages", learner},
                       {"quiz", {{"correct", s.prog.quiz_correct}, {"total", s.prog.quiz_total}}}};
    return root.dump(2);
}

namespace {
void MdPhrase(std::string& out, const json& p, const std::string& speaker = "") {
    std::string text = detail::S(p, "text");
    if (text.empty()) return;
    out += "- ";
    if (!speaker.empty()) out += "**" + speaker + ":** ";
    out += text;
    std::string r = detail::S(p, "reading"), m = detail::S(p, "meaning"), n = detail::S(p, "note");
    if (!r.empty() && r != text) out += "  \n  *" + r + "*";
    if (!m.empty()) out += "  \n  " + m;
    if (!n.empty()) out += "  \n  _" + n + "_";
    out += "\n";
}
void MdCheck(std::string& out, const json& c, const std::string& user) {
    std::string st = detail::S(c, "status");
    if (st == "ok") { out += "> ✓ Correct\n\n"; return; }
    if (st != "fixed" && st != "translated") return;
    out += st == "fixed" ? "> **Correction:** " : "> **How to say it:** ";
    out += detail::S(c, "corrected") + "\n";
    if (st == "fixed" && !user.empty()) out += ">\n> You wrote: " + user + "\n";
    for (const json& m : detail::Arr(c, "mistakes"))
        out += "> - ~~" + detail::S(m, "wrong") + "~~ → **" + detail::S(m, "right") + "** — " + detail::S(m, "why") + "\n";
    if (!detail::S(c, "tip").empty()) out += "> Tip: " + detail::S(c, "tip") + "\n";
    out += "\n";
}
}  // namespace

std::string ExportMarkdown(const SessionView& s) {
    const Language& L = s.lang();
    std::string out = "# " + s.row.title + "\n\n";
    out += std::string("- **Language:** ") + L.name + " (" + FindDialect(L, s.row.dialect).label + ")\n";
    out += std::string("- **Level:** ") + L.levels[static_cast<size_t>(s.row.level_index)] + " (" + L.scale + ")\n";
    out += std::string("- **Kind:** ") + InfoFor(s.kind()).label + "\n";
    out += "- **Exported:** " + Iso(static_cast<int64_t>(std::time(nullptr))) + "\n";
    if (s.kind() == Kind::Roleplay && !s.cfg.personas.empty()) {
        out += "\n## Scene: " + s.cfg.scenario_title + "\n\n" + s.cfg.setting + "\n\nYou: " + s.cfg.your_role + "\n\n";
        for (const Persona& p : s.cfg.personas) out += "- **" + p.name + "** — " + p.role + " (" + p.personality + ")\n";
    }
    if (s.prog.quiz_total > 0) out += "\n**Quiz score:** " + std::to_string(s.prog.quiz_correct) + " / " + std::to_string(s.prog.quiz_total) + "\n";
    out += "\n---\n\n";

    std::string last_user;
    for (const Entry& e : s.entries) {
        if (e.streaming || e.hidden || e.content.empty()) continue;
        if (e.role == "user") { last_user = e.content; out += "**You:** " + e.content + "\n\n"; continue; }
        out += "**Coach:**\n\n";
        if (e.kind.empty()) { out += e.content + "\n\n"; continue; }
        json j = json::parse(e.content, nullptr, false);
        if (!j.is_object()) { out += e.content + "\n\n"; continue; }
        if (e.kind == "chat") {
            if (j.contains("check")) MdCheck(out, j["check"], last_user);
            if (j.contains("reply")) { MdPhrase(out, j["reply"]); out += "\n"; }
        } else if (e.kind == "scene") {
            if (j.contains("check")) MdCheck(out, j["check"], last_user);
            for (const json& t : detail::Arr(j, "turns")) MdPhrase(out, t, detail::S(t, "speaker"));
            out += "\n";
        } else if (e.kind == "lesson") {
            out += detail::S(j, "intro") + "\n\n**Phrases**\n\n";
            for (const json& p : detail::Arr(j, "phrases")) MdPhrase(out, p);
            if (!detail::S(j, "sound_tip").empty()) out += "\n> Sound tip: " + detail::S(j, "sound_tip") + "\n";
            if (j.contains("grammar")) {
                out += "\n**Grammar: " + detail::S(j["grammar"], "title") + "**\n\n" + detail::S(j["grammar"], "explanation") + "\n\n";
                for (const json& p : detail::Arr(j["grammar"], "examples")) MdPhrase(out, p);
            }
            out += "\n**Mini dialogue**\n\n";
            for (const json& p : detail::Arr(j, "dialogue")) MdPhrase(out, p, detail::S(p, "speaker"));
            if (!detail::S(j, "try_it").empty()) out += "\n**Your turn:** " + detail::S(j, "try_it") + "\n";
            out += "\n";
        } else if (e.kind == "quiz") {
            json meta = json::parse(e.meta.empty() ? "{}" : e.meta, nullptr, false);
            const json& saved = detail::Arr(meta.is_object() ? meta : json::object(), "a");
            int n = 0;
            for (const json& it : detail::Arr(j, "items")) {
                out += std::to_string(++n) + ". " + detail::S(it, "prompt") + "\n";
                const json& opts = detail::Arr(it, "options");
                for (size_t k = 0; k < opts.size(); ++k) out += std::string("   - ") + static_cast<char>('A' + k) + ". " + opts[k].get<std::string>() + "\n";
                const size_t idx = static_cast<size_t>(n - 1);
                if (idx < saved.size() && saved[idx].is_object()) {
                    out += std::string("   - ") + (saved[idx].value("c", false) ? "✓ correct" : "✗ missed") + ". " + detail::S(it, "explanation") + "\n";
                }
            }
            out += "\n";
        } else if (e.kind == "answer") {
            out += detail::S(j, "answer") + "\n\n";
            for (const json& p : detail::Arr(j, "examples")) MdPhrase(out, p);
            if (!detail::S(j, "watch_out").empty()) out += "\n> Watch out: " + detail::S(j, "watch_out") + "\n";
            out += "\n";
        } else if (e.kind == "review") {
            out += detail::S(j, "summary") + "\n\n";
            for (const json& w : detail::Arr(j, "went_well")) out += "- ✓ " + w.get<std::string>() + "\n";
            for (const json& m : detail::Arr(j, "to_improve")) out += "- ~~" + detail::S(m, "wrong") + "~~ → **" + detail::S(m, "right") + "** — " + detail::S(m, "why") + "\n";
            for (const json& p : detail::Arr(j, "useful_phrases")) MdPhrase(out, p);
            if (!detail::S(j, "next_step").empty()) out += "\n**Next step:** " + detail::S(j, "next_step") + "\n";
            out += "\n";
        }
    }
    return out;
}

std::string ExportFolder(const std::string& data_dir) {
    fs::path dir;
    if (const char* e = std::getenv("COACH_EXPORT_DIR"); e && *e) dir = e;
    else if (const char* home = std::getenv("HOME"); home && fs::exists(fs::path(home) / "Documents")) dir = fs::path(home) / "Documents" / "Communication Coach";
    else dir = fs::path(data_dir) / "exports";
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir.string();
}

std::string WriteExport(const SessionView& s, bool markdown, const std::string& data_dir, std::string* error) {
    fs::path dir = ExportFolder(data_dir);
    char stamp[32];
    std::time_t now = std::time(nullptr);
    std::tm tmv{};
    localtime_r(&now, &tmv);
    std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M", &tmv);
    fs::path file = dir / (Slug(s.row.title) + "-" + std::to_string(s.row.id) + "-" + stamp + (markdown ? ".md" : ".json"));
    std::ofstream f(file, std::ios::binary);
    if (!f) { if (error) *error = "Could not write " + file.string(); return ""; }
    f << (markdown ? ExportMarkdown(s) : ExportJson(s));
    f.close();
    if (!f) { if (error) *error = "Could not finish writing " + file.string(); return ""; }
    return file.string();
}

}  // namespace coach::coach
