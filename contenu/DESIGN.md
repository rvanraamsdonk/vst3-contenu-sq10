# Contenu design system

Rules for every Contenu product (plugins, tools, the website). Read this before any UI work.
Code kit: `contenu/ui/` (JUCE). Web: `contenu/tokens.css`. Values live only in `contenu/ui/Tokens.h`.

## Principles
1. **Hardware, not software.** Labelled keys with LEDs, a small dark LCD, no menu diving. Settings sit behind one gear.
2. **The lit key decides the screen.** One main surface; a few mode keys change what it shows. Nothing lit = the default perform view.
3. **The work is the screen.** The content (lyrics, script, list) fills the left; controls sit in one right-hand column.
4. **Derived, then corrected.** The tool works things out; the user fixes. Manual input is the fallback. Everything undoes.
5. **Visible but quiet Contenu.** Ring mark + "contenu" at the foot of the column, About on ink, phone footer badge. Nothing louder.
6. **One undo list.** Every user action (typing burst, tap, import, analysis pass, tool, click edit, remote/phone edit) is exactly one step on one shared history. Undo/Redo keys, Ctrl+Z/Y and mode keys (e.g. Backspace while tapping) all walk that same list; nothing wipes it except loading a project. Leaving a mode never splits or drops it. Keep the history in the core, not in a UI widget's own undo.
7. **Built for the room.** Readable from a booth: second-screen window, full screen, phone, contrast in both themes.

## Colour
- Use tokens only; never a raw hex in product code. Add a token in `Tokens.h` if one is missing.
- Light and dark are both first-class. The LCD and ink surfaces stay the same in both.
- `accent` (amber) = live: lit LEDs, the current word, the big key. Never decoration.
- `confirm` (green) = on the beat, confirmed, done. `warning` needs attention. `error` only for errors.
- `ink` is the house navy, for brand surfaces only (About, splash), with `paper` and `ink-muted` on it.
- Each product has one dot colour (`dots`), used in its badge and About mark. LyricsRadar = amber.

## Type
- Inter for UI, Inter Display for the product name and big headings, JetBrains Mono for numbers, positions and the LCD.
- Group labels and key text: bold caps, letter-spaced (`track-*`). Body text is sentence case.
- The product name is always spaced caps after its dot ("● LYRICSRADAR"); the maker is lowercase "contenu".

## Components (`contenu::deck`, `contenu::brand`)
- `Key`: normal (LED + caption, toggles a mode), small (header actions), orange (the one big action per screen; max one).
- `Lamp`: takes the big key's place when the tool is busy listening or working by itself; it breathes while active.
- `Lcd`: big bold position, section (small, top right), beat dots, tempo and meter. Nothing else. One per product window.
- `ScreenWindow`: the second-screen view; double-click/F11 full screen, Esc leaves.
- `drawBadge`, `drawMaker`, `showAbout`: header badge, column foot, About box. Pass the product's `Product`.

## Layout and words
- Header: badge left; Undo/Redo, file actions, A-/A+, light/dark, help, gear right. Control column: LCD, mode group, big key, display group, maker.
- Groups have a caps label with a hairline (MARK TIMING, DISPLAY). Keys say what they do, in one or two words.
- Help is one short text window; About is the compact ink box. No splash on load.

## Web (site, phone pages)
- Include `tokens.css`; use `var(--cn-*)`. Dark follows the system unless `data-theme` is set on `<html>`.
- Fonts: self-host Inter, Inter Display, JetBrains Mono (OFL). Same badge, same dot, same quiet maker line.

## Not decided yet
- Accent per product (family amber vs the product's dot colour): test on the ADR tool's first mockup.
- Non-plugin tools (the Untitled-projects utility) may only use tokens and tone, not the right-column layout.
- Shared wording for modes and markers; the phone page still has its own dark palette (move to tokens later).

## Changing the system
Edit `Tokens.h`, run `cmake --build build --target Contenu_tokens_css`, check snapshots in light and dark, commit both files.
Reference board (mirror, not the source): https://claude.ai/artifact/W9WwDmkDHz4ZLErnmucykM. Refresh its Screens with `Contenu_gallery`.
