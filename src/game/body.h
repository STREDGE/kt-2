#pragma once
#include "../engine/math.h"
#include "../engine/renderer.h"

// Joint convention (fighter facing +X, its right side towards the camera at +Z):
//  limbs: +Z angle swings the limb forward; knees bend with negative Z, elbows with positive Z;
//  chest/head: +Z leans back; +Y twist brings the right shoulder forward.
enum Joint { J_PELVIS, J_CHEST, J_HEAD, J_UARM_R, J_FARM_R, J_UARM_L, J_FARM_L, J_THIGH_R, J_SHIN_R,
             J_THIGH_L, J_SHIN_L, J_COUNT };

struct Pose {
    V3 rootOff;
    V3 rootRot;
    V3 j[J_COUNT];
};

Pose lerpPose(const Pose& a, const Pose& b, float t);

struct BodyDims {
    float scale = 1.0f;
    float width = 1.0f;
    float thigh = 0.46f, shin = 0.46f, foot = 0.08f;
    float torso = 0.56f, neck = 0.10f, headR = 0.12f;
    float upperArm = 0.31f, forearm = 0.29f;
    float shoulderW = 0.20f, hipW = 0.10f;
    float limbR = 0.062f, fistR = 0.06f;
    float pelvisHeight() const { return thigh + shin + foot + 0.02f; }
};

enum class Hair { Short, Ponytail, Bald };

struct Look {
    V3 skin{0.86f, 0.68f, 0.56f};
    V3 top{0.7f, 0.1f, 0.1f};
    V3 sleeve{0.7f, 0.1f, 0.1f};
    V3 forearm{0.86f, 0.68f, 0.56f};
    V3 pants{0.15f, 0.15f, 0.2f};
    V3 shoes{0.1f, 0.1f, 0.1f};
    V3 hair{0.15f, 0.1f, 0.08f};
    V3 accent{1, 1, 1};
    Hair hairStyle = Hair::Short;
    bool beard = false;
    bool gloves = false;
    bool stripes = false;
    bool hat = false;
    bool glasses = false;
};

struct BodyMeshes {
    Mesh upperArm, forearm, thigh, shin, neck;
    void build(const BodyDims& d);
};

struct Skeleton {
    M4 m[J_COUNT];
};

Skeleton computeSkeleton(const BodyDims& d, const Pose& p, V3 pos, bool facingRight);
void drawBody(Renderer& r, const BodyMeshes& meshes, const BodyDims& d, const Look& look, const Skeleton& s,
              float glow, V3 glowColor);
