// database.h - the app's one SQLite file.
//
// A *session* is the unit you open, leave and come back to. Each has
// its own language, level, kind (learn / chat / ...), settings
// ("config", JSON - e.g. the role-play cast) and progress ("progress",
// JSON - e.g. which course unit you are on). Messages belong to one
// session, so every session resumes exactly where it was left.
//
// Older files are upgraded in place: the old per-mode "sessions" with
// messages become Chat sessions, empty ones are dropped, and the old
// vocabulary / speech tables are left untouched (just no longer used).
//
// Not thread-safe: call only from the UI thread.

#ifndef COACH_DATA_DATABASE_H
#define COACH_DATA_DATABASE_H

#include <cstdint>
#include <string>
#include <vector>

struct sqlite3;
struct sqlite3_stmt;

namespace coach::data {

struct SessionRow {
    int64_t id = 0;
    std::string title;
    std::string kind = "chat";  // learn | chat | roleplay | quiz | ask
    std::string language = "en";
    int level_index = 0;
    std::string dialect;
    int64_t created_at = 0;
    int64_t updated_at = 0;
    std::string config = "{}";    // JSON, kind specific
    std::string progress = "{}";  // JSON, kind specific
    int message_count = 0;        // filled by ListSessions
};

struct MessageRow {
    int64_t id = 0;
    int64_t session_id = 0;
    std::string role;     // "user" | "coach" | "request" (hidden prompt sent to the model)
    std::string kind;     // structured reply type ("chat", "lesson", "quiz", ...), "" for plain text
    std::string content;  // user text, or the model's reply (JSON for structured kinds)
    std::string meta;     // JSON: per-message state such as quiz answers
    int64_t created_at = 0;
};

class Database {
public:
    Database() = default;
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    bool Open(const std::string& path);
    void Close();
    bool IsOpen() const { return db_ != nullptr; }

    // ---- Sessions ----
    int64_t CreateSession(const SessionRow& row);  // returns the new id (0 on failure)
    bool GetSession(int64_t id, SessionRow* out);
    std::vector<SessionRow> ListSessions();        // newest activity first
    void UpdateSession(const SessionRow& row);     // title, level, dialect, config, progress
    void DeleteSession(int64_t id);

    // ---- Messages ----
    int64_t AddMessage(int64_t session_id, const std::string& role, const std::string& kind,
                       const std::string& content, const std::string& meta = "");
    void UpdateMessage(int64_t id, const std::string& content, const std::string& meta);
    std::vector<MessageRow> Messages(int64_t session_id);

    // Consecutive local days (ending today, or yesterday) on which you sent a message, in any session.
    int StreakDays();
    int UserMessagesToday();

    std::string GetSetting(const std::string& key, const std::string& fallback = "");
    void SetSetting(const std::string& key, const std::string& value);

    const std::string& LastError() const { return last_error_; }

private:
    bool Exec(const std::string& sql);
    sqlite3_stmt* Prepare(const std::string& sql);
    bool HasColumn(const std::string& table, const std::string& column);
    void AddColumnIfMissing(const std::string& table, const std::string& column, const std::string& decl);
    void MigrateLegacySessions();

    sqlite3* db_ = nullptr;
    std::string last_error_;
};

}  // namespace coach::data

#endif  // COACH_DATA_DATABASE_H
