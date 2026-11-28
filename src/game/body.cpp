#include "body.h"

Pose lerpPose(const Pose& a, const Pose& b, float t) {
    Pose r;
    r.rootOff = lerp3(a.rootOff, b.rootOff, t);
    r.rootRot = lerp3(a.rootRot, b.rootRot, t);
    for (int i = 0; i < J_COUNT; ++i) r.j[i] = lerp3(a.j[i], b.j[i], t);
    return r;
}

void BodyMeshes::build(const BodyDims& d) {
    upperArm = makeCapsule(d.limbR * 1.05f, d.upperArm);
    forearm = makeCapsule(d.limbR * 0.9f, d.forearm);
    thigh = makeCapsule(d.limbR * 1.45f, d.thigh);
    shin = makeCapsule(d.limbR * 1.15f, d.shin);
    neck = makeCapsule(d.limbR * 0.9f, d.neck + 0.04f);
}

Skeleton computeSkeleton(const BodyDims& d, const Pose& p, V3 pos, bool facingRight) {
    Skeleton s;
    M4 root = translate(pos) * rotY(facingRight ? 0.0f : PI) * translate(V3{0, d.pelvisHeight(), 0} + p.rootOff) *
              rotEuler(p.rootRot);
    s.m[J_PELVIS] = root * rotEuler(p.j[J_PELVIS]);
    s.m[J_CHEST] = s.m[J_PELVIS] * rotEuler(p.j[J_CHEST]);
    s.m[J_HEAD] = s.m[J_CHEST] * translate(V3{0, d.torso + d.neck, 0}) * rotEuler(p.j[J_HEAD]);
    s.m[J_UARM_R] = s.m[J_CHEST] * translate(V3{0, d.torso - 0.05f, d.shoulderW}) * rotEuler(p.j[J_UARM_R]);
    s.m[J_FARM_R] = s.m[J_UARM_R] * translate(V3{0, -d.upperArm, 0}) * rotEuler(p.j[J_FARM_R]);
    s.m[J_UARM_L] = s.m[J_CHEST] * translate(V3{0, d.torso - 0.05f, -d.shoulderW}) * rotEuler(p.j[J_UARM_L]);
    s.m[J_FARM_L] = s.m[J_UARM_L] * translate(V3{0, -d.upperArm, 0}) * rotEuler(p.j[J_FARM_L]);
    s.m[J_THIGH_R] = s.m[J_PELVIS] * translate(V3{0, -0.02f, d.hipW}) * rotEuler(p.j[J_THIGH_R]);
    s.m[J_SHIN_R] = s.m[J_THIGH_R] * translate(V3{0, -d.thigh, 0}) * rotEuler(p.j[J_SHIN_R]);
    s.m[J_THIGH_L] = s.m[J_PELVIS] * translate(V3{0, -0.02f, -d.hipW}) * rotEuler(p.j[J_THIGH_L]);
    s.m[J_SHIN_L] = s.m[J_THIGH_L] * translate(V3{0, -d.thigh, 0}) * rotEuler(p.j[J_SHIN_L]);
    return s;
}

void drawBody(Renderer& r, const BodyMeshes& bm, const BodyDims& d, const Look& look, const Skeleton& s, float glow,
              V3 glowColor) {
    const Mesh& box = r.box();
    const Mesh& sph = r.sphere();
    auto col = [&](V3 c) { return c + glowColor * glow; };
    float em = glow * 0.6f;
    float tw = 0.34f * d.width * d.scale;

    // Pelvis and torso.
    r.drawMesh(box, s.m[J_PELVIS] * translate(V3{0, 0.03f, 0}) * scale(V3{0.22f, 0.17f, tw * 0.82f}), col(look.pants),
               em);
    r.drawMesh(box, s.m[J_CHEST] * translate(V3{0, d.torso * 0.27f, 0}) * scale(V3{0.20f, d.torso * 0.42f, tw * 0.78f}),
               col(look.top), em);
    r.drawMesh(box, s.m[J_CHEST] * translate(V3{0, d.torso * 0.70f, 0}) * scale(V3{0.25f, d.torso * 0.52f, tw}),
               col(look.top), em);
    if (look.stripes) {
        r.drawMesh(box, s.m[J_CHEST] * translate(V3{0.126f, d.torso * 0.55f, 0}) * scale(V3{0.01f, d.torso * 0.8f, 0.05f}),
                   look.accent, 0.1f);
    }
    // Shoulders.
    r.drawMesh(sph, s.m[J_UARM_R] * scale(V3{d.limbR * 1.5f, d.limbR * 1.5f, d.limbR * 1.5f}), col(look.sleeve), em);
    r.drawMesh(sph, s.m[J_UARM_L] * scale(V3{d.limbR * 1.5f, d.limbR * 1.5f, d.limbR * 1.5f}), col(look.sleeve), em);

    // Neck and head.
    r.drawMesh(bm.neck, s.m[J_HEAD], look.skin);
    M4 head = s.m[J_HEAD] * translate(V3{0.01f, d.headR * 0.95f, 0});
    r.drawMesh(sph, head * scale(V3{d.headR * 1.0f, d.headR * 1.15f, d.headR * 0.95f}), look.skin);
    // Face details show which way the fighter looks.
    r.drawMesh(box, head * translate(V3{d.headR * 0.92f, 0.02f, 0.04f}) * scale(V3{0.02f, 0.02f, 0.025f}),
               V3{0.05f, 0.05f, 0.06f});
    r.drawMesh(box, head * translate(V3{d.headR * 0.92f, 0.02f, -0.04f}) * scale(V3{0.02f, 0.02f, 0.025f}),
               V3{0.05f, 0.05f, 0.06f});
    r.drawMesh(box, head * translate(V3{d.headR * 1.0f, -0.02f, 0}) * scale(V3{0.03f, 0.04f, 0.025f}), look.skin * 0.92f);
    if (look.glasses) {
        r.drawMesh(box, head * translate(V3{d.headR * 0.97f, 0.025f, 0}) * scale(V3{0.02f, 0.035f, 0.17f}),
                   V3{0.02f, 0.02f, 0.03f}, 0.0f);
    }
    if (look.hairStyle != Hair::Bald) {
        r.drawMesh(sph, head * translate(V3{-0.015f, 0.03f, 0}) * scale(V3{d.headR * 1.04f, d.headR * 1.08f, d.headR * 1.0f}),
                   look.hair);
    }
    if (look.hairStyle == Hair::Ponytail) {
        for (int i = 0; i < 4; ++i) {
            float rr = 0.045f - i * 0.006f;
            r.drawMesh(sph, head * translate(V3{-d.headR - 0.02f - i * 0.025f, 0.02f - i * 0.065f, 0}) * scale(V3{rr, rr * 1.3f, rr}),
                       look.hair);
        }
    }
    if (look.hat) {
        r.drawMesh(sph, head * translate(V3{-0.01f, 0.05f, 0}) * scale(V3{d.headR * 1.1f, d.headR * 0.95f, d.headR * 1.06f}),
                   look.accent);
        r.drawMesh(box, head * translate(V3{0, 0.0f, 0}) * scale(V3{d.headR * 2.15f, 0.04f, d.headR * 2.05f}),
                   look.accent * 0.8f);
    }
    if (look.beard) {
        r.drawMesh(sph, head * translate(V3{d.headR * 0.55f, -d.headR * 0.6f, 0}) * scale(V3{0.07f, 0.07f, 0.09f}),
                   look.hair);
    }

    // Arms.
    for (int side = 0; side < 2; ++side) {
        Joint ua = side == 0 ? J_UARM_R : J_UARM_L;
        Joint fa = side == 0 ? J_FARM_R : J_FARM_L;
        r.drawMesh(bm.upperArm, s.m[ua], col(look.sleeve), em);
        r.drawMesh(bm.forearm, s.m[fa], col(look.forearm), em);
        float fr = look.gloves ? d.fistR * 1.55f : d.fistR;
        V3 fc = look.gloves ? look.accent : look.skin;
        r.drawMesh(sph, s.m[fa] * translate(V3{0.01f, -d.forearm - fr * 0.5f, 0}) * scale(V3{fr, fr * 1.1f, fr * 0.95f}),
                   fc, look.gloves ? 0.08f : 0.0f);
    }

    // Legs.
    for (int side = 0; side < 2; ++side) {
        Joint th = side == 0 ? J_THIGH_R : J_THIGH_L;
        Joint sh = side == 0 ? J_SHIN_R : J_SHIN_L;
        r.drawMesh(bm.thigh, s.m[th], col(look.pants), em);
        r.drawMesh(bm.shin, s.m[sh], col(look.pants), em);
        if (look.stripes) {
            float zz = side == 0 ? d.limbR * 1.2f : -d.limbR * 1.2f;
            r.drawMesh(box, s.m[th] * translate(V3{0, -d.thigh * 0.5f, zz}) * scale(V3{0.025f, d.thigh, 0.012f}),
                       look.accent, 0.1f);
        }
        r.drawMesh(box, s.m[sh] * translate(V3{0.05f, -d.shin - d.foot * 0.5f, 0}) * scale(V3{0.24f, d.foot, 0.11f}),
                   look.shoes);
    }
}
