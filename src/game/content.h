#pragma once
#include <string>
#include <vector>

#include "sprites.h"

enum ClassId { CL_MAGE, CL_ARCHER, CL_KNIGHT, CL_PRIEST, CL_COUNT };

enum ItemKind {
    IK_STAFF, IK_BOW, IK_SWORD, IK_WAND, IK_ORB, IK_QUIVER, IK_SHIELD, IK_TOME, IK_ROBE, IK_LEATHER, IK_PLATE,
    IK_RING, IK_HPPOT, IK_MPPOT, IK_COUNT
};
enum EquipSlot { ES_WEAPON, ES_ABILITY, ES_ARMOR, ES_RING, ES_COUNT };
constexpr int kTiers = 7;
constexpr int kInvSize = 8;

struct Stats {
    int hp = 0, mp = 0, att = 0, def = 0, spd = 0, dex = 0, vit = 0, wis = 0;
};

struct ItemDef {
    std::string name;
    ItemKind kind;
    int tier;
    SpriteId icon;
    int dmgMin = 0, dmgMax = 0;
    int power = 0, mpCost = 0;
    Stats bonus;
};

struct ClassDef {
    std::string name;
    std::string abilityName;
    SpriteId sprite;
    ItemKind weapon, ability, armor;
    Stats base, perLevel;
    SpriteId proj;
    float projSpeed, projLife, projSize;
    int shots;
    float shotGap;
    bool pierce;
    float rateMul;
};

enum class Behavior { Wander, Chase, Keep, Orbit, Boss };
enum AimMode { AIM_TARGET, AIM_SPIN, AIM_RING };

struct Pattern {
    SpriteId spr;
    int count;
    float spread;  // degrees between bullets
    float speed, life;
    int dmg;
    AimMode aim;
    float rotStep;  // degrees added per volley (spin)
    float cooldown;
    float range;
    float angVel;  // degrees per second of curving
    int phase;     // -1 any phase
};

struct EnemyDef {
    std::string name;
    SpriteId spr;
    float size;
    int hp, def;
    float speed;
    int xp;
    Behavior beh;
    int tier;
    std::vector<Pattern> patterns;
    float keepDist;
};

const ClassDef& classDef(int c);
const ItemDef& itemDef(int id);
int itemCount();
int itemId(ItemKind k, int tier);
bool canEquip(int cls, int itemIdv, int slot);
int slotForKind(ItemKind k);
const std::vector<EnemyDef>& enemyDefs();
int xpForLevel(int level);
constexpr int kMaxLevel = 20;
enum EnemyType { EN_SLIME, EN_CRAB, EN_WOLF, EN_GOBLIN, EN_SHAMAN, EN_TREANT, EN_IMP, EN_GOLEM, EN_DKNIGHT, EN_BOSS };
