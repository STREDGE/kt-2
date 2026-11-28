#pragma once
#include "moves.h"

struct Pad {
    int dir = 5;  // absolute numpad direction: 4 left, 6 right
    int btn = 0;  // held buttons mask
};

enum class St {
    Stand, Walk, Crouch, Dash, Backdash, PreJump, Jump, Land, Attack, Hitstun, Blockstun, Air, Down, GetUp,
    WallSplat, Throwing, Thrown, KO, Win, Intro
};

constexpr float kWall = 6.2f;
constexpr int kBufLen = 32;

struct Fighter {
    const CharDef* def = nullptr;
    int side = 0;
    BodyMeshes meshes;

    V3 pos;
    float vx = 0, vy = 0;
    bool facingRight = true;
    St st = St::Stand;
    int stFrame = 0;
    int stDur = 0;
    int moveId = -1;
    int moveFrame = 0;
    bool noBlock = false;
    bool moveHit = false;
    int chainQueued = -1;
    int hp = 0;
    float hpTrail = 0;
    int comboHits = 0;
    int comboDmg = 0;
    int hitstop = 0;
    bool crouchStun = false;
    Lvl lastHitLvl = Lvl::High;
    float walkPhase = 0;
    int jumpDir = 8;
    bool airAttackUsed = false;
    int throwMove = -1;
    bool throwBroken = false;
    int wins = 0;
    int winVariant = 0;
    bool isKO = false;
    bool training = false;

    int dirBuf[kBufLen] = {};
    int btnBuf[kBufLen] = {};
    int pressBuf[kBufLen] = {};
    int bufHead = 0;

    Pose display;
    bool displayInit = false;

    void init(const CharDef* d, int side, float x);
    void resetForRound(float x);
    void feed(const Pad& pad);
    int dir() const { return dirBuf[bufHead]; }
    int held() const { return btnBuf[bufHead]; }
    int pressedWithin(int frames) const;
    bool doubleTap(int d) const;

    const MoveDef* move() const { return moveId >= 0 ? &def->moves[moveId] : nullptr; }
    bool grounded() const { return st != St::Jump && st != St::Air && st != St::Thrown && st != St::WallSplat; }
    bool actionable() const { return st == St::Stand || st == St::Walk || st == St::Crouch; }
    bool crouching() const;
    bool invulnerable() const {
        return st == St::GetUp || st == St::KO || st == St::Throwing || st == St::Thrown || st == St::Win ||
               st == St::Intro;
    }
    bool rage() const { return hp > 0 && hp <= def->maxHp / 4; }
    float face() const { return facingRight ? 1.0f : -1.0f; }

    void setState(St s, int dur = 0);
    void startMove(int id);
    int findMove(int pressed) const;
    Pose targetPose() const;
};
