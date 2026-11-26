// text_diff.h - a word-level diff between what the learner wrote and
// the coach's corrected version, plus its wrapped layout. This is what
// turns a correction from "a paragraph of chat" into a visible
// before/after: removed words struck through, added words highlighted.
//
// Tokens are words, single punctuation marks, or single CJK characters
// (Japanese/Chinese have no spaces), so the diff works in every
// supported language.

#ifndef COACH_UI_TEXT_DIFF_H
#define COACH_UI_TEXT_DIFF_H

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "ui/text_layout.h"
#include "ui/typography.h"
#include "ui/ui_renderer.h"

namespace coach::text {

enum class DiffKind { Same, Removed, Added };

struct DiffTok {
    std::string text;
    DiffKind kind = DiffKind::Same;
    bool space_before = false;
};

namespace detail_diff {

struct Tok {
    std::string text;
    bool space_before = false;
};

inline bool IsWordCp(uint32_t cp) {
    if (cp < 0x80) return std::isalnum(static_cast<int>(cp)) != 0;
    if (IsCjk(cp)) return false;
    return !(cp >= 0x2000 && cp <= 0x206F);  // general punctuation is not a word character
}

inline std::vector<Tok> Tokenize(const std::string& s) {
    std::vector<Tok> out;
    bool space = false;
    for (size_t i = 0; i < s.size();) {
        size_t len = 1;
        uint32_t cp = CodepointAt(s, i, &len);
        if (cp == ' ' || cp == '\n' || cp == '\t') {
            space = true;
            i += len;
            continue;
        }
        size_t j = i + len;
        if (IsWordCp(cp)) {
            // Extend over the rest of the word; an apostrophe between letters stays inside it.
            while (j < s.size()) {
                size_t l2 = 1;
                uint32_t c2 = CodepointAt(s, j, &l2);
                if (IsWordCp(c2)) {
                    j += l2;
                } else if ((c2 == '\'' || c2 == 0x2019) && j + l2 < s.size() && IsWordCp(CodepointAt(s, j + l2))) {
                    j += l2;
                } else {
                    break;
                }
            }
        }
        out.push_back({s.substr(i, j - i), space});
        space = false;
        i = j;
    }
    return out;
}

}  // namespace detail_diff

namespace detail_diff {

inline bool IsPunctCp(uint32_t cp) {
    if (cp < 0x80) return !std::isalnum(static_cast<int>(cp)) && cp > 0x20;
    return (cp >= 0x2000 && cp <= 0x206F) || (cp >= 0x3000 && cp <= 0x303F) || (cp >= 0xFF00 && cp <= 0xFF0F) ||
           (cp >= 0xFF1A && cp <= 0xFF20) || cp == 0xA1 || cp == 0xBF || cp == 0xAB || cp == 0xBB;
}

// Lowercase key used to compare words ignoring case (ASCII, Latin-1,
// Latin Extended-A, Cyrillic).
inline std::string Key(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        size_t len = 1;
        uint32_t cp = CodepointAt(s, i, &len);
        i += len;
        if (cp >= 'A' && cp <= 'Z') cp += 32;
        else if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) cp += 0x20;
        else if (cp >= 0x100 && cp <= 0x137 && cp % 2 == 0) cp += 1;
        else if (cp >= 0x410 && cp <= 0x42F) cp += 0x20;
        else if (cp >= 0x400 && cp <= 0x40F) cp += 0x50;
        AppendUtf8(cp, out);
    }
    return out;
}

inline bool IsPunctToken(const std::string& t) {
    for (size_t i = 0; i < t.size();) {
        size_t len = 1;
        if (!IsPunctCp(CodepointAt(t, i, &len))) return false;
        i += len;
    }
    return !t.empty();
}

}  // namespace detail_diff

// Word-level alignment of `target` against `heard` for a read-aloud
// check: case and punctuation are ignored (speech has neither). Removed =
// target words that weren't heard, Added = words heard that weren't in
// the target. `*match_ratio` = matched words / target words (0..1).
// Returns an empty vector if either side has no words or is too long.
inline std::vector<DiffTok> AlignSpeech(const std::string& target, const std::string& heard, double* match_ratio) {
    using detail_diff::Tok;
    auto words = [](const std::string& s) {
        std::vector<Tok> out;
        for (Tok& t : detail_diff::Tokenize(s)) {
            if (!detail_diff::IsPunctToken(t.text)) out.push_back(std::move(t));
        }
        return out;
    };
    std::vector<Tok> a = words(target), b = words(heard);
    if (match_ratio) *match_ratio = 0.0;
    const size_t n = a.size(), m = b.size();
    if (n == 0 || n > 400 || m > 400) return {};
    std::vector<std::string> ka, kb;
    for (auto& t : a) ka.push_back(detail_diff::Key(t.text));
    for (auto& t : b) kb.push_back(detail_diff::Key(t.text));

    std::vector<std::vector<uint16_t>> dp(n + 1, std::vector<uint16_t>(m + 1, 0));
    for (size_t i = n; i-- > 0;) {
        for (size_t j = m; j-- > 0;) {
            dp[i][j] = ka[i] == kb[j] ? static_cast<uint16_t>(dp[i + 1][j + 1] + 1) : std::max(dp[i + 1][j], dp[i][j + 1]);
        }
    }
    if (match_ratio) *match_ratio = static_cast<double>(dp[0][0]) / static_cast<double>(n);

    std::vector<DiffTok> out, removed, added;
    auto flush = [&]() {
        for (auto& t : removed) out.push_back(std::move(t));
        for (auto& t : added) out.push_back(std::move(t));
        removed.clear();
        added.clear();
    };
    size_t i = 0, j = 0;
    while (i < n || j < m) {
        if (i < n && j < m && ka[i] == kb[j]) {
            flush();
            out.push_back({a[i].text, DiffKind::Same, a[i].space_before});
            ++i; ++j;
        } else if (j >= m || (i < n && dp[i + 1][j] >= dp[i][j + 1])) {
            removed.push_back({a[i].text, DiffKind::Removed, a[i].space_before});
            ++i;
        } else {
            added.push_back({b[j].text, DiffKind::Added, b[j].space_before});
            ++j;
        }
    }
    flush();
    return out;
}

// Diffs `before` -> `after`. Returns an empty vector if the texts are
// identical, too long to diff cheaply, or too different for a diff to
// be meaningful (e.g. the learner wrote English and got a translation).
inline std::vector<DiffTok> DiffText(const std::string& before, const std::string& after) {
    using detail_diff::Tok;
    std::vector<Tok> a = detail_diff::Tokenize(before);
    std::vector<Tok> b = detail_diff::Tokenize(after);
    const size_t n = a.size(), m = b.size();
    if (n == 0 || m == 0 || n > 400 || m > 400) return {};

    // dp[i][j] = length of the longest common subsequence of a[i:] and b[j:].
    std::vector<std::vector<uint16_t>> dp(n + 1, std::vector<uint16_t>(m + 1, 0));
    for (size_t i = n; i-- > 0;) {
        for (size_t j = m; j-- > 0;) {
            dp[i][j] = a[i].text == b[j].text ? static_cast<uint16_t>(dp[i + 1][j + 1] + 1)
                                              : std::max(dp[i + 1][j], dp[i][j + 1]);
        }
    }
    const size_t lcs = dp[0][0];
    if (lcs == n && n == m) return {};              // nothing changed
    if (static_cast<double>(lcs) < 0.4 * static_cast<double>(n)) return {};  // not a correction of this text

    std::vector<DiffTok> out;
    std::vector<DiffTok> removed, added;
    auto flush = [&]() {
        for (auto& t : removed) out.push_back(std::move(t));
        for (auto& t : added) out.push_back(std::move(t));
        removed.clear();
        added.clear();
    };
    size_t i = 0, j = 0;
    while (i < n || j < m) {
        if (i < n && j < m && a[i].text == b[j].text) {
            flush();
            out.push_back({b[j].text, DiffKind::Same, b[j].space_before});
            ++i;
            ++j;
        } else if (j >= m || (i < n && dp[i + 1][j] >= dp[i][j + 1])) {
            removed.push_back({a[i].text, DiffKind::Removed, a[i].space_before});
            ++i;
        } else {
            added.push_back({b[j].text, DiffKind::Added, b[j].space_before});
            ++j;
        }
    }
    flush();
    return out;
}

// Pulls the lines under a "**Heading**" out of a coach reply, up to the
// next blank line or heading ("" if the heading isn't there).
inline std::string ExtractSection(const std::string& reply, const std::string& heading) {
    size_t pos = reply.find("**" + heading + "**");
    if (pos == std::string::npos) return "";
    pos = reply.find('\n', pos);
    if (pos == std::string::npos) return "";
    ++pos;
    std::string out;
    while (pos < reply.size()) {
        size_t end = reply.find('\n', pos);
        std::string line = reply.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
        pos = end == std::string::npos ? reply.size() : end + 1;
        if (line.empty() || line.find_first_not_of(" \t\r") == std::string::npos) {
            if (out.empty()) continue;  // blank lines before the text
            break;
        }
        if (line.rfind("**", 0) == 0) break;
        if (!out.empty()) out += '\n';
        out += line;
    }
    return out;
}

inline std::string ExtractCorrected(const std::string& reply) { return ExtractSection(reply, "Corrected"); }

// ---- Layout ------------------------------------------------------------------------

struct DiffItem {
    std::string text;
    DiffKind kind = DiffKind::Same;
    float x = 0.0f;
    float width = 0.0f;
};

struct DiffLayout {
    std::vector<std::vector<DiffItem>> lines;
    float line_height = 0.0f;
    float height = 0.0f;
};

inline DiffLayout LayoutDiff(const UiRenderer& ui, const std::vector<DiffTok>& toks, float width, float size) {
    DiffLayout out;
    out.line_height = std::round(size * 1.6f);
    std::vector<DiffItem> line;
    float x = 0.0f;
    const float space_w = ui.MeasureText(" ", size, Face::Regular);
    for (const DiffTok& t : toks) {
        const float w = ui.MeasureText(t.text, size, Face::Regular);
        const float gap = (t.space_before && x > 0.0f) ? space_w : 0.0f;
        if (x > 0.0f && x + gap + w > width) {
            out.lines.push_back(std::move(line));
            line.clear();
            x = 0.0f;
        }
        const float start = x + ((t.space_before && x > 0.0f) ? space_w : 0.0f);
        line.push_back({t.text, t.kind, start, w});
        x = start + w;
    }
    if (!line.empty()) out.lines.push_back(std::move(line));
    out.height = static_cast<float>(out.lines.size()) * out.line_height;
    return out;
}

}  // namespace coach::text

#endif  // COACH_UI_TEXT_DIFF_H
