// languages.h - what the coach can teach and the five kinds of session.
//
// Each language carries what makes it different to learn: its
// proficiency scale (CEFR / JLPT / HSK), how its writing is shown to a
// learner (hiragana readings, pinyin, transliteration), and its
// dialects (which also pick the voice used for listening).
//
// Every scale starts with a "Starter" level for people who know
// nothing yet - sounds, writing system and survival phrases.
// What each level actually means lives in levels.h.

#ifndef COACH_COACH_LANGUAGES_H
#define COACH_COACH_LANGUAGES_H

#include <cstddef>
#include <string>
#include <vector>

namespace coach::coach {

// ---- Session kinds -------------------------------------------------------------
enum class Kind { Learn, Chat, Roleplay, Quiz, Ask };

struct KindInfo {
    Kind kind;
    const char* key;      // stored in the database
    const char* label;
    const char* tagline;  // one line: what you do here
    const char* detail;   // how it works
};

inline const std::vector<KindInfo>& AllKinds() {
    static const std::vector<KindInfo> k = {
        {Kind::Learn, "learn", "Learn", "A guided course, from zero",
         "Short lessons with phrases you can say, one grammar point and a mini dialogue. Then practise, then move on. "
         "Start here if you are new."},
        {Kind::Chat, "chat", "Chat", "Talk and get corrected",
         "A conversation at your level. Everything you write is checked, and you always get suggested replies so "
         "you are never stuck."},
        {Kind::Roleplay, "roleplay", "Role-play", "Act out a scene with several people",
         "Pick a situation (restaurant, interview, party...). The AI plays everyone else, you play you. "
         "You get a review at the end."},
        {Kind::Quiz, "quiz", "Quiz", "Exercises marked instantly",
         "Sets of five questions on a topic you pick. Multiple choice is marked at once, with the reason for "
         "each answer."},
        {Kind::Ask, "ask", "Ask", "Ask anything about the language",
         "Grammar, words, differences, culture. Answers are short and come with examples you can listen to."},
    };
    return k;
}

inline const KindInfo& InfoFor(Kind k) {
    for (const KindInfo& i : AllKinds()) if (i.kind == k) return i;
    return AllKinds().front();
}
inline Kind KindFromKey(const std::string& key) {
    for (const KindInfo& i : AllKinds()) if (key == i.key) return i.kind;
    return Kind::Chat;
}

// ---- Languages --------------------------------------------------------------------
struct Dialect {
    const char* id;      // stored; also selects the voice
    const char* label;
    const char* prompt;  // sentence for the tutor's instructions
};

struct Language {
    const char* code;    // stored in the database
    const char* name;    // English name
    const char* native;  // name in its own script
    const char* scale;   // "CEFR", "JLPT" or "HSK"
    std::vector<const char*> levels;  // chip labels, easiest first (index 0 = Starter)
    int default_level;
    bool han_script;     // uses Han characters (affects font choice)
    bool japanese;       // shared Han characters should use the Japanese font
    const char* reading_name;  // "" if the script needs no help
    const char* script_rule;   // how the tutor must write the reading
    int reading_until;   // readings shown by default up to and including this level index
    std::vector<Dialect> dialects;
};

inline const std::vector<const char*>& CefrLevels() {
    static const std::vector<const char*> k = {"Starter", "A1", "A2", "B1", "B2", "C1", "C2"};
    return k;
}

inline const std::vector<Language>& AllLanguages() {
    static const std::vector<Language> kLangs = {
        {"en", "English", "English", "CEFR", CefrLevels(), 0, false, false, "", "", -1,
         {{"us", "American", "Use American spelling and vocabulary."},
          {"uk", "British", "Use British spelling and vocabulary."}}},
        {"de", "German", "Deutsch", "CEFR", CefrLevels(), 0, false, false, "", "", -1,
         {{"de", "Germany", "Use standard German as spoken in Germany."},
          {"at", "Austria", "Use Austrian German vocabulary where natural (Jänner, Erdäpfel, Servus)."},
          {"ch", "Switzerland", "Use Swiss Standard German (write ss, never ß) and point out Swiss words where natural."}}},
        {"fr", "French", "Français", "CEFR", CefrLevels(), 0, false, false, "", "", -1,
         {{"fr", "France", "Use French as spoken in France."},
          {"ca", "Canada (Québec)", "Use Canadian French, including common Québécois words where natural."}}},
        {"es", "Spanish", "Español", "CEFR", CefrLevels(), 0, false, false, "", "", -1,
         {{"es", "Spain", "Use European Spanish: vosotros is normal, vocabulary from Spain."},
          {"mx", "Latin America", "Use Latin American Spanish: ustedes (never vosotros), vocabulary common in Mexico."}}},
        {"it", "Italian", "Italiano", "CEFR", CefrLevels(), 0, false, false, "", "", -1,
         {{"it", "Standard", "Use standard Italian."}}},
        {"pt", "Portuguese", "Português", "CEFR", CefrLevels(), 0, false, false, "", "", -1,
         {{"br", "Brazil", "Use Brazilian Portuguese (você, a gente, gerund forms)."},
          {"pt", "Portugal", "Use European Portuguese (tu; pronoun after the verb: dá-me; estou a fazer)."}}},
        {"ru", "Russian", "Русский", "CEFR", CefrLevels(), 0, false, false, "Transliteration",
         "Put a Latin transliteration of every Russian text in the reading field, and mark stress on new words.", 2,
         {{"ru", "Standard", "Use standard modern Russian."}}},
        {"ja", "Japanese", "日本語", "JLPT", {"Starter", "N5", "N4", "N3", "N2", "N1"}, 0, true, true, "Reading",
         "Write natural Japanese (kanji and kana, kanji suited to the level). Put the full hiragana reading of every "
         "Japanese text in the reading field.", 3,
         {{"jp", "Standard (Tokyo)", "Use standard Japanese."}}},
        {"zh", "Chinese", "中文", "HSK", {"Starter", "HSK 1", "HSK 2", "HSK 3", "HSK 4", "HSK 5", "HSK 6"}, 0, true, false,
         "Pinyin",
         "Write Simplified Chinese (Mandarin). Put the full pinyin with tone marks of every Chinese text in the reading "
         "field (nǐ hǎo, not ni3 hao3).", 3,
         {{"cn", "Mandarin (Simplified)", "Use standard Mandarin in Simplified characters."}}},
    };
    return kLangs;
}

inline const Language& FindLanguage(const std::string& code) {
    for (const Language& l : AllLanguages()) {
        if (code == l.code) return l;
    }
    return AllLanguages().front();
}

inline int LanguageIndex(const std::string& code) {
    const auto& all = AllLanguages();
    for (size_t i = 0; i < all.size(); ++i) {
        if (code == all[i].code) return static_cast<int>(i);
    }
    return 0;
}

inline const Dialect& FindDialect(const Language& l, const std::string& id) {
    for (const Dialect& d : l.dialects) if (id == d.id) return d;
    return l.dialects.front();
}

inline int LevelIndexByLabel(const Language& l, const std::string& label) {
    for (size_t i = 0; i < l.levels.size(); ++i) if (label == l.levels[i]) return static_cast<int>(i);
    return 0;
}

}  // namespace coach::coach

#endif  // COACH_COACH_LANGUAGES_H
