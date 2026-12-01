<div align="center">

<img src="assets/banner.svg" alt="Communication Coach: your private, offline language coach" width="100%">

<br>

<img src="https://img.shields.io/badge/C%2B%2B-17-5468F0?style=for-the-badge&logo=cplusplus&logoColor=white&labelColor=1A1C23" alt="C++17">
<img src="https://img.shields.io/badge/WebGPU-wgpu--native-5468F0?style=for-the-badge&logo=webgpu&logoColor=white&labelColor=1A1C23" alt="WebGPU via wgpu-native">
<img src="https://img.shields.io/badge/Storage-SQLite-9B6BFF?style=for-the-badge&logo=sqlite&logoColor=white&labelColor=1A1C23" alt="SQLite">
<img src="https://img.shields.io/badge/LLM-Ollama-3ED68C?style=for-the-badge&logo=ollama&logoColor=white&labelColor=1A1C23" alt="Ollama">
<img src="https://img.shields.io/badge/Tested_on-Fedora_Linux-F5A525?style=for-the-badge&logo=fedora&logoColor=white&labelColor=1A1C23" alt="Fedora Linux">
<img src="https://img.shields.io/badge/Privacy-100%25_on--device-3ED68C?style=for-the-badge&labelColor=1A1C23" alt="100% on-device">
<img src="https://img.shields.io/badge/%C2%A9-All_rights_reserved-F5606B?style=for-the-badge&labelColor=1A1C23" alt="All rights reserved">

<br><br>

<img src="assets/typing.svg" alt="Learn from zero. Chat and get corrected. Role-play. Quiz. Ask. Everything runs on your machine." width="900">

<br>

<b>
<a href="#why">Why</a> &nbsp;·&nbsp;
<a href="#features">Features</a> &nbsp;·&nbsp;
<a href="#how-it-works">How it works</a> &nbsp;·&nbsp;
<a href="#screenshots">Screenshots</a> &nbsp;·&nbsp;
<a href="#quick-start">Quick start</a> &nbsp;·&nbsp;
<a href="#configuration">Configuration</a> &nbsp;·&nbsp;
<a href="#privacy">Privacy</a> &nbsp;·&nbsp;
<a href="#testing">Testing</a> &nbsp;·&nbsp;
<a href="#faq">FAQ</a>
</b>

<br><br>

<img src="assets/divider.svg" alt="" width="80%">

<br>

<img src="assets/stats.svg" alt="9 languages, 5 session kinds, 7 level ranks, 11 scenarios, 7 reply schemas, 100% on-device" width="900">

</div>

<br>

**Communication Coach** is a private language coach for **English, German, French, Spanish, Italian,
Portuguese, Russian, Japanese and Chinese**. A language model that runs on *your own computer* (through
[Ollama](https://ollama.com)) teaches you from zero, chats with you and corrects you, plays several people
in a role-play, quizzes you and answers your questions, while natural local voices let you *listen* to
every phrase.

> **Your text stays on your machine.** The only network traffic is to servers on `127.0.0.1`
> (Ollama and the voice server). No account, no cloud, no telemetry.

It is a native C++17 application: a GLFW window, a [wgpu-native](https://github.com/gfx-rs/wgpu-native)
(Vulkan) renderer that draws its own interface, and SQLite storage.

<a id="why"></a>

## Why Communication Coach?

Speaking and writing are the hardest skills to practise alone. A tutor is expensive and has a timetable;
most apps use fixed content, send your sentences to a server, and rarely explain *why* you were wrong.
Communication Coach puts a patient tutor on your computer, and makes small local models dependable
enough to teach.

<table>
<tr>
<td width="25%" valign="top">

### Private
Model, voices and database all run locally. Practise things you would never type into a cloud service.

</td>
<td width="25%" valign="top">

### Level-aware
Seven ranks, from *Starter* to *C2*, change vocabulary, grammar, sentence length, amount of English and help.

</td>
<td width="25%" valign="top">

### Structured
Every reply is JSON constrained by a schema, so small models are reliable and results are drawn as native cards.

</td>
<td width="25%" valign="top">

### Spoken
Natural local voices for every phrase, with a different voice for each character in a role-play.

</td>
</tr>
</table>

<a id="features"></a>

## Features

### Sessions: five kinds, saved after every message

Everything you do lives in a **session**: a course, a conversation, a scene. Each session has its own
language, level, settings and progress, is saved after every message, and reopens exactly where you left it
(the model's memory is rebuilt from the saved messages). Keep as many as you like: a Japanese course at
Starter next to a Spanish chat at B2. The **Sessions** panel lists them with their progress; **Export** (top
right of every session) saves one as **JSON** (the complete structured record) or **Markdown** (a readable
transcript).

<div align="center">
<img src="assets/sessions.svg" alt="The five session kinds: Learn, Chat, Role-play, Quiz and Ask" width="900">
</div>

| Kind | What it is |
| --- | --- |
| **Learn** | A guided course, from zero. Each unit: phrases you can say right away (with Listen), a sound or tone tip, one grammar point, a mini dialogue and a "your turn". Then *Practice with a quiz*, *Next unit*, or ask questions. The Starter level begins with a hand-written phrasebook that needs **no model at all**. |
| **Chat** | A conversation at your level. Every message you write is checked: a **correction card** shows exactly what changed and why. Wrote in English? It shows how to say it. You always get suggested replies, so you are never stuck. |
| **Role-play** | Pick a situation, choose how many other people are in it, edit their names and roles (or have the AI invent the cast). The AI plays *all* of them, each with their own personality, formality and **voice**; they answer you and each other. *End scene* gives a review. |
| **Quiz** | Five questions at a time on a topic you choose. Multiple choice is marked **instantly** (no model round-trip) with the reason; typed answers are checked against accepted answers. |
| **Ask** | Grammar, vocabulary, differences, culture: a short answer, examples you can listen to, a "watch out", and follow-up questions to click. |

<details>
<summary><b>The eleven role-play scenarios</b></summary>
<br>

| | | |
| --- | --- | --- |
| Ordering at a café | Dinner at a restaurant | Airport check-in |
| Hotel check-in | Shopping at a market | Meeting people at a party |
| Job interview | At the doctor's | Lost in the city |
| Team project meeting | Renting a flat | |

Each comes with a setting, your role and a cast of up to five people (one to five can be chosen), all
editable before you start.

</details>

### Levels that actually differ

Every language has a **Starter** level for people who know nothing (sounds, writing system, survival
phrases), then A1–C2 (Japanese: N5–N1, Chinese: HSK 1–6). For each level of each language the tutor is told
the approximate vocabulary size, the grammar met so far and the grammar this level introduces, the sentence
length allowed, what to avoid, how much English to use, and a sample sentence at that level. Suggested
replies fade out as you advance; meanings become tap-to-reveal from B2. See
[`src/coach/levels.h`](src/coach/levels.h).

<div align="center">
<img src="assets/levels.svg" alt="Bar chart: share of English falls from 100% at Starter to 0% at C2; suggested replies fall from 3 to 0" width="900">
</div>

<details>
<summary><b>The level table in full</b></summary>
<br>

| Rank | Name | CEFR | English in explanations | Suggested replies | Sentence length |
| :---: | --- | :---: | :---: | :---: | --- |
| 0 | Starter (absolute beginner) | below A1 | 100 % | 3 | 1 to 4 words |
| 1 | Beginner | A1 | 90 % | 3 | 3 to 7 words |
| 2 | Elementary | A2 | 75 % | 2 | 5 to 10 words |
| 3 | Intermediate | B1 | 50 % | 1 | 8 to 15 words |
| 4 | Upper-intermediate | B2 | 25 % | 0 | 12 to 22 words |
| 5 | Advanced | C1 | 10 % | 0 | native-like length and rhythm |
| 6 | Mastery | C2 | 0 % | 0 | unrestricted |

</details>

### Dialects and tone

Where it matters you choose a variety (American/British English, Spain/Latin American Spanish,
Brazilian/European Portuguese, France/Canadian French, German/Austrian/Swiss German). It changes the
vocabulary the tutor uses *and* the voice you hear. **Tone** (Gentle / Balanced / Direct) changes how many
mistakes it reports and how it phrases them.

### Docking: arrange your workspace

Every view is a tab in a pane. Drag a tab onto the *edge* of another pane to split the window
(left/right/top/bottom), onto a tab strip to merge, or use the split buttons at the right of each strip. Drag
the thin lines between panes to resize. The Sessions list and Settings are panes too. The layout is saved and
restored.

### Listening: voices

Neural voices come from a small local server, [`tools/coach_tts.py`](tools/coach_tts.py), which the app
starts and stops itself.

<div align="center">
<img src="assets/languages.svg" alt="Nine languages with their greetings and local voice engines" width="900">
</div>

| Engine | Languages | Notes |
| --- | --- | --- |
| **Kokoro** (local, neural) | English (US/UK), Spanish, French, Italian, Portuguese (Brazil), Japanese, Mandarin | many distinct voices, used for role-play casts |
| **Piper** (local, neural) | German, Russian | |
| **Edge** (online, optional) | everything, with regional variants | sends the text you listen to to Microsoft; **off unless you turn it on** in Settings |
| **eSpeak NG** (local, robotic) | fallback for every language | for Japanese and Chinese it speaks the *reading* (hiragana / pinyin): eSpeak NG cannot read kanji or hanzi and would otherwise say "Chinese letter" for each character |

Run `scripts/setup-voices.sh` once (about 1 GB; add `--online` for edge-tts) and restart the app.
**Settings → Listening** lists the voices per language with *Preview*. Every phrase has **Listen** and
**Slow**. The first Japanese or Chinese phrase after launch takes a while because the models load once, in
the background.

<a id="how-it-works"></a>

## How it works

<div align="center">
<img src="assets/flow.svg" alt="Animated data flow between you, the application, Ollama, the voice server and the SQLite database, all on 127.0.0.1" width="100%">
</div>

### The idea: constrain the shape, draw it natively

A small model is unreliable when asked to "reply in a nice format". So the app does not ask. It sends
Ollama a **JSON Schema** with every request ([structured outputs](https://ollama.com/blog/structured-outputs)),
and generation is constrained to match it. A correction becomes `{ wrong, right, why }` instead of a
paragraph, which lets the app draw a real correction card, mark a quiz without parsing prose, and store
exactly what happened. Because a stream of tokens is a *truncated* JSON document until its last token, a
small **partial-JSON parser** repairs each prefix, so cards appear field by field **while the model is still
writing**. If your Ollama is too old to know schemas, the client retries once in plain JSON mode.

Everything else is ordinary, deterministic code: the Starter phrasebook, quiz marking, saving, layout. These
work with **no model at all** and are covered by automatic tests.

```mermaid
flowchart LR
  U([You]) -->|type, click, listen| APP
  subgraph APP["Communication Coach - native C++17"]
    direction TB
    UI["GPU UI<br/>GLFW + wgpu-native"]
    CORE["Sessions, levels, prompts<br/>quiz marking, docking"]
    PARSE["Partial-JSON parser"]
    UI <--> CORE
    CORE --> PARSE
  end
  APP -->|prompt + JSON schema| OLL[("Ollama<br/>127.0.0.1:11434")]
  OLL -->|streamed JSON| APP
  APP -->|text + voice| TTS["Voice server<br/>Kokoro, Piper, eSpeak NG"]
  TTS -->|WAV audio| APP
  APP <-->|SQL| DB[("coach.db<br/>SQLite")]
```

<details>
<summary><b>What happens when you press Enter (sequence diagram)</b></summary>
<br>

```mermaid
sequenceDiagram
  autonumber
  actor L as Learner
  participant UI as UI and SessionView
  participant P as Prompt builder
  participant C as OllamaClient worker
  participant O as Ollama
  participant DB as SQLite
  L->>UI: write a message, press Enter
  UI->>DB: save the message
  UI->>P: build prompt for task, level, tone, dialect
  P-->>UI: system prompt and JSON schema
  UI->>C: SendTurn
  C->>O: POST /api/chat with format = schema, stream = true
  loop until done
    O-->>C: JSON chunk
    UI->>C: PollDelta every frame
    C-->>UI: delta text
    UI->>UI: ParsePartial and redraw the cards
  end
  UI->>DB: save the reply
  UI-->>L: correction, reply, suggestions
```

The interface thread never waits for the network: generation, voice synthesis and playback run on worker
threads, so **Esc** can always stop a reply.

</details>

<details>
<summary><b>The seven reply schemas</b></summary>
<br>

| Task | Schema | What the model must return | Temperature | Max tokens |
| --- | --- | --- | :---: | :---: |
| Chat | `chat_reply` | check (status, corrected, reading, meaning, up to 3 mistakes as *wrong / right / why*, tip), reply, up to 3 suggestions | 0.6 | 1800 |
| Lesson | `lesson` | intro, phrases, sound tip, grammar, mini dialogue, "try it" | 0.4 | 2400 |
| Quiz set | `quiz_set` | topic and five items (type, prompt, options, answer, accepted answers, explanation) | 0.4 | 2400 |
| Answer | `answer` | short answer, examples, watch-out, follow-ups | 0.4 | 1800 |
| Casting | `casting` | setting, your role, personas (name, role, personality, formality, gender) | 0.8 | 900 |
| Scene turn | `scene_turn` | a check of your line, turns by each character, suggestions | 0.7 | 1800 |
| Review | `review` | summary, what went well, what to improve, useful phrases, next step | 0.4 | 1800 |

Requests also set `min_p = 0.05`, a context window of 8192 tokens, a 30-minute keep-alive, and send only the
last 8 messages. See [`src/coach/prompts.h`](src/coach/prompts.h) and
[`src/coach/schemas.h`](src/coach/schemas.h).

</details>

<details>
<summary><b>The database (entity-relationship diagram)</b></summary>
<br>

```mermaid
erDiagram
  SESSIONS ||--o{ MESSAGES : has
  SESSIONS {
    integer id PK
    text title
    text kind "learn, chat, roleplay, quiz or ask"
    text language
    integer level_index "rank 0 to 6"
    text dialect
    text config "JSON"
    text progress "JSON"
    integer started_at
    integer updated_at
  }
  MESSAGES {
    integer id PK
    integer session_id FK
    text role
    text kind
    text content
    text meta "JSON"
    integer created_at
  }
  SETTINGS {
    text key PK
    text value
  }
```

One SQLite file in WAL mode. `config`, `progress` and `meta` hold JSON because they are always read and
written with their row. The session to messages link is a *logical* foreign key: SQLite enforcement is off
so that databases from older versions open cleanly, and the app deletes a session's messages itself.

</details>

<a id="screenshots"></a>

## Screenshots

> The images below are placeholders. Replace each file in [`docs/screenshots/`](docs/screenshots/) with a
> real screenshot of the same name and they will appear here automatically.

<table>
<tr>
<td width="50%"><img src="docs/screenshots/main-window.png" alt="Main window with the Sessions pane and an open session"><br><sub><b>Main window.</b> Sessions pane beside an open session.</sub></td>
<td width="50%"><img src="docs/screenshots/learn.png" alt="A Learn session lesson card"><br><sub><b>Learn.</b> Phrases with Listen and Slow, a tip, grammar and a dialogue.</sub></td>
</tr>
<tr>
<td width="50%"><img src="docs/screenshots/chat-correction.png" alt="A correction card in a Chat session"><br><sub><b>Chat.</b> A correction card shows what changed and why.</sub></td>
<td width="50%"><img src="docs/screenshots/roleplay.png" alt="A role-play scene with several speakers"><br><sub><b>Role-play.</b> Several characters, each with their own voice.</sub></td>
</tr>
<tr>
<td width="50%"><img src="docs/screenshots/quiz.png" alt="A quiz with instant marking"><br><sub><b>Quiz.</b> Multiple choice is marked instantly, with the reason.</sub></td>
<td width="50%"><img src="docs/screenshots/ask.png" alt="An Ask answer with examples and follow-ups"><br><sub><b>Ask.</b> Answer, examples, a watch-out and follow-ups.</sub></td>
</tr>
<tr>
<td width="50%"><img src="docs/screenshots/settings-voices.png" alt="Settings: listening voices with Preview"><br><sub><b>Settings.</b> Voices per language, with Preview.</sub></td>
<td width="50%"><img src="docs/screenshots/docking.png" alt="Two sessions docked side by side"><br><sub><b>Docking.</b> Split the window any way you like.</sub></td>
</tr>
</table>

<a id="quick-start"></a>

## Quick start

**Requirements** (indicative figures; the language model dominates):

| | Minimum | Recommended |
| --- | --- | --- |
| **OS** | Fedora Linux with Vulkan (documented, tested path) | the same |
| **RAM** | 8 GB (3B-parameter model) | 16 GB or more (7B-parameter model) |
| **GPU** | Vulkan-capable or integrated graphics | any recent GPU |
| **Disk** | about 3 GB (app, 3B model, fonts) | about 10 GB (adds a 7B model and about 1 GB of voices) |
| **Software** | [Ollama](https://ollama.com), CMake 3.20+, a C++17 compiler | |
| **Network** | only for the one-time downloads | |

### 1 · Get a model

```bash
ollama serve
ollama pull llama3.2:3b
ollama pull qwen2.5:7b      # recommended for Japanese / Chinese / Russian
```

### 2 · Build

```bash
scripts/fedora-setup.sh          # packages, wgpu-native, json, stb, fonts, miniaudio, then builds
```

### 3 · Add natural voices *(optional, once)*

```bash
scripts/setup-voices.sh          # about 1 GB; add --online for edge-tts
```

### 4 · Run

```bash
./build/coach
```

Press <kbd>Ctrl</kbd>+<kbd>N</kbd> to start your first session. `miniaudio.h` goes in
`<PROJECT_DEPS_DIR>/miniaudio/` (the setup script downloads it); without it the app builds with no audio
playback.

<a id="configuration"></a>

## Configuration

### Models

Default model per language: `COACH_MODEL` if set, your choice in Settings, for Japanese/Chinese an installed
**Qwen** model, then `llama3.2:3b`, then whatever is installed. `OLLAMA_HOST` (for example
`192.168.1.20:11434`) points the app at another machine. Needs a reasonably recent Ollama (older ones fall
back to plain JSON mode automatically).

> ⚠️ Small models still make language mistakes. Treat the coach as a **study aid** and double-check anything
> important. For better accuracy, use a larger model such as `qwen2.5:7b`.

### Environment variables *(all optional)*

| Variable | Effect |
| --- | --- |
| `COACH_MODEL` | Model to use (overrides the choice in Settings) |
| `OLLAMA_HOST` | Address of the Ollama server, e.g. `192.168.1.20:11434` |
| `COACH_DATA_DIR` | Folder for `coach.db` and the `voices/` folder |
| `COACH_EXPORT_DIR` | Folder for exported sessions |
| `COACH_TTS_URL` | Use an already running voice server |
| `COACH_TTS_SCRIPT` | Use a different voice-server script |

### Keyboard shortcuts

| Key | Action |
| --- | --- |
| <kbd>Enter</kbd> / <kbd>Shift</kbd>+<kbd>Enter</kbd> | Send / new line |
| <kbd>↑</kbd> (empty box) | Recall your last message |
| <kbd>Ctrl</kbd>+<kbd>A</kbd> / <kbd>C</kbd> / <kbd>X</kbd> / <kbd>V</kbd> | Select all / copy / cut / paste |
| <kbd>Ctrl</kbd>+<kbd>←</kbd>/<kbd>→</kbd>, <kbd>Ctrl</kbd>+<kbd>Backspace</kbd>/<kbd>Delete</kbd> | Word-wise move / delete |
| <kbd>Esc</kbd> | Stop the reply, or close a menu / dialog. **Never quits.** |
| <kbd>Ctrl</kbd>+<kbd>N</kbd> | New session |
| <kbd>Ctrl</kbd>+<kbd>W</kbd> | Close the current tab |
| <kbd>Ctrl</kbd>+<kbd>E</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>E</kbd> | Export the current session as JSON / Markdown |
| <kbd>Ctrl</kbd>+<kbd>D</kbd> | Toggle light / dark |
| <kbd>Ctrl</kbd>+<kbd>Q</kbd> | Quit |

### Your data

`~/.local/share/communication-coach/coach.db` (SQLite) holds sessions, messages, settings and your window
layout. Voice models live in `voices/` beside it. Exports go to `~/Documents/Communication Coach/` (or
`COACH_EXPORT_DIR`; if there is no Documents folder, `exports/` next to the database). **Copying `coach.db`
is a complete backup.**

<details>
<summary><b>Fonts</b></summary>
<br>

All files go in `<PROJECT_DEPS_DIR>/fonts/`; CMake copies them next to the binary.

| File | Used for |
| --- | --- |
| `Inter-Regular.ttf`, `Inter-SemiBold.ttf` | Latin, Cyrillic, Greek text |
| `JetBrainsMono-Regular.ttf` | numbers, timestamps, shortcuts, model names |
| `NotoSansJP-Regular.otf` (or `.ttf`) | Japanese kana and kanji |
| `NotoSansSC-Regular.otf` (or `.ttf`) | Simplified Chinese hanzi |

Use **static** fonts. A variable font (for example Google Fonts' `NotoSansJP[wght].ttf`) renders as its
thinnest weight because the renderer cannot pick a weight. Check a file with
`fc-scan --format '%{variable}\n' file.ttf` (`True` means variable, so don't use it).

```bash
cd <PROJECT_DEPS_DIR>/fonts
curl -L -o /tmp/Inter-4.0.zip https://github.com/rsms/inter/releases/download/v4.0/Inter-4.0.zip
unzip -j /tmp/Inter-4.0.zip "extras/ttf/Inter-Regular.ttf" "extras/ttf/Inter-SemiBold.ttf" -d .
curl -L -o NotoSansJP-Regular.otf https://github.com/notofonts/noto-cjk/raw/main/Sans/SubsetOTF/JP/NotoSansJP-Regular.otf
curl -L -o NotoSansSC-Regular.otf https://github.com/notofonts/noto-cjk/raw/main/Sans/SubsetOTF/SC/NotoSansSC-Regular.otf
```

`scripts/fedora-setup.sh` downloads any that are missing. The CJK files are the "subset" builds (common
characters, 4.5 MB / 8 MB). Characters are rasterized on demand, so only those you actually see use GPU
memory. Han characters shared by Japanese and Chinese use the Japanese or Chinese font depending on the
active language. Without CJK fonts the app still runs; those characters show as `?`.

</details>

<details>
<summary><b>Typing Japanese / Chinese</b></summary>
<br>

Pasting (<kbd>Ctrl</kbd>+<kbd>V</kbd>) always works, and the suggested replies have a **Say it** button, so
you can answer without typing characters at all. Typing with an input method (IME) depends on GLFW: it works
through X11/XIM (ibus, fcitx), but GLFW has no Wayland text-input support, so on a Wayland session you may
not be able to compose characters directly. If so, build with `-DCOACH_WAYLAND=OFF` (runs through XWayland)
or paste text composed elsewhere.

</details>

<details>
<summary><b>Upgrading from the previous version</b></summary>
<br>

The database is upgraded in place. Each old conversation becomes a Chat session (its messages still display);
empty ones are dropped; the old vocabulary and speech tables are left untouched but no longer used.

**Removed on purpose:** the vocabulary Recent/Top/Speech lists, the Pronounce and Present modes and the voice
analyser, whisper speech-to-text and the microphone code, and the old Correct / Converse / Explain / Quiz tabs
(Chat now corrects everything you write; Ask replaces Explain). Dictation went with the recogniser, since it
needed the same model.

</details>

<a id="privacy"></a>

## Privacy

- **Local by design.** Text generation, speech, storage and the interface all run on your computer. The app
  contacts only `127.0.0.1` (Ollama and the voice server) or an address *you* configure with `OLLAMA_HOST`.
- **No account, no telemetry.** There is nothing to sign in to and nothing is reported anywhere.
- **Online voices are opt-in.** The *Edge* engine sends the text you listen to to a remote service. It is
  **off** unless you turn it on in Settings.
- **You own your data.** One SQLite file you can inspect, back up, move or delete; exports are plain JSON or
  Markdown.

<a id="testing"></a>

## Testing

[`tests/`](tests/) holds unit tests for the partial-JSON parser, the dock layout logic, the reply schemas
and the database migration, plus `mock_ollama.py`, a stand-in server that speaks Ollama's protocol with
canned structured replies (used to drive the UI without a model).

```bash
cmake -S . -B build -DCOACH_BUILD_TESTS=ON && cmake --build build && ctest --test-dir build
```

| Test | What it checks |
| --- | --- |
| `test_partial` | The parser on **every** truncation point of a sample reply (289 prefixes): never wrong data, complete input gives the complete value, and mid-string, dangling key, trailing comma, code fence and cut escape cases |
| `test_dock` | Split, merge, move, collapse, reorder, save/load, and corrupt layouts rejected without crashing |
| `test_schemas` | All reply schemas are well-formed JSON with the expected titles |
| `test_db` | In-place migration of an old database (idempotent), create / read / update / delete, and message cleanup |

To try the interface without any model, run `python3 tests/mock_ollama.py` in place of `ollama serve`.

<details>
<summary><b>Code map</b></summary>
<br>

| Path | What |
| --- | --- |
| `src/main.cpp` | window, GPU, input plumbing |
| `src/coach/app.*` | the application: sessions, dock, dialogs, settings |
| `src/coach/panes_*.cpp` | drawing: dock and tabs, session panes, lists / settings / dialogs |
| `src/coach/session.*` | one session: transcript, turns, quiz grading, course and role-play state |
| `src/coach/blocks.h` | structured reply → native cards (phrases, corrections, quiz…) |
| `src/coach/prompts.h`, `schemas.h` | what the model is told, and the JSON shape of each reply |
| `src/coach/levels.h`, `content.h`, `languages.h` | per-level profiles, phrasebook, course units, scenarios |
| `src/coach/dock.h` | split / tab layout model |
| `src/coach/export.*` | JSON and Markdown export |
| `src/llm/` | Ollama client, partial-JSON parser, HTTP |
| `src/speech/voice.*` | Listen: starts the voice server, plays audio, eSpeak fallback |
| `src/data/database.*` | SQLite, migration |
| `tools/coach_tts.py` | the voice server |
| `assets/`, `docs/screenshots/` | README graphics and screenshots |

</details>

<details>
<summary><b>Troubleshooting</b></summary>
<br>

| Symptom | Likely cause | Remedy |
| --- | --- | --- |
| "Cannot reach Ollama", or no model listed | Ollama is not running, or is on another machine | Run `ollama serve`; set `OLLAMA_HOST`; press **Retry** |
| No sound, or a robotic voice | No audio library at build time, or voices not installed | Provide `miniaudio.h` and rebuild; run `scripts/setup-voices.sh`; restart |
| First Japanese or Chinese phrase is slow | Voice models load once, in the background | Wait; later phrases are fast |
| Japanese / Chinese characters show as `?` | CJK fonts missing | Put static `NotoSansJP` and `NotoSansSC` fonts in the fonts folder and rebuild |
| Text looks very thin | A variable font was installed | Use static font files (check with `fc-scan`) |
| Cannot type Japanese / Chinese on Wayland | GLFW has no Wayland text input | Build with `-DCOACH_WAYLAND=OFF`, or paste text |
| Corrections are wrong or odd | Small models make language errors | Use it as a study aid; try a larger model such as `qwen2.5:7b` |

</details>

## Roadmap

**Done**

- [x] Five session kinds, saved after every message and restored exactly
- [x] Seven level ranks with per-language grammar and vocabulary profiles
- [x] Schema-constrained replies with streaming, partial-JSON parsing and plain-JSON fallback
- [x] Local voices (Kokoro, Piper, eSpeak NG) with a different voice per role-play character
- [x] Docking layout, JSON and Markdown export, light and dark themes
- [x] In-place database upgrade from the previous version

**Not included yet**

- [ ] Pronunciation feedback (needs an acoustic model that was good enough locally)
- [ ] Spaced-repetition review
- [ ] Automatic level placement
- [ ] Importing an exported session
- [ ] IME composition preview, undo in the composer
- [ ] Right-to-left text
- [ ] HTTPS to a remote Ollama
- [ ] Packaging (Flatpak / AppImage / installer) and a tested Windows build

<a id="faq"></a>

## FAQ

<details>
<summary><b>Is anything I type uploaded?</b></summary>
<br>
No. The app only talks to <code>127.0.0.1</code> (or an address you configure). The one exception is the optional
<i>Edge</i> online voice, which is off by default and sends only the text you ask to hear.
</details>

<details>
<summary><b>Does it work offline?</b></summary>
<br>
Yes, once the models and voices are downloaded. The Starter phrasebook and quiz marking need no model at all.
</details>

<details>
<summary><b>Which model should I use?</b></summary>
<br>
<code>llama3.2:3b</code> is fine for English and European languages. For Japanese, Chinese and Russian use a
larger Qwen model such as <code>qwen2.5:7b</code>. Larger models are more accurate but need more memory.
</details>

<details>
<summary><b>Can it score my pronunciation?</b></summary>
<br>
Not yet. You can listen to every phrase (and slow it down), but speech recognition and scoring need a local
acoustic model of sufficient quality. It is on the roadmap.
</details>

<details>
<summary><b>Is it a replacement for a teacher?</b></summary>
<br>
No. It is a patient, private practice partner. Small models can make mistakes, so double-check anything
important.
</details>

<details>
<summary><b>How do I add a scenario, a unit or a language profile?</b></summary>
<br>
Content lives in <code>src/coach/content.h</code>, <code>levels.h</code> and <code>languages.h</code> and is compiled in:
edit the data, rebuild, and run the tests.
</details>

<details>
<summary><b>How do I back up my sessions?</b></summary>
<br>
Copy <code>~/.local/share/communication-coach/coach.db</code>. To share a single session, use Export (JSON or Markdown).
</details>

## Built with

Communication Coach stands on excellent open-source work. Each component below is used under **its own
license**, which remains with its authors; nothing in this README relicenses them.

[Ollama](https://ollama.com) · [GLFW](https://www.glfw.org) · [wgpu-native](https://github.com/gfx-rs/wgpu-native) ·
[SQLite](https://www.sqlite.org) · [nlohmann/json](https://github.com/nlohmann/json) ·
[stb_truetype](https://github.com/nothings/stb) · [miniaudio](https://github.com/mackron/miniaudio) ·
[Kokoro-82M](https://huggingface.co/hexgrad/Kokoro-82M) · [Piper](https://github.com/rhasspy/piper) ·
[eSpeak NG](https://github.com/espeak-ng/espeak-ng) · [edge-tts](https://github.com/rany2/edge-tts) ·
[Inter](https://github.com/rsms/inter) · [JetBrains Mono](https://www.jetbrains.com/lp/mono/) ·
[Noto CJK](https://github.com/notofonts/noto-cjk) · language models such as Llama 3.2 and Qwen 2.5, run through Ollama.

<br>

<div align="center">

<img src="assets/divider.svg" alt="" width="80%">

<br>

## © Copyright

**Copyright © 2026 [Your Name]. All rights reserved.**

This software, its source code, documentation, graphics and all other materials in this repository are the
exclusive property of the copyright holder. **No license is granted.** You may not copy, modify, merge,
publish, distribute, sublicense, sell or create derivative works from any part of it without prior written
permission from the copyright holder.

Third-party components named above remain the property of their respective owners and are used under their
own licenses.

<sub>For permissions and enquiries: [your-email@example.com]</sub>

<br>

<sub>Made with care, for people who want to speak.</sub>

</div>