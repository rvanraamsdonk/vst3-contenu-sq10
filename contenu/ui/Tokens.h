#pragma once

#include <cstdint>
#include <string>

/** Contenu design tokens: the one list of colours and type every Contenu product uses.
    Plain C++ (no JUCE), so the CSS for websites (contenu/tokens.css) is generated from the same list.
    Change a value here, then regenerate the CSS: cmake --build build --target Contenu_tokens_css.
    A unit test fails while the two differ. */
namespace contenu::tokens
{
// X (cppName, css-name, light, dark, role). Themed: different in light and dark.
#define CONTENU_THEMED_TOKENS(X) \
    X (background, "background", 0xffecebe7, 0xff232427, "panel behind everything") \
    X (panel,      "panel",      0xfff2f1ed, 0xff2d2f33, "key faces, small panels") \
    X (editorBg,   "sheet",      0xfffbfbf9, 0xff18191b, "the main work surface (editor, prompter, cue list)") \
    X (text,       "text",       0xff1d1e20, 0xffecedee, "body text") \
    X (muted,      "muted",      0xff66686b, 0xff9da0a4, "labels, captions, secondary text") \
    X (faint,      "faint",      0xffb3b4b6, 0xff55585c, "placeholders, disabled") \
    X (rule,       "rule",       0xffcfcdc8, 0xff3a3c40, "hairlines and group rules") \
    X (accent,     "accent",     0xffe8740f, 0xfff2913a, "live: LEDs, sung words, the big key") \
    X (downbeat,   "confirm",    0xff2e8b57, 0xff8fd19e, "on the beat, confirmed, done") \
    X (selection,  "selection",  0xffffe1c2, 0xff4a3a2a, "text selection") \
    X (highlight,  "highlight",  0xfffff1e2, 0xff2e2620, "the current line or item") \
    X (warning,    "warning",    0xffc77700, 0xffe8b04a, "needs attention") \
    X (error,      "error",      0xffd0453a, 0xffe86a5a, "errors only") \
    X (keyTop,     "key-top",    0xffffffff, 0xff3b3e42, "hardware key gradient, top") \
    X (keyBottom,  "key-bottom", 0xfff2f1ed, 0xff2d2f33, "hardware key gradient, bottom") \
    X (keyBorder,  "key-border", 0xffd3d1cc, 0xff111214, "hardware key outline") \
    X (keyShadow,  "key-shadow", 0xffcccac4, 0xff0c0d0e, "hardware key ledge") \
    X (keyText,    "key-text",   0xff3a3b3e, 0xffd5d7da, "key face text") \
    X (ledOff,     "led-off",    0xffbdbdbf, 0xff4a4c50, "an unlit LED")

// X (cppName, css-name, value, role). Fixed: the same in both themes.
#define CONTENU_FIXED_TOKENS(X) \
    X (ink,          "ink",           0xff1c2452, "Contenu house navy: About, splash, brand surfaces") \
    X (inkMuted,     "ink-muted",     0xffa9b0d0, "secondary text on ink") \
    X (paper,        "paper",         0xfffbfbf9, "light text and marks on ink") \
    X (lcdBg,        "lcd",           0xff222325, "the LCD readout (dark in both themes)") \
    X (lcdText,      "lcd-text",      0xfff59a45, "LCD text") \
    X (lcdBright,    "lcd-bright",    0xffffb466, "LCD big numbers") \
    X (lcdDim,       "lcd-dim",       0xffa88f74, "LCD labels") \
    X (lcdOff,       "lcd-off",       0xff4a4036, "LCD unlit dots") \
    X (lcdLine,      "lcd-line",      0xffe8c9a5, "LCD status line") \
    X (bigKeyTop,    "big-key-top",   0xfff68a2c, "the big action key, gradient top") \
    X (bigKeyBottom, "big-key-bottom",0xffec760f, "the big action key, gradient bottom") \
    X (bigKeyBorder, "big-key-border",0xffcf650a, "the big action key, outline") \
    X (bigKeyLedge,  "big-key-ledge", 0xffc45f09, "the big action key, ledge") \
    X (bigKeyDown,   "big-key-down",  0xffe86f0c, "the big action key, pressed")

/** Product dots: the coloured dot in each product's badge and About mark. One per product. */
// One registry of product dots, the same in every Contenu repo: each product's colour must differ from all others.
#define CONTENU_PRODUCT_DOTS(X) \
    X (lyricsRadar, "lyricsradar", 0xffe8740f, "LyricsRadar (amber)") \
    X (protean,     "protean",     0xff1fb5a8, "Protean (teal)") \
    X (scoundrel,   "scoundrel",   0xffd8434f, "Scoundrel (crimson)") \
    X (origin,      "origin",      0xff3f7fd6, "Origin (azure)") \
    X (orchestra,   "orchestra",   0xffe6c229, "Siel Orchestra (gold)") \
    X (kestrel,     "kestrel",     0xff8a5cd6, "Kestrel (violet)") \
    X (ds8,         "ds8",         0xff7d6be0, "DS8 (violet)") \
    X (stixMaster,  "stixmaster",  0xff9bd13a, "StixMaster (lime)") \
    X (sc55,        "sc55",        0xffff6f59, "SC-55 (coral)") \
    X (ms50,        "ms50",        0xffe9dcb4, "MS-50 (ivory)") \
    X (sq10,        "sq10",        0xff4fc3e8, "SQ-10 (sky)")

struct Colour   { const char* name; std::uint32_t argb; const char* role; };
struct Themed   { const char* name; std::uint32_t light, dark; const char* role; };

#define CONTENU_THEMED_ROW(id, css, l, d, role) Themed { css, l, d, role },
#define CONTENU_FIXED_ROW(id, css, v, role) Colour { css, v, role },
inline constexpr Themed themed[] = { CONTENU_THEMED_TOKENS (CONTENU_THEMED_ROW) };
inline constexpr Colour fixed[]  = { CONTENU_FIXED_TOKENS (CONTENU_FIXED_ROW) };
inline constexpr Colour dots[]   = { CONTENU_PRODUCT_DOTS (CONTENU_FIXED_ROW) };
#undef CONTENU_THEMED_ROW
#undef CONTENU_FIXED_ROW

/** Type: three families, all SIL Open Font License, bundled in every product (third_party/fonts). */
struct Font { const char* name; const char* family; const char* role; };
inline constexpr Font fonts[] = {
    { "sans",    "Inter",          "all UI text (Regular, SemiBold for bold)" },
    { "display", "Inter Display",  "badges, the product name, big headings (SemiBold)" },
    { "mono",    "JetBrains Mono", "numbers, positions, the LCD (Medium)" },
};

/** Sizes and spacing (px at 100% scale). Letter spacing is in em, like JUCE's kerning factor. */
struct Size { const char* name; float value; const char* unit; const char* role; };
inline constexpr Size sizes[] = {
    { "radius-key",       7.0f,  "px", "hardware key corners" },
    { "radius-big-key",   10.0f, "px", "big action key and lamp corners" },
    { "radius-lcd",       8.0f,  "px", "LCD corners" },
    { "key-height",       40.0f, "px", "a normal key face" },
    { "key-small-height", 30.0f, "px", "header keys" },
    { "led",              6.0f,  "px", "LED diameter under a key" },
    { "text-label",       10.0f, "px", "group labels (MARK TIMING), bold caps" },
    { "text-caption",     9.5f,  "px", "key captions, bold" },
    { "text-key",         11.0f, "px", "key face text, bold" },
    { "text-big-key",     15.0f, "px", "big key text, bold" },
    { "text-badge",       12.5f, "px", "product name in the header" },
    { "track-badge",      0.32f, "em", "product name letter spacing" },
    { "track-label",      0.18f, "em", "group label letter spacing" },
    { "track-key",        0.08f, "em", "key face letter spacing" },
};

inline std::string hex (std::uint32_t argb) // #rrggbb
{
    static constexpr char digits[] = "0123456789abcdef";
    std::string s = "#";
    for (int shift = 20; shift >= 0; shift -= 4)
        s += digits[(argb >> shift) & 0xf];
    return s;
}

/** The web version of the tokens: CSS custom properties, light by default, dark under [data-theme="dark"]
    or the system dark mode (unless [data-theme="light"]). */
inline std::string css()
{
    std::string out = "/* Contenu design tokens. Generated from contenu/ui/Tokens.h: do not edit by hand. */\n\n:root {\n";

    for (const auto& t : themed) out += std::string ("  --cn-") + t.name + ": " + hex (t.light) + "; /* " + t.role + " */\n";
    for (const auto& t : fixed)  out += std::string ("  --cn-") + t.name + ": " + hex (t.argb) + "; /* " + t.role + " */\n";
    for (const auto& t : dots)   out += std::string ("  --cn-dot-") + t.name + ": " + hex (t.argb) + "; /* " + t.role + " */\n";

    for (const auto& f : fonts)
        out += std::string ("  --cn-font-") + f.name + ": \"" + f.family + "\", "
             + (std::string (f.name) == "mono" ? "ui-monospace, monospace" : "system-ui, sans-serif") + "; /* " + f.role + " */\n";

    for (const auto& s : sizes)
    {
        auto v = std::to_string (s.value);
        while (v.back() == '0') v.pop_back();
        if (v.back() == '.') v.pop_back();
        out += std::string ("  --cn-") + s.name + ": " + v + s.unit + "; /* " + s.role + " */\n";
    }

    auto dark = [] (const std::string& indent)
    {
        std::string block;
        for (const auto& t : themed) block += indent + "--cn-" + t.name + ": " + hex (t.dark) + ";\n";
        return block;
    };

    out += "  color-scheme: light;\n}\n\n";
    out += "@media (prefers-color-scheme: dark) {\n  :root:not([data-theme=\"light\"]) {\n" + dark ("    ") + "    color-scheme: dark;\n  }\n}\n\n";
    out += ":root[data-theme=\"dark\"] {\n" + dark ("  ") + "  color-scheme: dark;\n}\n";
    return out;
}
} // namespace contenu::tokens
