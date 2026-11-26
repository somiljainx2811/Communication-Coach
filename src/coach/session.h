// session.h - one open session: its transcript, settings, progress and
// the conversation with the model. Each session owns its own
// OllamaClient, so sessions in different panes never share context, and
// reopening one rebuilds the model's memory from the saved messages -
// that is what makes "continue where I left off" real.

#ifndef COACH_COACH_SESSION_H
#define COACH_COACH_SESSION_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "coach/blocks.h"
#include "coach/config.h"
#include "coach/content.h"
#include "coach/languages.h"
#include "coach/levels.h"
#include "coach/prompts.h"
#include "data/database.h"
#include "llm/ollama_client.h"
#include "speech/voice.h"
#include "ui/text_input.h"
#include "ui/widgets.h"

namespace coach::coach {

// What a session needs from the app around it.
struct Services {
    data::Database* db = nullptr;
    speech::VoiceService* voice = nullptr;
    std::string host = "127.0.0.1";
    int port = 11434;
    std::function<std::string(const std::string& lang)> model_for;  // "" when no model is installed
    std::function<void(const std::string&)> toast;
};

struct Entry {
    int64_t id = 0;
    std::string role;  // "user" | "coach" | "request"
    std::string kind;  // structured kind for coach/request entries, "" for plain text
    std::string content, meta;
    int64_t time = 0;
    bool streaming = false;
    bool hidden = false;  // "request" entries are sent to the model but not shown
    std::vector<Block> blocks;
    // layout cache
    float h = 0.0f, w = -1.0f;
    bool dirty = true;
    text::RichLayout rich;
    float rich_w = -1.0f;
};

struct Suggestion { std::string text, reading, meaning; };

class SessionView {
public:
    SessionView(Services* services, data::SessionRow row);

    // ---- identity ----
    data::SessionRow row;
    SessionConfig cfg;
    Progress prog;
    const Language& lang() const { return FindLanguage(row.language); }
    Kind kind() const { return KindFromKey(row.kind); }
    LevelProfile level() const { return ProfileFor(lang(), row.level_index); }
    std::vector<Unit> units() const { return UnitsFor(lang(), row.level_index); }

    // ---- transcript + UI state ----
    std::vector<Entry> entries;
    widgets::TextEditSession input;
    widgets::ScrollState scroll;
    bool stick_to_bottom = true;
    std::string error;       // shown above the composer
    bool show_reading_override = false, reading_off = false;  // header toggles

    // Role-play setup form (one pair of fields per person).
    widgets::TextEditSession custom_scenario;
    std::vector<std::unique_ptr<widgets::TextEditSession>> name_fields, role_fields;
    int scenario_choice = 0;
    std::vector<Block> starter;   // Starter phrasebook shown on a new Learn session
    bool starter_built = false;

    // ---- model turns ----
    bool Busy() const { return llm_.IsGenerating() || casting_; }
    void Update(float dt);
    void SendUser(const std::string& text);     // what the learner typed
    void Stop() { llm_.CancelGeneration(); }
    void Retry();
    bool CanRetry() const { return !error.empty() && retry_.valid; }

    // Learn
    void StartLesson();
    void NextUnit();
    void SetUnit(int unit);
    void StartPractice();
    // Chat / Quiz / Ask
    void StartChat(const std::string& topic);
    void StartQuiz(const std::string& topic);
    // Role-play
    void ApplyScenario(int scenario_index, int count);
    void SetCastCount(int count);
    void AutoCast();
    bool StartScene(std::string* why_not);
    void EndScene();
    void SyncFormToConfig();

    // Quiz
    void PickQuizOption(int entry_index, int item, int option);
    bool SubmitTyped(const std::string& text);  // grades the next unanswered typed question; false if none
    bool HasPendingTyped() const;
    int LastQuizEntry() const;

    // Listening
    void Speak(const Event& ev);
    void SpeakText(const std::string& text, const std::string& reading, bool slow, int persona);
    std::string VoiceFor(int persona) const;

    // Settings
    void SetLevel(int level_index);
    void SetDialect(const std::string& id);
    void Rename(const std::string& title);
    void CycleStyle();
    void Save();

    bool EnvReading() const;   // readings visible?
    bool EnvMeaning() const { return true; }
    std::vector<Suggestion> LastSuggestions() const;

private:
    enum class Mode { NewUser, NewHidden, Retry };
    struct Retrying { bool valid = false; Task task = Task::Chat; std::string text; };

    void StartTurn(Task task, const std::string& text, Mode mode);
    PromptContext Context(int cast_count = 3) const;
    void Finish();
    void RebuildBlocks(size_t index);
    void ReseedHistory();
    void SaveQuizMeta(size_t entry_index);
    void AddEntry(Entry e);
    std::string PreviousUserText(size_t index) const;
    void ApplyCasting(const std::string& content);
    void BuildFormFields();

    Services* svc_;
    llm::OllamaClient llm_;
    Task current_ = Task::Chat;
    bool casting_ = false;
    Retrying retry_;
    std::string pending_user_text_;
};

}  // namespace coach::coach

#endif  // COACH_COACH_SESSION_H
