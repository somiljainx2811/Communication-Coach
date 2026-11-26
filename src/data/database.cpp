#include "data/database.h"

#include "sqlite3.h"

#include <algorithm>
#include <ctime>

namespace coach::data {

namespace {
std::string Col(sqlite3_stmt* s, int i) {
    const unsigned char* t = sqlite3_column_text(s, i);
    return t ? reinterpret_cast<const char*>(t) : "";
}
void BindText(sqlite3_stmt* s, int i, const std::string& v) { sqlite3_bind_text(s, i, v.c_str(), -1, SQLITE_TRANSIENT); }
int64_t Now() { return static_cast<int64_t>(std::time(nullptr)); }
}  // namespace

Database::~Database() { Close(); }

bool Database::Open(const std::string& path) {
    Close();
    if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
        last_error_ = db_ ? sqlite3_errmsg(db_) : "sqlite3_open failed";
        Close();
        return false;
    }
    sqlite3_busy_timeout(db_, 2000);
    Exec("PRAGMA journal_mode=WAL;");
    Exec("PRAGMA foreign_keys=OFF;");

    // Base tables exactly as older versions created them, so any old file opens.
    bool ok = Exec(
        "CREATE TABLE IF NOT EXISTS sessions (id INTEGER PRIMARY KEY AUTOINCREMENT, language TEXT NOT NULL DEFAULT 'en', "
        "started_at INTEGER NOT NULL);"
        "CREATE TABLE IF NOT EXISTS messages (id INTEGER PRIMARY KEY AUTOINCREMENT, session_id INTEGER NOT NULL, "
        "language TEXT NOT NULL DEFAULT 'en', role TEXT NOT NULL, content TEXT NOT NULL, created_at INTEGER NOT NULL);"
        "CREATE TABLE IF NOT EXISTS settings (key TEXT PRIMARY KEY, value TEXT NOT NULL);");
    if (!ok) { Close(); return false; }

    const bool had_kind = HasColumn("sessions", "kind");
    AddColumnIfMissing("sessions", "title", "TEXT NOT NULL DEFAULT ''");
    AddColumnIfMissing("sessions", "kind", "TEXT NOT NULL DEFAULT ''");
    AddColumnIfMissing("sessions", "level_index", "INTEGER NOT NULL DEFAULT 0");
    AddColumnIfMissing("sessions", "dialect", "TEXT NOT NULL DEFAULT ''");
    AddColumnIfMissing("sessions", "updated_at", "INTEGER NOT NULL DEFAULT 0");
    AddColumnIfMissing("sessions", "config", "TEXT NOT NULL DEFAULT '{}'");
    AddColumnIfMissing("sessions", "progress", "TEXT NOT NULL DEFAULT '{}'");
    AddColumnIfMissing("messages", "kind", "TEXT NOT NULL DEFAULT ''");
    AddColumnIfMissing("messages", "meta", "TEXT NOT NULL DEFAULT ''");
    if (!had_kind) MigrateLegacySessions();

    Exec("CREATE INDEX IF NOT EXISTS idx_messages_session ON messages(session_id, id);"
         "CREATE INDEX IF NOT EXISTS idx_messages_created ON messages(created_at);");
    return true;
}

void Database::Close() {
    if (db_) { sqlite3_close(db_); db_ = nullptr; }
}

bool Database::Exec(const std::string& sql) {
    char* err = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
        last_error_ = err ? err : "sqlite3_exec failed";
        sqlite3_free(err);
        return false;
    }
    return true;
}

sqlite3_stmt* Database::Prepare(const std::string& sql) {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        last_error_ = sqlite3_errmsg(db_);
        return nullptr;
    }
    return stmt;
}

bool Database::HasColumn(const std::string& table, const std::string& column) {
    sqlite3_stmt* stmt = Prepare("PRAGMA table_info(" + table + ");");
    if (!stmt) return false;
    bool found = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (Col(stmt, 1) == column) { found = true; break; }
    }
    sqlite3_finalize(stmt);
    return found;
}

void Database::AddColumnIfMissing(const std::string& table, const std::string& column, const std::string& decl) {
    if (!HasColumn(table, column)) Exec("ALTER TABLE " + table + " ADD COLUMN " + column + " " + decl + ";");
}

// Old files had one "session" per mode switch. Sessions with messages become
// Chat sessions (their old markdown replies still render); empty ones go.
void Database::MigrateLegacySessions() {
    struct Old { int64_t id; std::string language; int64_t started; };
    std::vector<Old> olds;
    if (sqlite3_stmt* s = Prepare("SELECT id, language, started_at FROM sessions WHERE kind = '';")) {
        while (sqlite3_step(s) == SQLITE_ROW) olds.push_back({sqlite3_column_int64(s, 0), Col(s, 1), sqlite3_column_int64(s, 2)});
        sqlite3_finalize(s);
    }
    for (const Old& o : olds) {
        int count = 0;
        int64_t last = o.started;
        std::string first_user;
        if (sqlite3_stmt* s = Prepare("SELECT COUNT(*), COALESCE(MAX(created_at),0) FROM messages WHERE session_id = ?1;")) {
            sqlite3_bind_int64(s, 1, o.id);
            if (sqlite3_step(s) == SQLITE_ROW) { count = sqlite3_column_int(s, 0); last = std::max<int64_t>(last, sqlite3_column_int64(s, 1)); }
            sqlite3_finalize(s);
        }
        if (count == 0) {
            if (sqlite3_stmt* s = Prepare("DELETE FROM sessions WHERE id = ?1;")) {
                sqlite3_bind_int64(s, 1, o.id); sqlite3_step(s); sqlite3_finalize(s);
            }
            continue;
        }
        if (sqlite3_stmt* s = Prepare("SELECT content FROM messages WHERE session_id = ?1 AND role = 'user' ORDER BY id LIMIT 1;")) {
            sqlite3_bind_int64(s, 1, o.id);
            if (sqlite3_step(s) == SQLITE_ROW) first_user = Col(s, 0);
            sqlite3_finalize(s);
        }
        if (first_user.size() > 40) {
            size_t cut = first_user.size() > 40 ? 40 : first_user.size();
            while (cut > 0 && (static_cast<unsigned char>(first_user[cut]) & 0xC0) == 0x80) --cut;  // don't split a character
            first_user = first_user.substr(0, cut) + "…";
        }
        std::replace(first_user.begin(), first_user.end(), '\n', ' ');
        std::string title = first_user.empty() ? "Earlier chat" : first_user;
        int level = 0;
        // Old builds remembered a level label per language.
        std::string lbl = GetSetting("level:" + o.language, "");
        static const char* kCefr[] = {"A1", "A2", "B1", "B2", "C1", "C2"};
        for (int i = 0; i < 6; ++i) if (lbl == kCefr[i]) level = i + 1;
        if (o.language == "ja") { for (int i = 0; i < 5; ++i) if (lbl == std::string("N") + std::to_string(5 - i)) level = i + 1; }
        if (o.language == "zh") { for (int i = 1; i <= 6; ++i) if (lbl == std::to_string(i)) level = i; }
        if (sqlite3_stmt* s = Prepare("UPDATE sessions SET kind='chat', title=?2, level_index=?3, updated_at=?4 WHERE id=?1;")) {
            sqlite3_bind_int64(s, 1, o.id); BindText(s, 2, title); sqlite3_bind_int(s, 3, level); sqlite3_bind_int64(s, 4, last);
            sqlite3_step(s); sqlite3_finalize(s);
        }
    }
}

int64_t Database::CreateSession(const SessionRow& r) {
    if (!db_) return 0;
    sqlite3_stmt* s = Prepare(
        "INSERT INTO sessions (language, started_at, title, kind, level_index, dialect, updated_at, config, progress) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?2, ?7, ?8);");
    if (!s) return 0;
    BindText(s, 1, r.language);
    sqlite3_bind_int64(s, 2, r.created_at ? r.created_at : Now());
    BindText(s, 3, r.title);
    BindText(s, 4, r.kind);
    sqlite3_bind_int(s, 5, r.level_index);
    BindText(s, 6, r.dialect);
    BindText(s, 7, r.config);
    BindText(s, 8, r.progress);
    sqlite3_step(s);
    sqlite3_finalize(s);
    return sqlite3_last_insert_rowid(db_);
}

static SessionRow ReadSession(sqlite3_stmt* s) {
    SessionRow r;
    r.id = sqlite3_column_int64(s, 0);
    r.language = Col(s, 1);
    r.created_at = sqlite3_column_int64(s, 2);
    r.title = Col(s, 3);
    r.kind = Col(s, 4);
    r.level_index = sqlite3_column_int(s, 5);
    r.dialect = Col(s, 6);
    r.updated_at = sqlite3_column_int64(s, 7);
    r.config = Col(s, 8);
    r.progress = Col(s, 9);
    return r;
}

static const char* kSessionCols = "id, language, started_at, title, kind, level_index, dialect, updated_at, config, progress";

bool Database::GetSession(int64_t id, SessionRow* out) {
    if (!db_) return false;
    sqlite3_stmt* s = Prepare(std::string("SELECT ") + kSessionCols + " FROM sessions WHERE id = ?1 AND kind != '';");
    if (!s) return false;
    sqlite3_bind_int64(s, 1, id);
    bool ok = sqlite3_step(s) == SQLITE_ROW;
    if (ok && out) *out = ReadSession(s);
    sqlite3_finalize(s);
    return ok;
}

std::vector<SessionRow> Database::ListSessions() {
    std::vector<SessionRow> out;
    if (!db_) return out;
    sqlite3_stmt* s = Prepare(
        std::string("SELECT ") + kSessionCols +
        ", (SELECT COUNT(*) FROM messages m WHERE m.session_id = sessions.id AND m.role = 'user') "
        "FROM sessions WHERE kind != '' ORDER BY updated_at DESC, id DESC;");
    if (!s) return out;
    while (sqlite3_step(s) == SQLITE_ROW) {
        SessionRow r = ReadSession(s);
        r.message_count = sqlite3_column_int(s, 10);
        out.push_back(std::move(r));
    }
    sqlite3_finalize(s);
    return out;
}

void Database::UpdateSession(const SessionRow& r) {
    if (!db_) return;
    sqlite3_stmt* s = Prepare(
        "UPDATE sessions SET title=?2, level_index=?3, dialect=?4, config=?5, progress=?6, updated_at=?7 WHERE id=?1;");
    if (!s) return;
    sqlite3_bind_int64(s, 1, r.id);
    BindText(s, 2, r.title);
    sqlite3_bind_int(s, 3, r.level_index);
    BindText(s, 4, r.dialect);
    BindText(s, 5, r.config);
    BindText(s, 6, r.progress);
    sqlite3_bind_int64(s, 7, Now());
    sqlite3_step(s);
    sqlite3_finalize(s);
}

void Database::DeleteSession(int64_t id) {
    if (!db_) return;
    for (const char* sql : {"DELETE FROM messages WHERE session_id = ?1;", "DELETE FROM sessions WHERE id = ?1;"}) {
        if (sqlite3_stmt* s = Prepare(sql)) { sqlite3_bind_int64(s, 1, id); sqlite3_step(s); sqlite3_finalize(s); }
    }
}

int64_t Database::AddMessage(int64_t session_id, const std::string& role, const std::string& kind,
                             const std::string& content, const std::string& meta) {
    if (!db_) return 0;
    std::string lang = "en";
    if (sqlite3_stmt* q = Prepare("SELECT language FROM sessions WHERE id = ?1;")) {
        sqlite3_bind_int64(q, 1, session_id);
        if (sqlite3_step(q) == SQLITE_ROW) lang = Col(q, 0);
        sqlite3_finalize(q);
    }
    sqlite3_stmt* s = Prepare(
        "INSERT INTO messages (session_id, language, role, kind, content, meta, created_at) VALUES (?1,?2,?3,?4,?5,?6,?7);");
    if (!s) return 0;
    sqlite3_bind_int64(s, 1, session_id);
    BindText(s, 2, lang); BindText(s, 3, role); BindText(s, 4, kind); BindText(s, 5, content); BindText(s, 6, meta);
    sqlite3_bind_int64(s, 7, Now());
    sqlite3_step(s);
    sqlite3_finalize(s);
    int64_t id = sqlite3_last_insert_rowid(db_);
    if (sqlite3_stmt* t = Prepare("UPDATE sessions SET updated_at = ?2 WHERE id = ?1;")) {
        sqlite3_bind_int64(t, 1, session_id); sqlite3_bind_int64(t, 2, Now()); sqlite3_step(t); sqlite3_finalize(t);
    }
    return id;
}

void Database::UpdateMessage(int64_t id, const std::string& content, const std::string& meta) {
    if (!db_ || id == 0) return;
    sqlite3_stmt* s = Prepare("UPDATE messages SET content = ?2, meta = ?3 WHERE id = ?1;");
    if (!s) return;
    sqlite3_bind_int64(s, 1, id); BindText(s, 2, content); BindText(s, 3, meta);
    sqlite3_step(s);
    sqlite3_finalize(s);
}

std::vector<MessageRow> Database::Messages(int64_t session_id) {
    std::vector<MessageRow> out;
    if (!db_) return out;
    sqlite3_stmt* s = Prepare("SELECT id, role, kind, content, meta, created_at FROM messages WHERE session_id = ?1 ORDER BY id;");
    if (!s) return out;
    sqlite3_bind_int64(s, 1, session_id);
    while (sqlite3_step(s) == SQLITE_ROW) {
        MessageRow m;
        m.id = sqlite3_column_int64(s, 0);
        m.session_id = session_id;
        m.role = Col(s, 1); m.kind = Col(s, 2); m.content = Col(s, 3); m.meta = Col(s, 4);
        m.created_at = sqlite3_column_int64(s, 5);
        out.push_back(std::move(m));
    }
    sqlite3_finalize(s);
    return out;
}

int Database::UserMessagesToday() {
    if (!db_) return 0;
    sqlite3_stmt* s = Prepare(
        "SELECT COUNT(*) FROM messages WHERE role = 'user' AND created_at >= "
        "CAST(strftime('%s', 'now', 'localtime', 'start of day', 'utc') AS INTEGER);");
    if (!s) return 0;
    int n = sqlite3_step(s) == SQLITE_ROW ? sqlite3_column_int(s, 0) : 0;
    sqlite3_finalize(s);
    return n;
}

int Database::StreakDays() {
    if (!db_) return 0;
    int today = 0;
    if (sqlite3_stmt* s = Prepare("SELECT CAST(julianday(date('now', 'localtime')) AS INTEGER);")) {
        if (sqlite3_step(s) == SQLITE_ROW) today = sqlite3_column_int(s, 0);
        sqlite3_finalize(s);
    }
    sqlite3_stmt* s = Prepare(
        "SELECT DISTINCT CAST(julianday(date(created_at, 'unixepoch', 'localtime')) AS INTEGER) AS d "
        "FROM messages WHERE role = 'user' ORDER BY d DESC LIMIT 800;");
    if (!s) return 0;
    std::vector<int> days;
    while (sqlite3_step(s) == SQLITE_ROW) days.push_back(sqlite3_column_int(s, 0));
    sqlite3_finalize(s);
    if (days.empty()) return 0;
    int expected = days.front() == today ? today : today - 1;
    if (days.front() != expected) return 0;
    int streak = 0;
    for (int d : days) {
        if (d != expected) break;
        ++streak;
        --expected;
    }
    return streak;
}

std::string Database::GetSetting(const std::string& key, const std::string& fallback) {
    if (!db_) return fallback;
    sqlite3_stmt* s = Prepare("SELECT value FROM settings WHERE key = ?1;");
    if (!s) return fallback;
    BindText(s, 1, key);
    std::string v = fallback;
    if (sqlite3_step(s) == SQLITE_ROW) v = Col(s, 0);
    sqlite3_finalize(s);
    return v;
}

void Database::SetSetting(const std::string& key, const std::string& value) {
    if (!db_) return;
    sqlite3_stmt* s = Prepare("INSERT INTO settings (key, value) VALUES (?1, ?2) ON CONFLICT(key) DO UPDATE SET value = excluded.value;");
    if (!s) return;
    BindText(s, 1, key); BindText(s, 2, value);
    sqlite3_step(s);
    sqlite3_finalize(s);
}

}  // namespace coach::data
