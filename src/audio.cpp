#include "audio.h"
#include "math_utils.h"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>

namespace vb {

namespace {
constexpr int kSampleRate = 44100;
constexpr int kChannels = 2;
constexpr int kBufferFrames = 512;
constexpr int kNumBuffers = 4;
} // namespace

AudioEngine::~AudioEngine() {
    shutdown();
}

bool AudioEngine::init() {
    if (running_.load()) {
        return true;
    }
    running_.store(true);
    worker_ = std::thread(&AudioEngine::audioLoop, this);
    return true;
}

void AudioEngine::shutdown() {
    if (!running_.exchange(false)) {
        return;
    }
    if (worker_.joinable()) {
        worker_.join();
    }
    std::lock_guard<std::mutex> lock(voiceMutex_);
    voices_.clear();
}

void AudioEngine::play(SoundId id, int param) {
    if (muted_.load(std::memory_order_relaxed) || !running_.load(std::memory_order_relaxed)) {
        return;
    }

    SynthVoice v{};
    v.id = id;
    v.param = param;

    switch (id) {
    case SoundId::Shoot:
        v.duration = 0.085f;
        v.freqStart = 880.0f;
        v.freqEnd = 220.0f;
        v.volume = 0.14f;
        break;
    case SoundId::Hit:
        v.duration = 0.06f;
        v.freqStart = 320.0f;
        v.freqEnd = 120.0f;
        v.volume = 0.16f;
        break;
    case SoundId::Explosion:
        v.duration = 0.24f;
        v.freqStart = 180.0f;
        v.freqEnd = 36.0f;
        v.volume = 0.28f;
        break;
    case SoundId::BigExplosion:
        v.duration = 0.55f;
        v.freqStart = 140.0f;
        v.freqEnd = 24.0f;
        v.volume = 0.40f;
        break;
    case SoundId::Dash:
        v.duration = 0.16f;
        v.freqStart = 520.0f;
        v.freqEnd = 180.0f;
        v.volume = 0.22f;
        break;
    case SoundId::Pickup: {
        static constexpr std::array<float, 8> kPentatonic = {
            523.25f, 587.33f, 659.25f, 783.99f, 880.00f, 1046.50f, 1174.66f, 1318.51f};
        int idx = std::clamp(param, 0, static_cast<int>(kPentatonic.size()) - 1);
        v.duration = 0.11f;
        v.freqStart = kPentatonic[idx];
        v.freqEnd = kPentatonic[idx] * 1.25f;
        v.volume = 0.16f;
        break;
    }
    case SoundId::Nova:
        v.duration = 0.45f;
        v.freqStart = 110.0f;
        v.freqEnd = 660.0f;
        v.volume = 0.36f;
        break;
    case SoundId::WaveClear:
        v.duration = 0.42f;
        v.freqStart = 440.0f;
        v.freqEnd = 880.0f;
        v.volume = 0.24f;
        break;
    case SoundId::Upgrade:
        v.duration = 0.30f;
        v.freqStart = 523.25f;
        v.freqEnd = 1046.50f;
        v.volume = 0.25f;
        break;
    case SoundId::PlayerHurt:
        v.duration = 0.30f;
        v.freqStart = 210.0f;
        v.freqEnd = 65.0f;
        v.volume = 0.35f;
        break;
    case SoundId::GameOver:
        v.duration = 0.75f;
        v.freqStart = 330.0f;
        v.freqEnd = 75.0f;
        v.volume = 0.35f;
        break;
    case SoundId::MenuClick:
        v.duration = 0.05f;
        v.freqStart = 720.0f;
        v.freqEnd = 960.0f;
        v.volume = 0.14f;
        break;
    case SoundId::Flame:
        v.duration = 0.22f;
        v.freqStart = 150.0f;
        v.freqEnd = 85.0f;
        v.volume = 0.14f;
        break;
    case SoundId::Teleport:
        v.duration = 0.42f;
        v.freqStart = 220.0f;
        v.freqEnd = 1560.0f;
        v.volume = 0.24f;
        break;
    }

    std::lock_guard<std::mutex> lock(voiceMutex_);
    if (voices_.size() < 28) {
        voices_.push_back(v);
    }
}

float AudioEngine::sampleVoice(SynthVoice& v, float dt) {
    float t = clampf(v.elapsed / v.duration, 0.0f, 1.0f);
    float env = (1.0f - t);
    env = env * env;

    // Quick xorshift32 noise
    noiseState_ ^= noiseState_ << 13;
    noiseState_ ^= noiseState_ >> 17;
    noiseState_ ^= noiseState_ << 5;
    float noise = (static_cast<int32_t>(noiseState_) / 2147483648.0f);

    float freq = lerpf(v.freqStart, v.freqEnd, t);
    v.phase += freq * dt;
    if (v.phase >= 1.0f) {
        v.phase -= std::floor(v.phase);
    }

    float sine = std::sin(v.phase * kTwoPi);
    float square = (v.phase < 0.5f) ? 1.0f : -1.0f;
    float tri = 1.0f - 4.0f * std::abs(v.phase - 0.5f);

    float s = 0.0f;
    switch (v.id) {
    case SoundId::Shoot:
        s = 0.55f * square + 0.45f * sine;
        break;
    case SoundId::Hit:
        s = 0.5f * noise + 0.5f * tri;
        break;
    case SoundId::Explosion:
    case SoundId::BigExplosion:
        s = 0.65f * noise + 0.35f * sine;
        break;
    case SoundId::Dash:
        s = 0.60f * noise + 0.40f * sine;
        break;
    case SoundId::Flame:
        s = 0.78f * noise + 0.22f * tri;
        break;
    case SoundId::Teleport: {
        // Two-stage warp: rising FM shimmer followed by crystalline materialization snap
        float warpFreq = (t < 0.52f)
                             ? lerpf(220.0f, 1560.0f, t / 0.52f)
                             : lerpf(1180.0f, 340.0f, (t - 0.52f) / 0.48f);
        v.phase += warpFreq * dt;
        if (v.phase >= 1.0f) v.phase -= std::floor(v.phase);
        v.phase2 += (warpFreq * 1.498f) * dt;
        if (v.phase2 >= 1.0f) v.phase2 -= std::floor(v.phase2);
        float mod = std::sin(v.phase2 * kTwoPi);
        float shimmer = std::sin((v.phase + mod * 0.28f) * kTwoPi);
        float snap = (t > 0.49f && t < 0.58f) ? (noise * 0.65f) : (noise * 0.12f);
        s = 0.58f * shimmer + 0.30f * mod + snap;
        break;
    }
    case SoundId::Pickup:
    case SoundId::MenuClick:
        s = 0.7f * sine + 0.3f * tri;
        break;
    case SoundId::Nova: {
        v.phase2 += (freq * 1.5f) * dt;
        if (v.phase2 >= 1.0f) v.phase2 -= std::floor(v.phase2);
        float sub = std::sin(v.phase2 * kTwoPi);
        s = 0.45f * sine + 0.35f * sub + 0.2f * noise * (1.0f - t);
        break;
    }
    case SoundId::WaveClear:
    case SoundId::Upgrade: {
        // Arpeggiated chord step
        int step = static_cast<int>(t * 3.0f);
        float mult = (step == 0) ? 1.0f : (step == 1 ? 1.25f : 1.5f);
        v.phase2 += (v.freqStart * mult) * dt;
        if (v.phase2 >= 1.0f) v.phase2 -= std::floor(v.phase2);
        s = 0.65f * std::sin(v.phase2 * kTwoPi) + 0.35f * tri;
        break;
    }
    case SoundId::PlayerHurt:
    case SoundId::GameOver:
        s = 0.5f * square + 0.3f * sine + 0.2f * noise;
        break;
    }

    v.elapsed += dt;
    return s * env * v.volume;
}

void AudioEngine::mixBuffer(int16_t* outSamples, int frameCount) {
    if (muted_.load(std::memory_order_relaxed)) {
        std::fill(outSamples, outSamples + frameCount * kChannels, int16_t{0});
        std::lock_guard<std::mutex> lock(voiceMutex_);
        voices_.clear();
        return;
    }

    std::vector<SynthVoice> localVoices;
    {
        std::lock_guard<std::mutex> lock(voiceMutex_);
        localVoices.swap(voices_);
    }

    const float dt = 1.0f / static_cast<float>(kSampleRate);
    for (int i = 0; i < frameCount; ++i) {
        float mix = 0.0f;
        for (auto& v : localVoices) {
            if (v.elapsed < v.duration) {
                mix += sampleVoice(v, dt);
            }
        }
        // Soft limiter
        mix = std::tanh(mix);
        int16_t pcm = static_cast<int16_t>(clampf(mix, -1.0f, 1.0f) * 28000.0f);
        outSamples[i * 2 + 0] = pcm;
        outSamples[i * 2 + 1] = pcm;
    }

    localVoices.erase(
        std::remove_if(localVoices.begin(), localVoices.end(),
                       [](const SynthVoice& v) { return v.elapsed >= v.duration; }),
        localVoices.end());

    if (!localVoices.empty()) {
        std::lock_guard<std::mutex> lock(voiceMutex_);
        for (auto& v : localVoices) {
            if (voices_.size() < 28) {
                voices_.push_back(v);
            }
        }
    }
}

void AudioEngine::audioLoop() {
    WAVEFORMATEX wfx{};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = kChannels;
    wfx.nSamplesPerSec = kSampleRate;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    HANDLE eventHandle = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HWAVEOUT waveOut = nullptr;
    MMRESULT res = waveOutOpen(&waveOut, WAVE_MAPPER, &wfx,
                               reinterpret_cast<DWORD_PTR>(eventHandle),
                               0, CALLBACK_EVENT);
    if (res != MMSYSERR_NOERROR || !waveOut) {
        if (eventHandle) CloseHandle(eventHandle);
        return;
    }

    std::vector<std::vector<int16_t>> buffers(
        kNumBuffers, std::vector<int16_t>(kBufferFrames * kChannels, 0));
    std::array<WAVEHDR, kNumBuffers> headers{};

    for (int i = 0; i < kNumBuffers; ++i) {
        headers[i].lpData = reinterpret_cast<LPSTR>(buffers[i].data());
        headers[i].dwBufferLength = static_cast<DWORD>(buffers[i].size() * sizeof(int16_t));
        waveOutPrepareHeader(waveOut, &headers[i], sizeof(WAVEHDR));
        mixBuffer(buffers[i].data(), kBufferFrames);
        waveOutWrite(waveOut, &headers[i], sizeof(WAVEHDR));
    }

    while (running_.load(std::memory_order_relaxed)) {
        bool wroteAny = false;
        for (int i = 0; i < kNumBuffers; ++i) {
            if (headers[i].dwFlags & WHDR_DONE) {
                mixBuffer(buffers[i].data(), kBufferFrames);
                waveOutWrite(waveOut, &headers[i], sizeof(WAVEHDR));
                wroteAny = true;
            }
        }
        if (!wroteAny && eventHandle) {
            WaitForSingleObject(eventHandle, 15);
        } else if (!wroteAny) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    waveOutReset(waveOut);
    for (int i = 0; i < kNumBuffers; ++i) {
        waveOutUnprepareHeader(waveOut, &headers[i], sizeof(WAVEHDR));
    }
    waveOutClose(waveOut);
    if (eventHandle) {
        CloseHandle(eventHandle);
    }
}

} // namespace vb
