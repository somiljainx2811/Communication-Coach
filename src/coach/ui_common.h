// ui_common.h - small drawing helpers shared by every pane.

#ifndef COACH_COACH_UI_COMMON_H
#define COACH_COACH_UI_COMMON_H

#include <algorithm>
#include <cmath>
#include <ctime>
#include <functional>
#include <string>
#include <vector>

#include "ui/geom.h"
#include "ui/text_diff.h"
#include "ui/text_input.h"
#include "ui/text_layout.h"
#include "ui/theme.h"
#include "ui/typography.h"
#include "ui/ui_renderer.h"
#include "ui/widgets.h"

namespace coach::coach {

// Everything a pane needs to draw one frame.
struct Frame {
    ::coach::UiRenderer* ui = nullptr;
    widgets::HoverAnimator* hover = nullptr;
    const theme::Palette* pal = nullptr;
    float dt = 0.016f;
    double wheel = 0.0;
    ::coach::UiInput in;  // real input; panes pass Masked() copies down
};

// Input that reacts to nothing: used under popups and outside a pane's rectangle.
inline ::coach::UiInput Blocked(const ::coach::UiInput& in) {
    ::coach::UiInput b = in;
    b.mouse_x = b.mouse_y = -10000.0f;
    b.clicked = b.pressed = b.mouse_down = false;
    return b;
}
inline ::coach::UiInput Masked(const ::coach::UiInput& in, bool allow) { return allow ? in : Blocked(in); }
inline bool Over(const ::coach::UiInput& in, float x, float y, float w, float h) {
    return widgets::PointInRect(in.mouse_x, in.mouse_y, x, y, w, h);
}

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool Contains(float px, float py) const { return widgets::PointInRect(px, py, x, y, w, h); }
};

inline ::coach::UiColor Alpha(::coach::UiColor c, float a) { return {c.r, c.g, c.b, a}; }

// Distinct, theme-independent colours for the people in a role-play.
inline ::coach::UiColor PersonaColor(int i) {
    static const ::coach::UiColor k[6] = {{0.38f, 0.58f, 0.96f, 1}, {0.96f, 0.62f, 0.30f, 1}, {0.36f, 0.78f, 0.60f, 1},
                                          {0.86f, 0.48f, 0.76f, 1}, {0.90f, 0.78f, 0.32f, 1}, {0.60f, 0.62f, 0.96f, 1}};
    return k[(i < 0 ? 0 : i) % 6];
}

// Wrapped plain text; returns its height. Pass draw=false to only measure.
inline float DrawWrapped(::coach::UiRenderer& ui, float x, float y, float w, const std::string& s, ::coach::UiColor color,
                         float size, Face face = Face::Regular, bool draw = true, float lh_mul = 1.45f) {
    if (s.empty()) return 0.0f;
    const float lh = std::round(size * lh_mul);
    auto lines = text::WrapPlain(ui, s, std::max(20.0f, w), size, face);
    if (draw) {
        for (size_t i = 0; i < lines.size(); ++i) {
            std::string line = s.substr(lines[i].start, lines[i].end - lines[i].start);
            while (!line.empty() && (line.back() == ' ' || line.back() == '\n')) line.pop_back();
            ui.DrawText(x, y + static_cast<float>(i) * lh + (lh - size) * 0.5f, line, color, size, face);
        }
    }
    return static_cast<float>(lines.size()) * lh;
}

inline void DrawRich(::coach::UiRenderer& ui, const theme::Palette& pal, const text::RichLayout& layout, float x, float y,
                     float box_width, ::coach::UiColor base) {
    for (const text::Box& box : layout.code_boxes) ui.DrawRoundedRect(x, y + box.y, box_width, box.h, 8.0f, pal.surface_alt);
    for (const text::RichLine& line : layout.lines) {
        float text_y = y + line.y + (line.height - line.size) * 0.5f;
        if (!line.marker.empty()) {
            float mw = ui.MeasureText(line.marker, line.size, Face::Regular);
            ui.DrawText(x + line.indent - mw - 7.0f, text_y, line.marker, pal.text_muted, line.size, Face::Regular);
        }
        for (const text::Run& run : line.runs)
            ui.DrawText(x + line.indent + run.x, text_y, run.text, run.tone == text::Tone::Code ? pal.accent_text : base, line.size, run.face);
    }
}

// A clickable pill / chip. Returns true on click.
inline bool DrawChip(const Frame& f, int id, float x, float y, float h, const std::string& label, bool selected,
                     const ::coach::UiInput& in, float* out_w = nullptr, float size = type::kSm, bool muted = false) {
    const theme::Palette& pal = *f.pal;
    float w = f.ui->MeasureText(label, size, Face::Bold) + 22.0f;
    if (out_w) *out_w = w;
    bool hovered = Over(in, x, y, w, h);
    float t = f.hover->Track(id, hovered, f.dt);
    ::coach::UiColor fill = selected ? pal.accent : ::coach::LerpColor(pal.surface_alt, pal.surface_hover, t);
    f.ui->DrawRoundedRect(x, y, w, h, h * 0.5f, fill);
    if (!selected) f.ui->DrawRoundedRectOutline(x, y, w, h, h * 0.5f, 1.0f, pal.border_soft);
    f.ui->DrawText(x + 11.0f, y + (h - size) * 0.5f, label, selected ? pal.on_accent : (muted ? pal.text_muted : pal.text_primary), size,
                   Face::Bold);
    return hovered && in.clicked;
}

// Small square icon button with a text glyph ("▶", "×" ...).
inline bool DrawIconButton(const Frame& f, int id, float x, float y, float s, const std::string& glyph, const ::coach::UiInput& in,
                           bool active = false, float size = type::kSm) {
    const theme::Palette& pal = *f.pal;
    bool hovered = Over(in, x, y, s, s);
    float t = f.hover->Track(id, hovered, f.dt);
    ::coach::UiColor fill = active ? pal.accent_soft : ::coach::LerpColor(Alpha(pal.surface_alt, 0.0f), pal.surface_hover, t);
    f.ui->DrawRoundedRect(x, y, s, s, 7.0f, fill);
    float tw = f.ui->MeasureText(glyph, size, Face::Bold);
    f.ui->DrawText(x + (s - tw) * 0.5f, y + (s - size) * 0.5f, glyph, active ? pal.accent_text : ::coach::LerpColor(pal.text_muted, pal.text_primary, t), size, Face::Bold);
    return hovered && in.clicked;
}

inline widgets::ButtonSpec Btn(int id, float x, float y, float w, float h, const std::string& label,
                               widgets::ButtonStyle style = widgets::ButtonStyle::Secondary) {
    widgets::ButtonSpec b;
    b.id = id; b.x = x; b.y = y; b.w = w; b.h = h; b.label = label; b.style = style;
    return b;
}

inline std::string Truncate(const ::coach::UiRenderer& ui, const std::string& s, float w, float size, Face face = Face::Regular) {
    return text::Ellipsize(ui, s, w, size, face);
}

inline std::string FormatTime(int64_t t) {
    char buf[32];
    std::time_t tt = static_cast<std::time_t>(t);
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &tt);
#else
    localtime_r(&tt, &tmv);
#endif
    std::strftime(buf, sizeof(buf), "%d %b %H:%M", &tmv);
    return buf;
}

inline std::string RelativeTime(int64_t t, int64_t now) {
    int64_t d = now - t;
    if (d < 60) return "just now";
    if (d < 3600) return std::to_string(d / 60) + " min ago";
    if (d < 86400) return std::to_string(d / 3600) + " h ago";
    if (d < 86400 * 7) return std::to_string(d / 86400) + " d ago";
    return FormatTime(t).substr(0, 6);
}

}  // namespace coach::coach

#endif  // COACH_COACH_UI_COMMON_H
