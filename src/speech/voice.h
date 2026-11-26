// voice.h - "Listen". Turns text into natural speech and plays it.
//
// Neural voices come from a small local server (tools/coach_tts.py,
// started and stopped by the app) that keeps Kokoro / Piper warm. If
// that cannot run, the app falls back to espeak-ng directly - and for
// Japanese and Chinese it speaks the *reading* (hiragana / pinyin),
// because espeak-ng cannot read kanji or hanzi and would announce
// "Chinese letter" for every character.
//
// Everything slow happens on a worker thread; the UI only calls
// Speak() and Update().

#ifndef COACH_SPEECH_VOICE_H
#define COACH_SPEECH_VOICE_H

#include <atomic>
#include <condition_variable>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "audio/audio_io.h"
#include "speech/process.h"

namespace coach::speech {

struct VoiceInfo {
    std::string id;       // "kokoro:jf_alpha:jp" - engine:voice:dialect
    std::string lang;
    std::string dialect;
    std::string engine;   // kokoro | piper | edge | espeak
    std::string label;
    char gender = 'f';
};

struct SpeakRequest {
    std::string lang;
    std::string text;
    std::string reading;   // hiragana / pinyin / transliteration, "" if none
    std::string voice_id;  // "" = best available for lang
    bool slow = false;
};

class VoiceService {
public:
    enum class State { Starting, Neural, Basic, Off };

    VoiceService() = default;
    ~VoiceService();
    VoiceService(const VoiceService&) = delete;
    VoiceService& operator=(const VoiceService&) = delete;

    // data_dir: where setup-voices.sh puts models (<data_dir>/voices). exe_dir: to find tools/coach_tts.py.
    void Init(const std::string& data_dir, const std::string& exe_dir, bool online);
    void Shutdown();
    void Restart(bool online);  // after toggling the online option

    void Speak(const SpeakRequest& request);
    void Stop();
    void WarmUp(const std::string& lang);  // load a language's models in the background

    // Per frame, UI thread: starts playback of finished audio.
    void Update();

    bool Busy() const { return busy_.load() || audio_.IsPlaying(); }
    State state() const;
    std::string StatusText() const;
    std::string LastError() const;
    bool online() const { return online_; }

    std::vector<VoiceInfo> Voices(const std::string& lang) const;
    // Picks a voice for a language/dialect/gender; `index` rotates among equally good ones (for role-play casts).
    std::string ChooseVoice(const std::string& lang, const std::string& dialect, char gender, int index = 0) const;
    // True when `id` is in the current voice list.
    bool HasVoice(const std::string& id) const;

private:
    void StartServer();
    void WorkerMain();
    void FetchVoices();
    bool SynthesizeViaServer(const SpeakRequest& r, audio::Pcm* out, std::string* error);
    bool SynthesizeViaEspeak(const SpeakRequest& r, audio::Pcm* out, std::string* error);
    std::string CacheKey(const SpeakRequest& r) const;
    void SetError(const std::string& e);

    audio::AudioEngine audio_;
    ChildProcess server_;
    std::string data_dir_, exe_dir_, host_ = "127.0.0.1";
    int port_ = 5055;
    bool online_ = false;
    bool external_server_ = false;

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::thread worker_, boot_thread_;
    std::vector<std::thread> warm_threads_;
    std::atomic<bool> quit_{false};
    std::atomic<bool> busy_{false};
    std::atomic<bool> server_ok_{false};
    std::atomic<int> generation_{0};  // bumped by Stop() so stale audio is dropped

    State state_ = State::Starting;
    std::string status_, error_;
    std::vector<VoiceInfo> voices_;
    std::set<std::string> warmed_;
    std::optional<SpeakRequest> pending_;
    int pending_gen_ = 0;
    std::optional<audio::Pcm> ready_;
    int ready_gen_ = 0;
    std::list<std::pair<std::string, audio::Pcm>> cache_;  // small LRU
    bool espeak_present_ = false;
};

}  // namespace coach::speech

#endif  // COACH_SPEECH_VOICE_H
