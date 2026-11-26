#include "audio/audio_io.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef COACH_HAS_AUDIO
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_GENERATION
#define MA_NO_ENCODING
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#endif

namespace coach::audio {

namespace {
double NowSeconds() {
    using namespace std::chrono;
    return duration_cast<duration<double>>(steady_clock::now().time_since_epoch()).count();
}
}  // namespace

// ---------------------------------------------------------------------------
// WAV encoding (no dependency needed for this)
// ---------------------------------------------------------------------------

#ifdef COACH_HAS_AUDIO

// ---------------------------------------------------------------------------
// Decoding
// ---------------------------------------------------------------------------

static bool DecodeWithConfig(ma_decoder& decoder, int target_rate, Pcm* out, std::string* error) {
    ma_uint64 total_frames = 0;
    ma_decoder_get_length_in_pcm_frames(&decoder, &total_frames);
    out->sample_rate = target_rate;
    out->samples.clear();
    if (total_frames > 0) out->samples.reserve(static_cast<size_t>(total_frames));
    std::vector<float> chunk(4096);
    for (;;) {
        ma_uint64 got = 0;
        ma_result r = ma_decoder_read_pcm_frames(&decoder, chunk.data(), chunk.size(), &got);
        if (got > 0) out->samples.insert(out->samples.end(), chunk.begin(), chunk.begin() + static_cast<long>(got));
        if (r != MA_SUCCESS || got == 0) break;
        if (out->samples.size() > static_cast<size_t>(target_rate) * 3600) break;  // sanity cap: 1 hour
    }
    ma_decoder_uninit(&decoder);
    if (out->samples.empty()) {
        if (error) *error = "the audio file contains no samples";
        return false;
    }
    return true;
}

bool DecodeFile(const std::string& path, int target_rate, Pcm* out, std::string* error) {
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 1, static_cast<ma_uint32>(target_rate));
    ma_decoder decoder;
    if (ma_decoder_init_file(path.c_str(), &cfg, &decoder) != MA_SUCCESS) {
        if (error) *error = "couldn't read \"" + path + "\" (supported: WAV, MP3, FLAC)";
        return false;
    }
    return DecodeWithConfig(decoder, target_rate, out, error);
}

bool DecodeMemory(const void* data, size_t size, int target_rate, Pcm* out, std::string* error) {
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 1, static_cast<ma_uint32>(target_rate));
    ma_decoder decoder;
    if (ma_decoder_init_memory(data, size, &cfg, &decoder) != MA_SUCCESS) {
        if (error) *error = "couldn't decode the audio data";
        return false;
    }
    return DecodeWithConfig(decoder, target_rate, out, error);
}

// ---------------------------------------------------------------------------
// Playback (speaker output for the Listen buttons). There is no microphone
// code in this app: it never records you.
// ---------------------------------------------------------------------------

struct AudioEngine::Impl {
    // A context restricted to real audio systems: without this miniaudio
    // silently falls back to a "null" device that plays to nowhere.
    ma_context context{};
    bool context_init = false;

    ma_device playback{};
    bool playback_init = false;
    std::shared_ptr<const std::vector<float>> play_data;
    std::atomic<uint64_t> play_pos{0};
    std::atomic<bool> play_active{false};
};

static void PlaybackCallback(ma_device* device, void* output, const void*, ma_uint32 frames) {
    auto* impl = static_cast<AudioEngine::Impl*>(device->pUserData);
    float* out = static_cast<float*>(output);
    auto data = impl->play_data;
    uint64_t pos = impl->play_pos.load();
    ma_uint32 i = 0;
    if (data && impl->play_active.load()) {
        for (; i < frames && pos < data->size(); ++i, ++pos) out[i] = (*data)[static_cast<size_t>(pos)];
        impl->play_pos.store(pos);
        if (pos >= data->size()) impl->play_active.store(false);
    }
    for (; i < frames; ++i) out[i] = 0.0f;
}

AudioEngine::AudioEngine() : impl_(new Impl) {}

static bool EnsureContext(AudioEngine::Impl* impl) {
    if (impl->context_init) return true;
    const ma_backend backends[] = {ma_backend_wasapi, ma_backend_dsound, ma_backend_winmm, ma_backend_coreaudio,
                                   ma_backend_pulseaudio, ma_backend_alsa, ma_backend_jack};
    ma_context_config cfg = ma_context_config_init();
    if (ma_context_init(backends, sizeof(backends) / sizeof(backends[0]), &cfg, &impl->context) != MA_SUCCESS) return false;
    impl->context_init = true;
    return true;
}

AudioEngine::~AudioEngine() {
    if (impl_->playback_init) ma_device_uninit(&impl_->playback);
    if (impl_->context_init) ma_context_uninit(&impl_->context);
}

bool AudioEngine::Play(const Pcm& pcm, std::string* error) {
    StopPlayback();
    if (pcm.samples.empty()) return false;
    if (impl_->playback_init) {
        ma_device_uninit(&impl_->playback);
        impl_->playback_init = false;
    }
    impl_->play_data = std::make_shared<const std::vector<float>>(pcm.samples);
    impl_->play_pos = 0;
    impl_->play_active = true;

    if (!EnsureContext(impl_.get())) {
        impl_->play_active = false;
        if (error) *error = "No audio system found (PulseAudio/PipeWire or ALSA).";
        return false;
    }
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 1;
    cfg.sampleRate = static_cast<ma_uint32>(pcm.sample_rate);
    cfg.dataCallback = PlaybackCallback;
    cfg.pUserData = impl_.get();
    if (ma_device_init(&impl_->context, &cfg, &impl_->playback) != MA_SUCCESS) {
        impl_->play_active = false;
        if (error) *error = "No audio output found.";
        return false;
    }
    impl_->playback_init = true;
    if (ma_device_start(&impl_->playback) != MA_SUCCESS) {
        impl_->play_active = false;
        if (error) *error = "Audio output couldn't be started.";
        return false;
    }
    return true;
}

void AudioEngine::StopPlayback() {
    impl_->play_active = false;
    if (impl_->playback_init) ma_device_stop(&impl_->playback);
}

bool AudioEngine::IsPlaying() const { return impl_->play_active.load(); }

#else  // ---------------------------- built without miniaudio ----------------------------

static const char* kNoAudio = "This build has no audio support (miniaudio.h was missing at build time).";

bool DecodeFile(const std::string&, int, Pcm*, std::string* error) { if (error) *error = kNoAudio; return false; }
bool DecodeMemory(const void*, size_t, int, Pcm*, std::string* error) { if (error) *error = kNoAudio; return false; }

struct AudioEngine::Impl {};
AudioEngine::AudioEngine() : impl_(new Impl) {}
AudioEngine::~AudioEngine() = default;
bool AudioEngine::Play(const Pcm&, std::string* error) { if (error) *error = kNoAudio; return false; }
void AudioEngine::StopPlayback() {}
bool AudioEngine::IsPlaying() const { return false; }

#endif

}  // namespace coach::audio
