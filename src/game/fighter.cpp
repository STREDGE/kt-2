#include "fighter.h"

#include <cmath>

void Fighter::init(const CharDef* d, int s, float x) {
    def = d;
    side = s;
    meshes.build(d->dims);
    wins = 0;
    resetForRound(x);
}

void Fighter::resetForRound(float x) {
    pos = {x, 0, 0};
    vx = vy = 0;
    facingRight = side == 0;
    hp = def->maxHp;
    hpTrail = float(hp);
    comboHits = comboDmg = 0;
    hitstop = 0;
    moveId = -1;
    chainQueued = -1;
    isKO = false;
    airAttackUsed = false;
    for (int i = 0; i < kBufLen; ++i) { dirBuf[i] = 5; btnBuf[i] = 0; pressBuf[i] = 0; }
    setState(St::Intro);
    displayInit = false;
}

void Fighter::feed(const Pad& pad) {
    int d = pad.dir;
    if (!facingRight) {
        static const int mirror[10] = {0, 3, 2, 1, 6, 5, 4, 9, 8, 7};
        d = mirror[d];
    }
    int prevBtn = btnBuf[bufHead];
    bufHead = (bufHead + 1) % kBufLen;
    dirBuf[bufHead] = d;
    btnBuf[bufHead] = pad.btn;
    pressBuf[bufHead] = pad.btn & ~prevBtn;
}

int Fighter::pressedWithin(int frames) const {
    int m = 0;
    for (int i = 0; i < frames; ++i) m |= pressBuf[(bufHead - i + kBufLen) % kBufLen];
    return m;
}

bool Fighter::doubleTap(int d) const {
    // Pattern within ~14 frames: d, not d, d (newly entered this frame).
    if (dirBuf[bufHead] != d || dirBuf[(bufHead - 1 + kBufLen) % kBufLen] == d) return false;
    bool gap = false;
    for (int i = 1; i < 14; ++i) {
        int v = dirBuf[(bufHead - i + kBufLen) % kBufLen];
        if (v != d) gap = true;
        else if (gap) return true;
    }
    return false;
}

bool Fighter::crouching() const {
    if (st == St::Crouch) return true;
    if (st == St::Attack && move() && move()->crouchBase) return true;
    if ((st == St::Hitstun || st == St::Blockstun) && crouchStun) return true;
    return false;
}

void Fighter::setState(St s, int dur) {
    st = s;
    stFrame = 0;
    stDur = dur;
}

void Fighter::startMove(int id) {
    moveId = id;
    moveFrame = 0;
    moveHit = false;
    chainQueued = -1;
    setState(St::Attack, def->moves[id].startup + def->moves[id].active + def->moves[id].recovery);
}

int Fighter::findMove(int pressed) const {
    if (!pressed) return -1;
    const auto& mv = def->moves;
    int d = dir();
    bool air = st == St::Jump;
    int best = -1;
    for (int i = 0; i < int(mv.size()); ++i) {
        const MoveDef& m = mv[i];
        if (m.chainFrom >= 0) continue;
        if (air != (m.dir == 0)) continue;
        if (air) {
            if (pressed & m.btn) return i;
            continue;
        }
        if (m.lvl == Lvl::Throw) {
            if ((pressedWithin(3) & m.btn) == m.btn && (held() & m.btn) == m.btn) return i;
            continue;
        }
        if (!(pressed & m.btn)) continue;
        if (m.dir == d) return i;  // exact direction match wins
        if (m.dir == 5 && (d == 5 || d == 4 || d == 6) && best < 0) best = i;
    }
    return best;
}

Pose Fighter::targetPose() const {
    float t = float(stFrame);
    switch (st) {
        case St::Stand: {
            Pose p = poseStance();
            p.rootOff.y += std::sin(t * 0.08f) * 0.012f;
            p.j[J_CHEST].z += std::sin(t * 0.08f) * 1.5f;
            return p;
        }
        case St::Walk: return poseWalk(walkPhase);
        case St::Crouch: return poseCrouch();
        case St::Dash: {
            Pose p = poseWalk(walkPhase);
            p.j[J_CHEST].z -= 12;
            return p;
        }
        case St::Backdash: {
            Pose p = poseStance();
            p.j[J_CHEST].z += 10;
            p.j[J_THIGH_L].z = 40;
            return p;
        }
        case St::PreJump: {
            Pose p = poseCrouch();
            p.rootOff.y = -0.2f;
            return p;
        }
        case St::Jump: {
            if (moveId >= 0) break;
            return poseJump(clampf(t / 40.0f, 0, 1));
        }
        case St::Land: {
            Pose p = poseCrouch();
            p.rootOff.y = -0.25f;
            return p;
        }
        case St::Hitstun: {
            float k = 1.0f - clampf((t - 3) / float(stDur), 0, 1);
            if (crouchStun) {
                Pose p = poseCrouch();
                p.j[J_CHEST].z += 15 * k;
                return p;
            }
            return poseHit(lastHitLvl, k);
        }
        case St::Blockstun: return poseBlock(crouchStun);
        case St::Air: return poseAir(t + 4);
        case St::KO: return pos.y > 0.05f ? poseAir(t + 4) : poseDown();
        case St::Down: return poseDown();
        case St::GetUp: return lerpPose(poseDown(), poseStance(), smooth01(t / float(stDur)));
        case St::WallSplat: {
            Pose p = poseHit(Lvl::High, 1.0f);
            p.j[J_CHEST].z += 15;
            p.j[J_UARM_L].z = -20;
            p.j[J_UARM_R].z = -20;
            p.rootOff.y -= std::min(t * 0.012f, 0.5f);
            return p;
        }
        case St::Throwing: {
            Pose w, s;
            animKeys(Anim::Grab, w, s);
            if (t > 18) {
                s.j[J_CHEST].z = -25;
                s.j[J_UARM_L].z = 40;
                s.j[J_UARM_R].z = 40;
            }
            return s;
        }
        case St::Thrown: return poseThrown(clampf((t - 10) / 30.0f, 0, 1));
        case St::Win: return poseWin(winVariant, t);
        case St::Intro: return poseIntro(winVariant, t);
        case St::Attack: break;
    }
    // Attack (and air attack) keyframes.
    const MoveDef* m = move();
    if (!m) return poseStance();
    Pose w, s;
    animKeys(m->anim, w, s);
    Pose base = m->crouchBase ? poseCrouch() : (m->dir == 0 ? poseJump(0.5f) : poseStance());
    float f = float(moveFrame);
    float wEnd = std::max(1.0f, m->startup * 0.55f);
    float sa = float(m->startup), se = float(m->startup + m->active);
    if (st == St::Jump) {
        // Air attacks keep the strike pose until landing.
        return f < sa ? lerpPose(w, s, smooth01(f / sa)) : s;
    }
    if (f < wEnd) return lerpPose(base, w, smooth01(f / wEnd));
    if (f < sa) return lerpPose(w, s, smooth01((f - wEnd) / (sa - wEnd)));
    if (f < se) return s;
    return lerpPose(s, base, smooth01((f - se) / float(m->recovery)));
}
