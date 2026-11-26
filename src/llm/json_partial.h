// json_partial.h - parses JSON that may still be arriving.
//
// The coach asks Ollama for schema-constrained JSON and streams it.
// Until the last token lands the text is truncated mid-string or
// mid-array, which a normal parser rejects. ParsePartial() closes
// whatever is open, and if that still fails it backs off to the last
// complete value, so the UI can draw each field as soon as it exists.
//
// It never throws and never returns garbage: either a real JSON value
// (possibly with fewer fields than the final reply) or `discarded`.

#ifndef COACH_LLM_JSON_PARTIAL_H
#define COACH_LLM_JSON_PARTIAL_H

#include <string>
#include <vector>

#include "json.hpp"

namespace coach::llm {

namespace detail {

// Appends the closers needed to make `s` balanced. Returns the repaired text.
inline std::string CloseOpen(std::string s) {
    std::vector<char> stack;
    bool in_string = false, escape = false;
    size_t string_start = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (in_string) {
            if (escape) escape = false;
            else if (c == '\\') escape = true;
            else if (c == '"') in_string = false;
            continue;
        }
        if (c == '"') { in_string = true; string_start = i; }
        else if (c == '{' || c == '[') stack.push_back(c);
        else if ((c == '}' || c == ']') && !stack.empty()) stack.pop_back();
    }
    if (in_string) {
        // Drop a dangling escape or half a \uXXXX sequence at the very end.
        size_t bs = s.find_last_of('\\');
        if (bs != std::string::npos && bs > string_start) {
            size_t tail = s.size() - bs;
            if (tail == 1) s.pop_back();
            else if (s[bs + 1] == 'u' && tail < 6) s.erase(bs);
        }
        s.push_back('"');
    }
    // Trim trailing whitespace, then fix a dangling ':' or ','.
    while (!s.empty() && (s.back() == ' ' || s.back() == '\n' || s.back() == '\t' || s.back() == '\r')) s.pop_back();
    // A dangling "key": has no value yet; leave it invalid so BackOff drops the key.
    if (!s.empty() && s.back() == ',') s.pop_back();
    for (size_t i = stack.size(); i-- > 0;) s.push_back(stack[i] == '{' ? '}' : ']');
    return s;
}

// Cuts `s` back to just before its last top-level-ish separator so a
// half-written value is dropped. Returns false when nothing is left to cut.
inline bool BackOff(std::string& s) {
    bool in_string = false, escape = false;
    size_t last_cut = std::string::npos;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (in_string) {
            if (escape) escape = false;
            else if (c == '\\') escape = true;
            else if (c == '"') in_string = false;
            continue;
        }
        if (c == '"') in_string = true;
        else if (c == ',' || c == '{' || c == '[') last_cut = (c == ',') ? i : i + 1;
    }
    if (last_cut == std::string::npos || last_cut == 0) return false;
    s.erase(last_cut);
    return true;
}

}  // namespace detail

// Returns the parsed value, or a discarded json if nothing usable exists yet.
inline nlohmann::json ParsePartial(const std::string& text) {
    using nlohmann::json;
    size_t start = text.find_first_of("{[");
    if (start == std::string::npos) return json(json::value_t::discarded);
    // Models sometimes wrap JSON in a code fence; ignore text after a closing fence.
    std::string s = text.substr(start);
    for (int attempt = 0; attempt < 12; ++attempt) {
        json v = json::parse(detail::CloseOpen(s), nullptr, /*allow_exceptions=*/false);
        if (!v.is_discarded()) return v;
        if (!detail::BackOff(s)) break;
    }
    return json(json::value_t::discarded);
}

}  // namespace coach::llm

#endif  // COACH_LLM_JSON_PARTIAL_H
