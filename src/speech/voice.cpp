#include "speech/voice.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>

#include "json.hpp"
#include "llm/http_client.h"

namespace coach::speech {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {
constexpr size_t kCacheEntries = 48;

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::map<std::string, std::string> ReadConf(const fs::path& path) {
    std::map<std::string, std::string> kv;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        kv[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return kv;
}

std::string FindScript(const std::string& exe_dir) {
    if (const char* s = std::getenv("COACH_TTS_SCRIPT"); s && *s && fs::exists(s)) return s;
    for (const char* rel : {"tools/coach_tts.py", "../tools/coach_tts.py", "../../tools/coach_tts.py",
                            "../share/communication-coach/coach_tts.py"}) {
        fs::path p = fs::path(exe_dir) / rel;
        std::error_code ec;
        if (fs::exists(p, ec)) return fs::weakly_canonical(p, ec).string();
    }
    return "";
}
}  // namespace

VoiceService::~VoiceService() { Shutdown(); }

void VoiceService::Init(const std::string& data_dir, const std::string& exe_dir, bool online) {
    data_dir_ = data_dir;
    exe_dir_ = exe_dir;
    online_ = online;
    espeak_present_ = ExecutableExists("espeak-ng");
    quit_ = false;
    worker_ = std::thread(&VoiceService::WorkerMain, this);
    boot_thread_ = std::thread([this] { StartServer(); });
}

void VoiceService::Shutdown() {
    quit_ = true;
    cv_.notify_all();
    if (boot_thread_.joinable()) boot_thread_.join();
    for (auto& t : warm_threads_) if (t.joinable()) t.join();
    warm_threads_.clear();
    if (worker_.joinable()) worker_.join();
    server_.Stop();
    audio_.StopPlayback();
}

void VoiceService::Restart(bool online) {
    std::string d = data_dir_, e = exe_dir_;
    Shutdown();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        state_ = State::Starting; voices_.clear(); warmed_.clear(); pending_.reset(); ready_.reset();
    }
    server_ok_ = false;
    Init(d, e, online);
}

void VoiceService::SetError(const std::string& e) {
    std::lock_guard<std::mutex> lock(mutex_);
    error_ = e;
}
std::string VoiceService::LastError() const { std::lock_guard<std::mutex> lock(mutex_); return error_; }
VoiceService::State VoiceService::state() const { std::lock_guard<std::mutex> lock(mutex_); return state_; }

std::string VoiceService::StatusText() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

// Launches (or connects to) the voice server, then loads the voice list.
void VoiceService::StartServer() {
    auto set_status = [this](State s, const std::string& text) {
        std::lock_guard<std::mutex> lock(mutex_);
        state_ = s; status_ = text;
    };
    set_status(State::Starting, "Starting voice engine...");

    // An already-running server (COACH_TTS_URL=host:port) is used as-is.
    if (const char* url = std::getenv("COACH_TTS_URL"); url && *url) {
        std::string u = url;
        size_t colon = u.rfind(':');
        if (colon != std::string::npos) { host_ = u.substr(0, colon); port_ = std::atoi(u.c_str() + colon + 1); }
        external_server_ = true;
    } else {
        fs::path voices_dir = fs::path(data_dir_) / "voices";
        auto conf = ReadConf(voices_dir / "tts.conf");
        std::string python = conf.count("python") ? conf["python"] : "";
        if (python.empty() || !fs::exists(python)) python = "python3";
        std::string script = FindScript(exe_dir_);
        if (conf.count("port")) port_ = std::atoi(conf["port"].c_str());
        if (script.empty() || !ExecutableExists(python)) {
            std::lock_guard<std::mutex> lock(mutex_);
            state_ = espeak_present_ ? State::Basic : State::Off;
            status_ = espeak_present_ ? "Basic voice only (voice engine files not found)" : "No voice engine installed";
            return;
        }
        std::vector<std::string> argv = {python, script, "--port", std::to_string(port_), "--exit-with-parent"};
        auto add = [&](const char* flag, const char* key) {
            if (conf.count(key) && !conf[key].empty()) { argv.push_back(flag); argv.push_back(conf[key]); }
        };
        add("--kokoro-model", "kokoro_model");
        add("--kokoro-voices", "kokoro_voices");
        add("--piper-dir", "piper_dir");
        if (online_) argv.push_back("--edge");
        std::string err;
        if (!server_.Start(argv, &err)) {
            SetError(err);
            set_status(espeak_present_ ? State::Basic : State::Off, "Basic voice only (could not start the voice engine)");
            return;
        }
    }

    // Wait up to ~25 s for it to answer.
    for (int i = 0; i < 100 && !quit_.load(); ++i) {
        std::string body, err;
        if (llm::http::Get(host_, port_, "/health", body, err)) { server_ok_ = true; break; }
        if (!external_server_ && !server_.Alive()) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    if (!server_ok_.load()) {
        set_status(espeak_present_ ? State::Basic : State::Off,
                   espeak_present_ ? "Basic voice only (voice engine did not start)" : "No voice engine available");
        return;
    }
    FetchVoices();
}

void VoiceService::FetchVoices() {
    std::string body, err;
    if (!llm::http::Get(host_, port_, "/voices", body, err)) return;
    json j = json::parse(body, nullptr, false);
    std::vector<VoiceInfo> v;
    bool neural = false;
    if (j.is_object() && j.contains("voices") && j["voices"].is_array()) {
        for (const json& e : j["voices"]) {
            VoiceInfo i;
            i.id = e.value("id", ""); i.lang = e.value("lang", ""); i.dialect = e.value("dialect", "");
            i.engine = e.value("engine", ""); i.label = e.value("label", "");
            std::string g = e.value("gender", "f"); i.gender = g == "m" ? 'm' : 'f';
            if (i.engine != "espeak") neural = true;
            v.push_back(std::move(i));
        }
    }
    std::lock_guard<std::mutex> lock(mutex_);
    voices_ = std::move(v);
    state_ = neural ? State::Neural : State::Basic;
    status_ = neural ? "Natural voices ready" : "Basic voices only - run scripts/setup-voices.sh for natural ones";
}

std::vector<VoiceInfo> VoiceService::Voices(const std::string& lang) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<VoiceInfo> out;
    for (const VoiceInfo& v : voices_) if (v.lang == lang) out.push_back(v);
    return out;
}

bool VoiceService::HasVoice(const std::string& id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const VoiceInfo& v : voices_) if (v.id == id) return true;
    return false;
}

// Prefers natural engines over the robotic one, the requested dialect over others, and the
// requested gender; `index` walks through the equally good candidates.
std::string VoiceService::ChooseVoice(const std::string& lang, const std::string& dialect, char gender, int index) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<const VoiceInfo*> c;
    for (const VoiceInfo& v : voices_) if (v.lang == lang) c.push_back(&v);
    if (c.empty()) return "";
    auto score = [&](const VoiceInfo* v) {
        int s = 0;
        if (v->engine != "espeak") s += 100;
        if (v->engine == "edge") s -= 20;  // online voices only win when nothing local matches the dialect
        if (v->dialect == dialect) s += 40;
        if (v->gender == gender) s += 10;
        return s;
    };
    std::stable_sort(c.begin(), c.end(), [&](auto* a, auto* b) { return score(a) > score(b); });
    int best = score(c[0]);
    size_t ties = 0;
    while (ties < c.size() && score(c[ties]) == best) ++ties;
    return c[static_cast<size_t>(index) % ties]->id;
}

void VoiceService::WarmUp(const std::string& lang) {
    if (!server_ok_.load()) {
        // The server may still be starting; try again shortly from a helper thread.
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ != State::Starting) return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (warmed_.count(lang)) return;
        warmed_.insert(lang);
    }
    warm_threads_.emplace_back([this, lang] {
        for (int i = 0; i < 120 && !quit_.load() && !server_ok_.load(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(250));
        if (!server_ok_.load() || quit_.load()) return;
        std::string out, err;
        json body = {{"lang", lang}};
        llm::http::PostStreaming(host_, port_, "/warm", body.dump(), "application/json",
                                 [&](const std::string& c) { out += c; }, [this] { return quit_.load(); }, err);
    });
}

std::string VoiceService::CacheKey(const SpeakRequest& r) const {
    return r.voice_id + "|" + (r.slow ? "s" : "n") + "|" + r.text + "|" + r.reading;
}

void VoiceService::Speak(const SpeakRequest& request) {
    if (request.text.empty()) return;
    audio_.StopPlayback();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_ = request;
        pending_gen_ = generation_.load();
        ready_.reset();
        busy_ = true;
    }
    cv_.notify_all();
}

void VoiceService::Stop() {
    ++generation_;
    audio_.StopPlayback();
    std::lock_guard<std::mutex> lock(mutex_);
    pending_.reset();
    ready_.reset();
    busy_ = false;
}

void VoiceService::Update() {
    std::optional<audio::Pcm> pcm;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (ready_ && ready_gen_ == generation_.load()) pcm = std::move(ready_);
        ready_.reset();
    }
    if (pcm) {
        std::string err;
        if (!audio_.Play(*pcm, &err)) SetError(err);
    }
}

void VoiceService::WorkerMain() {
    while (!quit_.load()) {
        SpeakRequest req;
        int gen = 0;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return quit_.load() || pending_.has_value(); });
            if (quit_.load()) return;
            req = *pending_;
            gen = pending_gen_;
            pending_.reset();
        }
        audio::Pcm pcm;
        std::string err;
        bool ok = false;
        const std::string key = CacheKey(req);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto it = cache_.begin(); it != cache_.end(); ++it) {
                if (it->first == key) { pcm = it->second; ok = true; cache_.splice(cache_.begin(), cache_, it); break; }
            }
        }
        if (!ok) {
            ok = server_ok_.load() ? SynthesizeViaServer(req, &pcm, &err) : false;
            if (!ok && espeak_present_) {
                std::string server_err = err;
                ok = SynthesizeViaEspeak(req, &pcm, &err);
                if (!ok && !server_err.empty()) err = server_err;
            }
            if (ok) {
                std::lock_guard<std::mutex> lock(mutex_);
                cache_.emplace_front(key, pcm);
                while (cache_.size() > kCacheEntries) cache_.pop_back();
            }
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (ok && gen == generation_.load() && !pending_) { ready_ = std::move(pcm); ready_gen_ = gen; }
            if (!ok) error_ = err.empty() ? "Could not synthesise speech" : err;
            else error_.clear();
            if (!pending_) busy_ = false;
        }
    }
}

bool VoiceService::SynthesizeViaServer(const SpeakRequest& r, audio::Pcm* out, std::string* error) {
    json body = {{"voice", r.voice_id}, {"lang", r.lang}, {"text", r.text}, {"reading", r.reading}, {"speed", r.slow ? 0.7 : 1.0}};
    std::string response, err;
    bool ok = llm::http::PostStreaming(host_, port_, "/speak", body.dump(), "application/json",
                                       [&](const std::string& c) { response += c; }, [this] { return quit_.load(); }, err);
    if (!ok) {
        // The body of an error response is a JSON {"error": ...}
        json j = json::parse(response, nullptr, false);
        *error = (j.is_object() && j.contains("error")) ? j["error"].get<std::string>() : err;
        return false;
    }
    std::string derr;
    if (!audio::DecodeMemory(response.data(), response.size(), 24000, out, &derr)) {
        *error = "could not decode the voice audio: " + derr;
        return false;
    }
    return true;
}

// Direct espeak-ng. For ja/zh it says the reading, never the kanji/hanzi.
bool VoiceService::SynthesizeViaEspeak(const SpeakRequest& r, audio::Pcm* out, std::string* error) {
    std::string voice = "en-us";
    std::string said = r.text;
    const std::string& l = r.lang;
    if (l == "de") voice = "de"; else if (l == "fr") voice = "fr"; else if (l == "es") voice = "es"; else if (l == "it") voice = "it";
    else if (l == "pt") voice = "pt-br"; else if (l == "ru") voice = "ru"; else if (l == "ja") voice = "ja"; else if (l == "zh") voice = "cmn";
    if ((l == "ja" || l == "zh") && !r.reading.empty()) {
        said = r.reading;
        if (l == "zh") voice = "cmn-latn-pinyin";
    }
    for (char& c : said) if (c == '\n') c = ' ';
    std::error_code ec;
    fs::path tmp = fs::temp_directory_path(ec) / ("coach-espeak-" + std::to_string(std::random_device{}()) + ".wav");
    std::string run_out, run_err;
    if (!RunCapture({"espeak-ng", "-v", voice, "-s", r.slow ? "110" : "150", "-w", tmp.string(), "--", said}, &run_out, &run_err, 20.0)) {
        *error = "espeak-ng failed: " + run_err;
        fs::remove(tmp, ec);
        return false;
    }
    bool ok = audio::DecodeFile(tmp.string(), 22050, out, error);
    fs::remove(tmp, ec);
    return ok;
}

}  // namespace coach::speech
