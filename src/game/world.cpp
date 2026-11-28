#include "world.h"

#include <cmath>

namespace {

float hash2(int x, int y, uint32_t s) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xFFFFFF) / float(0x1000000);
}

float valueNoise(float x, float y, uint32_t s) {
    int ix = int(std::floor(x)), iy = int(std::floor(y));
    float fx = x - ix, fy = y - iy;
    float a = hash2(ix, iy, s), b = hash2(ix + 1, iy, s), c = hash2(ix, iy + 1, s), d = hash2(ix + 1, iy + 1, s);
    float u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy);
    return lerpf(lerpf(a, b, u), lerpf(c, d, u), v);
}

float fbm(float x, float y, uint32_t s) {
    float sum = 0, amp = 0.5f, f = 1;
    for (int o = 0; o < 4; ++o) {
        sum += valueNoise(x * f, y * f, s + o * 101) * amp;
        amp *= 0.5f;
        f *= 2.0f;
    }
    return sum / 0.9375f;
}

}  // namespace

void World::generate(uint32_t s) {
    seed = s;
    tile.assign(n * n, T_DEEP);
    deco.assign(n * n, D_NONE);
    zone.assign(n * n, 0);
    Rng rng(s * 7u + 3u);
    float c = n * 0.5f;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            float dx = (x - c) / c, dy = (y - c) / c;
            float r = std::sqrt(dx * dx + dy * dy);
            float nz = fbm(x * 0.06f, y * 0.06f, s);
            float isl = 1.0f - std::pow(r, 1.7f) + (nz - 0.5f) * 0.45f;
            int i = idx(x, y);
            float rr = r + (nz - 0.5f) * 0.12f;
            int z = rr > 0.80f ? 0 : rr > 0.60f ? 1 : rr > 0.40f ? 2 : rr > 0.20f ? 3 : 4;
            zone[i] = uint8_t(z);
            if (isl < 0.12f) { tile[i] = T_DEEP; continue; }
            if (isl < 0.2f) { tile[i] = T_SHALLOW; continue; }
            float lake = fbm(x * 0.11f + 50, y * 0.11f + 50, s + 9);
            switch (z) {
                case 0: tile[i] = T_SAND; break;
                case 1: tile[i] = lake < 0.3f ? T_SHALLOW : T_GRASS; break;
                case 2: tile[i] = lake < 0.28f ? T_SHALLOW : T_FOREST; break;
                case 3: tile[i] = T_ROCKY; break;
                default: tile[i] = T_ASH; break;
            }
            float d = rng.f01();
            if (tile[i] == T_GRASS) deco[i] = d < 0.03f ? D_TREE : d < 0.06f ? D_BUSH : d < 0.1f ? D_FLOWER : D_NONE;
            else if (tile[i] == T_FOREST) deco[i] = d < 0.12f ? D_PINE : d < 0.2f ? D_TREE : d < 0.25f ? D_BUSH : D_NONE;
            else if (tile[i] == T_ROCKY) deco[i] = d < 0.07f ? D_ROCK : D_NONE;
            else if (tile[i] == T_SAND) deco[i] = d < 0.01f ? D_ROCK : D_NONE;
            else if (tile[i] == T_ASH) deco[i] = d < 0.03f ? D_ROCK : D_NONE;
        }

    // Central citadel: stone floor ringed by a wall with four gates.
    int cx = n / 2, cy = n / 2;
    boss = {float(cx) + 0.5f, float(cy) + 0.5f};
    for (int y = cy - 12; y <= cy + 12; ++y)
        for (int x = cx - 12; x <= cx + 12; ++x) {
            float d = std::sqrt(float((x - cx) * (x - cx) + (y - cy) * (y - cy)));
            int i = idx(x, y);
            if (d <= 10.5f) {
                tile[i] = T_STONE;
                deco[i] = D_NONE;
                zone[i] = 4;
            }
            if (d > 9.5f && d <= 10.5f) {
                bool gate = std::abs(x - cx) <= 1 || std::abs(y - cy) <= 1;
                tile[i] = gate ? T_STONE : T_WALL;
            }
        }
    for (int k = 0; k < 6; ++k) {
        float a = k * PI / 3 + 0.4f;
        int lx = cx + int(std::cos(a) * 6.5f), ly = cy + int(std::sin(a) * 6.5f);
        tile[idx(lx, ly)] = T_LAVA;
    }

    // Spawn on the southern beach.
    spawn = {c, c};
    for (int y = n - 1; y > n / 2; --y) {
        int i = idx(n / 2, y);
        if (tile[i] == T_SAND || tile[i] == T_GRASS) {
            spawn = {n / 2 + 0.5f, y - 1.5f};
            break;
        }
    }
    for (int y = int(spawn.y) - 2; y <= int(spawn.y) + 2; ++y)
        for (int x = int(spawn.x) - 2; x <= int(spawn.x) + 2; ++x)
            if (inside(x, y)) deco[idx(x, y)] = D_NONE;
}

bool World::blocksWalk(int x, int y) const {
    if (!inside(x, y)) return true;
    int i = idx(x, y);
    uint8_t t = tile[i];
    if (t == T_DEEP || t == T_WALL) return true;
    uint8_t d = deco[i];
    return d == D_TREE || d == D_PINE || d == D_ROCK;
}

bool World::blocksShot(int x, int y) const {
    if (!inside(x, y)) return true;
    int i = idx(x, y);
    if (tile[i] == T_WALL) return true;
    uint8_t d = deco[i];
    return d == D_TREE || d == D_PINE || d == D_ROCK;
}

int World::zoneAt(float x, float y) const {
    int ix = int(x), iy = int(y);
    return inside(ix, iy) ? zone[idx(ix, iy)] : 0;
}

bool World::walkable(V2 p, float r) const {
    int x0 = int(std::floor(p.x - r)), x1 = int(std::floor(p.x + r));
    int y0 = int(std::floor(p.y - r)), y1 = int(std::floor(p.y + r));
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            if (blocksWalk(x, y)) return false;
    return true;
}

V2 World::randomSpot(Rng& rng, V2 near, float minD, float maxD, int zoneWanted) const {
    for (int tries = 0; tries < 40; ++tries) {
        float a = rng.range(0, 2 * PI), d = rng.range(minD, maxD);
        V2 p{near.x + std::cos(a) * d, near.y + std::sin(a) * d};
        if (!walkable(p, 0.4f)) continue;
        int t = tileAt(int(p.x), int(p.y));
        if (t == T_SHALLOW || t == T_STONE) continue;
        if (zoneWanted >= 0 && zoneAt(p.x, p.y) != zoneWanted) continue;
        return p;
    }
    return {-1, -1};
}
