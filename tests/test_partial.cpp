#include "llm/json_partial.h"
#include <cstdio>
#include <string>
using namespace coach::llm;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
int main() {
    const std::string full =
        R"({"reply":{"text":"こんにちは。お元気ですか？","reading":"こんにちは。おげんきですか？","meaning":"Hello. How are you?"},)"
        R"("suggestions":[{"text":"元気です","reading":"げんきです","meaning":"I'm fine"},{"text":"はい","reading":"はい","meaning":"yes"}]})";
    // Every possible truncation point must be safe, and once parseable the
    // prefix must be a *subset* of the final value (never wrong data).
    int parsed = 0;
    for (size_t n = 0; n <= full.size(); ++n) {
        auto v = ParsePartial(full.substr(0, n));
        if (v.is_discarded()) continue;
        ++parsed;
        CHECK(v.is_object());
        if (v.contains("reply") && v["reply"].contains("meaning"))
            CHECK(std::string("Hello. How are you?").rfind(v["reply"]["meaning"].get<std::string>(), 0) == 0);
    }
    CHECK(parsed > 100);
    CHECK(ParsePartial(full) == nlohmann::json::parse(full));
    // mid-string, dangling key, dangling colon, trailing comma
    auto a = ParsePartial(R"({"a":"hel)");        CHECK(a["a"] == "hel");
    auto b = ParsePartial(R"({"a":1,"b)");        CHECK(b["a"] == 1 && !b.contains("b"));
    auto c = ParsePartial(R"({"a":1,"b":)");      CHECK(c["a"] == 1);
    auto d = ParsePartial(R"({"a":[1,2,)");       CHECK(d["a"].size() == 2);
    auto e = ParsePartial("```json\n{\"a\":\"x\"");CHECK(e["a"] == "x");
    auto f = ParsePartial(R"({"a":"say \)");      CHECK(f["a"] == "say ");
    auto g = ParsePartial("hello");               CHECK(g.is_discarded());
    auto h = ParsePartial(R"({"a":"\u30)");       CHECK(h["a"] == "");
    std::printf("%s (%d prefixes parsed)\n", fails ? "FAILED" : "all passed", parsed);
    return fails;
}
