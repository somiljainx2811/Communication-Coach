#!/usr/bin/env bash
# Installs natural, LOCAL text-to-speech voices for the Listen buttons.
#
#   Kokoro  (neural)  English (US/UK), Spanish, French, Italian, Portuguese (Brazil),
#                     Japanese, Mandarin Chinese - many distinct voices (used for role-play casts)
#   Piper   (neural)  German and Russian
#
# Everything stays on your computer (about 1 GB of downloads, once). Without this the app
# still works: it falls back to espeak-ng, which sounds robotic - and for Japanese/Chinese the
# app makes espeak read the hiragana / pinyin instead of announcing "Chinese letter".
#
#   ./scripts/setup-voices.sh            # install
#   ./scripts/setup-voices.sh --online   # also install edge-tts (ONLINE voices; text is sent to Microsoft)
#
# Afterwards restart the app; Settings -> Listening shows the voices and lets you preview them.
set -euo pipefail

ONLINE=0
[[ "${1:-}" == "--online" ]] && ONLINE=1

if [[ -n "${COACH_DATA_DIR:-}" ]]; then DATA_DIR="$COACH_DATA_DIR"
else DATA_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/communication-coach"; fi
VOICES="$DATA_DIR/voices"
VENV="$VOICES/venv"
MODELS="$VOICES/models"
PIPER="$VOICES/piper"
mkdir -p "$MODELS" "$PIPER"

command -v python3 >/dev/null || { echo "python3 is required (sudo dnf install python3)" >&2; exit 1; }

echo "==> Creating a Python environment in $VENV"
python3 -m venv "$VENV"
"$VENV/bin/pip" install --quiet --upgrade pip

echo "==> Installing the voice engines (this takes a few minutes)"
"$VENV/bin/pip" install --quiet numpy soundfile kokoro-onnx "misaki[ja,zh]" piper-tts
# misaki's Japanese extra wants the 500 MB 'unidic' dictionary; the small 'unidic-lite' works the same for us.
"$VENV/bin/pip" uninstall --yes --quiet unidic 2>/dev/null || true
"$VENV/bin/pip" install --quiet unidic-lite
if [[ $ONLINE -eq 1 ]]; then
    "$VENV/bin/pip" install --quiet edge-tts
    echo "    edge-tts installed. Turn on 'Online voices' in Settings -> Listening to use it."
fi

KOKORO_BASE="https://github.com/thewh1teagle/kokoro-onnx/releases/download/model-files-v1.0"
fetch() {  # url dest
    if [[ -s "$2" ]]; then echo "    have $(basename "$2")"; return 0; fi
    echo "    downloading $(basename "$2")"
    curl -fL --retry 3 -o "$2.part" "$1" && mv "$2.part" "$2"
}

echo "==> Kokoro model (~340 MB)"
fetch "$KOKORO_BASE/kokoro-v1.0.onnx" "$MODELS/kokoro-v1.0.onnx"
fetch "$KOKORO_BASE/voices-v1.0.bin" "$MODELS/voices-v1.0.bin"

echo "==> Piper voices for German and Russian"
HF="https://huggingface.co/rhasspy/piper-voices/resolve/main"
for v in "de/de_DE/thorsten/medium/de_DE-thorsten-medium" "de/de_DE/kerstin/low/de_DE-kerstin-low" \
         "ru/ru_RU/irina/medium/ru_RU-irina-medium" "ru/ru_RU/denis/medium/ru_RU-denis-medium"; do
    name="$(basename "$v")"
    fetch "$HF/$v.onnx" "$PIPER/$name.onnx" && fetch "$HF/$v.onnx.json" "$PIPER/$name.onnx.json" \
        || echo "    (could not fetch $name - German/Russian will use another voice)"
done

cat > "$VOICES/tts.conf" <<CONF
python=$VENV/bin/python
port=5055
kokoro_model=$MODELS/kokoro-v1.0.onnx
kokoro_voices=$MODELS/voices-v1.0.bin
piper_dir=$PIPER
CONF

echo
echo "Done. Restart the app. Voices are configured in $VOICES/tts.conf"
echo "The first Japanese/Chinese phrase after starting takes a while (models load once, in the background)."
