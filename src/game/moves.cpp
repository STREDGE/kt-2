#include "moves.h"

#include <cmath>

Pose poseStance() {
    Pose p{};
    p.rootOff = {0, -0.06f, 0};
    p.j[J_PELVIS] = {0, -20, 0};
    p.j[J_CHEST] = {0, -15, -6};
    p.j[J_HEAD] = {0, 30, 4};
    p.j[J_UARM_L] = {15, 0, 45};
    p.j[J_FARM_L] = {0, 0, 105};
    p.j[J_UARM_R] = {-20, 0, 25};
    p.j[J_FARM_R] = {0, 0, 125};
    p.j[J_THIGH_L] = {5, 0, 22};
    p.j[J_SHIN_L] = {0, 0, -22};
    p.j[J_THIGH_R] = {-5, 0, -18};
    p.j[J_SHIN_R] = {0, 0, -14};
    return p;
}

Pose poseCrouch() {
    Pose p = poseStance();
    p.rootOff = {0, -0.48f, 0};
    p.j[J_CHEST] = {0, -10, -32};
    p.j[J_HEAD] = {0, 25, 24};
    p.j[J_UARM_L] = {15, 0, 60};
    p.j[J_FARM_L] = {0, 0, 100};
    p.j[J_UARM_R] = {-20, 0, 40};
    p.j[J_FARM_R] = {0, 0, 120};
    p.j[J_THIGH_L] = {8, 0, 95};
    p.j[J_SHIN_L] = {0, 0, -125};
    p.j[J_THIGH_R] = {-8, 0, 62};
    p.j[J_SHIN_R] = {0, 0, -135};
    return p;
}

Pose poseWalk(float ph) {
    Pose p = poseStance();
    float s = std::sin(ph), c = std::cos(ph);
    p.rootOff.y += -0.02f + 0.02f * std::fabs(c);
    p.j[J_THIGH_L].z = 22 + 16 * s;
    p.j[J_SHIN_L].z = -22 - 22 * std::max(0.0f, c);
    p.j[J_THIGH_R].z = -18 - 16 * s;
    p.j[J_SHIN_R].z = -14 - 22 * std::max(0.0f, -c);
    return p;
}

Pose poseJump(float k) {
    Pose p = poseStance();
    p.rootOff = {0, 0.05f, 0};
    float tuck = std::sin(clampf(k, 0, 1) * PI);
    p.j[J_THIGH_L].z = 30 + 50 * tuck;
    p.j[J_SHIN_L].z = -30 - 70 * tuck;
    p.j[J_THIGH_R].z = 10 + 40 * tuck;
    p.j[J_SHIN_R].z = -40 - 60 * tuck;
    p.j[J_UARM_L] = {25, 0, 70};
    p.j[J_UARM_R] = {-30, 0, 50};
    return p;
}

Pose poseHit(Lvl lvl, float k) {
    Pose p = poseStance();
    float a = smooth01(k);
    if (lvl == Lvl::High) {
        p.j[J_CHEST].z += 22 * a;
        p.j[J_HEAD].z += 30 * a;
        p.j[J_HEAD].y -= 20 * a;
        p.rootOff.x -= 0.06f * a;
    } else if (lvl == Lvl::Mid) {
        p.j[J_CHEST].z -= 28 * a;
        p.j[J_HEAD].z += 10 * a;
        p.rootOff.y -= 0.08f * a;
    } else {
        p.j[J_THIGH_L].z -= 25 * a;
        p.j[J_SHIN_L].z -= 30 * a;
        p.j[J_CHEST].z -= 12 * a;
        p.rootOff.y -= 0.06f * a;
    }
    p.j[J_UARM_L].z -= 25 * a;
    p.j[J_FARM_L].z -= 50 * a;
    p.j[J_UARM_R].z -= 15 * a;
    p.j[J_FARM_R].z -= 50 * a;
    return p;
}

Pose poseBlock(bool crouch) {
    Pose p = crouch ? poseCrouch() : poseStance();
    p.j[J_UARM_L].z += 18;
    p.j[J_FARM_L].z = 135;
    p.j[J_UARM_R].z += 28;
    p.j[J_FARM_R].z = 138;
    p.j[J_CHEST].z += 6;
    p.j[J_HEAD].z -= 8;
    return p;
}

Pose poseAir(float t) {
    Pose p = poseStance();
    float spin = std::min(t * 7.0f, 95.0f);
    p.rootRot = {0, 0, spin};
    p.rootOff = {0, -0.2f, 0};
    p.j[J_CHEST] = {0, -5, 10};
    p.j[J_HEAD] = {0, 10, 15};
    float w = std::sin(t * 0.25f) * 15;
    p.j[J_UARM_L] = {30, 0, 120 + w};
    p.j[J_FARM_L] = {0, 0, 25};
    p.j[J_UARM_R] = {-30, 0, 140 - w};
    p.j[J_FARM_R] = {0, 0, 30};
    p.j[J_THIGH_L] = {10, 0, 45 + w};
    p.j[J_SHIN_L] = {0, 0, -50};
    p.j[J_THIGH_R] = {-10, 0, 15 - w};
    p.j[J_SHIN_R] = {0, 0, -30};
    return p;
}

Pose poseDown() {
    Pose p{};
    p.rootRot = {0, 0, 90};
    p.rootOff = {0, -0.83f, 0};
    p.j[J_CHEST] = {0, 0, 2};
    p.j[J_HEAD] = {0, 20, -10};
    p.j[J_UARM_L] = {40, 0, 30};
    p.j[J_FARM_L] = {0, 0, 40};
    p.j[J_UARM_R] = {-40, 0, 20};
    p.j[J_FARM_R] = {0, 0, 30};
    p.j[J_THIGH_L] = {8, 0, 8};
    p.j[J_SHIN_L] = {0, 0, -20};
    p.j[J_THIGH_R] = {-8, 0, 25};
    p.j[J_SHIN_R] = {0, 0, -45};
    return p;
}

Pose poseWin(int variant, float t) {
    Pose p = poseStance();
    p.rootOff = {0, -0.02f, 0};
    p.j[J_THIGH_L].z = 8;
    p.j[J_SHIN_L].z = -5;
    p.j[J_THIGH_R].z = -8;
    p.j[J_SHIN_R].z = -5;
    float b = std::sin(t * 0.08f) * 6;
    if (variant == 0) {
        p.j[J_UARM_R] = {-15, 0, 170 + b};
        p.j[J_FARM_R] = {0, 0, 15};
        p.j[J_HEAD].z = 15;
    } else if (variant == 1) {
        p.j[J_CHEST] = {0, 0, 0};
        p.j[J_UARM_L] = {50, 0, 20};
        p.j[J_FARM_L] = {0, 0, 120};
        p.j[J_UARM_R] = {-50, 0, 20};
        p.j[J_FARM_R] = {0, 0, 120};
        p.j[J_HEAD] = {0, 40, 8 + b};
    } else {
        p.j[J_UARM_R] = {-60, 0, 100 + b};
        p.j[J_FARM_R] = {0, 0, 70};
        p.j[J_UARM_L] = {60, 0, 100 - b};
        p.j[J_FARM_L] = {0, 0, 70};
        p.j[J_CHEST].z = 10;
        p.j[J_HEAD].z = 20;
    }
    return p;
}

Pose poseIntro(int variant, float t) {
    Pose p = poseStance();
    float s = std::sin(t * 0.12f);
    if (variant == 0) {
        p.j[J_UARM_R].z = 60 + 20 * s;
        p.j[J_FARM_R].z = 90;
        p.j[J_UARM_L].z = 60 - 20 * s;
    } else if (variant == 1) {
        p.j[J_CHEST].y -= 15 * s;
        p.j[J_THIGH_L].z = 40 + 25 * std::max(0.0f, s);
    } else {
        p.j[J_HEAD].y += 25 * s;
        p.j[J_HEAD].x += 8 * s;
        p.j[J_UARM_R] = {-40, 0, 20};
        p.j[J_FARM_R] = {0, 0, 135};
    }
    return p;
}

Pose poseThrown(float k) {
    Pose p = poseAir(k * 40);
    p.rootRot.z = -60 + 200 * smooth01(k);
    return p;
}

void animKeys(Anim a, Pose& w, Pose& s) {
    w = poseStance();
    s = poseStance();
    switch (a) {
        case Anim::Jab:
            w.j[J_CHEST].y = -25;
            w.j[J_UARM_L] = {15, 0, 55};
            w.j[J_FARM_L].z = 110;
            s.j[J_CHEST] = {0, -32, -6};
            s.j[J_UARM_L] = {6, 0, 92};
            s.j[J_FARM_L].z = 4;
            s.rootOff.x = 0.05f;
            break;
        case Anim::Straight:
            w.j[J_CHEST].y = -38;
            s.j[J_PELVIS].y = 0;
            s.j[J_CHEST] = {0, 28, -8};
            s.j[J_UARM_R] = {-3, 0, 92};
            s.j[J_FARM_R].z = 4;
            s.j[J_THIGH_R].z = -28;
            s.rootOff.x = 0.1f;
            break;
        case Anim::Hook:
            w.j[J_CHEST].y = -45;
            w.j[J_UARM_L] = {55, 0, 55};
            w.j[J_FARM_L].z = 95;
            s.j[J_CHEST] = {0, 22, -4};
            s.j[J_UARM_L] = {35, 0, 88};
            s.j[J_FARM_L].z = 75;
            s.rootOff.x = 0.06f;
            break;
        case Anim::Uppercut:
            w.rootOff.y = -0.2f;
            w.j[J_CHEST] = {0, -32, -22};
            w.j[J_UARM_R] = {-15, 0, 5};
            w.j[J_FARM_R].z = 80;
            w.j[J_THIGH_L].z = 45;
            w.j[J_SHIN_L].z = -60;
            w.j[J_THIGH_R].z = 0;
            w.j[J_SHIN_R].z = -55;
            s.rootOff = {0.08f, 0.04f, 0};
            s.j[J_CHEST] = {0, 22, 12};
            s.j[J_UARM_R] = {-10, 0, 155};
            s.j[J_FARM_R].z = 45;
            s.j[J_HEAD].z = 15;
            break;
        case Anim::BodyBlow:
            w.rootOff.y = -0.12f;
            w.j[J_CHEST] = {0, -32, -12};
            s.rootOff = {0.12f, -0.16f, 0};
            s.j[J_CHEST] = {0, 22, -22};
            s.j[J_UARM_R] = {-5, 0, 72};
            s.j[J_FARM_R].z = 25;
            s.j[J_THIGH_L].z = 45;
            s.j[J_SHIN_L].z = -55;
            break;
        case Anim::LowPunch:
            w = poseCrouch();
            s = poseCrouch();
            s.j[J_UARM_L] = {10, 0, 55};
            s.j[J_FARM_L].z = 2;
            s.j[J_CHEST].z = -40;
            s.rootOff.x = 0.05f;
            break;
        case Anim::Elbow:
            w.j[J_CHEST].y = -42;
            s.j[J_CHEST] = {0, 32, -10};
            s.j[J_UARM_R] = {-35, 0, 95};
            s.j[J_FARM_R].z = 150;
            s.rootOff.x = 0.16f;
            break;
        case Anim::FrontKick:
            w.j[J_THIGH_L].z = 90;
            w.j[J_SHIN_L].z = -105;
            w.j[J_CHEST].z = 6;
            s.j[J_THIGH_L].z = 88;
            s.j[J_SHIN_L].z = -4;
            s.j[J_CHEST].z = 18;
            s.rootOff.x = 0.06f;
            break;
        case Anim::MidKick:
            w.j[J_PELVIS].y = 15;
            w.j[J_THIGH_R] = {-20, 0, 60};
            w.j[J_SHIN_R].z = -95;
            s.j[J_PELVIS].y = 45;
            s.j[J_CHEST] = {0, -30, 20};
            s.j[J_THIGH_R] = {-35, 0, 92};
            s.j[J_SHIN_R].z = -5;
            s.j[J_UARM_R].z = -10;
            break;
        case Anim::HighKick:
            w.j[J_PELVIS].y = 15;
            w.j[J_THIGH_R] = {-20, 0, 80};
            w.j[J_SHIN_R].z = -100;
            s.j[J_PELVIS].y = 40;
            s.j[J_CHEST] = {0, -30, 32};
            s.j[J_THIGH_R] = {-25, 0, 128};
            s.j[J_SHIN_R].z = -4;
            s.j[J_UARM_R].z = -15;
            break;
        case Anim::LowKick:
            w.j[J_THIGH_L].z = 50;
            w.j[J_SHIN_L].z = -60;
            s.j[J_THIGH_L] = {12, 0, 46};
            s.j[J_SHIN_L].z = -2;
            s.j[J_CHEST].z = 8;
            s.rootOff = {0.05f, -0.08f, 0};
            break;
        case Anim::Sweep:
            w = poseCrouch();
            s = poseCrouch();
            s.rootOff = {0.05f, -0.56f, 0};
            s.j[J_CHEST] = {0, -25, -45};
            s.j[J_THIGH_R] = {-15, 0, 82};
            s.j[J_SHIN_R].z = -6;
            s.j[J_UARM_L] = {20, 0, 15};
            s.j[J_FARM_L].z = 20;
            break;
        case Anim::Knee:
            w.j[J_UARM_L] = {25, 0, 95};
            w.j[J_UARM_R] = {-25, 0, 95};
            s.j[J_UARM_L] = {25, 0, 80};
            s.j[J_FARM_L].z = 70;
            s.j[J_UARM_R] = {-25, 0, 80};
            s.j[J_FARM_R].z = 70;
            s.j[J_THIGH_R] = {-5, 0, 115};
            s.j[J_SHIN_R].z = -125;
            s.j[J_CHEST].z = -12;
            s.rootOff = {0.1f, 0.05f, 0};
            break;
        case Anim::Axe:
            w.j[J_THIGH_L].z = 150;
            w.j[J_SHIN_L].z = -8;
            w.j[J_CHEST].z = 30;
            s.j[J_THIGH_L].z = 62;
            s.j[J_SHIN_L].z = -4;
            s.j[J_CHEST].z = 5;
            s.rootOff.x = 0.08f;
            break;
        case Anim::JumpKick:
            w = poseJump(0.5f);
            s = poseJump(0.5f);
            s.j[J_THIGH_L].z = 92;
            s.j[J_SHIN_L].z = -4;
            s.j[J_THIGH_R].z = 10;
            s.j[J_SHIN_R].z = -100;
            s.j[J_CHEST].z = 22;
            break;
        case Anim::Grab:
            w.j[J_UARM_L] = {25, 0, 80};
            w.j[J_FARM_L].z = 40;
            w.j[J_UARM_R] = {-25, 0, 80};
            w.j[J_FARM_R].z = 40;
            s = w;
            s.j[J_UARM_L].z = 92;
            s.j[J_FARM_L].z = 50;
            s.j[J_UARM_R].z = 92;
            s.j[J_FARM_R].z = 50;
            s.rootOff.x = 0.12f;
            break;
        case Anim::Headbutt:
            w.j[J_CHEST].z = 22;
            w.j[J_HEAD].z = 22;
            s.j[J_CHEST].z = -32;
            s.j[J_HEAD].z = -20;
            s.rootOff.x = 0.18f;
            break;
        case Anim::Backfist:
            w.j[J_CHEST].y = 10;
            w.j[J_UARM_L] = {40, 0, 70};
            w.j[J_FARM_L].z = 130;
            s.j[J_CHEST].y = -60;
            s.j[J_UARM_L] = {10, 0, 92};
            s.j[J_FARM_L].z = 2;
            s.rootOff.x = 0.08f;
            break;
        case Anim::Hammer:
            w.j[J_UARM_L] = {15, 0, 170};
            w.j[J_FARM_L].z = 30;
            w.j[J_UARM_R] = {-15, 0, 170};
            w.j[J_FARM_R].z = 30;
            w.j[J_CHEST].z = 15;
            s.j[J_UARM_L] = {15, 0, 62};
            s.j[J_FARM_L].z = 8;
            s.j[J_UARM_R] = {-15, 0, 62};
            s.j[J_FARM_R].z = 8;
            s.j[J_CHEST].z = -28;
            s.rootOff = {0.12f, -0.08f, 0};
            break;
    }
}

namespace {

MoveDef mv(const char* name, int dir, int btn, int chain, int st, int act, int rec, int dmg, Lvl lvl, Eff eff,
           float reach, float hy, float rad, Anim anim, int hitstun = 16, int blockstun = 10, float launch = 0,
           float push = 1.0f) {
    MoveDef m;
    m.name = name;
    m.dir = dir;
    m.btn = btn;
    m.chainFrom = chain;
    m.startup = st;
    m.active = act;
    m.recovery = rec;
    m.dmg = dmg;
    m.lvl = lvl;
    m.eff = eff;
    m.reach = reach;
    m.hy = hy;
    m.rad = rad;
    m.advance = 0;
    m.hitstun = hitstun;
    m.blockstun = blockstun;
    m.launch = launch;
    m.push = push;
    m.anim = anim;
    m.crouchBase = anim == Anim::LowPunch || anim == Anim::Sweep;
    m.heavy = dmg >= 16;
    return m;
}

std::vector<CharDef> buildRoster() {
    std::vector<CharDef> r;

    {
        CharDef c;
        c.name = "ГОША";
        c.nick = "КУЛАК С КАШТАКА";
        c.style = "БОКС";
        c.look.top = {0.72f, 0.08f, 0.10f};
        c.look.sleeve = c.look.top;
        c.look.forearm = c.look.top;
        c.look.pants = {0.72f, 0.08f, 0.10f};
        c.look.shoes = {0.9f, 0.9f, 0.92f};
        c.look.hair = {0.12f, 0.08f, 0.06f};
        c.look.accent = {0.95f, 0.95f, 0.95f};
        c.look.stripes = true;
        c.look.gloves = false;
        c.walkF = 2.4f;
        c.walkB = 2.0f;
        c.weight = 1.0f;
        c.maxHp = 170;
        auto& m = c.moves;
        m.push_back(mv("ДЖЕБ", 5, B1, -1, 10, 2, 12, 7, Lvl::High, Eff::Normal, 0.80f, 1.46f, 0.18f, Anim::Jab, 14, 10));
        m.push_back(mv("ДВОЙКА", 5, B2, 0, 11, 2, 15, 11, Lvl::High, Eff::Normal, 0.86f, 1.44f, 0.19f, Anim::Straight, 16, 10));
        m.push_back(mv("ХУК", 5, B1, 1, 14, 3, 20, 17, Lvl::High, Eff::Knockback, 0.74f, 1.46f, 0.24f, Anim::Hook, 22, 12, 0, 1.6f));
        m.push_back(mv("ПРЯМОЙ", 5, B2, -1, 12, 2, 16, 12, Lvl::High, Eff::Normal, 0.86f, 1.44f, 0.19f, Anim::Straight, 16, 10));
        m.push_back(mv("ЛОУ-КИК", 5, B3, -1, 14, 2, 18, 9, Lvl::Low, Eff::Normal, 0.82f, 0.30f, 0.22f, Anim::LowKick, 16, 12));
        m.push_back(mv("МИДЛ-КИК", 5, B4, -1, 15, 3, 20, 14, Lvl::Mid, Eff::Normal, 0.88f, 1.00f, 0.22f, Anim::MidKick, 18, 12));
        m.push_back(mv("АППЕРКОТ", 3, B2, -1, 15, 3, 24, 16, Lvl::Mid, Eff::Launch, 0.62f, 1.18f, 0.27f, Anim::Uppercut, 20, 14, 9.2f));
        m.push_back(mv("ПО КОРПУСУ", 6, B2, -1, 14, 3, 18, 17, Lvl::Mid, Eff::Knockback, 0.82f, 1.02f, 0.22f, Anim::BodyBlow, 20, 12, 0, 1.4f));
        m.push_back(mv("НИЖНИЙ ДЖЕБ", 2, B1, -1, 11, 2, 14, 6, Lvl::Low, Eff::Normal, 0.78f, 0.38f, 0.2f, Anim::LowPunch, 14, 10));
        m.push_back(mv("ПОДСЕЧКА", 2, B4, -1, 18, 3, 26, 14, Lvl::Low, Eff::Knockdown, 0.98f, 0.16f, 0.25f, Anim::Sweep, 20, 14));
        m.push_back(mv("ОВЕРХЕНД", 4, B2, -1, 19, 3, 20, 24, Lvl::High, Eff::Knockdown, 0.80f, 1.48f, 0.24f, Anim::Hook, 24, 14));
        m.push_back(mv("КОЛЕНО", 6, B4, -1, 16, 3, 22, 18, Lvl::Mid, Eff::Launch, 0.56f, 1.00f, 0.26f, Anim::Knee, 20, 12, 7.8f));
        m.push_back(mv("УДАР В ПРЫЖКЕ", 0, B3 | B4, -1, 8, 7, 10, 14, Lvl::Mid, Eff::Knockback, 0.70f, 0.90f, 0.26f, Anim::JumpKick, 18, 12));
        m.push_back(mv("ЧЕРЕЗ БЕДРО", 5, B1 | B3, -1, 12, 2, 28, 35, Lvl::Throw, Eff::Knockdown, 0.75f, 1.2f, 0.3f, Anim::Grab));
        m.push_back(mv("ЛБОМ", 5, B2 | B4, -1, 12, 2, 28, 38, Lvl::Throw, Eff::Knockdown, 0.75f, 1.2f, 0.3f, Anim::Grab));
        r.push_back(c);
    }
    {
        CharDef c;
        c.name = "ЛИДА";
        c.nick = "САМБИСТКА ИЗ ТПУ";
        c.style = "САМБО";
        c.dims.scale = 0.95f;
        c.dims.width = 0.88f;
        c.look.skin = {0.92f, 0.76f, 0.66f};
        c.look.top = {0.12f, 0.25f, 0.70f};
        c.look.sleeve = c.look.top;
        c.look.forearm = c.look.skin;
        c.look.pants = {0.10f, 0.10f, 0.14f};
        c.look.shoes = {0.12f, 0.25f, 0.70f};
        c.look.hair = {0.75f, 0.55f, 0.25f};
        c.look.accent = {0.95f, 0.85f, 0.2f};
        c.look.hairStyle = Hair::Ponytail;
        c.walkF = 2.6f;
        c.walkB = 2.2f;
        c.weight = 1.08f;
        c.maxHp = 165;
        auto& m = c.moves;
        m.push_back(mv("ДЖЕБ", 5, B1, -1, 10, 2, 12, 6, Lvl::High, Eff::Normal, 0.76f, 1.40f, 0.18f, Anim::Jab, 14, 10));
        m.push_back(mv("КРОСС", 5, B2, 0, 12, 2, 15, 10, Lvl::High, Eff::Normal, 0.82f, 1.38f, 0.19f, Anim::Straight, 16, 10));
        m.push_back(mv("ХАЙ-КИК", 5, B4, 1, 15, 3, 22, 18, Lvl::High, Eff::Knockdown, 0.92f, 1.40f, 0.24f, Anim::HighKick, 22, 14));
        m.push_back(mv("ПРЯМОЙ", 5, B2, -1, 12, 2, 15, 11, Lvl::High, Eff::Normal, 0.82f, 1.38f, 0.19f, Anim::Straight, 16, 10));
        m.push_back(mv("ЛОУ-КИК", 5, B3, -1, 13, 2, 17, 8, Lvl::Low, Eff::Normal, 0.84f, 0.30f, 0.22f, Anim::LowKick, 16, 12));
        m.push_back(mv("ВЕРТУШКА", 5, B4, -1, 14, 3, 20, 15, Lvl::High, Eff::Normal, 0.94f, 1.40f, 0.23f, Anim::HighKick, 18, 12));
        m.push_back(mv("ФРОНТ-КИК", 6, B3, -1, 14, 3, 20, 14, Lvl::Mid, Eff::Knockback, 0.92f, 1.00f, 0.22f, Anim::FrontKick, 18, 12, 0, 1.8f));
        m.push_back(mv("СВЕЧА", 3, B4, -1, 15, 3, 24, 15, Lvl::Mid, Eff::Launch, 0.70f, 1.10f, 0.26f, Anim::FrontKick, 20, 14, 9.6f));
        m.push_back(mv("ПОДСЕЧКА", 2, B3, -1, 16, 3, 24, 13, Lvl::Low, Eff::Knockdown, 1.00f, 0.16f, 0.25f, Anim::Sweep, 20, 14));
        m.push_back(mv("НИЖНИЙ ДЖЕБ", 2, B1, -1, 11, 2, 14, 6, Lvl::Low, Eff::Normal, 0.74f, 0.38f, 0.2f, Anim::LowPunch, 14, 10));
        m.push_back(mv("ТОПОР", 4, B4, -1, 20, 3, 22, 22, Lvl::Mid, Eff::Knockdown, 0.84f, 1.10f, 0.26f, Anim::Axe, 22, 14));
        m.push_back(mv("ДВОЙНОЙ", 5, B4, 4, 14, 3, 20, 13, Lvl::Mid, Eff::Normal, 0.88f, 1.00f, 0.22f, Anim::MidKick, 18, 12));
        m.push_back(mv("УДАР В ПРЫЖКЕ", 0, B3 | B4, -1, 7, 7, 10, 14, Lvl::Mid, Eff::Knockback, 0.72f, 0.90f, 0.26f, Anim::JumpKick, 18, 12));
        m.push_back(mv("ЧЕРЕЗ БЕДРО", 5, B1 | B3, -1, 12, 2, 28, 38, Lvl::Throw, Eff::Knockdown, 0.78f, 1.2f, 0.3f, Anim::Grab));
        m.push_back(mv("РЫЧАГ ЛОКТЯ", 5, B2 | B4, -1, 12, 2, 28, 42, Lvl::Throw, Eff::Knockdown, 0.78f, 1.2f, 0.3f, Anim::Grab));
        r.push_back(c);
    }
    {
        CharDef c;
        c.name = "РОМА";
        c.nick = "БАЙКЕР С ЧЕРЕМОШНИКОВ";
        c.style = "УЛИЧНЫЙ БОЙ";
        c.dims.scale = 1.07f;
        c.dims.width = 1.2f;
        c.dims.limbR = 0.072f;
        c.look.skin = {0.80f, 0.60f, 0.48f};
        c.look.top = {0.08f, 0.08f, 0.09f};
        c.look.sleeve = c.look.top;
        c.look.forearm = c.look.top;
        c.look.pants = {0.16f, 0.24f, 0.42f};
        c.look.shoes = {0.22f, 0.14f, 0.08f};
        c.look.hair = {0.35f, 0.25f, 0.18f};
        c.look.accent = {0.55f, 0.55f, 0.58f};
        c.look.hairStyle = Hair::Bald;
        c.look.beard = true;
        c.look.glasses = true;
        c.walkF = 2.0f;
        c.walkB = 1.7f;
        c.weight = 0.9f;
        c.maxHp = 180;
        auto& m = c.moves;
        m.push_back(mv("ДЖЕБ", 5, B1, -1, 11, 2, 13, 8, Lvl::High, Eff::Normal, 0.82f, 1.52f, 0.19f, Anim::Jab, 14, 10));
        m.push_back(mv("БЭКФИСТ", 5, B1, 0, 13, 2, 17, 12, Lvl::High, Eff::Normal, 0.88f, 1.52f, 0.21f, Anim::Backfist, 16, 10));
        m.push_back(mv("ТЯЖЕЛЫЙ ПРЯМОЙ", 5, B2, -1, 14, 2, 18, 16, Lvl::High, Eff::Knockback, 0.90f, 1.50f, 0.21f, Anim::Straight, 18, 12, 0, 1.6f));
        m.push_back(mv("МОЛОТ", 6, B2, -1, 20, 3, 22, 26, Lvl::Mid, Eff::Knockdown, 0.82f, 1.20f, 0.28f, Anim::Hammer, 24, 14));
        m.push_back(mv("ПИНОК", 5, B3, -1, 15, 3, 20, 13, Lvl::Mid, Eff::Knockback, 0.94f, 1.00f, 0.22f, Anim::FrontKick, 18, 12, 0, 2.0f));
        m.push_back(mv("НОГОЙ С РАЗВОРОТА", 5, B4, -1, 17, 3, 22, 18, Lvl::Mid, Eff::Normal, 0.92f, 1.05f, 0.23f, Anim::MidKick, 20, 12));
        m.push_back(mv("АППЕРКОТ", 3, B2, -1, 16, 3, 24, 18, Lvl::Mid, Eff::Launch, 0.64f, 1.20f, 0.27f, Anim::Uppercut, 20, 14, 8.6f));
        m.push_back(mv("ЛОКОТЬ", 6, B1, -1, 14, 3, 18, 15, Lvl::Mid, Eff::Normal, 0.66f, 1.25f, 0.23f, Anim::Elbow, 20, 12));
        m.push_back(mv("НИЖНИЙ", 2, B1, -1, 12, 2, 15, 7, Lvl::Low, Eff::Normal, 0.80f, 0.38f, 0.2f, Anim::LowPunch, 14, 10));
        m.push_back(mv("ПОДСЕЧКА", 2, B4, -1, 20, 3, 26, 16, Lvl::Low, Eff::Knockdown, 1.02f, 0.16f, 0.26f, Anim::Sweep, 20, 14));
        m.push_back(mv("ГОЛОВОЙ", 4, B1, -1, 16, 3, 20, 20, Lvl::Mid, Eff::Knockback, 0.62f, 1.40f, 0.24f, Anim::Headbutt, 22, 12, 0, 1.5f));
        m.push_back(mv("КОЛЕНО", 6, B4, -1, 16, 3, 22, 18, Lvl::Mid, Eff::Launch, 0.58f, 1.00f, 0.26f, Anim::Knee, 20, 12, 7.6f));
        m.push_back(mv("УДАР В ПРЫЖКЕ", 0, B3 | B4, -1, 9, 7, 10, 16, Lvl::Mid, Eff::Knockback, 0.72f, 0.90f, 0.26f, Anim::JumpKick, 18, 12));
        m.push_back(mv("ОБ КОЛЕНО", 5, B1 | B3, -1, 13, 2, 28, 40, Lvl::Throw, Eff::Knockdown, 0.80f, 1.2f, 0.3f, Anim::Grab));
        m.push_back(mv("БАЙКЕРСКИЙ ЗАХВАТ", 5, B2 | B4, -1, 13, 2, 28, 45, Lvl::Throw, Eff::Knockdown, 0.80f, 1.2f, 0.3f, Anim::Grab));
        r.push_back(c);
    }

    for (auto& c : r) {
        BodyDims& d = c.dims;
        float s = d.scale;
        d.thigh *= s; d.shin *= s; d.torso *= s; d.neck *= s; d.headR *= s;
        d.upperArm *= s; d.forearm *= s; d.shoulderW *= s * d.width; d.hipW *= s * d.width;
        d.limbR *= s; d.fistR *= s;
    }
    return r;
}

}  // namespace

const std::vector<CharDef>& roster() {
    static std::vector<CharDef> r = buildRoster();
    return r;
}
