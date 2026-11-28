#include "stage.h"

#include <cmath>

int stageCount() { return 3; }

namespace {

struct Builder {
    Stage& s;
    Rng rng;
    void box(V3 c, V3 size, V3 col, float em = 0.0f, V3 rotDeg = {0, 0, 0}) {
        s.boxes.push_back({translate(c) * rotEuler(rotDeg) * scale(size), col, em});
    }
    void ball(V3 c, V3 size, V3 col, float em = 0.0f) { s.spheres.push_back({translate(c) * scale(size), col, em}); }

    void window(V3 c, float w, float h, bool lit, bool carved) {
        if (carved) {
            box(c + V3{0, 0, -0.02f}, {w + 0.22f, h + 0.26f, 0.06f}, {0.85f, 0.85f, 0.8f});
            box(c + V3{0, h * 0.5f + 0.2f, -0.01f}, {w + 0.36f, 0.12f, 0.07f}, {0.85f, 0.85f, 0.8f});
        }
        V3 col = lit ? V3{1.0f, 0.72f, 0.35f} : V3{0.05f, 0.06f, 0.09f};
        box(c, {w, h, 0.04f}, col, lit ? 1.1f : 0.0f);
        box(c + V3{0, 0, 0.03f}, {0.04f, h, 0.02f}, {0.2f, 0.15f, 0.1f});
    }

    void woodenHouse(float x, float z, float w, float h, V3 col) {
        float d = 5.0f;
        box({x, h * 0.5f, z - d * 0.5f}, {w, h, d}, col);
        box({x, 0.35f, z + 0.02f - d * 0.5f}, {w + 0.1f, 0.7f, d + 0.1f}, col * 0.6f);
        float roofLen = w * 0.5f / std::cos(35 * DEG) + 0.3f;
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            V3 c{x + sgn * w * 0.25f, h + std::tan(35 * DEG) * w * 0.25f, z - d * 0.5f};
            box(c, {roofLen, 0.18f, d + 0.4f}, V3{0.28f, 0.22f, 0.2f}, 0, {0, 0, -sgn * 35.0f});
            box(c + V3{0, 0.12f, 0}, {roofLen, 0.08f, d + 0.4f}, V3{0.85f, 0.9f, 1.0f}, 0, {0, 0, -sgn * 35.0f});
        }
        int n = std::max(2, int(w / 2.2f));
        for (int i = 0; i < n; ++i) {
            float wx = x - w * 0.5f + w * (i + 0.5f) / n;
            window({wx, h * 0.55f, z + 0.03f}, 0.7f, 1.1f, rng.chance(0.6f), true);
        }
    }

    void panelBlock(float x, float z, float w, int floors, V3 col) {
        float fh = 2.8f, h = floors * fh;
        box({x, h * 0.5f, z - 5}, {w, h, 10}, col);
        box({x, h + 0.1f, z - 5}, {w + 0.2f, 0.2f, 10.2f}, V3{0.8f, 0.85f, 0.95f});
        int cols = int(w / 1.9f);
        for (int f = 0; f < floors; ++f)
            for (int c = 0; c < cols; ++c) {
                float wx = x - w * 0.5f + w * (c + 0.5f) / cols;
                window({wx, f * fh + 1.5f, z + 0.03f}, 0.9f, 1.2f, rng.chance(0.4f), false);
                if (c % 3 == 1 && f > 0)
                    box({wx, f * fh + 0.85f, z + 0.5f}, {1.6f, 0.9f, 0.9f}, col * 0.8f);
            }
    }

    void lamp(float x, float z, int idx) {
        box({x, 2.3f, z}, {0.12f, 4.6f, 0.12f}, {0.12f, 0.12f, 0.14f});
        box({x + 0.4f, 4.55f, z}, {0.9f, 0.08f, 0.08f}, {0.12f, 0.12f, 0.14f});
        ball({x + 0.8f, 4.42f, z}, {0.2f, 0.14f, 0.2f}, {1.0f, 0.75f, 0.4f}, 2.5f);
        if (idx < 4) {
            s.light.lampPos[idx] = {x + 0.8f, 4.2f, z};
            s.light.lampCount = std::max(s.light.lampCount, idx + 1);
        }
    }

    void pine(float x, float z, float h) {
        box({x, h * 0.15f, z}, {0.25f, h * 0.3f, 0.25f}, {0.25f, 0.17f, 0.1f});
        for (int i = 0; i < 4; ++i) {
            float k = i / 4.0f;
            float r = (1.0f - k) * h * 0.28f + 0.2f;
            float y = h * 0.25f + k * h * 0.65f;
            ball({x, y, z}, {r, h * 0.16f, r}, V3{0.06f, 0.16f, 0.1f});
            ball({x, y + h * 0.07f, z}, {r * 0.8f, h * 0.06f, r * 0.8f}, V3{0.8f, 0.85f, 0.95f});
        }
    }

    void birch(float x, float z, float h) {
        box({x, h * 0.5f, z}, {0.16f, h, 0.16f}, {0.9f, 0.9f, 0.86f}, 0, {0, 0, rng.range(-4.0f, 4.0f)});
        for (int i = 0; i < 4; ++i)
            box({x, h * (0.2f + i * 0.2f), z + 0.085f}, {0.17f, 0.06f, 0.01f}, {0.1f, 0.1f, 0.1f});
    }

    void fence(float x0, float x1, float z) {
        box({(x0 + x1) * 0.5f, 0.7f, z}, {x1 - x0, 0.08f, 0.06f}, {0.3f, 0.22f, 0.15f});
        for (float x = x0; x <= x1; x += 0.35f)
            box({x, 0.6f, z}, {0.12f, 1.2f + rng.range(-0.1f, 0.1f), 0.05f}, {0.32f, 0.24f, 0.17f});
    }

    void drift(float x, float z, float w) { ball({x, 0.0f, z}, {w, 0.35f, w * 0.4f}, {0.82f, 0.86f, 0.95f}); }

    void car(float x, float z, V3 col) {
        box({x, 0.55f, z}, {3.6f, 0.6f, 1.6f}, col);
        box({x - 0.2f, 1.05f, z}, {2.0f, 0.5f, 1.5f}, col * 0.9f);
        box({x - 0.2f, 1.33f, z}, {2.0f, 0.1f, 1.5f}, V3{0.85f, 0.9f, 1.0f});
        for (int i = -1; i <= 1; i += 2)
            for (int j = -1; j <= 1; j += 2)
                box({x + i * 1.1f, 0.28f, z + j * 0.75f}, {0.6f, 0.56f, 0.2f}, {0.05f, 0.05f, 0.05f});
        box({x + 1.81f, 0.6f, z + 0.5f}, {0.02f, 0.15f, 0.25f}, {1, 0.95f, 0.8f}, 0.8f);
        box({x + 1.81f, 0.6f, z - 0.5f}, {0.02f, 0.15f, 0.25f}, {1, 0.95f, 0.8f}, 0.8f);
    }
};

}  // namespace

void Stage::build(int variant) {
    boxes.clear();
    spheres.clear();
    light = Lighting{};
    Builder b{*this, Rng(1000u + unsigned(variant) * 77u)};
    skyTop = {0.02f, 0.03f, 0.08f, 1};
    skyBottom = {0.12f, 0.12f, 0.22f, 1};

    // Ground: snowy floor with a trampled fighting strip.
    b.box({0, -0.25f, -5}, {60, 0.5f, 40}, {0.72f, 0.77f, 0.88f});
    b.box({0, -0.24f, 0}, {14.0f, 0.5f, 3.2f}, {0.55f, 0.58f, 0.68f});
    b.ball({-16, 28, -70}, {3, 3, 3}, {0.9f, 0.92f, 1.0f}, 1.6f);

    if (variant == 0) {
        name = "ДЕРЕВЯННЫЙ ТОМСК";
        const V3 cols[] = {{0.42f, 0.27f, 0.16f}, {0.35f, 0.3f, 0.22f}, {0.3f, 0.36f, 0.3f}, {0.45f, 0.33f, 0.2f}};
        float x = -18;
        int i = 0;
        while (x < 18) {
            float w = b.rng.range(5.5f, 7.5f);
            b.woodenHouse(x + w * 0.5f, -5.5f - b.rng.range(0, 1.0f), w, b.rng.range(3.6f, 4.6f), cols[i++ % 4]);
            x += w + b.rng.range(1.0f, 2.5f);
        }
        b.fence(-20, 20, -3.6f);
        b.lamp(-5.5f, -2.8f, 0);
        b.lamp(5.0f, -2.8f, 1);
        b.pine(-10, -9, 9);
        b.pine(11, -10, 10);
        b.pine(1, -13, 11);
        // Church silhouette in the distance.
        b.box({8, 6, -32}, {4, 12, 4}, {0.75f, 0.72f, 0.7f});
        b.ball({8, 13.2f, -32}, {1.6f, 2.2f, 1.6f}, {0.85f, 0.65f, 0.25f}, 0.35f);
        b.box({8, 16.2f, -32}, {0.12f, 1.6f, 0.12f}, {0.85f, 0.7f, 0.3f}, 0.4f);
        b.drift(-9, 2.2f, 2.5f);
        b.drift(10, 2.5f, 3.0f);
    } else if (variant == 1) {
        name = "ДВОР НА КАШТАКЕ";
        b.panelBlock(-9, -9, 16, 5, {0.62f, 0.6f, 0.55f});
        b.panelBlock(10, -11, 16, 5, {0.55f, 0.57f, 0.6f});
        b.box({0, 1.2f, -6.5f}, {6, 2.4f, 0.2f}, {0.25f, 0.27f, 0.3f});  // garages
        for (int i = 0; i < 3; ++i)
            b.box({-2 + i * 2.0f, 1.0f, -6.38f}, {1.8f, 1.9f, 0.05f}, {0.3f + 0.1f * i, 0.32f, 0.36f});
        b.box({0, 2.45f, -6.5f}, {6.2f, 0.12f, 1.0f}, {0.85f, 0.9f, 1.0f});
        b.car(-6.5f, -3.4f, {0.75f, 0.73f, 0.6f});
        b.car(7.5f, -3.2f, {0.25f, 0.35f, 0.55f});
        b.lamp(-10.5f, -3.0f, 0);
        b.lamp(12.0f, -3.0f, 1);
        b.birch(-12, -4.5f, 7);
        b.birch(-13.5f, -5.5f, 8);
        b.birch(4, -6, 7.5f);
        // Playground swing.
        b.box({-3.5f, 1.2f, -4.2f}, {0.08f, 2.4f, 0.08f}, {0.7f, 0.2f, 0.15f});
        b.box({-1.5f, 1.2f, -4.2f}, {0.08f, 2.4f, 0.08f}, {0.7f, 0.2f, 0.15f});
        b.box({-2.5f, 2.4f, -4.2f}, {2.1f, 0.08f, 0.08f}, {0.7f, 0.2f, 0.15f});
        b.box({-2.5f, 0.6f, -4.2f}, {0.6f, 0.06f, 0.25f}, {0.5f, 0.35f, 0.2f});
        b.drift(-8, 2.3f, 2.0f);
        b.drift(9, 2.4f, 2.6f);
    } else {
        name = "НАБЕРЕЖНАЯ ТОМИ";
        light.fogDensity = 0.028f;
        b.box({0, -0.6f, -16}, {80, 0.2f, 20}, {0.62f, 0.7f, 0.82f});  // frozen river
        b.box({0, 0.45f, -3.6f}, {40, 0.9f, 0.3f}, {0.5f, 0.5f, 0.52f});  // parapet
        for (float x = -18; x <= 18; x += 3.0f)
            b.box({x, 1.2f, -3.6f}, {0.12f, 0.6f, 0.12f}, {0.15f, 0.15f, 0.17f});
        b.box({0, 1.5f, -3.6f}, {40, 0.06f, 0.06f}, {0.15f, 0.15f, 0.17f});
        // Bridge with piers and lights.
        b.box({4, 4.5f, -24}, {70, 0.8f, 4}, {0.35f, 0.36f, 0.4f});
        for (float x = -26; x <= 30; x += 9)
            b.box({x, 2.0f, -24}, {1.5f, 4.4f, 3}, {0.3f, 0.31f, 0.34f});
        for (float x = -30; x <= 34; x += 3)
            b.ball({x, 5.6f, -22.2f}, {0.12f, 0.12f, 0.12f}, {1.0f, 0.8f, 0.5f}, 3.0f);
        // Far bank with lit buildings.
        for (int i = 0; i < 10; ++i) {
            float x = -30 + i * 7.0f + b.rng.range(-1, 1);
            float h = b.rng.range(5, 16);
            b.box({x, h * 0.5f, -38}, {5, h, 4}, {0.2f, 0.21f, 0.25f});
            for (int k = 0; k < 6; ++k)
                b.box({x + b.rng.range(-2, 2), b.rng.range(1, h - 1), -35.95f}, {0.5f, 0.6f, 0.05f},
                      {1.0f, 0.75f, 0.4f}, b.rng.chance(0.7f) ? 1.4f : 0.0f);
        }
        b.lamp(-6, -2.8f, 0);
        b.lamp(6, -2.8f, 1);
        b.box({-11, 0.45f, -1.8f}, {1.6f, 0.08f, 0.5f}, {0.35f, 0.25f, 0.15f});  // bench
        b.box({-11, 0.25f, -1.8f}, {1.5f, 0.5f, 0.05f}, {0.15f, 0.15f, 0.15f});
        b.drift(9.5f, 2.4f, 2.2f);
    }

    Rng r(42u + unsigned(variant));
    snow.clear();
    snowVel.clear();
    for (int i = 0; i < 900; ++i) {
        snow.push_back({V3{r.range(-14, 14), r.range(0, 9), r.range(-8, 4)}, V4{0.9f, 0.93f, 1.0f, r.range(0.5f, 0.9f)},
                        r.range(0.018f, 0.04f)});
        snowVel.push_back({r.range(-0.3f, 0.1f), -r.range(0.5f, 1.1f), 0});
    }
}

void Stage::update(float dt, float camX) {
    for (size_t i = 0; i < snow.size(); ++i) {
        Point3D& p = snow[i];
        p.pos += snowVel[i] * dt;
        p.pos.x += std::sin(p.pos.y * 1.7f + float(i)) * 0.15f * dt;
        if (p.pos.y < 0) p.pos.y += 9;
        if (p.pos.x < camX - 14) p.pos.x += 28;
        if (p.pos.x > camX + 14) p.pos.x -= 28;
    }
}

void Stage::draw(Renderer& r) const {
    for (const auto& b : boxes) r.drawMesh(r.box(), b.m, b.color, b.emissive);
    for (const auto& s : spheres) r.drawMesh(r.sphere(), s.m, s.color, s.emissive);
}
