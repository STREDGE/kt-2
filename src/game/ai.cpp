#include "ai.h"

#include <cmath>

void AI::reset(int level, unsigned seed) {
    level_ = level;
    rng_ = Rng(seed);
    plan_.clear();
    stepFrame_ = 0;
    idle_ = 0;
}

void AI::planAttack(const Fighter& me, float dist, bool punish) {
    const auto& mv = me.def->moves;
    std::vector<int> options;
    std::vector<float> weights;
    for (int i = 0; i < int(mv.size()); ++i) {
        const MoveDef& m = mv[i];
        if (m.chainFrom >= 0 || m.dir == 0) continue;
        float range = m.reach + m.rad + 0.3f;
        if (m.lvl == Lvl::Throw) range = m.reach + 0.3f;
        if (dist > range) continue;
        float w = 1.0f;
        if (punish) w = m.startup <= 12 ? 3.0f : (m.eff == Eff::Launch ? 2.5f : 0.3f);
        else if (m.lvl == Lvl::Low) w = 0.8f;
        else if (m.lvl == Lvl::Throw) w = level_ >= 1 ? 0.5f : 0.2f;
        else if (m.eff == Eff::Launch) w = 0.9f;
        options.push_back(i);
        weights.push_back(w);
    }
    if (options.empty()) {
        push(6, 0, 10);
        return;
    }
    float total = 0;
    for (float w : weights) total += w;
    float r = rng_.f01() * total;
    int pick = options.back();
    for (size_t i = 0; i < options.size(); ++i) {
        r -= weights[i];
        if (r <= 0) { pick = options[i]; break; }
    }
    const MoveDef& m = mv[pick];
    push(m.dir, m.btn, 1);
    // Continue strings when available.
    int cur = pick;
    for (int depth = 0; depth < 2; ++depth) {
        int next = -1;
        for (int i = 0; i < int(mv.size()); ++i)
            if (mv[i].chainFrom == cur) next = i;
        if (next < 0 || !rng_.chance(0.45f + 0.2f * level_)) break;
        push(5, 0, mv[cur].startup);
        push(5, mv[next].btn, 1);
        cur = next;
    }
    push(5, 0, mv[cur].startup + mv[cur].active + mv[cur].recovery);
}

Pad AI::think(const Fighter& me, const Fighter& op) {
    Pad pad;
    float dx = op.pos.x - me.pos.x;
    float dist = std::fabs(dx);
    bool right = me.facingRight;
    auto absDir = [&](int rel) {
        if (right) return rel;
        static const int mirror[10] = {0, 3, 2, 1, 6, 5, 4, 9, 8, 7};
        return mirror[rel];
    };

    const float react[3] = {0.25f, 0.55f, 0.85f};
    const float lowRead[3] = {0.15f, 0.45f, 0.8f};
    const float punishP[3] = {0.15f, 0.5f, 0.9f};

    bool busy = !(me.actionable() || me.st == St::Blockstun || me.st == St::Hitstun || me.st == St::Down);

    // Defensive reaction overrides any plan.
    if (op.st == St::Attack && op.move() && me.actionable()) {
        const MoveDef& m = *op.move();
        bool threat = op.moveFrame < m.startup && dist < m.reach + m.rad + 0.7f;
        if (threat && op.moveFrame == 2 && rng_.chance(react[level_])) {
            plan_.clear();
            if (m.lvl == Lvl::Low && rng_.chance(lowRead[level_])) push(1, 0, m.startup + m.active + 4);
            else if (m.lvl == Lvl::Throw) push(2, 0, 16);
            else if (m.lvl == Lvl::Low) push(4, 0, m.startup + 4);
            else push(4, 0, m.startup + m.active + 4);
        }
    }
    // Throw breaks.
    if (me.st == St::Thrown && op.throwMove >= 0 && me.stFrame == 6 && rng_.chance(react[level_] * 0.7f)) {
        plan_.clear();
        int btn = (op.def->moves[op.throwMove].btn & B1) ? B1 : B2;
        push(5, btn, 1);
    }

    if (plan_.empty() && !busy) {
        bool punishable = op.st == St::Attack && op.move() &&
                          op.moveFrame >= op.move()->startup + op.move()->active && dist < 1.5f;
        if (me.st == St::Blockstun || me.st == St::Hitstun) {
            // Hold guard while stunned.
            push(4, 0, 4);
        } else if (punishable && rng_.chance(punishP[level_])) {
            planAttack(me, dist, true);
        } else if (op.st == St::Air && !op.isKO && dist < 1.6f) {
            push(5, B1, 1);
            push(5, 0, 8);
            if (rng_.chance(0.5f)) {
                push(5, B2, 1);
                push(5, 0, 12);
            }
        } else if (op.st == St::Down || op.st == St::GetUp) {
            if (dist < 1.2f && rng_.chance(0.3f)) {
                push(2, B4, 1);
                push(5, 0, 40);
            } else {
                push(rng_.chance(0.5f) ? 4 : 5, 0, 12);
            }
        } else if (dist > 2.6f) {
            if (rng_.chance(0.35f)) {
                push(6, 0, 2);
                push(5, 0, 2);
                push(6, 0, 10);
            } else {
                push(6, 0, rng_.irange(10, 24));
            }
        } else if (dist > 1.5f) {
            float r = rng_.f01();
            if (r < 0.6f) push(6, 0, rng_.irange(6, 16));
            else if (r < 0.75f) push(4, 0, rng_.irange(6, 14));
            else push(5, 0, rng_.irange(6, 14));
        } else {
            float aggression = 0.35f + 0.2f * level_;
            float r = rng_.f01();
            if (r < aggression) planAttack(me, dist, false);
            else if (r < aggression + 0.2f) push(4, 0, rng_.irange(8, 18));
            else if (r < aggression + 0.28f) push(1, 0, rng_.irange(10, 20));
            else push(5, 0, rng_.irange(8, 20));
        }
    }

    if (!plan_.empty()) {
        Step& s = plan_.front();
        int rel = s.rel == 0 ? 5 : s.rel;
        pad.dir = absDir(rel);
        pad.btn = stepFrame_ == 0 ? s.btn : 0;
        if (++stepFrame_ >= s.frames) {
            plan_.pop_front();
            stepFrame_ = 0;
        }
    }
    return pad;
}
