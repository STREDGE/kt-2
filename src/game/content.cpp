#include "content.h"

namespace {

std::vector<ClassDef> buildClasses() {
    std::vector<ClassDef> c(CL_COUNT);
    c[CL_MAGE] = {"МАГ", "ОГНЕННАЯ ВСПЫШКА", SP_MAGE, IK_STAFF, IK_ORB, IK_ROBE,
                  {120, 140, 12, 0, 10, 12, 8, 12}, {20, 12, 1, 0, 1, 1, 1, 1},
                  SP_P_BOLT, 14.0f, 0.6f, 0.55f, 2, 0.28f, false, 1.0f};
    c[CL_ARCHER] = {"ЛУЧНИК", "ЗАЛП", SP_ARCHER, IK_BOW, IK_QUIVER, IK_LEATHER,
                    {150, 100, 14, 0, 12, 12, 10, 10}, {22, 10, 1, 0, 1, 1, 1, 1},
                    SP_P_ARROW, 16.0f, 0.5f, 0.6f, 1, 0.0f, true, 0.9f};
    c[CL_KNIGHT] = {"РЫЦАРЬ", "УДАР ЩИТОМ", SP_KNIGHT, IK_SWORD, IK_SHIELD, IK_PLATE,
                    {200, 100, 15, 8, 9, 10, 14, 8}, {28, 8, 1, 1, 1, 1, 1, 1},
                    SP_P_SLASH, 10.0f, 0.32f, 0.8f, 1, 0.0f, true, 1.1f};
    c[CL_PRIEST] = {"ЖРИЦА", "ИСЦЕЛЕНИЕ", SP_PRIEST, IK_WAND, IK_TOME, IK_ROBE,
                    {130, 150, 11, 0, 11, 13, 10, 15}, {18, 14, 1, 0, 1, 1, 1, 1},
                    SP_P_HOLY, 15.0f, 0.55f, 0.55f, 1, 0.0f, false, 1.05f};
    return c;
}

const char* kTierNames[IK_COUNT][kTiers] = {
    {"ПОСОХ УЧЕНИКА", "ДУБОВЫЙ ПОСОХ", "ПОСОХ ИСКР", "ПОСОХ БУРИ", "ПОСОХ ЗВЕЗД", "ПОСОХ ПЛАМЕНИ", "ПОСОХ ПЕПЛА"},
    {"КОРОТКИЙ ЛУК", "ОХОТНИЧИЙ ЛУК", "ЛУК СЛЕДОПЫТА", "ЛУК ВЕТРА", "ЛУК ЛУНЫ", "ЛУК ЗАРИ", "ЛУК ПЕПЛА"},
    {"РЖАВЫЙ МЕЧ", "СТАЛЬНОЙ МЕЧ", "МЕЧ СТРАЖА", "РУНИЧЕСКИЙ МЕЧ", "МЕЧ ГРОЗЫ", "МЕЧ РАССВЕТА", "МЕЧ ПЕПЛА"},
    {"ЖЕЗЛ ПОСЛУШНИКА", "СВЕТЛЫЙ ЖЕЗЛ", "ЖЕЗЛ МОЛИТВЫ", "ЖЕЗЛ СВЕТА", "ЖЕЗЛ СИЯНИЯ", "ЖЕЗЛ СОЛНЦА", "ЖЕЗЛ ПЕПЛА"},
    {"ТУСКЛАЯ СФЕРА", "СФЕРА ИСКР", "СФЕРА ЖАРА", "СФЕРА ПЛАМЕНИ", "СФЕРА ВУЛКАНА", "СФЕРА СВЕРХНОВОЙ", "СФЕРА ПЕПЛА"},
    {"ПРОСТОЙ КОЛЧАН", "КОЖАНЫЙ КОЛЧАН", "КОЛЧАН ОХОТНИКА", "КОЛЧАН БУРИ", "КОЛЧАН ЛУНЫ", "КОЛЧАН ЗАРИ", "КОЛЧАН ПЕПЛА"},
    {"ДЕРЕВЯННЫЙ ЩИТ", "ОКОВАННЫЙ ЩИТ", "СТАЛЬНОЙ ЩИТ", "ЩИТ СТРАЖА", "РУНИЧЕСКИЙ ЩИТ", "ЩИТ БАСТИОНА", "ЩИТ ПЕПЛА"},
    {"ТОНКИЙ ТОМ", "ТОМ МОЛИТВ", "ТОМ ИСЦЕЛЕНИЯ", "ТОМ ЖИЗНИ", "ТОМ СВЕТА", "ТОМ БЛАГОДАТИ", "ТОМ ПЕПЛА"},
    {"ХОЛЩОВАЯ РЯСА", "ШЕРСТЯНАЯ РЯСА", "РЯСА ЧАРОДЕЯ", "РЯСА ЗВЕЗД", "РЯСА АРХИМАГА", "РЯСА ВЕЧНОСТИ", "РЯСА ПЕПЛА"},
    {"КУРТКА", "КОЖАНЫЙ ДОСПЕХ", "ДОСПЕХ СЛЕДОПЫТА", "ДОСПЕХ ТЕНИ", "ДОСПЕХ ВЕТРА", "ДОСПЕХ ЗАРИ", "ДОСПЕХ ПЕПЛА"},
    {"КОЛЬЧУГА", "ЛАТЫ", "ЛАТЫ СТРАЖА", "РУНИЧЕСКИЕ ЛАТЫ", "ЛАТЫ ТИТАНА", "ЛАТЫ БАСТИОНА", "ЛАТЫ ПЕПЛА"},
    {"МЕДНОЕ КОЛЬЦО", "СЕРЕБРЯНОЕ КОЛЬЦО", "КОЛЬЦО СИЛЫ", "КОЛЬЦО ЗДОРОВЬЯ", "КОЛЬЦО ЛОВКОСТИ", "КОЛЬЦО МУДРОСТИ",
     "КОЛЬЦО ПЕПЛА"},
    {"ЗЕЛЬЕ ЗДОРОВЬЯ", "", "", "", "", "", ""},
    {"ЗЕЛЬЕ МАГИИ", "", "", "", "", "", ""},
};

const SpriteId kIcons[IK_COUNT] = {SP_I_STAFF, SP_I_BOW,     SP_I_SWORD,   SP_I_WAND,  SP_I_ORB,
                                   SP_I_QUIVER, SP_I_SHIELD, SP_I_TOME,    SP_I_ROBE,  SP_I_LEATHER,
                                   SP_I_PLATE,  SP_I_RING,   SP_I_HPPOT,   SP_I_MPPOT};

std::vector<ItemDef> buildItems() {
    std::vector<ItemDef> items;
    items.push_back(ItemDef{"", IK_COUNT, 0, SP_COUNT, 0, 0, 0, 0, Stats{}});  // id 0 = empty
    for (int k = 0; k < IK_COUNT; ++k) {
        int tiers = (k == IK_HPPOT || k == IK_MPPOT) ? 1 : kTiers;
        for (int t = 0; t < tiers; ++t) {
            ItemDef d;
            d.name = kTierNames[k][t];
            d.kind = ItemKind(k);
            d.tier = t;
            d.icon = kIcons[k];
            switch (k) {
                case IK_STAFF: d.dmgMin = 18 + t * 9; d.dmgMax = 30 + t * 12; break;
                case IK_BOW: d.dmgMin = 22 + t * 10; d.dmgMax = 36 + t * 13; break;
                case IK_SWORD: d.dmgMin = 40 + t * 14; d.dmgMax = 60 + t * 18; break;
                case IK_WAND: d.dmgMin = 26 + t * 10; d.dmgMax = 40 + t * 13; break;
                case IK_ORB: d.power = 90 + t * 45; d.mpCost = 40 + t * 5; break;
                case IK_QUIVER: d.power = 70 + t * 35; d.mpCost = 30 + t * 4; break;
                case IK_SHIELD: d.power = 60 + t * 30; d.mpCost = 35 + t * 4; break;
                case IK_TOME: d.power = 80 + t * 30; d.mpCost = 45 + t * 5; break;
                case IK_ROBE: d.bonus.def = 2 + t * 2; d.bonus.mp = 10 + t * 10; d.bonus.wis = t; break;
                case IK_LEATHER: d.bonus.def = 4 + t * 2; d.bonus.dex = 1 + t; break;
                case IK_PLATE: d.bonus.def = 8 + t * 3; d.bonus.hp = 10 * t; break;
                case IK_RING:
                    d.bonus.hp = (t == 3 ? 60 : 10 * t);
                    d.bonus.att = (t == 2 ? 4 : t / 2);
                    d.bonus.dex = (t == 4 ? 5 : t / 2);
                    d.bonus.wis = (t == 5 ? 5 : t / 2);
                    d.bonus.def = t >= 6 ? 4 : 0;
                    break;
                default: break;
            }
            items.push_back(d);
        }
    }
    return items;
}

std::vector<EnemyDef> buildEnemies() {
    std::vector<EnemyDef> e;
    // name, sprite, size, hp, def, speed, xp, behavior, tier, patterns, keep distance
    e.push_back({"СЛИЗЕНЬ", SP_SLIME, 0.9f, 40, 0, 1.2f, 4, Behavior::Wander, 0,
                 {{SP_P_ORB_G, 1, 0, 5.0f, 0.9f, 8, AIM_TARGET, 0, 1.3f, 5.5f, 0, -1}}, 0});
    e.push_back({"КРАБ", SP_CRAB, 0.9f, 60, 0, 2.0f, 6, Behavior::Chase, 0,
                 {{SP_P_SHARD, 3, 20, 6.0f, 0.7f, 10, AIM_TARGET, 0, 1.4f, 5.0f, 0, -1}}, 0});
    e.push_back({"ВОЛК", SP_WOLF, 1.0f, 120, 2, 3.6f, 12, Behavior::Chase, 1,
                 {{SP_P_SHARD, 1, 0, 8.0f, 0.25f, 18, AIM_TARGET, 0, 0.8f, 2.2f, 0, -1}}, 0});
    e.push_back({"ГОБЛИН-ЛУЧНИК", SP_GOBLIN, 1.0f, 100, 0, 2.2f, 14, Behavior::Keep, 1,
                 {{SP_P_ARROW, 1, 0, 9.0f, 0.8f, 16, AIM_TARGET, 0, 1.0f, 7.5f, 0, -1},
                  {SP_P_ARROW, 3, 18, 8.0f, 0.8f, 14, AIM_TARGET, 0, 2.6f, 7.5f, 0, -1}}, 5.0f});
    e.push_back({"ШАМАН", SP_SHAMAN, 1.0f, 220, 4, 1.6f, 30, Behavior::Keep, 2,
                 {{SP_P_ORB_P, 8, 45, 4.0f, 1.6f, 18, AIM_SPIN, 11, 2.0f, 8.0f, 0, -1},
                  {SP_P_ORB_P, 2, 12, 7.0f, 1.0f, 16, AIM_TARGET, 0, 1.2f, 7.5f, 0, -1}}, 6.0f});
    e.push_back({"ДРЕВЕНЬ", SP_TREANT, 1.6f, 500, 8, 1.0f, 45, Behavior::Chase, 2,
                 {{SP_P_ORB_G, 12, 30, 3.5f, 2.0f, 22, AIM_RING, 0, 2.5f, 8.0f, 0, -1},
                  {SP_P_ORB_G, 3, 10, 6.0f, 1.2f, 20, AIM_TARGET, 0, 1.4f, 7.0f, 0, -1}}, 0});
    e.push_back({"БЕС", SP_IMP, 0.9f, 150, 2, 4.0f, 25, Behavior::Orbit, 2,
                 {{SP_P_ORB_R, 2, 15, 7.0f, 0.9f, 20, AIM_TARGET, 0, 0.9f, 6.0f, 0, -1}}, 3.0f});
    e.push_back({"ГОЛЕМ", SP_GOLEM, 1.5f, 1200, 15, 1.2f, 90, Behavior::Chase, 3,
                 {{SP_P_SHARD, 5, 10, 6.0f, 1.2f, 35, AIM_TARGET, 0, 1.6f, 7.0f, 0, -1},
                  {SP_P_SHARD, 16, 22.5f, 4.0f, 1.4f, 28, AIM_RING, 0, 3.2f, 7.0f, 0, -1}}, 0});
    e.push_back({"ТЕМНЫЙ РЫЦАРЬ", SP_DKNIGHT, 1.2f, 900, 10, 2.6f, 80, Behavior::Chase, 3,
                 {{SP_P_ORB_P, 3, 12, 8.0f, 1.0f, 40, AIM_TARGET, 0, 1.1f, 7.5f, 0, -1},
                  {SP_P_ORB_P, 6, 60, 5.0f, 1.2f, 30, AIM_SPIN, 17, 1.8f, 7.5f, 60, -1}}, 0});
    e.push_back({"КОРОЛЬ ПЕПЛА", SP_BOSS, 3.0f, 14000, 20, 1.0f, 1500, Behavior::Boss, 4,
                 {{SP_P_ORB_Y, 4, 90, 6.0f, 2.2f, 45, AIM_SPIN, 13, 0.14f, 14.0f, 0, 0},
                  {SP_P_ORB_R, 7, 9, 9.0f, 1.4f, 55, AIM_TARGET, 0, 1.5f, 14.0f, 0, 0},
                  {SP_P_ORB_R, 24, 15, 5.0f, 2.4f, 50, AIM_RING, 0, 1.2f, 14.0f, 0, 1},
                  {SP_P_SHARD, 3, 14, 10.0f, 1.2f, 60, AIM_TARGET, 0, 0.7f, 14.0f, 0, 1},
                  {SP_P_ORB_P, 6, 60, 6.5f, 2.2f, 55, AIM_SPIN, 19, 0.1f, 14.0f, 40, 2},
                  {SP_P_STAR, 5, 7, 13.0f, 1.1f, 70, AIM_TARGET, 0, 0.9f, 14.0f, 0, 2}}, 0});
    return e;
}

}  // namespace

const ClassDef& classDef(int c) {
    static std::vector<ClassDef> cl = buildClasses();
    return cl[c];
}

const ItemDef& itemDef(int id) {
    static std::vector<ItemDef> it = buildItems();
    if (id < 0 || id >= int(it.size())) return it[0];
    return it[id];
}

int itemCount() { return 1 + (IK_COUNT - 2) * kTiers + 2; }

int itemId(ItemKind k, int tier) {
    if (k == IK_HPPOT) return 1 + (IK_COUNT - 2) * kTiers;
    if (k == IK_MPPOT) return 2 + (IK_COUNT - 2) * kTiers;
    if (tier < 0) tier = 0;
    if (tier >= kTiers) tier = kTiers - 1;
    return 1 + int(k) * kTiers + tier;
}

int slotForKind(ItemKind k) {
    switch (k) {
        case IK_STAFF: case IK_BOW: case IK_SWORD: case IK_WAND: return ES_WEAPON;
        case IK_ORB: case IK_QUIVER: case IK_SHIELD: case IK_TOME: return ES_ABILITY;
        case IK_ROBE: case IK_LEATHER: case IK_PLATE: return ES_ARMOR;
        case IK_RING: return ES_RING;
        default: return -1;
    }
}

bool canEquip(int cls, int id, int slot) {
    if (id <= 0) return true;
    const ItemDef& d = itemDef(id);
    const ClassDef& c = classDef(cls);
    if (slotForKind(d.kind) != slot) return false;
    switch (slot) {
        case ES_WEAPON: return d.kind == c.weapon;
        case ES_ABILITY: return d.kind == c.ability;
        case ES_ARMOR: return d.kind == c.armor;
        case ES_RING: return true;
        default: return false;
    }
}

const std::vector<EnemyDef>& enemyDefs() {
    static std::vector<EnemyDef> e = buildEnemies();
    return e;
}

int xpForLevel(int level) { return 40 * level + 18 * level * level; }
