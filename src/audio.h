#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

namespace vb {

enum class SoundId {
    Shoot,
    Hit,
    Explosion,
    BigExplosion,
    Dash,
    Pickup,
    Nova,
    WaveClear,
    Upgrade,
    PlayerHurt,
    GameOver,
    MenuClick,
    Flame,
    Teleport,
};

struct SynthVoice {
    SoundId id = SoundId::Shoot;
    float elapsed = 0.0f;
    float duration = 0.1f;
    float freqStart = 440.0f;
    float freqEnd = 220.0f;
    float volume = 0.25f;
    float phase = 0.0f;
    float phase2 = 0.0f;
    int param = 0;
};

class AudioEngine {
public:
    AudioEngine() = default;
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool init();
    void shutdown();

    void play(SoundId id, int param = 0);

    void setMuted(bool muted) { muted_.store(muted, std::memory_order_relaxed); }
    bool isMuted() const { return muted_.load(std::memory_order_relaxed); }
    void toggleMute() {
        bool cur = muted_.load(std::memory_order_relaxed);
        muted_.store(!cur, std::memory_order_relaxed);
    }

private:
    void audioLoop();
    void mixBuffer(int16_t* outSamples, int frameCount);
    float sampleVoice(SynthVoice& v, float dt);

    std::mutex voiceMutex_;
    std::vector<SynthVoice> voices_;
    std::atomic<bool> running_{false};
    std::atomic<bool> muted_{false};
    std::thread worker_;
    uint32_t noiseState_ = 0x9E3779B9u;
};

} // namespace vb
