#!/usr/bin/env python3
"""Stand-in for `ollama serve`: same HTTP protocol, canned structured replies.
Picks the reply by the `title` of the JSON schema the app sends in `format`."""
import json, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

LOG = open("/tmp/mock_ollama.log", "a")
def P(t, r="", m=""): return {"text": t, "reading": r, "meaning": m}

def reply(title, system, user, schema):
    ja = "Japanese" in system.split("\n")[0]
    zh = "Chinese" in system.split("\n")[0]
    de = "German" in system.split("\n")[0]
    if title == "chat_reply":
        if ja:
            first = user.startswith("[OPEN]")
            check = {"status": "none"} if first else {"status": "fixed", "corrected": "私は学生です。", "corrected_reading": "わたしはがくせいです。", "meaning": "I am a student.",
                     "mistakes": [{"wrong": "私は学生", "right": "私は学生です", "why": "Polite sentences end with です."}], "tip": "Add です to be polite."}
            return {"check": {"corrected": "", "corrected_reading": "", "meaning": "", "mistakes": [], "tip": "", **check} if first else check,
                    "reply": P("はじめまして。お名前は何ですか？", "はじめまして。おなまえはなんですか？", "Nice to meet you. What is your name?"),
                    "suggestions": [P("わたしはサムです。", "わたしはサムです。", "I am Sam."), P("わかりません。", "わかりません。", "I don't understand."), P("もういちどおねがいします。", "もういちどおねがいします。", "Once more, please.")]}
        return {"check": {"status": "fixed", "corrected": "I went to the market yesterday.", "corrected_reading": "", "meaning": "",
                          "mistakes": [{"wrong": "I go to market", "right": "I went to the market", "why": "Use the past tense for yesterday."}], "tip": "Remember the article before market."},
                "reply": P("Nice! What did you buy at the market?", "", ""),
                "suggestions": [P("I bought some fruit.", "", ""), P("I bought vegetables.", "", "")]}
    if title == "lesson":
        return {"intro": "In this lesson you learn to greet people and say your name, which is the first thing you need in any conversation.",
                "phrases": [dict(P("おはようございます", "おはようございます", "Good morning"), note="Polite; used until about 10am."),
                            dict(P("こんばんは", "こんばんは", "Good evening"), note="Used after sunset."),
                            dict(P("はじめまして", "はじめまして", "Nice to meet you"), note="Said the first time you meet."),
                            dict(P("わたしは…です", "わたしは…です", "I am …"), note="Fill in your name."),
                            dict(P("よろしくおねがいします", "よろしくおねがいします", "Pleased to meet you"), note="Say it after your name.")],
                "sound_tip": "Long vowels matter: おはよう is 'ohayō' with a long o. Hold the sound twice as long.",
                "grammar": {"title": "A は B です", "explanation": "は marks the topic and です makes the sentence polite. 'わたしはサムです' means 'As for me, I am Sam'. The particle は is written with は but pronounced 'wa'.",
                            "examples": [P("わたしは学生です。", "わたしはがくせいです。", "I am a student."), P("これはほんです。", "これはほんです。", "This is a book.")]},
                "dialogue": [dict(P("はじめまして。わたしはサムです。", "はじめまして。わたしはサムです。", "Nice to meet you. I am Sam."), speaker="A"),
                             dict(P("はじめまして。ゆいです。", "はじめまして。ゆいです。", "Nice to meet you. I am Yui."), speaker="B"),
                             dict(P("よろしくおねがいします。", "よろしくおねがいします。", "Pleased to meet you."), speaker="A"),
                             dict(P("こちらこそ。", "こちらこそ。", "Likewise."), speaker="B")],
                "try_it": "Introduce yourself: say はじめまして, then わたしは and your name, then よろしくおねがいします."}
    if title == "quiz_set":
        return {"topic": "Greetings", "items": [
            {"type": "choice", "prompt": "How do you say 'Good morning' politely?", "reading": "", "options": ["おはようございます", "こんばんは", "さようなら", "ありがとう"], "answer": 0, "accepted": [], "explanation": "おはようございます is the polite morning greeting."},
            {"type": "choice", "prompt": "What does 'はじめまして' mean?", "reading": "", "options": ["Goodbye", "Nice to meet you", "Thank you", "Excuse me"], "answer": 1, "accepted": [], "explanation": "You say it the first time you meet someone."},
            {"type": "type", "prompt": "Translate: I am Sam.", "reading": "", "options": [], "answer": -1, "accepted": ["わたしはサムです", "私はサムです"], "explanation": "は marks the topic, です is the polite ending."},
            {"type": "choice", "prompt": "Which particle marks the topic?", "reading": "", "options": ["を", "は", "に", "で"], "answer": 1, "accepted": [], "explanation": "は (pronounced wa) marks the topic."},
            {"type": "choice", "prompt": "'Good evening' is…", "reading": "", "options": ["おはよう", "こんにちは", "こんばんは", "おやすみ"], "answer": 2, "accepted": [], "explanation": "こんばんは is used in the evening."}]}
    if title == "answer":
        return {"answer": "は marks the topic of the sentence (what you are talking about), while が marks the subject, often new information. At your level, use は when introducing yourself.",
                "examples": [P("わたしは学生です。", "わたしはがくせいです。", "I am a student."), P("ねこがいます。", "ねこがいます。", "There is a cat.")],
                "watch_out": "Beginners often use が when introducing themselves; it sounds abrupt.", "follow_ups": ["When do I use が?", "How do I say 'this is'?"]}
    if title == "scene_turn":
        names = schema["properties"]["turns"]["items"]["properties"]["speaker"]["enum"]
        first = user.startswith("[OPEN SCENE]")
        turns = [dict(speaker=names[0], **P("いらっしゃいませ！", "いらっしゃいませ！", "Welcome!")),
                 dict(speaker=names[-1], **P("ここはおいしいですよ。", "ここはおいしいですよ。", "It's tasty here."))]
        check = {"status": "none", "corrected": "", "corrected_reading": "", "meaning": "", "mistakes": [], "tip": ""} if first else \
                {"status": "ok", "corrected": "", "corrected_reading": "", "meaning": "", "mistakes": [], "tip": ""}
        return {"check": check, "turns": turns, "suggestions": [P("コーヒーをください。", "コーヒーをください。", "Coffee, please."), P("メニューをおねがいします。", "メニューをおねがいします。", "The menu, please.")]}
    if title == "review":
        return {"summary": "You handled the order well and kept the conversation going.", "went_well": ["Polite endings", "Good use of ください"],
                "to_improve": [{"wrong": "コーヒー", "right": "コーヒーをください", "why": "Add the request ending."}],
                "useful_phrases": [P("おすすめは何ですか？", "おすすめはなんですか？", "What do you recommend?")], "next_step": "Practise counting items (ひとつ、ふたつ)."}
    if title == "casting":
        n = schema["properties"]["personas"]["minItems"]
        base = [("ゆい", "Barista", "friendly and quick", "f", "polite"), ("けんた", "A friend", "relaxed and funny", "m", "casual"), ("みなみ", "Cashier", "efficient", "f", "polite")]
        return {"your_role": "a customer", "setting": "A busy café at lunchtime.", "personas": [dict(name=b[0], role=b[1], personality=b[2], gender=b[3], formality=b[4]) for b in base[:n]]}
    return {"text": "ok"}

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        body = json.dumps({"models": [{"name": "llama3.2:3b"}, {"name": "qwen2.5:7b"}]}).encode()
        self.send_response(200); self.send_header("Content-Type", "application/json"); self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0")); req = json.loads(self.rfile.read(n))
        msgs = req["messages"]; system = msgs[0]["content"]; user = msgs[-1]["content"]
        fmt = req.get("format")
        LOG.write(json.dumps({"fmt_title": fmt.get("title") if isinstance(fmt, dict) else fmt, "n_msgs": len(msgs), "user": user[:80], "opts": req.get("options")}) + "\n"); LOG.flush()
        if isinstance(fmt, dict): text = json.dumps(reply(fmt.get("title"), system, user, fmt), ensure_ascii=False)
        else: text = "plain reply"
        self.send_response(200); self.send_header("Content-Type", "application/x-ndjson"); self.send_header("Transfer-Encoding", "chunked"); self.end_headers()
        def chunk(b): self.wfile.write(f"{len(b):x}\r\n".encode() + b + b"\r\n"); self.wfile.flush()
        time.sleep(0.4)
        for i in range(0, len(text), 14):
            chunk((json.dumps({"message": {"role": "assistant", "content": text[i:i+14]}, "done": False}, ensure_ascii=False) + "\n").encode()); time.sleep(0.02)
        chunk((json.dumps({"message": {"role": "assistant", "content": ""}, "done": True}) + "\n").encode())
        self.wfile.write(b"0\r\n\r\n")

if __name__ == "__main__":
    ThreadingHTTPServer(("127.0.0.1", 11434), H).serve_forever()
