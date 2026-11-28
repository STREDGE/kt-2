#pragma once
#include <mutex>
#include <vector>

enum class Sfx { Whoosh, HitLight, HitHeavy, Block, Thud, KO, Select, Bell, Launch, Shoot, Zap, Hurt, LevelUp, Loot };

// Procedural sound synthesizer; the platform layer pulls samples from mix().
class Audio {
public:
    static constexpr int kRate = 48000;
    void play(Sfx s, float vol = 1.0f, float pitch = 1.0f);
    void setAmbience(float v) { ambience_ = v; }
    // Fills interleaved stereo float samples.
    void mix(float* out, int frames);

private:
    struct Voice {
        Sfx type;
        float t = 0, dur = 0, vol = 1, pitch = 1, lp = 0, phase = 0;
        unsigned rng = 1;
    };
    float sample(Voice& v);
    std::mutex mu_;
    std::vector<Voice> voices_;
    float ambience_ = 0.0f;
    float windLp_ = 0, windLp2_ = 0, windT_ = 0;
    unsigned windRng_ = 777;
};
