// config.h - per-session settings and progress, stored as JSON in the
// sessions table so every session keeps its own state.

#ifndef COACH_COACH_CONFIG_H
#define COACH_COACH_CONFIG_H

#include <string>
#include <vector>

#include "json.hpp"

namespace coach::coach {

enum class Style { Gentle, Balanced, Direct };
inline const char* StyleLabel(Style s) { return s == Style::Gentle ? "Gentle" : s == Style::Direct ? "Direct" : "Balanced"; }
inline Style NextStyle(Style s) { return s == Style::Gentle ? Style::Balanced : s == Style::Balanced ? Style::Direct : Style::Gentle; }

struct Persona {
    std::string name, role, personality, formality = "polite", voice;  // voice: "" = automatic
    char gender = 'f';
};

struct SessionConfig {
    Style style = Style::Balanced;
    std::string topic;  // chat / quiz focus chosen by the learner

    // Role-play
    std::string scenario_id, scenario_title, setting, your_role;
    std::vector<Persona> personas;
    bool started = false;
    bool ended = false;

    nlohmann::json ToJson() const {
        nlohmann::json j;
        j["style"] = style == Style::Gentle ? "gentle" : style == Style::Direct ? "direct" : "balanced";
        j["topic"] = topic;
        j["scenario_id"] = scenario_id;
        j["scenario_title"] = scenario_title;
        j["setting"] = setting;
        j["your_role"] = your_role;
        j["started"] = started;
        j["ended"] = ended;
        j["personas"] = nlohmann::json::array();
        for (const Persona& p : personas)
            j["personas"].push_back({{"name", p.name}, {"role", p.role}, {"personality", p.personality},
                                     {"formality", p.formality}, {"gender", std::string(1, p.gender)}, {"voice", p.voice}});
        return j;
    }
    static SessionConfig FromJson(const std::string& text) {
        SessionConfig c;
        nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
        if (!j.is_object()) return c;
        auto str = [&](const char* k) { return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string(); };
        std::string s = str("style");
        c.style = s == "gentle" ? Style::Gentle : s == "direct" ? Style::Direct : Style::Balanced;
        c.topic = str("topic");
        c.scenario_id = str("scenario_id");
        c.scenario_title = str("scenario_title");
        c.setting = str("setting");
        c.your_role = str("your_role");
        c.started = j.value("started", false);
        c.ended = j.value("ended", false);
        if (j.contains("personas") && j["personas"].is_array()) {
            for (const auto& pj : j["personas"]) {
                if (!pj.is_object()) continue;
                Persona p;
                auto ps = [&](const char* k) { return pj.contains(k) && pj[k].is_string() ? pj[k].get<std::string>() : std::string(); };
                p.name = ps("name"); p.role = ps("role"); p.personality = ps("personality");
                p.formality = ps("formality").empty() ? "polite" : ps("formality");
                p.voice = ps("voice");
                std::string g = ps("gender");
                p.gender = g == "m" ? 'm' : 'f';
                c.personas.push_back(std::move(p));
            }
        }
        return c;
    }
};

// Progress through a Learn course and quiz scores.
struct Progress {
    int unit = 0;          // current course unit (index)
    bool lesson_shown = false;  // the current unit's lesson has been generated
    std::vector<int> done;      // completed unit indices
    int quiz_correct = 0, quiz_total = 0;

    nlohmann::json ToJson() const {
        return {{"unit", unit}, {"lesson_shown", lesson_shown}, {"done", done},
                {"quiz_correct", quiz_correct}, {"quiz_total", quiz_total}};
    }
    static Progress FromJson(const std::string& text) {
        Progress p;
        nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
        if (!j.is_object()) return p;
        p.unit = j.value("unit", 0);
        p.lesson_shown = j.value("lesson_shown", false);
        p.quiz_correct = j.value("quiz_correct", 0);
        p.quiz_total = j.value("quiz_total", 0);
        if (j.contains("done") && j["done"].is_array())
            for (const auto& d : j["done"]) if (d.is_number_integer()) p.done.push_back(d.get<int>());
        return p;
    }
    bool IsDone(int u) const {
        for (int d : done) if (d == u) return true;
        return false;
    }
};

}  // namespace coach::coach

#endif  // COACH_COACH_CONFIG_H
