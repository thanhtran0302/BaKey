# BaKey brand guideline

BaKey is a fork of Vikey: the rules are Vikey's, with the fork's name and logo.

One small set of rules, used the same way on the website, the Mac app, the iOS app and anything we publish.
Code that implements it: `App/Model/Brand.swift` (Mac + iOS), `site/style.css` (`--blue`, `.brand`).

## Name and tagline
- **BaKey**: capital B and K, one word ("ba" is "three" in Vietnamese: three languages). Never "Bakey", "BAKEY" or "Ba Key".
- Tagline: **BaKey - Français, English, Tiếng Việt**.
- In running text the name is plain text in the surrounding font and color: "BaKey bascule tout seul…".

## Wordmark
- "Ba" in ink, "Key" in brand indigo, same font, **bold (700)**, no letter-spacing, never all caps.
- Use it wherever the name stands alone as a logo: website header, demo labels, app window/screen headers, About.
- Usually next to the icon, gap ≈ 0.3 × the text height.

| | Light | Dark |
|---|---|---|
| "Ba" (ink) | `#111318` | white / label color |
| "Key" (brand indigo) | `#4F46E5` | `#8C87FF` |

## Colors
- **Brand indigo** `#4F46E5` (dark mode `#8C87FF`), hover/pressed `#4338CA`. The only accent color: buttons, links, the wordmark, highlights.
- Ink `#111318`, muted text `#5B6472`, lines `#E6EAF0`, chip/tint background `#EEF0FF` (or brand at 14% on any background).
- Status only: green for "done/added", red `#D14343` for "wrong" (demo: red dotted/wavy underline on the plain keyboard's wrong words).
- **No pink, no second accent, no gradients on text.** A soft indigo glow behind hero art is fine.

## Typography
- The system font everywhere: SF Pro on Apple platforms, `-apple-system, BlinkMacSystemFont, "Helvetica Neue", Inter, sans-serif` on the web. Monospace: SF Mono / Menlo.
- Headlines 800 (web) / bold (apps); body regular. Short lines, no orphans, no split phrases ([[feedback_no_weird_line_breaks]]).

## Icon
- `design/BaKey.svg`: a white keycap on an indigo rounded square (gradient `#6366F1` → `#4338CA`), "Ba" in brand indigo
  on the key and three dots under it (three languages, one key). `design/BaKey-small.svg` for 16-24 px: white "Ba" on
  the indigo square, no keycap. `Windows/App/BaKey.ico` holds both (small up to 24 px), PNGs in `design/`.
- Don't recolor, outline or put it on a busy background.
- Tray (Windows): a small key with "VI" (white on brand indigo) in Vietnamese, "EN" (taskbar ink on a soft tint) in
  English/French, drawn at the taskbar's size (`Windows/App/main.cpp`).

## Voice
- Vietnamese first, English as the second language of every page and app (D31).
- Short, concrete, no hype: say what happens ("gõ "treen" ra "trên""), not adjectives.
