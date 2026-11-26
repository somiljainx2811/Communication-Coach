// audio_io.h - speaker playback and WAV/MP3/FLAC decoding, on top of
// miniaudio (a single header; PulseAudio/PipeWire, ALSA or JACK are loaded
// at runtime, nothing extra to link). Used by the Listen buttons only:
// this app has no microphone code.
//
// Everything is mono float samples. If the build has no miniaudio
// (COACH_HAS_AUDIO undefined) every call fails gracefully with a message.

#ifndef COACH_AUDIO_AUDIO_IO_H
#define COACH_AUDIO_AUDIO_IO_H

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace coach::audio {

struct Pcm {
    std::vector<float> samples;  // mono, -1..1
    int sample_rate = 16000;
    double Seconds() const { return sample_rate > 0 ? static_cast<double>(samples.size()) / sample_rate : 0.0; }
};

// Decodes a WAV/MP3/FLAC file or in-memory buffer to mono float at `target_rate`.
bool DecodeFile(const std::string& path, int target_rate, Pcm* out, std::string* error);
bool DecodeMemory(const void* data, size_t size, int target_rate, Pcm* out, std::string* error);

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool Play(const Pcm& pcm, std::string* error);  // starts immediately, replacing anything playing
    void StopPlayback();
    bool IsPlaying() const;

    struct Impl;  // implementation detail (public only so the audio callback can name it)

private:
    std::unique_ptr<Impl> impl_;
};

}  // namespace coach::audio

#endif  // COACH_AUDIO_AUDIO_IO_H
