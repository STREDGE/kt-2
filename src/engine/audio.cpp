#include "audio.h"

#include <cmath>

#include "math.h"

namespace {
float noise(unsigned& s) {
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return (s & 0xFFFF) / 32768.0f - 1.0f;
}
}  // namespace

void Audio::play(Sfx s, float vol, float pitch) {
    static unsigned seed = 1234567u;
    seed = seed * 1664525u + 1013904223u;
    Voice v;
    v.type = s;
    v.vol = vol;
    v.pitch = pitch;
    v.rng = seed | 1u;
    switch (s) {
        case Sfx::Whoosh: v.dur = 0.18f; break;
        case Sfx::HitLight: v.dur = 0.12f; break;
        case Sfx::HitHeavy: v.dur = 0.32f; break;
        case Sfx::Block: v.dur = 0.10f; break;
        case Sfx::Thud: v.dur = 0.30f; break;
        case Sfx::KO: v.dur = 1.6f; break;
        case Sfx::Select: v.dur = 0.07f; break;
        case Sfx::Bell: v.dur = 1.2f; break;
        case Sfx::Launch: v.dur = 0.35f; break;
        case Sfx::Shoot: v.dur = 0.09f; break;
        case Sfx::Zap: v.dur = 0.14f; break;
        case Sfx::Hurt: v.dur = 0.18f; break;
        case Sfx::LevelUp: v.dur = 0.7f; break;
        case Sfx::Loot: v.dur = 0.25f; break;
    }
    std::lock_guard<std::mutex> lk(mu_);
    if (voices_.size() < 24) voices_.push_back(v);
}

float Audio::sample(Voice& v) {
    const float dt = 1.0f / kRate;
    float t = v.t, k = t / v.dur, out = 0;
    float n = noise(v.rng);
    switch (v.type) {
        case Sfx::Whoosh: {
            float cut = 0.05f + 0.25f * std::sin(PI * k);
            v.lp += (n - v.lp) * cut;
            out = v.lp * std::sin(PI * k) * 0.5f;
            break;
        }
        case Sfx::HitLight: {
            v.lp += (n - v.lp) * 0.35f;
            v.phase += 2 * PI * 180 * v.pitch * dt;
            out = (v.lp * 0.8f + std::sin(v.phase) * 0.6f) * std::exp(-k * 6.0f);
            break;
        }
        case Sfx::HitHeavy: {
            v.lp += (n - v.lp) * 0.2f;
            float f = 110.0f * v.pitch * (1.0f - 0.5f * k);
            v.phase += 2 * PI * f * dt;
            out = (v.lp * 0.9f * std::exp(-k * 9.0f) + std::sin(v.phase) * 0.9f * std::exp(-k * 4.0f));
            break;
        }
        case Sfx::Block: {
            v.phase += 2 * PI * 1400 * v.pitch * dt;
            out = (std::sin(v.phase) * 0.4f + n * 0.3f) * std::exp(-k * 8.0f);
            break;
        }
        case Sfx::Thud: {
            v.lp += (n - v.lp) * 0.06f;
            v.phase += 2 * PI * 55 * dt;
            out = (std::sin(v.phase) * 0.9f + v.lp * 1.5f) * std::exp(-k * 5.0f);
            break;
        }
        case Sfx::KO: {
            v.lp += (n - v.lp) * 0.08f;
            float f = 70.0f * (1.0f - 0.4f * k);
            v.phase += 2 * PI * f * dt;
            out = (std::sin(v.phase) * std::exp(-k * 3.0f) + v.lp * 2.0f * std::exp(-k * 2.5f)) * 0.9f;
            break;
        }
        case Sfx::Select: {
            v.phase += 2 * PI * 880 * v.pitch * dt;
            out = (std::sin(v.phase) > 0 ? 0.25f : -0.25f) * (1.0f - k);
            break;
        }
        case Sfx::Bell: {
            v.phase += 2 * PI * 620 * dt;
            out = (std::sin(v.phase) * 0.5f + std::sin(v.phase * 1.51f) * 0.3f + std::sin(v.phase * 2.76f) * 0.15f) *
                  std::exp(-k * 4.0f);
            break;
        }
        case Sfx::Launch: {
            v.lp += (n - v.lp) * 0.3f;
            float f = 90.0f + 260.0f * k;
            v.phase += 2 * PI * f * dt;
            out = (std::sin(v.phase) * 0.6f + v.lp * 0.5f) * std::exp(-k * 3.0f);
            break;
        }
        case Sfx::Shoot: {
            float f = (900.0f - 600.0f * k) * v.pitch;
            v.phase += 2 * PI * f * dt;
            out = (std::sin(v.phase) > 0 ? 0.22f : -0.22f) * (1.0f - k);
            break;
        }
        case Sfx::Zap: {
            float f = (1400.0f - 1100.0f * k) * v.pitch;
            v.phase += 2 * PI * f * dt;
            out = (std::sin(v.phase) * 0.3f + n * 0.12f) * (1.0f - k);
            break;
        }
        case Sfx::Hurt: {
            float f = 220.0f * v.pitch * (1.0f - 0.5f * k);
            v.phase += 2 * PI * f * dt;
            out = (std::sin(v.phase) > 0 ? 0.35f : -0.35f) * (1.0f - k) + n * 0.15f * (1.0f - k);
            break;
        }
        case Sfx::LevelUp: {
            static const float notes[4] = {523.0f, 659.0f, 784.0f, 1046.0f};
            float f = notes[std::min(3, int(k * 4))];
            v.phase += 2 * PI * f * dt;
            out = (std::sin(v.phase) > 0 ? 0.2f : -0.2f) * (1.0f - k * 0.7f);
            break;
        }
        case Sfx::Loot: {
            float f = k < 0.5f ? 660.0f : 990.0f;
            v.phase += 2 * PI * f * dt;
            out = std::sin(v.phase) * 0.3f * (1.0f - k);
            break;
        }
    }
    v.t += dt;
    return out * v.vol;
}

void Audio::mix(float* out, int frames) {
    std::lock_guard<std::mutex> lk(mu_);
    for (int i = 0; i < frames; ++i) {
        float s = 0;
        for (auto& v : voices_) s += sample(v);
        // Winter wind ambience: doubly filtered noise with a slow swell.
        windT_ += 1.0f / kRate;
        float wn = noise(windRng_);
        float cut = 0.004f + 0.003f * std::sin(windT_ * 0.7f);
        windLp_ += (wn - windLp_) * cut;
        windLp2_ += (windLp_ - windLp2_) * cut;
        s += windLp2_ * 6.0f * ambience_ * (0.6f + 0.4f * std::sin(windT_ * 0.31f));
        s = std::tanh(s * 0.8f);
        out[2 * i] = s;
        out[2 * i + 1] = s;
    }
    for (size_t i = 0; i < voices_.size();) {
        if (voices_[i].t >= voices_[i].dur) {
            voices_[i] = voices_.back();
            voices_.pop_back();
        } else {
            ++i;
        }
    }
}
