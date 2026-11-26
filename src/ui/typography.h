// typography.h - the app's type system: three font faces and a small
// fixed scale of sizes. Sizes are *logical* pixels (CSS-style em
// size); UiRenderer bakes every (face, size) pair below into its glyph
// atlas at startup, multiplied by the display's scale factor, so text
// is rendered 1:1 from the atlas (crisp) instead of being scaled.
//
// Only use the named sizes - asking for an unbaked size still works
// (the nearest baked size is scaled), but it will look softer.

#ifndef COACH_UI_TYPOGRAPHY_H
#define COACH_UI_TYPOGRAPHY_H

#include <string>

namespace coach {

enum class Face {
    Regular,  // Inter Regular  - body text
    Bold,     // Inter SemiBold - headings, labels, emphasis
    Mono,     // JetBrains Mono - numbers, timestamps, shortcuts, code
};

namespace type {
constexpr float kXs = 11.0f;    // captions, section labels, shortcut hints
constexpr float kSm = 12.5f;    // secondary text, buttons, chips
constexpr float kBody = 15.0f;  // chat text
constexpr float kMd = 17.0f;    // panel headings
constexpr float kLg = 22.0f;    // stat values
constexpr float kXl = 28.0f;    // empty-state title

// Line height multiplier for multi-line body text.
constexpr float kLineHeight = 1.5f;
}  // namespace type

// Where to find each face. Paths are resolved relative to the
// executable's directory (see main.cpp); on Linux a missing file is
// searched for in the system font directories before giving up.
struct FontPaths {
    std::string regular = "src/assets/fonts/Inter-Regular.ttf";
    std::string bold = "src/assets/fonts/Inter-SemiBold.ttf";
    std::string mono = "src/assets/fonts/JetBrainsMono-Regular.ttf";
    // CJK fallbacks (used only for characters Inter doesn't have):
    // Japanese kana + shared Han characters, and Simplified Chinese.
    // Glyphs are rasterized on demand, so any character works.
    std::string cjk_jp = "src/assets/fonts/NotoSansJP-Regular.ttf";
    std::string cjk_sc = "src/assets/fonts/NotoSansSC-Regular.ttf";
};

}  // namespace coach

#endif  // COACH_UI_TYPOGRAPHY_H
