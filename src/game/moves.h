#pragma once
#include <string>
#include <vector>

#include "body.h"

// Directions use numpad notation relative to facing: 6 forward, 4 back, 2 down, 8 up, 5 neutral.
enum Btn { B1 = 1, B2 = 2, B3 = 4, B4 = 8 };

enum class Lvl { High, Mid, Low, Throw };
enum class Eff { Normal, Knockback, Launch, Knockdown };

enum class Anim {
    Jab, Straight, Hook, Uppercut, BodyBlow, LowPunch, Elbow, FrontKick, MidKick, HighKick, LowKick, Sweep, Knee,
    Axe, JumpKick, Grab, Headbutt, Backfist, Hammer
};

struct MoveDef {
    std::string name;
    int dir;        // 5 neutral (also accepts 4/6), other values must match exactly; 0 = airborne
    int btn;        // button mask that must be pressed
    int chainFrom;  // index of the move this one continues, -1 for none
    int startup, active, recovery;
    int dmg;
    Lvl lvl;
    Eff eff;
    float reach, hy, rad;
    float advance;
    int hitstun, blockstun;
    float launch;
    float push;
    Anim anim;
    bool crouchBase;
    bool heavy;
};

struct CharDef {
    std::string name;
    std::string nick;
    std::string style;
    BodyDims dims;
    Look look;
    float walkF, walkB, weight;
    int maxHp;
    std::vector<MoveDef> moves;
};

const std::vector<CharDef>& roster();

Pose poseStance();
Pose poseCrouch();
Pose poseWalk(float phase);
Pose poseJump(float k);
Pose poseHit(Lvl lvl, float k);
Pose poseBlock(bool crouch);
Pose poseAir(float t);
Pose poseDown();
Pose poseWin(int variant, float t);
Pose poseIntro(int variant, float t);
Pose poseThrown(float k);
void animKeys(Anim a, Pose& windup, Pose& strike);
