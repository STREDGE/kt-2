#pragma once
#include "../engine/renderer.h"

enum SpriteId {
    // Heroes: idle, walkA, walkB, attack.
    SP_MAGE, SP_MAGE_W1, SP_MAGE_W2, SP_MAGE_ATK,
    SP_ARCHER, SP_ARCHER_W1, SP_ARCHER_W2, SP_ARCHER_ATK,
    SP_KNIGHT, SP_KNIGHT_W1, SP_KNIGHT_W2, SP_KNIGHT_ATK,
    SP_PRIEST, SP_PRIEST_W1, SP_PRIEST_W2, SP_PRIEST_ATK,
    // Monsters: two frames each.
    SP_SLIME, SP_SLIME2, SP_CRAB, SP_CRAB2, SP_WOLF, SP_WOLF2, SP_GOBLIN, SP_GOBLIN2, SP_SHAMAN, SP_SHAMAN2,
    SP_TREANT, SP_TREANT2, SP_GOLEM, SP_GOLEM2, SP_DKNIGHT, SP_DKNIGHT2, SP_BOSS, SP_BOSS2, SP_IMP, SP_IMP2,
    // Projectiles (pointing right).
    SP_P_BOLT, SP_P_ARROW, SP_P_SLASH, SP_P_HOLY, SP_P_ORB_R, SP_P_ORB_P, SP_P_ORB_G, SP_P_ORB_Y, SP_P_SHARD,
    SP_P_STAR,
    // Items.
    SP_I_STAFF, SP_I_BOW, SP_I_SWORD, SP_I_WAND, SP_I_ROBE, SP_I_LEATHER, SP_I_PLATE, SP_I_RING, SP_I_ORB,
    SP_I_QUIVER, SP_I_SHIELD, SP_I_TOME, SP_I_HPPOT, SP_I_MPPOT,
    // World objects.
    SP_BAG_BROWN, SP_BAG_PURPLE, SP_BAG_WHITE, SP_TREE, SP_PINE, SP_ROCK, SP_BUSH, SP_FLOWER, SP_PORTAL,
    SP_COUNT
};

enum TileTex {
    TX_GRASS, TX_GRASS2, TX_FOREST, TX_SAND, TX_SHALLOW, TX_WATER, TX_ROCKY, TX_STONE, TX_WALL_SIDE, TX_WALL_TOP,
    TX_ASH, TX_LAVA, TX_COUNT
};

struct UvRect {
    float u0, v0, u1, v1;
};

struct Atlas {
    GLuint tex = 0;
    UvRect sprite[SP_COUNT];
    UvRect tile[TX_COUNT];
    V4 tileColor[TX_COUNT];
    void build();
};
