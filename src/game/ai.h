#pragma once
#include <deque>

#include "fighter.h"

class AI {
public:
    void reset(int level, unsigned seed);
    Pad think(const Fighter& me, const Fighter& op);

private:
    struct Step {
        int rel;
        int btn;
        int frames;
    };
    void push(int rel, int btn, int frames) { plan_.push_back({rel, btn, frames}); }
    void planAttack(const Fighter& me, float dist, bool punish);
    int level_ = 1;
    Rng rng_;
    std::deque<Step> plan_;
    int stepFrame_ = 0;
    int idle_ = 0;
};
