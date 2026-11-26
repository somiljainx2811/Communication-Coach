// schemas.h - the JSON shape of every kind of reply. Handed to Ollama as
// `format`, so the model cannot return anything else. Field order is the
// order the model writes them, which is also the order the UI can show
// them while the reply is still streaming.

#ifndef COACH_COACH_SCHEMAS_H
#define COACH_COACH_SCHEMAS_H

#include <string>
#include <vector>

#include "json.hpp"

namespace coach::coach::schema {

inline std::string Phrase() {
    return R"({"type":"object","properties":{"text":{"type":"string"},"reading":{"type":"string"},"meaning":{"type":"string"}},"required":["text","reading","meaning"]})";
}

inline std::string Check() {
    return R"({"type":"object","properties":{"status":{"type":"string","enum":["ok","fixed","translated","none"]},)"
           R"("corrected":{"type":"string"},"corrected_reading":{"type":"string"},"meaning":{"type":"string"},)"
           R"("mistakes":{"type":"array","maxItems":3,"items":{"type":"object","properties":{"wrong":{"type":"string"},)"
           R"("right":{"type":"string"},"why":{"type":"string"}},"required":["wrong","right","why"]}},)"
           R"("tip":{"type":"string"}},"required":["status","corrected","corrected_reading","meaning","mistakes","tip"]})";
}

inline std::string Suggestions() {
    return R"({"type":"array","maxItems":3,"items":)" + Phrase() + "}";
}

// Everything the learner sees in a normal conversation turn.
inline std::string ChatReply() {
    return R"({"title":"chat_reply","type":"object","properties":{"check":)" + Check() + R"(,"reply":)" + Phrase() +
           R"(,"suggestions":)" + Suggestions() + R"(},"required":["check","reply","suggestions"]})";
}

// A role-play turn: one to three people speak, `speaker` limited to the cast.
inline std::string SceneTurn(const std::vector<std::string>& names) {
    nlohmann::json en = nlohmann::json::array();
    for (const std::string& n : names) en.push_back(n);
    std::string speaker = R"({"type":"string","enum":)" + en.dump() + "}";
    return R"({"title":"scene_turn","type":"object","properties":{"check":)" + Check() +
           R"(,"turns":{"type":"array","minItems":1,"maxItems":3,"items":{"type":"object","properties":{"speaker":)" + speaker +
           R"(,"text":{"type":"string"},"reading":{"type":"string"},"meaning":{"type":"string"}},"required":["speaker","text","reading","meaning"]}},)"
           R"("suggestions":)" + Suggestions() + R"(},"required":["check","turns","suggestions"]})";
}

inline std::string Lesson() {
    return R"({"title":"lesson","type":"object","properties":{"intro":{"type":"string"},)"
           R"("phrases":{"type":"array","minItems":4,"maxItems":6,"items":{"type":"object","properties":{"text":{"type":"string"},)"
           R"("reading":{"type":"string"},"meaning":{"type":"string"},"note":{"type":"string"}},"required":["text","reading","meaning","note"]}},)"
           R"("sound_tip":{"type":"string"},)"
           R"("grammar":{"type":"object","properties":{"title":{"type":"string"},"explanation":{"type":"string"},"examples":{"type":"array","minItems":2,"maxItems":3,"items":)" + Phrase() +
           R"(}},"required":["title","explanation","examples"]},)"
           R"("dialogue":{"type":"array","minItems":4,"maxItems":6,"items":{"type":"object","properties":{"speaker":{"type":"string"},"text":{"type":"string"},)"
           R"("reading":{"type":"string"},"meaning":{"type":"string"}},"required":["speaker","text","reading","meaning"]}},)"
           R"("try_it":{"type":"string"}},"required":["intro","phrases","sound_tip","grammar","dialogue","try_it"]})";
}

inline std::string QuizSet() {
    return R"({"title":"quiz_set","type":"object","properties":{"topic":{"type":"string"},"items":{"type":"array","minItems":5,"maxItems":5,"items":{"type":"object","properties":{)"
           R"("type":{"type":"string","enum":["choice","type"]},"prompt":{"type":"string"},"reading":{"type":"string"},)"
           R"("options":{"type":"array","maxItems":4,"items":{"type":"string"}},"answer":{"type":"integer"},)"
           R"("accepted":{"type":"array","maxItems":3,"items":{"type":"string"}},"explanation":{"type":"string"}},)"
           R"("required":["type","prompt","reading","options","answer","accepted","explanation"]}}},"required":["topic","items"]})";
}

inline std::string Answer() {
    return R"({"title":"answer","type":"object","properties":{"answer":{"type":"string"},"examples":{"type":"array","maxItems":4,"items":)" +
           Phrase() + R"(},"watch_out":{"type":"string"},"follow_ups":{"type":"array","maxItems":3,"items":{"type":"string"}}},)"
           R"("required":["answer","examples","watch_out","follow_ups"]})";
}

inline std::string Review() {
    return R"({"title":"review","type":"object","properties":{"summary":{"type":"string"},"went_well":{"type":"array","maxItems":3,"items":{"type":"string"}},)"
           R"("to_improve":{"type":"array","maxItems":4,"items":{"type":"object","properties":{"wrong":{"type":"string"},"right":{"type":"string"},"why":{"type":"string"}},"required":["wrong","right","why"]}},)"
           R"("useful_phrases":{"type":"array","maxItems":4,"items":)" + Phrase() + R"(},"next_step":{"type":"string"}},)"
           R"("required":["summary","went_well","to_improve","useful_phrases","next_step"]})";
}

inline std::string Casting(int count) {
    return R"({"title":"casting","type":"object","properties":{"your_role":{"type":"string"},"setting":{"type":"string"},"personas":{"type":"array","minItems":)" +
           std::to_string(count) + R"(,"maxItems":)" + std::to_string(count) +
           R"(,"items":{"type":"object","properties":{"name":{"type":"string"},"role":{"type":"string"},"personality":{"type":"string"},)"
           R"("gender":{"type":"string","enum":["f","m"]},"formality":{"type":"string","enum":["casual","polite","formal"]}},)"
           R"("required":["name","role","personality","gender","formality"]}}},"required":["your_role","setting","personas"]})";
}

}  // namespace coach::coach::schema

#endif  // COACH_COACH_SCHEMAS_H
