// Upgrades a database in the OLD format and checks nothing is lost.
#include <cstdio>
#include <string>
#include "data/database.h"
#include "sqlite3.h"
using namespace coach::data;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
int main() {
    const std::string path = "test_legacy.db";
    std::remove(path.c_str());
    {   // the schema older versions created, with data in it
        sqlite3* d = nullptr; sqlite3_open(path.c_str(), &d);
        sqlite3_exec(d,
            "CREATE TABLE sessions (id INTEGER PRIMARY KEY AUTOINCREMENT, language TEXT NOT NULL DEFAULT 'en', started_at INTEGER NOT NULL);"
            "CREATE TABLE messages (id INTEGER PRIMARY KEY AUTOINCREMENT, session_id INTEGER NOT NULL, language TEXT NOT NULL DEFAULT 'en', role TEXT NOT NULL, content TEXT NOT NULL, created_at INTEGER NOT NULL);"
            "CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL);"
            "INSERT INTO sessions(language,started_at) VALUES('de',1000),('ja',1000),('ja',1000);"
            "INSERT INTO messages(session_id,language,role,content,created_at) VALUES(1,'de','user','Ich habe gestern ein Buch gelesen und es war sehr interessant für mich',1005),(1,'de','coach','Gut!',1006),(3,'ja','user','私は学生です',1005);"
            "INSERT INTO settings VALUES('level:de','B1'),('level:ja','N4');", nullptr, nullptr, nullptr);
        sqlite3_close(d);
    }
    for (int round = 0; round < 2; ++round) {  // second open: the migration must be idempotent
        Database db;
        CHECK(db.Open(path));
        auto list = db.ListSessions();
        CHECK(list.size() == 2);                         // the empty session is gone
        bool de = false, ja = false;
        for (auto& s : list) {
            CHECK(s.kind == "chat");
            if (s.language == "de") { de = true; CHECK(s.level_index == 3); CHECK(s.message_count == 1); CHECK(s.title.find("Ich habe gestern") == 0); }
            if (s.language == "ja") { ja = true; CHECK(s.level_index == 2); CHECK(s.title == "私は学生です"); }
        }
        CHECK(de && ja);
        CHECK(db.Messages(1).size() == 2);
    }
    Database db;
    CHECK(db.Open(path));
    SessionRow r; r.title = "New"; r.kind = "learn"; r.language = "zh"; r.progress = "{\"unit\":2}";
    int64_t id = db.CreateSession(r);
    db.AddMessage(id, "user", "", "你好");
    db.AddMessage(id, "coach", "chat", "{\"a\":1}", "{}");
    SessionRow got; CHECK(db.GetSession(id, &got)); CHECK(got.progress == "{\"unit\":2}");
    CHECK(db.Messages(id).size() == 2);
    db.DeleteSession(id);
    CHECK(!db.GetSession(id, &got) && db.Messages(id).empty());
    std::remove(path.c_str());
    std::printf("%s\n", fails ? "FAILED" : "db: all passed");
    return fails;
}
