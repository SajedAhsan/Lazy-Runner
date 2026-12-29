#define NOMINMAX
#include "audio.hpp"

#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <cstring>

namespace lr {

namespace {

uint16_t readU16(const uint8_t* p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

uint32_t readU32(const uint8_t* p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

int16_t readS16(const uint8_t* p) {
    return (int16_t)readU16(p);
}

int clampSample(int v) {
    if (v < -32768) return -32768;
    if (v > 32767) return 32767;
    return v;
}

} // namespace

bool loadWav16FromMemory(const uint8_t* data, size_t size, WavSound& out, std::string& error,
                         int targetRate, const std::string& label) {
    if (!data || size < 12) {
        error = "Invalid WAV (too small): " + label;
        return false;
    }
    if (std::memcmp(data, "RIFF", 4) != 0 || std::memcmp(data + 8, "WAVE", 4) != 0) {
        error = "Invalid WAV (missing RIFF/WAVE header): " + label;
        return false;
    }

    bool hasFmt = false;
    bool hasData = false;
    uint16_t audioFormat = 0;
    uint16_t channels = 0;
    uint32_t sampleRate = 0;
    uint16_t bitsPerSample = 0;
    const uint8_t* pcmPtr = nullptr;
    uint32_t pcmBytes = 0;

    size_t pos = 12;
    while (pos + 8 <= size) {
        const char* id = reinterpret_cast<const char*>(data + pos);
        uint32_t chunkSize = readU32(data + pos + 4);
        pos += 8;
        if (pos + chunkSize > size) {
            error = "Truncated WAV chunk: " + label;
            return false;
        }
        if (std::memcmp(id, "fmt ", 4) == 0 && chunkSize >= 16) {
            audioFormat = readU16(data + pos + 0);
            channels = readU16(data + pos + 2);
            sampleRate = readU32(data + pos + 4);
            bitsPerSample = readU16(data + pos + 14);
            hasFmt = true;
        } else if (std::memcmp(id, "data", 4) == 0) {
            pcmPtr = data + pos;
            pcmBytes = chunkSize;
            hasData = true;
        }
        pos += chunkSize + (chunkSize & 1u); // chunks are word-aligned
    }

    if (!hasFmt || !hasData) {
        error = "Invalid WAV (missing fmt or data chunk): " + label;
        return false;
    }
    if (audioFormat != 1 || bitsPerSample != 16 || (channels != 1 && channels != 2) || sampleRate == 0) {
        error = "Unsupported WAV (expected 16-bit PCM mono/stereo): " + label;
        return false;
    }

    size_t bytesPerFrame = (size_t)channels * 2u;
    size_t frameCount = pcmBytes / bytesPerFrame;
    std::vector<int16_t> mono(frameCount, 0);
    for (size_t i = 0; i < frameCount; ++i) {
        const uint8_t* fp = pcmPtr + i * bytesPerFrame;
        if (channels == 1) {
            mono[i] = readS16(fp);
        } else {
            int l = readS16(fp);
            int r = readS16(fp + 2);
            mono[i] = (int16_t)((l + r) / 2);
        }
    }

    if ((int)sampleRate == targetRate || frameCount == 0) {
        out.samples = std::move(mono);
        return true;
    }

    // Linear resample to mixer sample rate.
    double ratio = (double)sampleRate / (double)targetRate;
    size_t outCount = (size_t)((double)frameCount / ratio);
    out.samples.resize(outCount);
    for (size_t i = 0; i < outCount; ++i) {
        double srcPos = (double)i * ratio;
        size_t idx0 = (size_t)srcPos;
        size_t idx1 = std::min(idx0 + 1, frameCount - 1);
        double frac = srcPos - (double)idx0;
        double v = mono[idx0] * (1.0 - frac) + mono[idx1] * frac;
        out.samples[i] = (int16_t)clampSample((int)(v + 0.5));
    }
    return true;
}

AudioMixer::AudioMixer() = default;

AudioMixer::~AudioMixer() {
    shutdown();
}

bool AudioMixer::init() {
    shutdown();

    WAVEFORMATEX wfx = {};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = SAMPLE_RATE;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = (WORD)(wfx.nChannels * (wfx.wBitsPerSample / 8));
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    HWAVEOUT hwo = nullptr;
    if (waveOutOpen(&hwo, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        ok_ = false;
        return false;
    }

    WAVEHDR* hdrs = new WAVEHDR[NUM_BUFFERS];
    std::memset(hdrs, 0, sizeof(WAVEHDR) * NUM_BUFFERS);
    buffers_.assign(NUM_BUFFERS, std::vector<int16_t>(BUFFER_SAMPLES, 0));

    for (int i = 0; i < NUM_BUFFERS; ++i) {
        hdrs[i].lpData = reinterpret_cast<LPSTR>(buffers_[i].data());
        hdrs[i].dwBufferLength = (DWORD)(BUFFER_SAMPLES * sizeof(int16_t));
        waveOutPrepareHeader(hwo, &hdrs[i], sizeof(WAVEHDR));
        fillBuffer(buffers_[i].data(), BUFFER_SAMPLES);
        waveOutWrite(hwo, &hdrs[i], sizeof(WAVEHDR));
    }

    waveOut_ = hwo;
    headers_ = hdrs;
    ok_ = true;
    return true;
}

void AudioMixer::shutdown() {
    if (waveOut_) {
        HWAVEOUT hwo = (HWAVEOUT)waveOut_;
        waveOutReset(hwo);
        if (headers_) {
            WAVEHDR* hdrs = (WAVEHDR*)headers_;
            for (int i = 0; i < NUM_BUFFERS; ++i) {
                waveOutUnprepareHeader(hwo, &hdrs[i], sizeof(WAVEHDR));
            }
            delete[] hdrs;
            headers_ = nullptr;
        }
        waveOutClose(hwo);
        waveOut_ = nullptr;
    }
    buffers_.clear();
    ok_ = false;
}

int AudioMixer::addSound(WavSound sound) {
    sounds_.push_back(std::move(sound));
    return (int)sounds_.size() - 1;
}

void AudioMixer::playSfx(int id, float volume) {
    if (id < 0 || id >= (int)sounds_.size()) return;
    if (sounds_[id].samples.empty()) return;

    int slot = -1;
    for (int i = 0; i < MAX_VOICES; ++i) {
        if (!voices_[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        // Steal oldest (furthest progressed) voice if all slots are busy.
        slot = 0;
        for (int i = 1; i < MAX_VOICES; ++i) {
            if (voices_[i].pos > voices_[slot].pos) slot = i;
        }
    }
    voices_[slot].active = true;
    voices_[slot].soundId = id;
    voices_[slot].pos = 0;
    voices_[slot].volume = volume;
}

void AudioMixer::playMusic(int id, float volume) {
    if (id < 0 || id >= (int)sounds_.size()) {
        musicId_ = -1;
        musicPos_ = 0;
        return;
    }
    musicId_ = id;
    musicPos_ = 0;
    musicVolume_ = volume;
}

void AudioMixer::stopMusic() {
    musicId_ = -1;
    musicPos_ = 0;
}

void AudioMixer::fillBuffer(int16_t* dst, int count) {
    if (muted_) {
        std::memset(dst, 0, (size_t)count * sizeof(int16_t));
        // Still advance music/voices cleanly so playback stays seamless on unmute.
        if (musicId_ >= 0 && musicId_ < (int)sounds_.size() && !sounds_[musicId_].samples.empty()) {
            musicPos_ = (musicPos_ + (size_t)count) % sounds_[musicId_].samples.size();
        }
        for (int v = 0; v < MAX_VOICES; ++v) {
            if (!voices_[v].active) continue;
            voices_[v].pos += (size_t)count;
            if (voices_[v].pos >= sounds_[voices_[v].soundId].samples.size()) {
                voices_[v].active = false;
            }
        }
        return;
    }

    for (int i = 0; i < count; ++i) {
        int mix = 0;

        if (musicId_ >= 0 && musicId_ < (int)sounds_.size()) {
            const auto& ms = sounds_[musicId_].samples;
            if (!ms.empty()) {
                mix += (int)((float)ms[musicPos_] * musicVolume_);
                ++musicPos_;
                if (musicPos_ >= ms.size()) musicPos_ = 0;
            }
        }

        for (int v = 0; v < MAX_VOICES; ++v) {
            if (!voices_[v].active) continue;
            const auto& s = sounds_[voices_[v].soundId].samples;
            if (voices_[v].pos < s.size()) {
                mix += (int)((float)s[voices_[v].pos] * voices_[v].volume);
                ++voices_[v].pos;
            }
            if (voices_[v].pos >= s.size()) {
                voices_[v].active = false;
            }
        }

        dst[i] = (int16_t)clampSample(mix);
    }
}

void AudioMixer::update() {
    if (!ok_ || !waveOut_ || !headers_) return;
    HWAVEOUT hwo = (HWAVEOUT)waveOut_;
    WAVEHDR* hdrs = (WAVEHDR*)headers_;

    for (int i = 0; i < NUM_BUFFERS; ++i) {
        if (hdrs[i].dwFlags & WHDR_DONE) {
            fillBuffer(buffers_[i].data(), BUFFER_SAMPLES);
            waveOutWrite(hwo, &hdrs[i], sizeof(WAVEHDR));
        }
    }
}

} // namespace lr
