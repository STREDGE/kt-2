#pragma once
#include <cstdint>
#include <vector>

#include "../engine/math.h"

enum Tile : uint8_t {
    T_DEEP, T_SHALLOW, T_SAND, T_GRASS, T_FOREST, T_ROCKY, T_ASH, T_STONE, T_WALL, T_LAVA, T_DIRT, T_MOSS, T_CRYPT,
    T_FORGE, T_COBBLE
};
enum Deco : uint8_t { D_NONE, D_TREE, D_PINE, D_ROCK, D_BUSH, D_FLOWER, D_TORCH, D_BONES, D_FOUNTAIN, D_CHEST };
enum MapKind : uint8_t { MAP_HUB, MAP_REALM, MAP_DUNGEON };

struct World {
    int n = 160;
    uint32_t seed = 1;
    MapKind kind = MAP_REALM;
    int dungeon = 0;
    std::vector<uint8_t> tile, deco, zone;
    V2 spawn, boss, chest, hubPortal;
    std::vector<V2> rooms;
    V4 wallTint{1, 1, 1, 1};

    void generate(MapKind kind, int dungeon, uint32_t seed);
    int idx(int x, int y) const { return y * n + x; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < n && y < n; }
    uint8_t tileAt(int x, int y) const { return inside(x, y) ? tile[idx(x, y)] : uint8_t(T_DEEP); }
    bool blocksWalk(int x, int y) const;
    bool blocksShot(int x, int y) const;
    int zoneAt(float x, float y) const;
    bool walkable(V2 p, float r) const;
    V2 randomSpot(Rng& rng, V2 near, float minD, float maxD, int zoneWanted) const;

private:
    void genRealm();
    void genHub();
    void genDungeon();
};
