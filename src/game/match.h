#pragma once
#include <string>
#include <vector>

#include "../engine/audio.h"
#include "fighter.h"

struct Particle {
    V3 p, v;
    V4 c;
    float size, life, maxLife, grav;
};

struct Match {
    Fighter f[2];
    Audio* audio = nullptr;
    std::vector<Particle> sparks;
    float shake = 0;
    int slowFrames = 0;
    std::string pop[2];
    int popTimer[2] = {0, 0};
    int lastDamage[2] = {0, 0};
    std::string lastMove[2];
    Rng rng{991};

    void step(const Pad& p0, const Pad& p1, bool active);

private:
    void updateFighter(Fighter& a, Fighter& o, bool active);
    void neutral(Fighter& a, int pressed);
    void physics(Fighter& a);
    void checkHits(Fighter& a, Fighter& d);
    void resolveHit(Fighter& a, Fighter& d, const MoveDef& m, V3 at);
    void beginThrow(Fighter& a, Fighter& d);
    void updateThrow(Fighter& a, Fighter& o);
    void burst(V3 at, int n, V3 color, float speed, float size);
    void dust(V3 at, int n);
    void say(int side, const std::string& s, int frames = 70);
    void sfx(Sfx s, float vol = 1.0f, float pitch = 1.0f);
};

std::string hitsWord(int n);
