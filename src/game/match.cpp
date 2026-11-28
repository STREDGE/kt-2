#include "match.h"

#include <cmath>

namespace {
constexpr float kDt = 1.0f / 60.0f;
constexpr float kGravity = 26.0f;

void setIf(Fighter& a, St s) {
    if (a.st != s) a.setState(s);
}

void consumePresses(Fighter& a) {
    for (int i = 0; i < 4; ++i) a.pressBuf[(a.bufHead - i + kBufLen) % kBufLen] = 0;
}

int pressedNow(const Fighter& a) { return a.pressedWithin(3); }
}  // namespace

std::string hitsWord(int n) {
    int m10 = n % 10, m100 = n % 100;
    const char* w = "УДАРОВ";
    if (m10 == 1 && m100 != 11) w = "УДАР";
    else if (m10 >= 2 && m10 <= 4 && (m100 < 12 || m100 > 14)) w = "УДАРА";
    return std::to_string(n) + " " + w;
}

void Match::sfx(Sfx s, float vol, float pitch) {
    if (audio) audio->play(s, vol, pitch);
}

void Match::say(int side, const std::string& s, int frames) {
    pop[side] = s;
    popTimer[side] = frames;
}

void Match::burst(V3 at, int n, V3 color, float speed, float size) {
    for (int i = 0; i < n; ++i) {
        Particle p;
        p.p = at;
        float a = rng.range(0, 2 * PI);
        float sp = speed * rng.range(0.3f, 1.0f);
        p.v = {std::cos(a) * sp, std::sin(a) * sp, rng.range(-1.0f, 1.0f)};
        p.c = {color.x, color.y, color.z, 1.0f};
        p.size = size * rng.range(0.5f, 1.0f);
        p.maxLife = p.life = rng.range(0.15f, 0.35f);
        p.grav = 6.0f;
        sparks.push_back(p);
    }
    Particle flash;
    flash.p = at;
    flash.v = {0, 0, 0};
    flash.c = {color.x, color.y, color.z, 0.8f};
    flash.size = size * 6;
    flash.maxLife = flash.life = 0.08f;
    flash.grav = 0;
    sparks.push_back(flash);
}

void Match::dust(V3 at, int n) {
    for (int i = 0; i < n; ++i) {
        Particle p;
        p.p = at + V3{rng.range(-0.5f, 0.5f), 0.05f, rng.range(-0.3f, 0.3f)};
        p.v = {rng.range(-1.5f, 1.5f), rng.range(0.5f, 2.0f), rng.range(-0.5f, 0.5f)};
        p.c = {0.85f, 0.9f, 1.0f, 0.5f};
        p.size = rng.range(0.04f, 0.09f);
        p.maxLife = p.life = rng.range(0.4f, 0.8f);
        p.grav = 3.0f;
        sparks.push_back(p);
    }
}

void Match::step(const Pad& p0, const Pad& p1, bool active) {
    f[0].feed(p0);
    f[1].feed(p1);
    for (int i = 0; i < 2; ++i) updateFighter(f[i], f[1 - i], active);
    for (int i = 0; i < 2; ++i)
        if (f[i].hitstop == 0) physics(f[i]);

    // Push boxes.
    Fighter &a = f[0], &b = f[1];
    bool skip = a.st == St::Throwing || a.st == St::Thrown || b.st == St::Throwing || b.st == St::Thrown ||
                a.st == St::Down || b.st == St::Down || a.st == St::KO || b.st == St::KO;
    if (!skip && std::fabs(a.pos.y - b.pos.y) < 1.1f) {
        float dx = b.pos.x - a.pos.x;
        float minD = 0.52f;
        if (std::fabs(dx) < minD) {
            float s = dx >= 0 ? 1.0f : -1.0f;
            if (std::fabs(dx) < 1e-4f) s = a.facingRight ? 1.0f : -1.0f;
            float push = (minD - std::fabs(dx)) * 0.5f;
            a.pos.x -= s * push;
            b.pos.x += s * push;
            for (Fighter* x : {&a, &b}) {
                if (x->pos.x > kWall) {
                    float over = x->pos.x - kWall;
                    x->pos.x = kWall;
                    (x == &a ? b : a).pos.x -= over;
                }
                if (x->pos.x < -kWall) {
                    float over = -kWall - x->pos.x;
                    x->pos.x = -kWall;
                    (x == &a ? b : a).pos.x += over;
                }
            }
        }
    }

    for (int i = 0; i < 2; ++i) {
        Fighter& x = f[i];
        const Fighter& o = f[1 - i];
        bool canTurn = x.actionable() || x.st == St::Land || x.st == St::GetUp || x.st == St::Intro ||
                       x.st == St::Blockstun || x.st == St::Win;
        if (canTurn && std::fabs(o.pos.x - x.pos.x) > 0.05f) x.facingRight = o.pos.x > x.pos.x;
    }

    checkHits(f[0], f[1]);
    checkHits(f[1], f[0]);

    for (int i = 0; i < 2; ++i) {
        Fighter& x = f[i];
        if (x.hpTrail > x.hp) x.hpTrail = std::max(float(x.hp), x.hpTrail - 0.45f);
        else x.hpTrail = float(x.hp);
        if (popTimer[i] > 0) --popTimer[i];
    }

    for (size_t i = 0; i < sparks.size();) {
        Particle& p = sparks[i];
        p.life -= kDt;
        if (p.life <= 0) {
            sparks[i] = sparks.back();
            sparks.pop_back();
            continue;
        }
        p.v.y -= p.grav * kDt;
        p.p += p.v * kDt;
        ++i;
    }
    shake *= 0.88f;
}

void Match::updateFighter(Fighter& a, Fighter& o, bool active) {
    // Strings can be buffered even during hit-stop.
    if (a.st == St::Attack && a.chainQueued < 0) {
        int pr = a.pressedWithin(1);
        for (int i = 0; pr && i < int(a.def->moves.size()); ++i) {
            const MoveDef& c = a.def->moves[i];
            if (c.chainFrom == a.moveId && (pr & c.btn)) { a.chainQueued = i; break; }
        }
    }
    if (a.hitstop > 0) {
        --a.hitstop;
        return;
    }
    ++a.stFrame;
    if (a.moveId >= 0) ++a.moveFrame;
    int f = a.stFrame;
    float fc = a.face();

    switch (a.st) {
        case St::Intro:
        case St::Win:
            a.vx = 0;
            break;
        case St::Stand:
        case St::Walk:
        case St::Crouch:
            if (!active) {
                a.vx = 0;
                setIf(a, St::Stand);
                break;
            }
            neutral(a, pressedNow(a));
            break;
        case St::Dash:
            a.vx = fc * 5.5f * (1.0f - f / 18.0f);
            a.walkPhase += 0.35f;
            if (f > 7 && pressedNow(a)) { a.vx = 0; neutral(a, pressedNow(a)); break; }
            if (f >= 16) a.setState(St::Stand);
            break;
        case St::Backdash:
            a.vx = -fc * 4.8f * (1.0f - f / 20.0f);
            if (f >= 18) a.setState(St::Stand);
            break;
        case St::PreJump:
            a.vx = 0;
            if (f >= 4) {
                a.setState(St::Jump);
                a.vy = 8.4f;
                a.vx = a.jumpDir == 9 ? fc * 2.6f : a.jumpDir == 7 ? -fc * 2.4f : 0.0f;
                a.pos.y = 0.01f;
                a.airAttackUsed = false;
                a.moveId = -1;
            }
            break;
        case St::Jump:
            if (a.moveId < 0 && !a.airAttackUsed) {
                int m = a.findMove(pressedNow(a));
                if (m >= 0) {
                    a.moveId = m;
                    a.moveFrame = 0;
                    a.moveHit = false;
                    a.airAttackUsed = true;
                    consumePresses(a);
                    sfx(Sfx::Whoosh, 0.6f);
                }
            }
            break;
        case St::Land:
            a.vx = 0;
            if (f >= 5) a.setState(St::Stand);
            break;
        case St::Attack: {
            const MoveDef& m = *a.move();
            a.vx *= 0.7f;
            if (f == std::max(1, m.startup - 5)) sfx(Sfx::Whoosh, m.heavy ? 0.9f : 0.5f, m.heavy ? 0.8f : 1.2f);
            int cancel = m.startup + m.active + 2;
            if (a.chainQueued >= 0 && f >= cancel) {
                a.startMove(a.chainQueued);
                consumePresses(a);
                break;
            }
            if (f >= a.stDur) {
                a.moveId = -1;
                int d = a.dir();
                a.setState(d == 1 || d == 2 || d == 3 ? St::Crouch : St::Stand);
            }
            break;
        }
        case St::Hitstun:
        case St::Blockstun:
            a.vx *= 0.82f;
            if (f >= a.stDur) {
                int d = a.dir();
                a.setState(d == 1 || d == 2 || d == 3 ? St::Crouch : St::Stand);
            }
            break;
        case St::Air:
        case St::KO:
            break;
        case St::Down:
            a.vx *= 0.8f;
            if ((f >= 50 || (f > 14 && a.pressedWithin(1))) && active) a.setState(St::GetUp, 22);
            break;
        case St::GetUp:
            a.vx = 0;
            if (f >= a.stDur) a.setState(St::Stand);
            break;
        case St::WallSplat:
            a.vx = 0;
            a.vy = 0;
            a.pos.y = std::max(0.0f, a.pos.y - 0.025f);
            if (f >= 40) a.setState(St::Down);
            break;
        case St::Throwing:
            updateThrow(a, o);
            break;
        case St::Thrown:
            break;
    }
}

void Match::neutral(Fighter& a, int pressed) {
    a.comboHits = 0;
    a.comboDmg = 0;
    int m = a.findMove(pressed);
    if (m >= 0) {
        a.vx = 0;
        a.startMove(m);
        consumePresses(a);
        return;
    }
    int d = a.dir();
    float fc = a.face();
    if (d == 7 || d == 8 || d == 9) {
        a.jumpDir = d;
        a.setState(St::PreJump);
        return;
    }
    if (a.doubleTap(6)) { a.setState(St::Dash); return; }
    if (a.doubleTap(4)) { a.setState(St::Backdash); return; }
    if (d == 1 || d == 2 || d == 3) {
        a.vx = 0;
        setIf(a, St::Crouch);
    } else if (d == 6) {
        a.vx = fc * a.def->walkF;
        a.walkPhase += 0.2f;
        setIf(a, St::Walk);
    } else if (d == 4) {
        a.vx = -fc * a.def->walkB;
        a.walkPhase -= 0.17f;
        setIf(a, St::Walk);
    } else {
        a.vx = 0;
        setIf(a, St::Stand);
    }
}

void Match::physics(Fighter& a) {
    bool airborne = a.st == St::Jump || a.st == St::Air || (a.st == St::KO && a.pos.y > 0.0f);
    if (a.st == St::Thrown || a.st == St::WallSplat) return;
    if (airborne) a.vy -= kGravity * kDt;
    a.pos.x += a.vx * kDt;
    a.pos.y += a.vy * kDt;
    if (!airborne) {
        a.pos.y = 0;
        a.vy = 0;
    } else if (a.pos.y <= 0 && a.vy < 0) {
        a.pos.y = 0;
        a.vy = 0;
        if (a.st == St::Jump) {
            a.moveId = -1;
            a.vx = 0;
            a.setState(St::Land);
        } else {
            a.vx *= 0.35f;
            if (a.isKO) {
                if (a.st != St::KO) a.setState(St::KO);
            } else {
                a.setState(St::Down);
            }
            sfx(Sfx::Thud, 0.8f);
            dust(a.pos, 12);
            shake = std::max(shake, 0.05f);
        }
    }
    float lim = kWall;
    if (std::fabs(a.pos.x) > lim) {
        float s = a.pos.x > 0 ? 1.0f : -1.0f;
        a.pos.x = s * lim;
        bool intoWall = a.vx * s > 2.5f;
        if (intoWall && !a.isKO && (a.st == St::Air || a.st == St::Hitstun)) {
            a.setState(St::WallSplat);
            a.vx = 0;
            a.vy = 0;
            sfx(Sfx::HitHeavy, 0.7f, 0.7f);
            dust(a.pos + V3{0, 1.0f, 0}, 10);
            shake = std::max(shake, 0.08f);
        } else {
            a.vx = 0;
        }
    }
}

void Match::checkHits(Fighter& a, Fighter& d) {
    if (a.moveId < 0 || a.moveHit) return;
    bool attacking = a.st == St::Attack || (a.st == St::Jump && a.moveId >= 0);
    if (!attacking || a.hitstop > 0) return;
    const MoveDef& m = *a.move();
    int f = a.moveFrame;
    if (f < m.startup || f >= m.startup + m.active) return;
    if (d.invulnerable()) return;

    if (m.lvl == Lvl::Throw) {
        a.moveHit = true;
        float dist = std::fabs(d.pos.x - a.pos.x);
        bool throwable = d.grounded() && !d.crouching() && d.st != St::Down && d.st != St::Hitstun &&
                         d.st != St::Air && !(d.st == St::Attack && d.move() && d.move()->lvl == Lvl::Throw);
        if (dist <= m.reach + 0.35f && throwable) beginThrow(a, d);
        return;
    }

    float hx = a.pos.x + a.face() * m.reach;
    float hy = a.pos.y + m.hy;
    float sc = d.def->dims.scale;
    float cx = d.pos.x, hw = 0.32f, y0 = d.pos.y, y1 = d.pos.y + 1.75f * sc;
    if (d.st == St::Down) {
        cx = d.pos.x - d.face() * 0.35f;
        hw = 0.75f;
        y0 = 0;
        y1 = 0.35f;
    } else if (d.st == St::Air) {
        hw = 0.55f;
        y0 = d.pos.y + 0.15f;
        y1 = d.pos.y + 1.1f;
    } else if (d.crouching()) {
        y1 = d.pos.y + 1.1f * sc;
    } else if (d.st == St::Jump) {
        y0 = d.pos.y + 0.3f;
    }
    float qx = clampf(hx, cx - hw, cx + hw), qy = clampf(hy, y0, y1);
    float ddx = hx - qx, ddy = hy - qy;
    if (ddx * ddx + ddy * ddy > m.rad * m.rad) return;
    a.moveHit = true;
    resolveHit(a, d, m, V3{qx * 0.5f + hx * 0.5f, qy * 0.5f + hy * 0.5f, 0.15f});
}

void Match::resolveHit(Fighter& a, Fighter& d, const MoveDef& m, V3 at) {
    float fc = a.face();
    int dd = d.dir();
    bool canBlockState = (d.st == St::Stand || d.st == St::Walk || d.st == St::Crouch || d.st == St::Blockstun) &&
                         !d.noBlock;
    bool blocked = false;
    if (canBlockState) {
        bool standDir = dd == 4 || dd == 5;
        bool crouchDir = dd == 1 || dd == 2;
        if ((m.lvl == Lvl::High || m.lvl == Lvl::Mid) && standDir && !d.crouching()) blocked = true;
        if (m.lvl == Lvl::Low && crouchDir) blocked = true;
    }
    if (blocked) {
        d.crouchStun = m.lvl == Lvl::Low || d.crouching();
        d.setState(St::Blockstun, m.blockstun);
        d.vx = fc * (1.4f + m.push * 0.9f);
        a.hitstop = d.hitstop = 5;
        sfx(Sfx::Block, 0.8f);
        burst(at, 10, V3{0.5f, 0.75f, 1.0f}, 3.0f, 0.05f);
        shake = std::max(shake, 0.02f);
        return;
    }

    bool counter = (d.st == St::Attack || (d.st == St::Jump && d.moveId >= 0)) && d.move() &&
                   d.moveFrame < d.move()->startup;
    bool airborne = d.st == St::Air || d.st == St::Jump || d.st == St::WallSplat || d.pos.y > 0.05f;
    float scaleDmg = 1.0f;
    if (d.comboHits > 0) scaleDmg = std::max(airborne ? 0.3f : 0.5f, 1.0f - (airborne ? 0.1f : 0.08f) * d.comboHits);
    if (d.st == St::Down) scaleDmg *= 0.5f;
    int dmg = std::max(1, int(std::lround(m.dmg * scaleDmg * (counter ? 1.25f : 1.0f) * (a.rage() ? 1.12f : 1.0f))));
    d.hp -= dmg;
    d.comboHits++;
    d.comboDmg += dmg;
    if (d.training) d.hp = std::max(d.hp, 1);
    d.lastHitLvl = m.lvl;
    d.moveId = -1;
    lastDamage[a.side] = dmg;
    lastMove[a.side] = m.name;

    if (d.hp <= 0) {
        d.hp = 0;
        d.isKO = true;
        d.setState(St::Air);
        d.vy = 6.5f;
        d.vx = fc * 3.4f;
        d.pos.y = std::max(d.pos.y, 0.05f);
        slowFrames = 90;
    } else if (d.st == St::Down) {
        d.setState(St::Down);
        d.vy = 0;
    } else if (d.st == St::WallSplat) {
        if (d.comboHits < 8) d.stFrame = std::max(0, d.stFrame - 20);
    } else if (airborne) {
        float base = m.eff == Eff::Launch ? m.launch * 0.75f : 5.0f;
        float decay = std::max(0.45f, 1.0f - 0.09f * (d.comboHits - 1));
        d.setState(St::Air);
        d.vy = std::max(3.0f, base * decay) * d.def->weight;
        d.vx = fc * (m.eff == Eff::Knockdown || m.eff == Eff::Knockback ? 3.2f : 1.5f);
        d.pos.y = std::max(d.pos.y, 0.05f);
    } else {
        switch (m.eff) {
            case Eff::Normal:
                d.crouchStun = d.crouching();
                d.setState(St::Hitstun, m.hitstun + (counter ? 8 : 0));
                d.vx = fc * 1.8f * m.push;
                break;
            case Eff::Knockback:
                d.crouchStun = false;
                d.setState(St::Hitstun, m.hitstun + 4 + (counter ? 6 : 0));
                d.vx = fc * 3.2f * m.push;
                break;
            case Eff::Launch:
                d.setState(St::Air);
                d.vy = m.launch * d.def->weight;
                d.vx = fc * 1.2f;
                d.pos.y = 0.05f;
                sfx(Sfx::Launch, 0.7f);
                break;
            case Eff::Knockdown:
                d.setState(St::Air);
                d.vy = 4.6f * d.def->weight;
                d.vx = fc * 3.6f;
                d.pos.y = 0.05f;
                break;
        }
    }

    bool heavy = m.heavy || counter || d.hp == 0;
    sfx(heavy ? Sfx::HitHeavy : Sfx::HitLight, heavy ? 1.0f : 0.8f, 0.9f + rng.range(0, 0.2f));
    if (d.hp == 0) sfx(Sfx::KO, 1.0f);
    int stop = d.hp == 0 ? 20 : (heavy ? 8 : 5);
    a.hitstop = d.hitstop = stop;
    V3 col = counter ? V3{1.0f, 0.35f, 0.2f} : V3{1.0f, 0.85f, 0.45f};
    burst(at, heavy ? 26 : 14, col, heavy ? 5.5f : 3.5f, heavy ? 0.07f : 0.05f);
    shake = std::max(shake, d.hp == 0 ? 0.2f : (heavy ? 0.09f : 0.035f));
    if (counter) say(a.side, "КОНТРАТАКА!", 60);
    if (d.comboHits >= 2) say(a.side, hitsWord(d.comboHits) + "  " + std::to_string(d.comboDmg), 80);
}

void Match::beginThrow(Fighter& a, Fighter& d) {
    a.setState(St::Throwing);
    a.throwMove = a.moveId;
    a.throwBroken = false;
    a.vx = 0;
    d.setState(St::Thrown);
    d.moveId = -1;
    d.vx = d.vy = 0;
    d.facingRight = !a.facingRight;
    sfx(Sfx::Whoosh, 0.7f, 0.7f);
}

void Match::updateThrow(Fighter& a, Fighter& o) {
    int f = a.stFrame;
    float fc = a.face();
    const MoveDef& m = a.def->moves[a.throwMove];
    if (a.throwBroken) {
        if (f >= 18) a.setState(St::Stand);
        return;
    }
    if (f <= 14 && o.st == St::Thrown) {
        int breakBtn = (m.btn & B1) ? B1 : B2;
        if (o.pressedWithin(1) & breakBtn) {
            a.throwBroken = true;
            a.stFrame = 0;
            a.vx = -fc * 3.0f;
            o.setState(St::Blockstun, 16);
            o.vx = fc * 3.0f;
            sfx(Sfx::Block, 1.0f, 0.7f);
            say(o.side, "ВЫРВАЛСЯ!", 60);
            return;
        }
    }
    if (o.st != St::Thrown) return;
    float k = clampf((f - 10) / 30.0f, 0, 1);
    o.pos.x = a.pos.x + fc * (0.65f + 0.3f * k);
    o.pos.y = std::sin(k * PI) * 0.9f;
    o.vx = o.vy = 0;
    if (f == 40) {
        int dmg = int(std::lround(m.dmg * (a.rage() ? 1.12f : 1.0f)));
        o.hp -= dmg;
        if (o.training) o.hp = std::max(o.hp, 1);
        lastDamage[a.side] = dmg;
        lastMove[a.side] = m.name;
        o.pos = V3{a.pos.x + fc * 0.95f, 0, 0};
        if (o.pos.x > kWall) o.pos.x = kWall;
        if (o.pos.x < -kWall) o.pos.x = -kWall;
        if (o.hp <= 0) {
            o.hp = 0;
            o.isKO = true;
            o.setState(St::KO);
            slowFrames = 60;
            sfx(Sfx::KO, 1.0f);
        } else {
            o.setState(St::Down);
        }
        o.facingRight = !a.facingRight;
        sfx(Sfx::Thud, 1.0f);
        sfx(Sfx::HitHeavy, 0.9f, 0.8f);
        dust(o.pos, 20);
        shake = std::max(shake, 0.14f);
        say(a.side, m.name, 70);
    }
    if (f >= 40 + 28) a.setState(St::Stand);
}
