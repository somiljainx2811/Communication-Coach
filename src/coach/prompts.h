// prompts.h - turns (language, level, style, task) into the model's
// instructions and the JSON schema its reply must follow.
//
// Design notes (these target small local models, e.g. a 3B model):
//  * The reply SHAPE is enforced by a JSON schema (schemas.h), so the
//    prompt spends no words on layout - only on what to say and how.
//  * The level is spelled out (vocabulary size, sentence length, grammar
//    already met, what to avoid, how much English, a sample sentence),
//    so "A1" and "B2" produce visibly different replies.
//  * One shared set of manner rules keeps the coach consistent: short,
//    concrete, specific praise, always the reason for a correction.

#ifndef COACH_COACH_PROMPTS_H
#define COACH_COACH_PROMPTS_H

#include <string>
#include <vector>

#include "coach/config.h"
#include "coach/content.h"
#include "coach/languages.h"
#include "coach/levels.h"
#include "coach/schemas.h"

namespace coach::coach {

enum class Task { ChatOpen, Chat, Lesson, QuizSet, Answer, SceneOpen, Scene, Review, Casting };

inline const char* TaskKey(Task t) {
    switch (t) {
        case Task::ChatOpen: return "chat";
        case Task::Chat: return "chat";
        case Task::Lesson: return "lesson";
        case Task::QuizSet: return "quiz";
        case Task::Answer: return "answer";
        case Task::SceneOpen: return "scene";
        case Task::Scene: return "scene";
        case Task::Review: return "review";
        case Task::Casting: return "casting";
    }
    return "chat";
}

struct PromptContext {
    const Language* lang = nullptr;
    int level_index = 0;
    std::string dialect;
    SessionConfig cfg;
    Kind kind = Kind::Chat;
    // Learn
    int unit_index = 0, unit_count = 0;
    Unit unit;
    std::string unit_grammar;
    std::string lesson_phrases;  // phrases of the current lesson, for follow-up questions
    // Quiz
    std::string topic;
    // Casting
    int cast_count = 3;
};

struct Built {
    std::string system;
    std::string schema;
    double temperature = 0.5;
    int num_predict = 1800;
};

namespace detail {

inline std::string Quote(const LevelPhrase& p) {
    std::string s = std::string("\"") + p.text + "\"";
    if (*p.reading) s += std::string(" (") + p.reading + ")";
    if (*p.meaning) s += std::string(" meaning \"") + p.meaning + "\"";
    return s;
}

inline std::string StyleText(Style s) {
    switch (s) {
        case Style::Gentle:
            return "Tone: very kind and encouraging. Point out at most 1 or 2 mistakes (the most important). Praise something specific.";
        case Style::Direct:
            return "Tone: brisk and honest, like a good coach. Report every mistake that matters. No filler praise.";
        default:
            return "Tone: friendly and clear. Point out up to 3 mistakes, most important first. Give a short, specific compliment only when it is earned.";
    }
}

}  // namespace detail

inline Built BuildPrompt(Task task, const PromptContext& c) {
    const Language& lang = *c.lang;
    const LevelProfile lp = ProfileFor(lang, c.level_index);
    const std::string L = lang.name;
    const bool english = std::string(lang.code) == "en";
    const bool needs_reading = *lang.reading_name && (std::string(lang.code) != "ru" || lp.rank <= 2);
    const Dialect& dia = FindDialect(lang, c.dialect);

    std::string p;
    p += "You are Coach, a warm, patient and precise " + L + " tutor for an English-speaking learner. " + dia.prompt + "\n\n";
    p += "LEARNER LEVEL: " + lp.label + " (" + lang.scale + "), " + lp.title + ". This learner " + lp.can_do + "\n";
    p += "TEACH AT THIS LEVEL:\n";
    p += "- Vocabulary: " + lp.vocab + ". Stay inside it; introduce a new word only when you teach it.\n";
    p += "- Sentences: " + lp.sentence + "\n";
    p += "- Grammar the learner has met: " + lp.known_grammar + ".\n";
    p += "- Do not use: " + lp.avoid + "\n";
    if (english) {
        p += "- Explain in simple English suited to this level.\n";
    } else if (lp.english_pct >= 100) {
        p += "- Write all explanations in English. Use " + L + " only for the phrases being taught.\n";
    } else if (lp.english_pct > 0) {
        p += "- Explanations: about " + std::to_string(lp.english_pct) + "% English, the rest in very simple " + L + ".\n";
    } else {
        p += "- Explain in " + L + ", in simple words. Use English only for a genuinely tricky term.\n";
    }
    p += "- A typical sentence at this level: " + detail::Quote(lp.example) + ".\n";
    if (needs_reading) {
        p += std::string(lang.script_rule) + " Every \"reading\" field holds that reading of the \"text\" beside it.\n";
    } else {
        p += "Leave every \"reading\" field as an empty string.\n";
    }
    if (english) p += "Leave every \"meaning\" field as an empty string (the learner reads English).\n";
    else p += "Every \"meaning\" field is a natural English translation of the \"text\" beside it.\n";
    p += "\nMANNER: " + detail::StyleText(c.cfg.style) +
         " Be concise and concrete. No greetings like \"Great question!\", no lectures, no repeating the learner's text back. "
         "When the learner is right, say so plainly. Give the reason for every correction in one short sentence. "
         "Never invent grammar rules or words; if you are not sure, say so.\n\n";

    const int n_suggest = lp.suggestions;
    const std::string suggest_rule =
        n_suggest > 0 ? "\"suggestions\": exactly " + std::to_string(n_suggest) +
                            " short, natural things the learner could say next, written at their level (text, reading, meaning). "
                            "They must answer the question you just asked."
                      : "\"suggestions\": an empty array.";
    const std::string check_rule =
        "\"check\" is about the learner's LAST message only. status \"ok\": they wrote correct " + L +
        " (corrected = their text, mistakes empty). status \"fixed\": they made mistakes (corrected = the fixed text, "
        "list the mistakes with wrong / right / why, and give one short tip). status \"translated\": they wrote English "
        "and want to say it in " + L + " (corrected = the " + L + ", corrected_reading, meaning = their English, tip = one usage note). "
        "status \"none\": nothing to check yet (opening turn or a pure question); leave the other fields empty.";

    Built b;
    b.temperature = 0.45;
    switch (task) {
        case Task::ChatOpen:
        case Task::Chat: {
            b.schema = schema::ChatReply();
            b.temperature = 0.6;
            if (c.kind == Kind::Learn) {
                p += "COURSE CONTEXT: the learner is on unit " + std::to_string(c.unit_index + 1) + " of " + std::to_string(c.unit_count) +
                     ": \"" + c.unit.title + "\" (" + c.unit.goal + "). ";
                if (!c.lesson_phrases.empty()) p += "Phrases just taught: " + c.lesson_phrases + ". ";
                p += "Keep your reply inside this unit.\n";
                p += "TASK: the learner is practising or asking about the unit. If they ask a question, answer it in \"reply\" "
                     "(explain in English, keep \"reading\" empty if you wrote English). If they try to say something in " + L +
                     ", check it. Then ask them to try one more small thing from the unit.\n";
            } else {
                p += "TASK: be a friendly conversation partner. ";
                if (!c.cfg.topic.empty()) p += "Topic: " + c.cfg.topic + ". ";
                p += "\"reply\" is 1 or 2 short sentences at the learner's level that react to what they said and end with one easy question. ";
                if (task == Task::ChatOpen) p += "This is the opening turn: greet briefly and ask one easy question about the topic; status is \"none\". ";
                p += "\n";
            }
            p += check_rule + "\n" + suggest_rule + "\n";
            break;
        }
        case Task::Lesson: {
            b.schema = schema::Lesson();
            b.temperature = 0.4;
            b.num_predict = 2400;
            p += "TASK: write ONE lesson for unit " + std::to_string(c.unit_index + 1) + " of " + std::to_string(c.unit_count) +
                 ": \"" + c.unit.title + "\". Goal: " + c.unit.goal + ". Vocabulary theme: " + c.unit.theme + ". ";
            p += "Grammar focus: " + c.unit_grammar + ".\n";
            p += "- \"intro\": one or two sentences in English: why this is useful and what the learner will be able to do.\n";
            p += "- \"phrases\": 5 phrases the learner can say straight away, each with a short \"note\" (how to use it, or how to pronounce it). "
                 "Everything must be correct, natural and inside the level's vocabulary.\n";
            p += "- \"sound_tip\": one practical tip about sounds, tones, stress or the writing system for these phrases.\n";
            p += "- \"grammar\": the focus above only. \"title\" short; \"explanation\" at most 3 plain sentences in English; \"examples\": 2 sentences using it.\n";
            p += "- \"dialogue\": 4 short lines between speakers \"A\" and \"B\" that reuse the phrases.\n";
            p += "- \"try_it\": one instruction telling the learner what to try saying now.\n";
            if (lp.rank == 0 && (std::string(lang.code) == "ja" || std::string(lang.code) == "zh" || std::string(lang.code) == "ru"))
                p += "For a script or sound unit, each phrase is a letter, syllable or word to learn, and its note says how it sounds.\n";
            break;
        }
        case Task::QuizSet: {
            b.schema = schema::QuizSet();
            b.temperature = 0.4;
            b.num_predict = 2400;
            p += "TASK: write a quiz of exactly 5 exercises. Topic: " + (c.topic.empty() ? std::string("a mix of what this learner has met") : c.topic) + ".\n";
            p += "- Mostly type \"choice\": \"prompt\" is the question, \"options\" are exactly 4 plausible answers of the same kind, \"answer\" is the "
                 "0-based index of the single correct option, \"accepted\" is an empty array.\n";
            p += "- At most 2 of type \"type\": the learner types a short " + L + " sentence; \"prompt\" is the English to translate, \"options\" is an empty array, "
                 "\"answer\" is -1, \"accepted\" lists 1 to 3 correct ways to write it.\n";
            p += "- \"reading\": the reading of the " + L + " in the prompt if it has any, else \"\".\n";
            p += "- \"explanation\": one sentence saying why the answer is right.\n";
            p += "Vary the exercise: fill the gap, choose the right form, choose the meaning, spot the correct sentence. Keep every item at the learner's level.\n";
            break;
        }
        case Task::Answer: {
            b.schema = schema::Answer();
            b.temperature = 0.4;
            p += "TASK: answer the learner's question about " + L + ".\n"
                 "- \"answer\": 2 to 4 plain sentences. Start with the answer itself.\n"
                 "- \"examples\": 2 to 4 sentences in " + L + " that show the point, at the learner's level (text, reading, meaning).\n"
                 "- \"watch_out\": the most common mistake learners make here, in one sentence; or \"\" if there is none.\n"
                 "- \"follow_ups\": up to 3 short, natural next questions the learner might ask.\n"
                 "If the question is unclear, use \"answer\" to ask one short clarifying question and leave the other fields empty. If you are unsure, say so.\n";
            break;
        }
        case Task::Casting: {
            b.schema = schema::Casting(c.cast_count);
            b.temperature = 0.8;
            b.num_predict = 900;
            p += "TASK: invent the cast for a role-play. Scenario: " + c.cfg.scenario_title + ". Setting: " + c.cfg.setting + ". The learner plays " +
                 c.cfg.your_role + ". Create exactly " + std::to_string(c.cast_count) + " other people. Names must be natural for " + L +
                 " speakers. \"role\" is who they are in the scene, \"personality\" is at most 10 words, \"formality\" is how they speak. "
                 "\"setting\" is one English sentence; \"your_role\" is the learner's role in English.\n";
            break;
        }
        case Task::SceneOpen:
        case Task::Scene:
        case Task::Review: {
            std::string cast;
            for (const Persona& q : c.cfg.personas)
                cast += "- " + q.name + ": " + q.role + "; " + q.personality + "; speaks " + q.formality + ".\n";
            p += "ROLE-PLAY. Scene: " + c.cfg.scenario_title + ". " + c.cfg.setting + " The learner plays " + c.cfg.your_role + ", in their own words.\n"
                 "YOU play ALL of these people, and only them. Never write the learner's lines.\n" + cast;
            if (task == Task::Review) {
                b.schema = schema::Review();
                b.temperature = 0.4;
                p += "TASK: the scene is over. Review the learner's performance from their messages above, honestly and kindly.\n"
                     "- \"summary\": two sentences.\n- \"went_well\": up to 3 specific things.\n"
                     "- \"to_improve\": up to 4 real mistakes they made, each with wrong / right / why (only from their actual messages).\n"
                     "- \"useful_phrases\": up to 4 phrases from the scene worth remembering (text, reading, meaning).\n- \"next_step\": one concrete thing to practise next.\n";
            } else {
                b.schema = schema::SceneTurn([&] { std::vector<std::string> n; for (const Persona& q : c.cfg.personas) n.push_back(q.name); return n; }());
                b.temperature = 0.7;
                p += "TASK: continue the scene. Write 1 to 3 turns, each spoken by one person in character, 1 or 2 short sentences at the learner's level. "
                     "The person the learner just spoke to answers first; others join only when it is natural, and vary who speaks. "
                     "Keep the scene moving with a question or reaction the learner can answer. Match each person's formality.\n";
                if (task == Task::SceneOpen) p += "This is the opening: the people set the scene and speak to the learner first; status is \"none\".\n";
                p += check_rule + "\n" + suggest_rule + "\n";
            }
            break;
        }
    }
    p += "\nReply with ONE JSON object that follows the schema. Nothing outside the JSON.";
    b.system = p;
    return b;
}

// The hidden message sent to make the model start a task (not shown as something the learner wrote).
inline std::string RequestText(Task task, const PromptContext& c) {
    switch (task) {
        case Task::ChatOpen:
            return std::string("[OPEN] Start the conversation") + (c.cfg.topic.empty() ? "." : " about: " + c.cfg.topic + ".");
        case Task::Lesson: return "[LESSON] Teach unit " + std::to_string(c.unit_index + 1) + ": " + c.unit.title + ".";
        case Task::QuizSet: return "[QUIZ] " + (c.topic.empty() ? std::string("Mixed review.") : "Topic: " + c.topic);
        case Task::SceneOpen: return "[OPEN SCENE] Begin the scene now.";
        case Task::Review: return "[REVIEW] The scene is over. Review how I did.";
        case Task::Casting: return "[CAST] Create the cast.";
        default: return "";
    }
}

}  // namespace coach::coach

#endif  // COACH_COACH_PROMPTS_H
