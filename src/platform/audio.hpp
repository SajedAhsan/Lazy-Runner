#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lr {

struct WavSound {
    std::vector<int16_t> samples; // mono 44100 Hz
};

bool loadWav16FromMemory(const uint8_t* data, size_t size, WavSound& out, std::string& error,
                         int targetRate = 44100, const std::string& label = "WAV");

class AudioMixer {
public:
    static constexpr int SAMPLE_RATE = 44100;
    static constexpr int NUM_BUFFERS = 4;
    static constexpr int BUFFER_SAMPLES = 1024; // ~23.2 ms per buffer
    static constexpr int MAX_VOICES = 16;

    AudioMixer();
    ~AudioMixer();

    AudioMixer(const AudioMixer&) = delete;
    AudioMixer& operator=(const AudioMixer&) = delete;

    bool init();
    void shutdown();

    int addSound(WavSound sound);
    void playSfx(int id, float volume = 0.8f);
    void playMusic(int id, float volume = 0.35f);
    void stopMusic();
    void setMuted(bool muted) { muted_ = muted; }
    bool isMuted() const { return muted_; }
    void update();

private:
    struct Voice {
        bool active = false;
        int soundId = -1;
        size_t pos = 0;
        float volume = 1.0f;
    };

    void fillBuffer(int16_t* dst, int count);

    void* waveOut_ = nullptr;
    void* headers_ = nullptr;
    std::vector<std::vector<int16_t>> buffers_;
    std::vector<WavSound> sounds_;
    Voice voices_[MAX_VOICES];
    int musicId_ = -1;
    size_t musicPos_ = 0;
    float musicVolume_ = 0.35f;
    bool muted_ = false;
    bool ok_ = false;
};

} // namespace lr
