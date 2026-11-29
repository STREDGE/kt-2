#pragma once
#include <string>
#include <vector>

#include "sprites.h"

enum ClassId {
    CL_MAGE, CL_DRUID, CL_ARCHER, CL_RANGER, CL_KNIGHT, CL_PALADIN, CL_PRIEST, CL_ORACLE, CL_ROGUE, CL_POISONER,
    CL_DRAGOON, CL_WARDEN, CL_HUNTER, CL_MECHANIC, CL_WANDERER, CL_SHAMAN, CL_COUNT
};
enum WeaponType { WT_STAFF, WT_BOW, WT_SWORD, WT_WAND, WT_DAGGER, WT_SPEAR, WT_XBOW, WT_SLING, WT_COUNT };
enum ArmorType { AT_ROBE, AT_LEATHER, AT_PLATE, AT_COUNT };
enum AbilityKind {
    AB_FIREBURST, AB_ROOTS, AB_VOLLEY, AB_TRAP, AB_SHIELDBASH, AB_CONSECRATE, AB_HEAL, AB_AEGIS, AB_VANISH, AB_POISON,
    AB_DASH, AB_BANNER, AB_BOMB, AB_TURRET, AB_WINDSONG, AB_SPIRITS, AB_COUNT
};
enum StatId { ST_HP, ST_MP, ST_ATT, ST_DEF, ST_SPD, ST_DEX, ST_VIT, ST_WIS, ST_COUNT };
enum ItemCat { IC_NONE, IC_WEAPON, IC_ABILITY, IC_ARMOR, IC_RING, IC_HPPOT, IC_MPPOT, IC_STATPOT };
enum WeaponSpecial { WS_NONE, WS_CONVERGE };
enum EquipSlot { ES_WEAPON, ES_ABILITY, ES_ARMOR, ES_RING, ES_COUNT };

// Tiers start at T0. Weapons reach T14, armor T15, abilities T7, rings T6.
constexpr int kWeaponTiers = 15, kAbilityTiers = 8, kArmorTiers = 16, kRingTiers = 7;
constexpr int kInvSize = 8;

// Loot bag categories, from lowest to highest priority: a bag takes the highest category among its items.
enum LootCat {
    LC_BROWN,   // common consumables: HP and MP potions
    LC_PINK,    // starter gear
    LC_PURPLE,  // mid gear, boss marks, some consumables
    LC_EGG,     // pet eggs
    LC_CYAN,    // high gear, some uniques when set on the item
    LC_BLUE,    // permanent stat potions
    LC_GOLD,    // keys, blueprints, skins, pet food, event tokens
    LC_ORANGE,  // set gear
    LC_RED,     // top tier gear
    LC_WHITE,   // rare uniques outside the tier scale
    LC_COUNT
};

// Item ids carry the rolled quality in their top bits; the rest is the index into the item table.
// Quality is the number of enchantment slots: 0 common, 1 uncommon, 2 rare, 3 legendary, 4 divine.
constexpr int kQualityShift = 13, kMaxQuality = 4;
constexpr int kItemIdMask = (1 << kQualityShift) - 1;
inline int itemBase(int id) { return id & kItemIdMask; }
inline int itemQuality(int id) { return (id >> kQualityShift) & 7; }
inline int withQuality(int id, int q) { return itemBase(id) | (q << kQualityShift); }
constexpr int kMaxLevel = 20;

struct Stats {
    int hp = 0, mp = 0, att = 0, def = 0, spd = 0, dex = 0, vit = 0, wis = 0;
    int& at(int i) { int* p[8] = {&hp, &mp, &att, &def, &spd, &dex, &vit, &wis}; return *p[i]; }
    int get(int i) const { const int p[8] = {hp, mp, att, def, spd, dex, vit, wis}; return p[i]; }
};

struct WeaponDef {
    std::string noun;
    SpriteId proj, icon;
    float speed, life, size;
    int shots;
    float gap, spread;
    bool pierce;
    float rateMul;
    int dmin0, dminStep, dmax0, dmaxStep;
};

struct ItemDef {
    std::string name;
    ItemCat cat = IC_NONE;
    int sub = 0;   // weapon type / ability kind / armor type / ring or potion stat
    int tier = 0;
    bool unique = false;
    int lootCat = -1;     // explicit bag category (LootCat), -1 = derived from category and tier
    int minQuality = 0;   // e.g. 2 for shiny versions of uniques
    int special = WS_NONE;  // weapon firing pattern beyond plain shots/spread
    SpriteId icon = SP_I_RING;
    int dmgMin = 0, dmgMax = 0;
    int shots = 0;      // weapon override, 0 = weapon default
    float spread = 0;   // degrees between shots when overriding
    SpriteId proj = SP_COUNT;
    float projSpeed = 0;  // tiles/s, 0 = weapon default
    float projLife = 0;   // seconds, 0 = weapon default
    float rateMul = 0;    // attack (volley) rate multiplier, 0 = weapon default
    int xpBonus = 0;      // % bonus to experience gained while equipped
    int power = 0, mpCost = 0;
    Stats bonus;
    std::string note;
};

struct ClassDef {
    std::string name, abilityName, desc;
    WeaponType weapon;
    AbilityKind ability;
    ArmorType armor;
    Stats base, perLevel, maxStats;
    float defPerLevelChance = 0;  // chance of an extra +1 DEF on level up (on top of perLevel.def)
    int unlockFrom;  // -1 = available from the start
    int unlockLevel;
    SpriteId sprite;
};

enum class Behavior { Wander, Chase, Keep, Orbit, Boss, Still };
enum AimMode { AIM_TARGET, AIM_SPIN, AIM_RING };

struct Pattern {
    SpriteId spr;
    int count;
    float spread;
    float speed, life;
    int dmg;
    AimMode aim;
    float rotStep;
    float cooldown;
    float range;
    float angVel;
    int phase;
};

enum Zone { Z_BEACH, Z_MEADOW, Z_FOREST, Z_HIGHLAND, Z_ASH, Z_REALM_BOSS = 20, Z_DUNGEON = 10 };

struct EnemyDef {
    std::string name;
    SpriteId spr;
    float size;
    int hp, def;
    float speed;
    int xp;
    Behavior beh;
    int zone;  // realm zone, Z_DUNGEON + index, or Z_REALM_BOSS
    std::vector<Pattern> patterns;
    float keepDist;
    bool boss = false;
    int portal = -1;          // dungeon this monster may drop a portal to
    float portalChance = 0;
    std::vector<int> uniques;  // unique item ids this boss can drop
    int lootTier = 0;
    bool elite = false;        // rolls the elite stat potion group
};

// One roll of a loot table: with probability `chance` one item drops, picked by weight.
struct LootEntry {
    int item;
    float weight;
};
struct LootGroup {
    float chance;
    std::vector<LootEntry> items;
};

enum EnemyType {
    EN_SLIME, EN_CRAB, EN_GULL, EN_WORM,
    EN_WOLF, EN_GOBLIN, EN_BOAR, EN_SCARECROW,
    EN_SHAMAN, EN_TREANT, EN_IMP, EN_SPIDER, EN_WITCH,
    EN_GOLEM, EN_DKNIGHT, EN_HARPY, EN_OGRE,
    EN_FIRESPIRIT, EN_ASHGUARD, EN_DEMON,
    EN_BOSS, EN_THORNLORD, EN_COLOSSUS,
    EN_RAT, EN_BAT, EN_RATKING,
    EN_SPIDERLING, EN_BROODMOTHER,
    EN_SKELETON, EN_GHOST, EN_DROWNED, EN_CRYPTKEEPER,
    EN_SMITHGOLEM, EN_FORGESPIRIT, EN_FORGELORD,
    EN_COUNT
};

struct DungeonDef {
    std::string name;
    int floorTex;  // TileTex
    std::vector<int> monsters;
    int boss;
    V4 wallTint;
};

const ClassDef& classDef(int c);
const WeaponDef& weaponDef(int w);
const ItemDef& itemDef(int id);
int itemCount();
int weaponId(int type, int tier);
int abilityId(int kind, int tier);
int armorId(int type, int tier);
int ringId(int stat, int tier);
int hpPotId();
int mpPotId();
int statPotId(int stat);
int doubleShotBowId();
bool canEquip(int cls, int id, int slot);
int slotForItem(int id);
const std::vector<EnemyDef>& enemyDefs();
const std::vector<DungeonDef>& dungeons();
int xpForLevel(int level);
const char* statName(int s);
V4 tierColor(int tier, bool unique);
bool validItem(int id);
int itemLootCat(int id);
int bagSpriteCell(int lootCat);  // cell in art/loot_bags.png
V4 lootCatColor(int lootCat);
V4 qualityColor(int q);
// Loot tables per enemy type; favourCls (or -1) raises the weight of items that class can use.
std::vector<LootGroup> lootTable(int enemyType, int favourCls);
std::vector<int> zoneMonsters(int zone);
