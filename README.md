# Communication Coach

A private language coach for **English, German, French, Spanish, Italian, Portuguese, Russian,
Japanese and Chinese**. A local LLM (via [Ollama](https://ollama.com)) teaches you from zero,
chats and corrects you, plays several people in a role-play, quizzes you and answers questions;
natural local voices let you *listen* to everything. Your text stays on your machine: the only
network traffic is to servers on `127.0.0.1` (Ollama and the voice server).

Native C++ app: GLFW window, wgpu-native (Vulkan) renderer, SQLite storage.

## What you can do

**Sessions.** Everything you do lives in a *session* - a course, a conversation, a scene. Each
session has its own language, level, settings and progress, is saved after every message, and
reopens exactly where you left it (the model's memory is rebuilt from the saved messages). Keep as
many as you like: a Japanese course at Starter next to a Spanish chat at B2. The **Sessions** panel
lists them with their progress; **Export** (top right of every session) saves one as **JSON** (the
complete structured record) or **Markdown** (a readable transcript).

**Five kinds of session**, chosen when you create one:

| Kind | What it is |
| --- | --- |
| **Learn** | A guided course, from zero. Each unit: phrases you can say right away (with Listen), a sound/tone tip, one grammar point, a mini dialogue, "your turn". Then *Practice with a quiz*, *Next unit*, or ask questions. The Starter level begins with a hand-written phrasebook that needs no model at all. |
| **Chat** | A conversation at your level. Every message you write is checked: a correction card shows exactly what changed and why. Wrote in English? It shows how to say it. You always get suggested replies, so you are never stuck. |
| **Role-play** | Pick a situation (cafe, airport, interview, party...), choose how many other people are in it, edit their names and roles (or have the AI invent the cast). The AI plays *all* of them, each with their own personality, formality and **voice**; they answer you and each other. *End scene* gives a review. |
| **Quiz** | Five questions at a time on a topic you choose. Multiple choice is marked instantly (no model round-trip) with the reason; typed answers are checked against accepted answers. |
| **Ask** | Grammar, vocabulary, differences, culture: a short answer, examples you can listen to, a "watch out", and follow-up questions to click. |

**Levels that actually differ.** Every language has a **Starter** level for people who know nothing
(sounds, writing system, survival phrases), then A1-C2 (Japanese: N5-N1, Chinese: HSK 1-6). For
each level of each language the tutor is told the approximate vocabulary size, the grammar met so
far and the grammar this level introduces, the sentence length allowed, what to avoid, how much
English to use, and a sample sentence at that level. Suggested replies fade out as you advance;
meanings become tap-to-reveal from B2. See `src/coach/levels.h`.

**Dialects and tone.** Where it matters you choose a variety (American/British English,
Spain/Latin American Spanish, Brazilian/European Portuguese, France/Canadian French,
German/Austrian/Swiss German); it changes the vocabulary the tutor uses and the voice you hear.
Tone (Gentle / Balanced / Direct) changes how many mistakes it reports and how it phrases them.

**Docking.** Every view is a tab in a pane. Drag a tab onto the *edge* of another pane to split the
window (left/right/top/bottom), onto a tab strip to merge, or use the split buttons at the right of
each strip. Drag the thin lines between panes to resize. Sessions list and Settings are panes too.
The layout is saved and restored.

## Listening (voices)

Neural voices come from a small local server, `tools/coach_tts.py`, which the app starts and
stops itself:

| Engine | Languages | Notes |
| --- | --- | --- |
| **Kokoro** (local, neural) | English (US/UK), Spanish, French, Italian, Portuguese (Brazil), Japanese, Mandarin | many distinct voices, used for role-play casts |
| **Piper** (local, neural) | German, Russian | |
| **Edge** (online, optional) | everything, with regional variants | sends the text you listen to to Microsoft; off unless you turn it on in Settings |
| **espeak-ng** (local, robotic) | fallback | for Japanese and Chinese it speaks the *reading* (hiragana / pinyin): espeak-ng cannot read kanji or hanzi and otherwise says "Chinese letter" for each character |

Run `scripts/setup-voices.sh` once (about 1 GB; add `--online` for edge-tts) and restart the app.
Settings -> Listening lists the voices per language with Preview. Every phrase has **Listen** and
**Slow**. The first Japanese or Chinese phrase after launch takes a while because the models
load once, in the background.

## Models

Default model per language: `COACH_MODEL` if set, your choice in Settings, for Japanese/Chinese an
installed **Qwen** model, then `llama3.2:3b`, then whatever is installed. `OLLAMA_HOST`
(`192.168.1.20:11434`) points the app at another machine.

```bash
ollama serve
ollama pull llama3.2:3b
ollama pull qwen2.5:7b      # recommended for Japanese / Chinese / Russian
```

Replies are requested as JSON constrained by a schema (Ollama's structured outputs), which is what
makes small models dependable here; the app draws the result natively as it streams. Needs a
reasonably recent Ollama (older ones fall back to plain JSON mode automatically). Small models
still make language mistakes - treat the coach as a study aid and double-check anything important.

## Fonts

All files go in `<PROJECT_DEPS_DIR>/fonts/`; CMake copies them next to the binary.

| File | Used for |
| --- | --- |
| `Inter-Regular.ttf`, `Inter-SemiBold.ttf` | Latin, Cyrillic, Greek text |
| `JetBrainsMono-Regular.ttf` | numbers, timestamps, shortcuts, model names |
| `NotoSansJP-Regular.otf` (or `.ttf`) | Japanese kana and kanji |
| `NotoSansSC-Regular.otf` (or `.ttf`) | Simplified Chinese hanzi |

Use **static** fonts. A variable font (e.g. Google Fonts' `NotoSansJP[wght].ttf`) renders as
its thinnest weight here because the renderer can't pick a weight. Check a file with
`fc-scan --format '%{variable}\n' file.ttf` (`True` = variable = don't use it).

```bash
cd <PROJECT_DEPS_DIR>/fonts
curl -L -o /tmp/Inter-4.0.zip https://github.com/rsms/inter/releases/download/v4.0/Inter-4.0.zip
unzip -j /tmp/Inter-4.0.zip "extras/ttf/Inter-Regular.ttf" "extras/ttf/Inter-SemiBold.ttf" -d .
curl -L -o NotoSansJP-Regular.otf https://github.com/notofonts/noto-cjk/raw/main/Sans/SubsetOTF/JP/NotoSansJP-Regular.otf
curl -L -o NotoSansSC-Regular.otf https://github.com/notofonts/noto-cjk/raw/main/Sans/SubsetOTF/SC/NotoSansSC-Regular.otf
```

`scripts/fedora-setup.sh` downloads any that are missing. The CJK files are the "subset"
builds (common characters, 4.5 MB / 8 MB). Characters are rasterized on demand, so only
those you actually see use GPU memory. Han characters shared by Japanese and Chinese use the
Japanese or Chinese font depending on the active language. Without CJK fonts the app still
runs; those characters show as `?`.

## Typing Japanese / Chinese

Pasting (Ctrl+V) always works. Typing with an input method (IME) depends on GLFW: it
works through X11/XIM (ibus, fcitx) but GLFW has no Wayland text-input support, so on a
Wayland session you may not be able to compose characters directly. If so, build with
`-DCOACH_WAYLAND=OFF` (runs through XWayland) or paste text composed elsewhere.

## Typing Japanese / Chinese

Pasting (Ctrl+V) always works, and the suggested replies have a **Say it** button, so you can answer
without typing characters at all. Typing with an input method (IME) depends on GLFW: it works through
X11/XIM (ibus, fcitx) but GLFW has no Wayland text-input support, so on a Wayland session you may
not be able to compose characters directly. If so, build with `-DCOACH_WAYLAND=OFF` (runs through
XWayland) or paste text composed elsewhere.

## Build (Fedora)

```bash
scripts/fedora-setup.sh          # packages, wgpu-native, json, stb, fonts, miniaudio, then builds
scripts/setup-voices.sh          # natural voices (optional, once)
./build/coach
```

`miniaudio.h` goes in `<PROJECT_DEPS_DIR>/miniaudio/` (the setup script downloads it); without it the
app builds with no audio playback.

## Shortcuts

| Key | Action |
| --- | --- |
| Enter / Shift+Enter | Send / new line |
| Up (empty box) | Recall your last message |
| Ctrl+A / C / X / V | Select all / copy / cut / paste |
| Ctrl+Left/Right, Ctrl+Backspace/Delete | Word-wise move / delete |
| Esc | Stop the reply, or close a menu / dialog - never quits |
| Ctrl+N | New session |
| Ctrl+W | Close the current tab |
| Ctrl+E / Ctrl+Shift+E | Export the current session as JSON / Markdown |
| Ctrl+D | Toggle light/dark |
| Ctrl+Q | Quit |

Environment variables (optional): `COACH_MODEL`, `OLLAMA_HOST`, `COACH_DATA_DIR`, `COACH_EXPORT_DIR`,
`COACH_TTS_URL` (use an already running voice server), `COACH_TTS_SCRIPT`.

## Your data

`~/.local/share/communication-coach/coach.db` (SQLite): sessions, messages, settings and your window
layout. Voice models live in `voices/` beside it. Exports go to `~/Documents/Communication Coach/`
(or `COACH_EXPORT_DIR`; if there is no Documents folder, `exports/` next to the database).

**Upgrading from the previous version:** the database is upgraded in place. Each old conversation
becomes a Chat session (its messages still display); empty ones are dropped; the old vocabulary and
speech tables are left untouched but no longer used. **Removed on purpose:** the vocabulary
Recent/Top/Speech lists, the Pronounce and Present modes and the voice analyser, whisper
speech-to-text and the microphone code, and the old Correct / Converse / Explain / Quiz tabs
(Chat now corrects everything you write; Ask replaces Explain). Dictation went with the
recogniser, since it needed the same model.

## Not included (yet)

Pronunciation feedback (it needs an acoustic model that was not good enough locally), spaced-repetition
review, importing an exported session, IME composition preview, undo in the composer, right-to-left
text, HTTPS to Ollama.

## Tests

`tests/` holds unit tests for the partial-JSON parser, the dock layout logic and the database
migration, plus `mock_ollama.py`, a stand-in server that speaks Ollama's protocol with canned
structured replies (used to drive the UI without a model).

```bash
cmake -S . -B build -DCOACH_BUILD_TESTS=ON && cmake --build build && ctest --test-dir build
```

## Code map

| Path | What |
| --- | --- |
| `src/main.cpp` | window, GPU, input plumbing |
| `src/coach/app.*` | the application: sessions, dock, dialogs, settings |
| `src/coach/panes_*.cpp` | drawing: dock and tabs, session panes, lists/settings/dialogs |
| `src/coach/session.*` | one session: transcript, turns, quiz grading, course and role-play state |
| `src/coach/blocks.h` | structured reply -> native cards (phrases, corrections, quiz...) |
| `src/coach/prompts.h`, `schemas.h` | what the model is told, and the JSON shape of each reply |
| `src/coach/levels.h`, `content.h`, `languages.h` | per-level profiles, phrasebook, course units, scenarios |
| `src/coach/dock.h` | split/tab layout model |
| `src/coach/export.*` | JSON and Markdown export |
| `src/llm/` | Ollama client, partial-JSON parser, HTTP |
| `src/speech/voice.*` | Listen: starts the voice server, plays audio, espeak fallback |
| `src/data/database.*` | SQLite, migration |
| `tools/coach_tts.py` | the voice server |
