#pragma once
#include <cstdint>
#include <vector>

#include "../engine/math.h"

enum Tile : uint8_t { T_DEEP, T_SHALLOW, T_SAND, T_GRASS, T_FOREST, T_ROCKY, T_ASH, T_STONE, T_WALL, T_LAVA };
enum Deco : uint8_t { D_NONE, D_TREE, D_PINE, D_ROCK, D_BUSH, D_FLOWER };

struct World {
    int n = 160;
    uint32_t seed = 1;
    std::vector<uint8_t> tile, deco, zone;
    V2 spawn, boss;

    void generate(uint32_t seed);
    int idx(int x, int y) const { return y * n + x; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < n && y < n; }
    uint8_t tileAt(int x, int y) const { return inside(x, y) ? tile[idx(x, y)] : uint8_t(T_DEEP); }
    bool blocksWalk(int x, int y) const;
    bool blocksShot(int x, int y) const;
    int zoneAt(float x, float y) const;
    bool walkable(V2 p, float r) const;
    V2 randomSpot(Rng& rng, V2 near, float minD, float maxD, int zoneWanted) const;
};
