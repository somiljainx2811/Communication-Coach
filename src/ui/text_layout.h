// text_layout.h - text measurement/layout helpers shared by the
// composer (plain wrapped text with a caret) and the transcript
// (Markdown-lite rendering of coach replies).
//
// Everything here is pure computation on top of UiRenderer::MeasureText:
// it produces line/run descriptions in logical pixels; actually
// drawing them is left to the caller (which knows the palette).

#ifndef COACH_UI_TEXT_LAYOUT_H
#define COACH_UI_TEXT_LAYOUT_H

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "ui/typography.h"
#include "ui/ui_renderer.h"

namespace coach::text {

// ---- UTF-8 helpers ----------------------------------------------------

inline bool IsContinuationByte(unsigned char c) { return (c & 0xC0) == 0x80; }

// Byte offset just past the codepoint that starts at `pos`.
inline size_t NextBoundary(const std::string& s, size_t pos) {
    if (pos >= s.size()) return s.size();
    ++pos;
    while (pos < s.size() && IsContinuationByte(static_cast<unsigned char>(s[pos]))) ++pos;
    return pos;
}

// Byte offset of the start of the codepoint that ends at `pos`.
inline size_t PrevBoundary(const std::string& s, size_t pos) {
    if (pos == 0) return 0;
    --pos;
    while (pos > 0 && IsContinuationByte(static_cast<unsigned char>(s[pos]))) --pos;
    return pos;
}

inline void AppendUtf8(uint32_t cp, std::string& out) {
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

// Decodes the codepoint starting at byte `pos` (assumed valid UTF-8; a
// malformed byte decodes as U+FFFD) and reports its length in bytes.
inline uint32_t CodepointAt(const std::string& s, size_t pos, size_t* len = nullptr) {
    unsigned char c = static_cast<unsigned char>(s[pos]);
    size_t n = 1;
    uint32_t cp = c;
    if (c >= 0xF0) { n = 4; cp = c & 0x07; }
    else if (c >= 0xE0) { n = 3; cp = c & 0x0F; }
    else if (c >= 0xC0) { n = 2; cp = c & 0x1F; }
    else if (c >= 0x80) { cp = 0xFFFD; }
    if (n > 1) {
        if (pos + n > s.size()) { if (len) *len = 1; return 0xFFFD; }
        for (size_t i = 1; i < n; ++i) cp = (cp << 6) | (static_cast<unsigned char>(s[pos + i]) & 0x3F);
    }
    if (len) *len = n;
    return cp;
}

// Scripts written without spaces between words (Chinese, Japanese): a
// line may break between any two of these characters.
inline bool IsCjk(uint32_t cp) {
    return (cp >= 0x2E80 && cp <= 0x9FFF) || (cp >= 0xA960 && cp <= 0xA97F) || (cp >= 0xF900 && cp <= 0xFAFF) ||
           (cp >= 0xFE30 && cp <= 0xFE4F) || (cp >= 0xFF00 && cp <= 0xFFEF) || (cp >= 0x20000 && cp <= 0x2FA1F);
}

// Punctuation that must not start a line (closing brackets, 。、, etc.).
inline bool IsLineStartForbidden(uint32_t cp) {
    switch (cp) {
        case 0x3001: case 0x3002: case 0xFF0C: case 0xFF0E: case 0xFF01: case 0xFF1F: case 0xFF1A: case 0xFF1B:
        case 0x300D: case 0x300F: case 0xFF09: case 0x3011: case 0x30FC: case 0x2026:
            return true;
        default:
            return false;
    }
}

// Returns `s` shortened with an ellipsis so it fits in `max_width`.
inline std::string Ellipsize(const UiRenderer& ui, const std::string& s, float max_width, float size,
                             Face face = Face::Regular) {
    if (ui.MeasureText(s, size, face) <= max_width) return s;
    const std::string dots = "\xE2\x80\xA6";  // …
    const float dots_w = ui.MeasureText(dots, size, face);
    std::string out;
    size_t pos = 0;
    while (pos < s.size()) {
        size_t next = NextBoundary(s, pos);
        std::string candidate = out + s.substr(pos, next - pos);
        if (ui.MeasureText(candidate, size, face) + dots_w > max_width) break;
        out = candidate;
        pos = next;
    }
    return out + dots;
}

// ---- Plain wrapping (composer) -----------------------------------------

// One visual line of a wrapped buffer: bytes [start, end) of the
// source. Lines tile the buffer: a line's text is followed either by a
// hard '\n' (consumed - the next line starts after it) or directly by
// the next line (soft wrap; the break happens after a space, which
// stays at the end of its line). `end` excludes the '\n'.
struct LineSpan {
    size_t start = 0;
    size_t end = 0;
};

inline std::vector<LineSpan> WrapPlain(const UiRenderer& ui, const std::string& s, float max_width, float size,
                                       Face face = Face::Regular) {
    std::vector<LineSpan> lines;
    const size_t n = s.size();
    size_t line_start = 0;
    float line_w = 0.0f;
    size_t i = 0;

    auto close_line = [&](size_t end, size_t next_start) {
        lines.push_back({line_start, end});
        line_start = next_start;
        line_w = 0.0f;
    };

    while (i < n) {
        if (s[i] == '\n') {
            close_line(i, i + 1);
            ++i;
            continue;
        }
        // One word = a run of non-space characters, plus trailing spaces.
        // In CJK text every character is its own word (no spaces exist
        // to break at), glued to any punctuation that can't start a line.
        size_t j = i;
        if (IsCjk(CodepointAt(s, i))) {
            j = NextBoundary(s, i);
            while (j < n && IsLineStartForbidden(CodepointAt(s, j))) j = NextBoundary(s, j);
        } else {
            while (j < n && s[j] != ' ' && s[j] != '\n') {
                if (IsCjk(CodepointAt(s, j))) break;  // a CJK character ends a Latin word
                j = NextBoundary(s, j);
            }
        }
        size_t k = j;
        while (k < n && s[k] == ' ') ++k;

        float word_w = ui.MeasureText(s.substr(i, j - i), size, face);
        if (line_w + word_w > max_width && line_w > 0.0f) {
            close_line(i, i);
        }
        if (word_w > max_width) {
            // A single word wider than the line: split it by characters.
            size_t p = i;
            while (p < j) {
                size_t q = NextBoundary(s, p);
                float cw = ui.MeasureText(s.substr(p, q - p), size, face);
                if (line_w + cw > max_width && line_w > 0.0f) close_line(p, p);
                line_w += cw;
                p = q;
            }
            line_w += ui.MeasureText(s.substr(j, k - j), size, face);
        } else {
            line_w += ui.MeasureText(s.substr(i, k - i), size, face);
        }
        i = k;
    }
    lines.push_back({line_start, n});
    return lines;
}

// The line containing byte offset `offset`.
inline size_t LineIndexForOffset(const std::vector<LineSpan>& lines, size_t offset) {
    size_t idx = 0;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].start <= offset) idx = i;
        else break;
    }
    return idx;
}

// The byte offset on `line` whose left edge is closest to x.
inline size_t OffsetAtX(const UiRenderer& ui, const std::string& s, const LineSpan& line, float x, float size,
                        Face face = Face::Regular) {
    size_t best = line.start;
    float best_dist = std::fabs(x);
    size_t pos = line.start;
    while (pos < line.end) {
        size_t next = NextBoundary(s, pos);
        float w = ui.MeasureText(s.substr(line.start, next - line.start), size, face);
        float dist = std::fabs(x - w);
        if (dist < best_dist) {
            best_dist = dist;
            best = next;
        }
        pos = next;
    }
    return best;
}

// ---- Markdown-lite layout (coach replies) ---------------------------------

enum class Tone { Normal, Code };

struct Run {
    std::string text;
    Face face = Face::Regular;
    Tone tone = Tone::Normal;
    float x = 0.0f;      // relative to the layout's left edge
    float width = 0.0f;
};

struct RichLine {
    std::vector<Run> runs;
    float y = 0.0f;       // top of the line box, relative to the layout top
    float height = 0.0f;
    float size = type::kBody;
    std::string marker;   // "•" or "1." - drawn left of `indent`
    float indent = 0.0f;
};

struct Box {
    float y = 0.0f;
    float h = 0.0f;
};

struct RichLayout {
    std::vector<RichLine> lines;
    std::vector<Box> code_boxes;  // backgrounds for fenced code blocks
    float height = 0.0f;
    float max_line_width = 0.0f;  // widest line (indent included) - for shrink-wrapping bubbles
};

namespace detail {

struct Token {
    std::string text;
    Face face = Face::Regular;
    Tone tone = Tone::Normal;
    bool space_before = false;
};

// Splits one block's text into word tokens, interpreting **bold**,
// `code` and *italic* (italic markers are stripped; there is no italic
// face). With markdown=false everything is taken literally.
inline std::vector<Token> Tokenize(const std::string& s, bool markdown, bool force_bold) {
    std::vector<Token> tokens;
    std::string word;
    bool bold = false, code = false, italic = false;
    bool pending_space = false;
    Face word_face = Face::Regular;
    Tone word_tone = Tone::Normal;

    auto current_face = [&]() {
        if (code) return Face::Mono;
        return (bold || force_bold) ? Face::Bold : Face::Regular;
    };
    auto flush = [&]() {
        if (word.empty()) return;
        tokens.push_back({word, word_face, word_tone, pending_space});
        word.clear();
        pending_space = false;
    };

    for (size_t i = 0; i < s.size();) {
        char c = s[i];
        if (markdown && !code && c == '*' && i + 1 < s.size() && s[i + 1] == '*') {
            flush();
            bold = !bold;
            i += 2;
            continue;
        }
        if (markdown && c == '`') {
            flush();
            code = !code;
            ++i;
            continue;
        }
        if (markdown && !code && c == '*') {
            bool next_is_space = (i + 1 >= s.size()) || s[i + 1] == ' ';
            if (italic) {
                flush();
                italic = false;
                ++i;
                continue;
            }
            if (!next_is_space && s.find('*', i + 1) != std::string::npos) {
                flush();
                italic = true;
                ++i;
                continue;
            }
        }
        if (c == ' ' || c == '\t') {
            flush();
            pending_space = true;
            ++i;
            continue;
        }
        size_t clen = 1;
        uint32_t cp = CodepointAt(s, i, &clen);
        if (IsCjk(cp)) {
            // Each CJK character is its own token so lines can break
            // between any two (punctuation that can't start a line stays
            // glued to the previous character).
            if (!IsLineStartForbidden(cp)) flush();
            if (word.empty()) {
                word_face = current_face();
                word_tone = code ? Tone::Code : Tone::Normal;
            }
            word.append(s, i, clen);
            i += clen;
            // Keep the token open only for a following closing punctuation mark.
            if (i >= s.size() || !IsLineStartForbidden(CodepointAt(s, i))) flush();
            continue;
        }
        if (word.empty()) {
            word_face = current_face();
            word_tone = code ? Tone::Code : Tone::Normal;
        }
        word.append(s, i, clen);
        i += clen;
    }
    flush();
    return tokens;
}

}  // namespace detail

// Lays out `source` into wrapped lines no wider than `width`.
//  - markdown=true : headings (#), bullets (-, *, +, •), numbered lists
//    (1. / 1)), **bold**, `code`, and ``` fenced blocks.
//  - markdown=false: plain text; newlines kept, no markers interpreted
//    (used for the user's own messages).
inline RichLayout LayoutRich(const UiRenderer& ui, const std::string& source, float width, float size,
                             bool markdown) {
    RichLayout out;
    const float body_lh = std::round(size * type::kLineHeight);
    const float para_gap = std::round(size * 0.55f);
    const float list_gap = std::round(size * 0.2f);

    float cursor_y = 0.0f;
    bool first_block = true;
    bool in_code = false;
    float code_box_top = 0.0f;
    bool prev_was_list = false;
    bool pending_blank = false;

    auto add_gap = [&](bool tight) {
        if (first_block) return;
        cursor_y += tight ? list_gap : para_gap;
    };

    auto emit_block = [&](const std::string& content, float indent, const std::string& marker, bool force_bold,
                          float block_size, bool is_code) {
        const float avail = std::max(40.0f, width - indent);
        const float line_h = std::round(block_size * type::kLineHeight);
        std::vector<detail::Token> tokens;
        if (is_code) {
            // Code lines are laid out as one mono run, hard-wrapped by width.
            detail::Token t;
            t.text = content;
            t.face = Face::Mono;
            t.tone = Tone::Code;
            tokens.push_back(t);
        } else {
            tokens = detail::Tokenize(content, markdown, force_bold);
        }

        RichLine line;
        line.size = block_size;
        line.indent = indent;
        line.marker = marker;
        line.height = line_h;
        float x = 0.0f;
        bool line_has_content = false;

        auto finish_line = [&]() {
            line.y = cursor_y;
            float used = 0.0f;
            if (!line.runs.empty()) used = line.runs.back().x + line.runs.back().width;
            out.max_line_width = std::max(out.max_line_width, indent + used);
            out.lines.push_back(line);
            cursor_y += line_h;
            line = RichLine{};
            line.size = block_size;
            line.indent = indent;
            line.height = line_h;
            x = 0.0f;
            line_has_content = false;
        };
        auto append = [&](const std::string& txt, Face face, Tone tone, bool space_before) {
            float space_w = (space_before && line_has_content) ? ui.MeasureText(" ", block_size, Face::Regular) : 0.0f;
            float w = ui.MeasureText(txt, block_size, face);
            if (!line.runs.empty() && line.runs.back().face == face && line.runs.back().tone == tone) {
                Run& r = line.runs.back();
                if (space_w > 0.0f) r.text += " ";
                r.text += txt;
                r.width += space_w + w;
            } else {
                Run r;
                r.text = txt;
                r.face = face;
                r.tone = tone;
                r.x = x + space_w;
                r.width = w;
                line.runs.push_back(std::move(r));
            }
            x += space_w + w;
            line_has_content = true;
        };

        for (const detail::Token& tok : tokens) {
            float space_w = (tok.space_before && line_has_content) ? ui.MeasureText(" ", block_size, Face::Regular) : 0.0f;
            float w = ui.MeasureText(tok.text, block_size, tok.face);
            if (line_has_content && x + space_w + w > avail) finish_line();
            if (w > avail) {
                // Too wide for any line: split by characters.
                size_t p = 0;
                bool first_piece = true;
                while (p < tok.text.size()) {
                    size_t q = p;
                    std::string piece;
                    while (q < tok.text.size()) {
                        size_t nq = NextBoundary(tok.text, q);
                        std::string cand = piece + tok.text.substr(q, nq - q);
                        if (ui.MeasureText(cand, block_size, tok.face) > avail - x && !piece.empty()) break;
                        piece = cand;
                        q = nq;
                    }
                    append(piece, tok.face, tok.tone, first_piece && tok.space_before);
                    first_piece = false;
                    p = q;
                    if (p < tok.text.size()) finish_line();
                }
                continue;
            }
            append(tok.text, tok.face, tok.tone, tok.space_before);
        }
        // Always emit at least one line per block (empty code lines keep their height).
        finish_line();
    };

    // Split into source lines.
    std::vector<std::string> src_lines;
    {
        size_t start = 0;
        while (true) {
            size_t nl = source.find('\n', start);
            std::string l = source.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
            if (!l.empty() && l.back() == '\r') l.pop_back();
            src_lines.push_back(std::move(l));
            if (nl == std::string::npos) break;
            start = nl + 1;
        }
    }

    for (const std::string& raw : src_lines) {
        // Trim trailing whitespace.
        std::string line = raw;
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.pop_back();

        if (markdown && line.rfind("```", 0) == 0) {
            if (!in_code) {
                in_code = true;
                add_gap(false);
                first_block = false;
                cursor_y += 6.0f;
                code_box_top = cursor_y - 6.0f;
            } else {
                in_code = false;
                cursor_y += 6.0f;
                out.code_boxes.push_back({code_box_top, cursor_y - code_box_top});
                prev_was_list = false;
            }
            pending_blank = false;
            continue;
        }
        if (in_code) {
            emit_block(line, 10.0f, "", false, type::kSm, true);
            continue;
        }

        if (line.empty()) {
            pending_blank = true;
            continue;
        }

        // Determine the block type.
        size_t lead = 0;
        while (lead < line.size() && line[lead] == ' ') ++lead;
        std::string body = line.substr(lead);
        float indent = 0.0f;
        std::string marker;
        bool heading = false;
        bool is_list = false;

        if (markdown) {
            size_t hashes = 0;
            while (hashes < body.size() && body[hashes] == '#') ++hashes;
            if (hashes >= 1 && hashes <= 4 && hashes < body.size() && body[hashes] == ' ') {
                heading = true;
                body = body.substr(hashes + 1);
            } else if (body.size() >= 2 && (body[0] == '-' || body[0] == '*' || body[0] == '+') && body[1] == ' ') {
                is_list = true;
                marker = "\xE2\x80\xA2";  // •
                body = body.substr(2);
            } else if (body.size() >= 4 && body.compare(0, 3, "\xE2\x80\xA2 ") == 0) {
                is_list = true;
                marker = "\xE2\x80\xA2";
                body = body.substr(4);
            } else {
                size_t d = 0;
                while (d < body.size() && std::isdigit(static_cast<unsigned char>(body[d]))) ++d;
                if (d >= 1 && d <= 3 && d + 1 < body.size() && (body[d] == '.' || body[d] == ')') && body[d + 1] == ' ') {
                    is_list = true;
                    marker = body.substr(0, d) + ".";
                    body = body.substr(d + 2);
                }
            }
            if (is_list) indent = 20.0f + static_cast<float>(lead / 2) * 16.0f;
        }

        bool tight = is_list && prev_was_list && !pending_blank;
        if (!first_block) add_gap(tight);
        if (heading && !first_block) cursor_y += 3.0f;
        first_block = false;
        pending_blank = false;

        float block_size = heading ? type::kMd : size;
        emit_block(body, indent, marker, heading, block_size, false);
        prev_was_list = is_list;
    }
    if (in_code) {
        // Unterminated fence (e.g. a reply still streaming): close the box.
        cursor_y += 6.0f;
        out.code_boxes.push_back({code_box_top, cursor_y - code_box_top});
    }

    if (out.lines.empty()) {
        out.height = body_lh;
    } else {
        out.height = cursor_y;
    }
    return out;
}

}  // namespace coach::text

#endif  // COACH_UI_TEXT_LAYOUT_H
