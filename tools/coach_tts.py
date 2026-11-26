#!/usr/bin/env python3
"""coach_tts.py - the voice server for Communication Coach.

A tiny HTTP server on 127.0.0.1 that turns text into speech with the best
engine available for each language, so the app can sound like a person
instead of a robot, and can say Japanese and Chinese at all.

Engines (each optional; the app works with whichever are installed):

  kokoro  neural, local.  English (US/UK), Spanish, French, Italian,
          Portuguese (Brazil), Japanese, Mandarin.  Needs: kokoro-onnx,
          misaki[ja,zh] + unidic-lite (for ja/zh), and the two model files.
  piper   neural, local.  German, Russian (and more).  Needs: piper-tts
          and one or more voice files (*.onnx + *.onnx.json).
  edge    neural, ONLINE (Microsoft's service; sends the text to it).
          Every language with regional variants.  Off unless you enable it.
  espeak  robotic, local fallback.  For Japanese and Chinese it speaks the
          *reading* (hiragana / pinyin) because it cannot read kanji or
          hanzi - it would announce "Chinese letter" for each character.

API (JSON in, audio out):
  GET  /health   -> {"ok": true, "engines": {...}}
  GET  /voices   -> {"voices": [{"id","lang","dialect","engine","label","gender"}...]}
  POST /speak    {"voice","lang","text","reading","speed"} -> audio/wav (or audio/mpeg)
  POST /warm     {"lang"} -> loads that language's models now, so the first Listen is fast
"""
import argparse, asyncio, collections, importlib.util, io, json, os, re, shutil, subprocess, sys, tempfile, threading, time, wave
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

# --------------------------------------------------------------------------- catalogue
KOKORO = {  # lang -> [(dialect, voice, gender, kokoro_lang)]
    "en": [("us", "af_heart", "f", "en-us"), ("us", "af_bella", "f", "en-us"), ("us", "af_sarah", "f", "en-us"),
           ("us", "am_michael", "m", "en-us"), ("us", "am_adam", "m", "en-us"),
           ("uk", "bf_emma", "f", "en-gb"), ("uk", "bf_isabella", "f", "en-gb"),
           ("uk", "bm_george", "m", "en-gb"), ("uk", "bm_daniel", "m", "en-gb")],
    "es": [(d, v, g, "es") for d in ("es", "mx") for v, g in (("ef_dora", "f"), ("em_alex", "m"))],
    "fr": [("fr", "ff_siwis", "f", "fr-fr")],
    "it": [("it", "if_sara", "f", "it"), ("it", "im_nicola", "m", "it")],
    "pt": [("br", "pf_dora", "f", "pt-br"), ("br", "pm_alex", "m", "pt-br")],
    "ja": [("jp", "jf_alpha", "f", "ja"), ("jp", "jf_gongitsune", "f", "ja"), ("jp", "jf_nezumi", "f", "ja"),
           ("jp", "jf_tebukuro", "f", "ja"), ("jp", "jm_kumo", "m", "ja")],
    "zh": [("cn", "zf_xiaoxiao", "f", "cmn"), ("cn", "zf_xiaobei", "f", "cmn"), ("cn", "zf_xiaoni", "f", "cmn"),
           ("cn", "zf_xiaoyi", "f", "cmn"), ("cn", "zm_yunxi", "m", "cmn"), ("cn", "zm_yunjian", "m", "cmn"),
           ("cn", "zm_yunyang", "m", "cmn"), ("cn", "zm_yunxia", "m", "cmn")],
}
PIPER_GENDER = {"thorsten": "m", "karlsson": "m", "pavoque": "m", "kerstin": "f", "ramona": "f", "eva_k": "f",
                "irina": "f", "denis": "m", "dmitri": "m", "ruslan": "m"}
EDGE = [  # (lang, dialect, voice, gender)
    ("en", "us", "en-US-AriaNeural", "f"), ("en", "us", "en-US-GuyNeural", "m"),
    ("en", "uk", "en-GB-SoniaNeural", "f"), ("en", "uk", "en-GB-RyanNeural", "m"),
    ("de", "de", "de-DE-KatjaNeural", "f"), ("de", "de", "de-DE-ConradNeural", "m"),
    ("de", "at", "de-AT-IngridNeural", "f"), ("de", "at", "de-AT-JonasNeural", "m"),
    ("de", "ch", "de-CH-LeniNeural", "f"), ("de", "ch", "de-CH-JanNeural", "m"),
    ("fr", "fr", "fr-FR-DeniseNeural", "f"), ("fr", "fr", "fr-FR-HenriNeural", "m"),
    ("fr", "ca", "fr-CA-SylvieNeural", "f"), ("fr", "ca", "fr-CA-JeanNeural", "m"),
    ("es", "es", "es-ES-ElviraNeural", "f"), ("es", "es", "es-ES-AlvaroNeural", "m"),
    ("es", "mx", "es-MX-DaliaNeural", "f"), ("es", "mx", "es-MX-JorgeNeural", "m"),
    ("it", "it", "it-IT-ElsaNeural", "f"), ("it", "it", "it-IT-DiegoNeural", "m"),
    ("pt", "br", "pt-BR-FranciscaNeural", "f"), ("pt", "br", "pt-BR-AntonioNeural", "m"),
    ("pt", "pt", "pt-PT-RaquelNeural", "f"), ("pt", "pt", "pt-PT-DuarteNeural", "m"),
    ("ru", "ru", "ru-RU-SvetlanaNeural", "f"), ("ru", "ru", "ru-RU-DmitryNeural", "m"),
    ("ja", "jp", "ja-JP-NanamiNeural", "f"), ("ja", "jp", "ja-JP-KeitaNeural", "m"),
    ("zh", "cn", "zh-CN-XiaoxiaoNeural", "f"), ("zh", "cn", "zh-CN-YunxiNeural", "m"),
]
ESPEAK = {  # lang -> [(dialect, voice)]
    "en": [("us", "en-us"), ("uk", "en-gb")], "de": [("de", "de"), ("at", "de"), ("ch", "de")],
    "fr": [("fr", "fr"), ("ca", "fr-be")], "es": [("es", "es"), ("mx", "es-419")], "it": [("it", "it")],
    "pt": [("br", "pt-br"), ("pt", "pt")], "ru": [("ru", "ru")], "ja": [("jp", "ja")], "zh": [("cn", "cmn")],
}
DIALECT_DEFAULT = {"en": "us", "de": "de", "fr": "fr", "es": "es", "it": "it", "pt": "br", "ru": "ru", "ja": "jp", "zh": "cn"}

def have_module(name):
    try:
        return importlib.util.find_spec(name) is not None
    except Exception:
        return False

# --------------------------------------------------------------------------- engines
class Engines:
    def __init__(self, a):
        self.kokoro_model = a.kokoro_model or os.environ.get("COACH_KOKORO_MODEL", "")
        self.kokoro_voices = a.kokoro_voices or os.environ.get("COACH_KOKORO_VOICES", "")
        self.piper_dir = a.piper_dir or os.environ.get("COACH_PIPER_DIR", "")
        self.edge_enabled = a.edge or os.environ.get("COACH_ENABLE_EDGE") == "1"
        self.lock = threading.Lock()
        self._kokoro = None; self._g2p = {}; self._piper = {}
        self.cache = collections.OrderedDict()
        self.kokoro_ok = bool(have_module("kokoro_onnx") and os.path.isfile(self.kokoro_model) and os.path.isfile(self.kokoro_voices))
        self.piper_voices = self._scan_piper() if have_module("piper") else []
        self.edge_ok = bool(self.edge_enabled and have_module("edge_tts"))
        self.espeak_ok = shutil.which("espeak-ng") is not None

    def _scan_piper(self):
        out = []
        if not (self.piper_dir and os.path.isdir(self.piper_dir)): return out
        for f in sorted(os.listdir(self.piper_dir)):
            if not f.endswith(".onnx"): continue
            stem = f[:-5]
            m = re.match(r"^([a-z]{2})(?:_[A-Z]{2})?-([A-Za-z0-9_]+)(?:-(x_low|low|medium|high))?$", stem)
            if not m: continue
            lang, name, quality = m.group(1), m.group(2), m.group(3) or ""
            out.append({"file": os.path.join(self.piper_dir, f), "lang": lang, "name": name, "quality": quality,
                        "gender": PIPER_GENDER.get(name.lower(), "f"), "stem": stem})
        return out

    def engines(self):
        return {"kokoro": self.kokoro_ok, "piper": bool(self.piper_voices), "edge": self.edge_ok, "espeak": self.espeak_ok}

    def voices(self):
        v = []
        if self.kokoro_ok:
            for lang, items in KOKORO.items():
                for dialect, name, g, _ in items:
                    v.append({"id": f"kokoro:{name}:{dialect}", "lang": lang, "dialect": dialect, "engine": "kokoro",
                              "label": f"{name.split('_',1)[1].title()} ({'female' if g=='f' else 'male'})", "gender": g})
        for p in self.piper_voices:
            d = DIALECT_DEFAULT.get(p["lang"], "")
            for dialect in ([d] if p["lang"] != "de" else ["de", "at", "ch"]):
                v.append({"id": f"piper:{p['stem']}:{dialect}", "lang": p["lang"], "dialect": dialect, "engine": "piper",
                          "label": f"{p['name'].replace('_',' ').title()} ({'female' if p['gender']=='f' else 'male'}, {p['quality'] or 'standard'})",
                          "gender": p["gender"]})
        if self.edge_ok:
            for lang, dialect, name, g in EDGE:
                v.append({"id": f"edge:{name}:{dialect}", "lang": lang, "dialect": dialect, "engine": "edge",
                          "label": f"{name.split('-',2)[2].replace('Neural','')} online ({'female' if g=='f' else 'male'})", "gender": g})
        if self.espeak_ok:
            for lang, items in ESPEAK.items():
                for dialect, name in items:
                    for g, var in (("f", "+f3"), ("m", "+m3")):
                        v.append({"id": f"espeak:{name}{var}:{dialect}", "lang": lang, "dialect": dialect, "engine": "espeak",
                                  "label": f"Basic robotic voice ({'female' if g=='f' else 'male'})", "gender": g})
        return v

    # ---- helpers
    @staticmethod
    def clean(text):
        text = re.sub(r"[*`#_]+", "", text or "")
        text = text.replace("…", ", ").replace("...", ", ")
        return re.sub(r"\s+", " ", text).strip()

    @staticmethod
    def wav_bytes(samples, rate):
        import numpy as np
        samples = np.asarray(samples, dtype="float32")
        peak = float(np.max(np.abs(samples))) if samples.size else 0.0
        if peak > 0.95: samples = samples * (0.95 / peak)   # some voices overshoot; avoid clipping
        pcm = (np.clip(samples, -1.0, 1.0) * 32767).astype("<i2").tobytes()
        buf = io.BytesIO()
        with wave.open(buf, "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate); w.writeframes(pcm)
        return buf.getvalue()

    def warm(self, lang):
        """Load the heavy models for `lang` ahead of the first request (Japanese cold start is ~30 s)."""
        for v in self.voices():
            if v["lang"] == lang and v["engine"] in ("kokoro", "piper"):
                try: self.speak(v["id"], lang, {"ja": "こんにちは", "zh": "你好"}.get(lang, "Hello"), "", 1.0)
                except Exception as e: sys.stderr.write(f"warm-up failed: {e}\n")
                return True
        return False

    # ---- synthesis
    def speak(self, voice, lang, text, reading, speed):
        text = self.clean(text); reading = self.clean(reading)
        if not text: raise ValueError("empty text")
        speed = min(2.0, max(0.4, float(speed or 1.0)))
        parts = (voice or "").split(":")
        engine = parts[0] if parts and parts[0] in ("kokoro", "piper", "edge", "espeak") else ""
        if not engine:  # pick the best installed engine for this language
            voices = [x for x in self.voices() if x["lang"] == lang]
            if not voices: raise ValueError(f"no voice for language {lang}")
            voice = voices[0]["id"]; parts = voice.split(":"); engine = parts[0]
        if os.environ.get("COACH_TTS_VERBOSE"):
            sys.stderr.write(f"speak voice={voice or '(auto)'} lang={lang} speed={speed} text={text[:28]!r}\n")
        key = (voice, speed, text, reading)
        with self.lock:
            if key in self.cache:
                self.cache.move_to_end(key); return self.cache[key]
        if engine == "kokoro": data, mime = self._kokoro_speak(parts[1], lang, text, speed), "audio/wav"
        elif engine == "piper": data, mime = self._piper_speak(parts[1], text, speed), "audio/wav"
        elif engine == "edge": data, mime = self._edge_speak(parts[1], text, speed), "audio/mpeg"
        else: data, mime = self._espeak_speak(parts[1], lang, text, reading, speed), "audio/wav"
        with self.lock:
            self.cache[key] = (data, mime)
            while len(self.cache) > 80: self.cache.popitem(last=False)
        return data, mime

    def _kokoro_speak(self, name, lang, text, speed):
        with self.lock:
            if self._kokoro is None:
                from kokoro_onnx import Kokoro
                self._kokoro = Kokoro(self.kokoro_model, self.kokoro_voices)
            klang = next((l for items in KOKORO.values() for _, n, _, l in items if n == name), "en-us")
            if lang in ("ja", "zh"):
                # Kokoro's own phonemiser handles kanji/hanzi correctly; the default (espeak) does not.
                if lang not in self._g2p:
                    if lang == "ja":
                        from misaki import ja; self._g2p[lang] = ja.JAG2P()
                    else:
                        from misaki import zh; self._g2p[lang] = zh.ZHG2P()
                phonemes, _ = self._g2p[lang](text)
                samples, rate = self._kokoro.create(phonemes, voice=name, speed=speed, lang=klang, is_phonemes=True)
            else:
                samples, rate = self._kokoro.create(text, voice=name, speed=speed, lang=klang)
        return self.wav_bytes(samples, rate)

    def _piper_speak(self, stem, text, speed):
        info = next((p for p in self.piper_voices if p["stem"] == stem), None)
        if not info: raise ValueError("unknown piper voice")
        from piper import PiperVoice
        try:
            from piper import SynthesisConfig
        except Exception:
            SynthesisConfig = None
        with self.lock:
            if stem not in self._piper: self._piper[stem] = PiperVoice.load(info["file"])
            buf = io.BytesIO()
            with wave.open(buf, "wb") as w:
                if SynthesisConfig is not None:
                    self._piper[stem].synthesize_wav(text, w, syn_config=SynthesisConfig(length_scale=1.0 / speed))
                else:
                    self._piper[stem].synthesize_wav(text, w)
        return buf.getvalue()

    def _edge_speak(self, name, text, speed):
        import edge_tts
        rate = f"{int(round((speed - 1.0) * 100)):+d}%"
        fd, path = tempfile.mkstemp(suffix=".mp3"); os.close(fd)
        try:
            asyncio.run(edge_tts.Communicate(text, name, rate=rate).save(path))
            with open(path, "rb") as f: return f.read()
        finally:
            try: os.remove(path)
            except OSError: pass

    def _espeak_speak(self, voice, lang, text, reading, speed):
        said = text
        if lang in ("ja", "zh") and reading:   # espeak cannot read kanji / hanzi; the reading it can
            said = reading
            if lang == "zh": voice = "cmn-latn-pinyin" + (voice[voice.find("+"):] if "+" in voice else "")
        fd, path = tempfile.mkstemp(suffix=".wav"); os.close(fd)
        try:
            subprocess.run(["espeak-ng", "-v", voice, "-s", str(int(150 * speed)), "-w", path, "--", said],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=30)
            with open(path, "rb") as f: return f.read()
        finally:
            try: os.remove(path)
            except OSError: pass

# --------------------------------------------------------------------------- http
def make_handler(engines):
    class H(BaseHTTPRequestHandler):
        def log_message(self, fmt, *args):
            if os.environ.get("COACH_TTS_VERBOSE"): sys.stderr.write("tts: " + fmt % args + "\n")
        def _json(self, obj, code=200):
            body = json.dumps(obj).encode()
            self.send_response(code); self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
        def do_GET(self):
            if self.path.startswith("/health"): self._json({"ok": True, "engines": engines.engines()})
            elif self.path.startswith("/voices"): self._json({"voices": engines.voices()})
            else: self._json({"error": "not found"}, 404)
        def do_POST(self):
            if self.path.startswith("/warm"):
                try:
                    n = int(self.headers.get("Content-Length", "0"))
                    req = json.loads(self.rfile.read(n) or b"{}")
                    return self._json({"ok": engines.warm(req.get("lang", "en"))})
                except Exception as e:
                    return self._json({"error": f"{type(e).__name__}: {e}"}, 500)
            if not self.path.startswith("/speak"): return self._json({"error": "not found"}, 404)
            try:
                n = int(self.headers.get("Content-Length", "0"))
                req = json.loads(self.rfile.read(n) or b"{}")
                data, mime = engines.speak(req.get("voice", ""), req.get("lang", "en"), req.get("text", ""),
                                           req.get("reading", ""), req.get("speed", 1.0))
            except Exception as e:  # report, never crash the server
                return self._json({"error": f"{type(e).__name__}: {e}"}, 500)
            self.send_response(200); self.send_header("Content-Type", mime)
            self.send_header("Content-Length", str(len(data))); self.end_headers(); self.wfile.write(data)
    return H

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", type=int, default=5055)
    ap.add_argument("--kokoro-model"); ap.add_argument("--kokoro-voices"); ap.add_argument("--piper-dir")
    ap.add_argument("--edge", action="store_true", help="enable the ONLINE edge-tts engine")
    ap.add_argument("--exit-with-parent", action="store_true", help="quit when the process that started this server exits")
    a = ap.parse_args()
    e = Engines(a)
    if a.exit_with_parent:  # the app started us: never outlive it, even if it crashes or is killed
        parent = os.getppid()
        def watch():
            while True:
                time.sleep(2)
                if os.getppid() != parent: os._exit(0)
        threading.Thread(target=watch, daemon=True).start()
    srv = ThreadingHTTPServer(("127.0.0.1", a.port), make_handler(e))
    sys.stderr.write(f"coach_tts listening on 127.0.0.1:{a.port}  engines={e.engines()}\n")
    try: srv.serve_forever()
    except KeyboardInterrupt: pass

if __name__ == "__main__":
    main()
