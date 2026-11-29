#include "content.h"

#include <algorithm>

namespace {

const char* kWeaponTierWords[kWeaponTiers] = {"УЧЕНИКА", "СТРАННИКА", "ЖЕЛЕЗА", "СТАЛИ",  "СЕРЕБРА", "ЧАР", "РУН",
                                              "ЛУНЫ",    "ГРОЗЫ",     "ЗВЕЗД",  "ДРАКОНА", "НЕБЕС",  "ПЕПЛА",
                                              "ВЕЧНОСТИ", "ПРЕДЕЛА"};
const char* kAbilityTierWords[kAbilityTiers] = {"УЧЕНИКА", "СТРАННИКА", "СТАЛИ", "ЧАР", "РУН", "ЗВЕЗД", "ПЕПЛА",
                                                "ВЕЧНОСТИ"};
const char* kArmorTierWords[kArmorTiers] = {"НОВИЧКА", "ПУТНИКА", "ОХОТНИКА", "СТРАЖИ",  "ВОИНА", "ВЕТЕРАНА", "ЧАР",
                                            "РУН",     "ЛУНЫ",    "ГРОЗЫ",    "ДРАКОНА", "ТИТАНА", "НЕБЕС", "ПЕПЛА",
                                            "ВЕЧНОСТИ", "ПРЕДЕЛА"};
const char* kRoman[kRingTiers] = {"I", "II", "III", "IV", "V", "VI", "VII"};
const char* kStatNames[ST_COUNT] = {"ЗДОРОВЬЕ", "МАГИЯ", "АТАКА", "ЗАЩИТА", "СКОРОСТЬ", "ЛОВКОСТЬ", "ЖИВУЧЕСТЬ", "МУДРОСТЬ"};
const char* kStatGen[ST_COUNT] = {"ЗДОРОВЬЯ", "МАГИИ", "АТАКИ", "ЗАЩИТЫ", "СКОРОСТИ", "ЛОВКОСТИ", "ЖИВУЧЕСТИ", "МУДРОСТИ"};

struct AbilityInfo {
    const char* noun;
    SpriteId icon;
    int p0, pStep, c0, cStep;
};
const AbilityInfo kAbil[AB_COUNT] = {
    {"СФЕРА", SP_I_ORB, 110, 50, 40, 5},     {"ЖЕЛУДЬ", SP_I_SEED, 60, 25, 45, 5},
    {"КОЛЧАН", SP_I_QUIVER, 70, 35, 30, 4},  {"КАПКАН", SP_I_TRAP, 150, 60, 40, 5},
    {"ЩИТ", SP_I_SHIELD, 60, 30, 35, 4},     {"РЕЛИКВИЯ", SP_I_RELIC, 50, 25, 45, 5},
    {"ТОМ", SP_I_TOME, 80, 30, 45, 5},       {"ЗЕРКАЛО", SP_I_MIRROR, 1000, 150, 60, 5},
    {"ПЛАЩ", SP_I_CLOAK, 2500, 400, 40, 5},  {"ФЛАКОН", SP_I_FLASK, 140, 60, 40, 5},
    {"ШПОРЫ", SP_I_SPURS, 80, 35, 30, 4},    {"ЗНАМЯ", SP_I_BANNER, 10, 5, 50, 5},
    {"ЗАРЯД", SP_I_BOMB, 200, 80, 50, 6},    {"ШЕСТЕРНЯ", SP_I_GEAR, 30, 15, 50, 5},
    {"ДУДКА", SP_I_PIPE, 20, 3, 45, 5},      {"ТОТЕМ", SP_I_TOTEM, 40, 18, 45, 5},
};
// Balance: chance that the Archer gains +1 DEF on a level up. The class table only fixes the range
// (0 or 1 per level, 0-19 in total by level 20), the exact chance is a tuning knob.
constexpr float kArcherDefPerLevelChance = 0.5f;

const char* kArmorNoun[AT_COUNT] = {"РЯСА", "КУРТКА", "ЛАТЫ"};
const SpriteId kArmorIcon[AT_COUNT] = {SP_I_ROBE, SP_I_LEATHER, SP_I_PLATE};

std::vector<WeaponDef> buildWeapons() {
    return {
        {"ПОСОХ", SP_P_BOLT, SP_I_STAFF, 14.0f, 0.6f, 0.55f, 2, 0.28f, 0, false, 1.0f, 18, 8, 30, 11},
        {"ЛУК", SP_P_ARROW, SP_I_BOW, 16.0f, 0.5f, 0.6f, 1, 0, 0, true, 0.9f, 22, 9, 36, 12},
        {"МЕЧ", SP_P_SLASH, SP_I_SWORD, 10.0f, 0.32f, 0.8f, 1, 0, 0, true, 1.1f, 40, 12, 60, 16},
        {"ЖЕЗЛ", SP_P_HOLY, SP_I_WAND, 15.0f, 0.55f, 0.55f, 1, 0, 0, false, 1.05f, 26, 9, 40, 12},
        {"КИНЖАЛ", SP_P_DAGGER, SP_I_DAGGER, 15.0f, 0.38f, 0.5f, 1, 0, 0, false, 1.35f, 24, 8, 38, 10},
        {"КОПЬЕ", SP_P_SPEAR, SP_I_SPEAR, 13.0f, 0.42f, 0.7f, 1, 0, 0, true, 0.95f, 34, 10, 52, 14},
        {"АРБАЛЕТ", SP_P_XBOLT, SP_I_XBOW, 18.0f, 0.55f, 0.65f, 1, 0, 0, true, 0.6f, 60, 16, 90, 22},
        {"ПРАЩА", SP_P_STONE, SP_I_SLING, 12.0f, 0.6f, 0.5f, 2, 0, 10, false, 1.0f, 20, 8, 32, 10},
    };
}

Stats mk(int hp, int mp, int att, int def, int spd, int dex, int vit, int wis) {
    Stats s;
    s.hp = hp; s.mp = mp; s.att = att; s.def = def; s.spd = spd; s.dex = dex; s.vit = vit; s.wis = wis;
    return s;
}

std::vector<ClassDef> buildClasses() {
    std::vector<ClassDef> c(CL_COUNT);
    auto set = [&](int id, const char* name, const char* ab, const char* desc, WeaponType w, AbilityKind a,
                   ArmorType ar, Stats base, Stats lvl, int from) {
        ClassDef& d = c[id];
        d.name = name; d.abilityName = ab; d.desc = desc;
        d.weapon = w; d.ability = a; d.armor = ar;
        d.base = base; d.perLevel = lvl;
        for (int i = 0; i < ST_COUNT; ++i)
            d.maxStats.at(i) = base.get(i) + 19 * lvl.get(i) + (i < 2 ? 100 : 15);
        d.unlockFrom = from;
        d.unlockLevel = 10;
        d.sprite = SpriteId(SP_CLASS0 + id * 4);
    };
    set(CL_MAGE, "МАГ", "ОГНЕННАЯ ВСПЫШКА", "ДВОЙНЫЕ ЗАРЯДЫ, ВЗРЫВ ПО ЗОНЕ", WT_STAFF, AB_FIREBURST, AT_ROBE,
        mk(110, 140, 12, 0, 10, 12, 8, 12), mk(20, 12, 2, 0, 1, 2, 1, 1), -1);
    set(CL_DRUID, "ДРУИД", "КОРНИ", "ОПУТЫВАЕТ ВРАГОВ НА МЕСТЕ", WT_STAFF, AB_ROOTS, AT_ROBE,
        mk(120, 130, 11, 0, 11, 11, 10, 12), mk(22, 11, 2, 0, 1, 1, 1, 2), CL_MAGE);
    // Archer (Стрелок): bow, quiver, leather armour, ring. Level 1 stats, per-level gains and the
    // caps reachable with stat potions follow the class table exactly.
    set(CL_ARCHER, "СТРЕЛОК", "ЗАЛП", "СТРЕЛЫ НАСКВОЗЬ, ВЕЕР СТРЕЛ", WT_BOW, AB_VOLLEY, AT_LEATHER,
        mk(150, 100, 17, 0, 22, 15, 5, 15), mk(25, 5, 2, 0, 1, 1, 1, 1), -1);
    c[CL_ARCHER].maxStats = mk(750, 300, 75, 25, 55, 50, 40, 50);
    c[CL_ARCHER].defPerLevelChance = kArcherDefPerLevelChance;
    set(CL_RANGER, "СЛЕДОПЫТ", "КАПКАН", "СТАВИТ ВЗРЫВНОЙ КАПКАН", WT_BOW, AB_TRAP, AT_LEATHER,
        mk(130, 110, 13, 0, 12, 11, 10, 11), mk(24, 9, 2, 0, 1, 1, 1, 1), CL_ARCHER);
    set(CL_KNIGHT, "РЫЦАРЬ", "УДАР ЩИТОМ", "КРЕПКИЙ, ОГЛУШАЕТ ВРАГОВ", WT_SWORD, AB_SHIELDBASH, AT_PLATE,
        mk(200, 100, 15, 8, 9, 10, 14, 8), mk(28, 6, 2, 1, 1, 1, 2, 1), -1);
    set(CL_PALADIN, "ПАЛАДИН", "ОСВЯЩЕНИЕ", "ЖЖЕТ ВРАГОВ, ЛЕЧИТ ОТРЯД", WT_SWORD, AB_CONSECRATE, AT_PLATE,
        mk(190, 110, 14, 6, 10, 10, 12, 12), mk(26, 8, 2, 1, 1, 1, 1, 2), CL_KNIGHT);
    set(CL_PRIEST, "ЖРИЦА", "ИСЦЕЛЕНИЕ", "ЛЕЧИТ СЕБЯ И НАПАРНИКА", WT_WAND, AB_HEAL, AT_ROBE,
        mk(120, 150, 11, 0, 11, 13, 10, 15), mk(20, 14, 1, 0, 1, 2, 1, 2), -1);
    set(CL_ORACLE, "ОРАКУЛ", "ЗАСЛОН", "ДАЕТ ОТРЯДУ НЕУЯЗВИМОСТЬ", WT_WAND, AB_AEGIS, AT_ROBE,
        mk(125, 150, 12, 0, 11, 12, 10, 14), mk(21, 13, 2, 0, 1, 1, 1, 2), CL_PRIEST);
    set(CL_ROGUE, "РАЗБОЙНИК", "ТУМАН", "СТАНОВИТСЯ НЕВИДИМЫМ", WT_DAGGER, AB_VANISH, AT_LEATHER,
        mk(140, 100, 13, 0, 15, 14, 10, 9), mk(24, 8, 2, 0, 2, 2, 1, 1), CL_WANDERER);
    set(CL_POISONER, "ОТРАВИТЕЛЬ", "ЯДОВИТЫЙ ФЛАКОН", "ЯДОВИТОЕ ОБЛАКО ПО ЗОНЕ", WT_DAGGER, AB_POISON, AT_LEATHER,
        mk(135, 110, 14, 0, 14, 13, 10, 11), mk(24, 9, 2, 0, 1, 2, 1, 1), CL_ROGUE);
    set(CL_DRAGOON, "ДРАГУН", "РЫВОК", "ПРОНЗАЕТ СТРОЙ РЫВКОМ", WT_SPEAR, AB_DASH, AT_PLATE,
        mk(180, 100, 15, 6, 12, 10, 12, 8), mk(26, 7, 2, 1, 2, 1, 2, 1), CL_KNIGHT);
    set(CL_WARDEN, "СТРАЖ", "ЗНАМЯ", "ЗНАМЯ ЛЕЧИТ И ЗАЩИЩАЕТ", WT_SPEAR, AB_BANNER, AT_PLATE,
        mk(200, 110, 13, 9, 9, 9, 15, 10), mk(30, 8, 1, 1, 1, 1, 2, 1), CL_DRAGOON);
    set(CL_HUNTER, "ОХОТНИК", "БОМБА", "МОЩНЫЙ АРБАЛЕТ, БОМБЫ", WT_XBOW, AB_BOMB, AT_LEATHER,
        mk(140, 110, 16, 0, 11, 9, 10, 10), mk(24, 8, 2, 0, 1, 1, 1, 1), CL_RANGER);
    set(CL_MECHANIC, "МЕХАНИК", "ТУРЕЛЬ", "СТАВИТ СТРЕЛЯЮЩУЮ ТУРЕЛЬ", WT_XBOW, AB_TURRET, AT_LEATHER,
        mk(140, 120, 14, 2, 10, 10, 11, 12), mk(24, 10, 2, 0, 1, 1, 1, 1), CL_HUNTER);
    set(CL_WANDERER, "БРОДЯГА", "ПЕСНЬ ВЕТРА", "УСКОРЯЕТ ОТРЯД", WT_SLING, AB_WINDSONG, AT_LEATHER,
        mk(135, 120, 12, 0, 13, 13, 10, 12), mk(23, 10, 2, 0, 2, 2, 1, 1), CL_ARCHER);
    set(CL_SHAMAN, "ШАМАН", "ДУХИ", "ПРИЗЫВАЕТ ДУХОВ-ЗАЩИТНИКОВ", WT_SLING, AB_SPIRITS, AT_ROBE,
        mk(125, 140, 12, 0, 11, 12, 10, 13), mk(22, 12, 2, 0, 1, 1, 1, 2), CL_MAGE);
    return c;
}

// The first release had fewer tiers. Its items keep their ids; tiers added later live in a block
// appended at the end of the table (see weaponId and friends).
constexpr int kWeaponTiersV1 = 13, kAbilityTiersV1 = 7, kArmorTiersV1 = 14;

struct ItemTable {
    std::vector<ItemDef> items;
    int weapon0, ability0, armor0, ring0, unique0, hppot, mppot, statpot0;
    int weaponX, abilityX, armorX;  // appended tiers: weapons T13-T14, abilities T7, armor T14-T15
    std::vector<int> uniquesOf[EN_COUNT];
    int doubleShotBow = 0;
};

ItemTable buildItems() {
    ItemTable t;
    auto& it = t.items;
    it.push_back(ItemDef{});
    const auto& weps = weaponDef(0), &dummy = weps;
    (void)dummy;
    auto makeWeapon = [&](int w, int k) {
        const WeaponDef& wd = weaponDef(w);
        ItemDef d;
        d.name = wd.noun + " " + kWeaponTierWords[k];
        d.cat = IC_WEAPON; d.sub = w; d.tier = k; d.icon = wd.icon;
        d.dmgMin = wd.dmin0 + k * wd.dminStep;
        d.dmgMax = wd.dmax0 + k * wd.dmaxStep;
        if (w == WT_BOW && k >= 7) { d.shots = 3; d.spread = 7; }
        if (w == WT_DAGGER && k >= 9) { d.shots = 2; d.spread = 6; }
        if (k >= 10) d.bonus.att = k - 9;
        return d;
    };
    auto makeAbility = [&](int a, int k) {
        ItemDef d;
        d.name = std::string(kAbil[a].noun) + " " + kAbilityTierWords[k];
        d.cat = IC_ABILITY; d.sub = a; d.tier = k; d.icon = kAbil[a].icon;
        d.power = kAbil[a].p0 + k * kAbil[a].pStep;
        d.mpCost = kAbil[a].c0 + k * kAbil[a].cStep;
        if (k >= 3) d.bonus.wis = k - 2;
        return d;
    };
    auto makeArmor = [&](int a, int k) {
        ItemDef d;
        d.name = std::string(kArmorNoun[a]) + " " + kArmorTierWords[k];
        d.cat = IC_ARMOR; d.sub = a; d.tier = k; d.icon = kArmorIcon[a];
        if (a == AT_ROBE) { d.bonus.def = 2 + k * 2; d.bonus.mp = 10 + k * 8; d.bonus.wis = k / 2; }
        if (a == AT_LEATHER) { d.bonus.def = 4 + k * 2; d.bonus.dex = k / 2; d.bonus.spd = k / 3; }
        if (a == AT_PLATE) { d.bonus.def = 8 + k * 3; d.bonus.hp = k * 8; d.bonus.vit = k / 3; }
        return d;
    };
    t.weapon0 = int(it.size());
    for (int w = 0; w < WT_COUNT; ++w)
        for (int k = 0; k < kWeaponTiersV1; ++k) it.push_back(makeWeapon(w, k));
    t.ability0 = int(it.size());
    for (int a = 0; a < AB_COUNT; ++a)
        for (int k = 0; k < kAbilityTiersV1; ++k) it.push_back(makeAbility(a, k));
    t.armor0 = int(it.size());
    for (int a = 0; a < AT_COUNT; ++a)
        for (int k = 0; k < kArmorTiersV1; ++k) it.push_back(makeArmor(a, k));
    t.ring0 = int(it.size());
    for (int s = 0; s < ST_COUNT; ++s)
        for (int k = 0; k < kRingTiers; ++k) {
            ItemDef d;
            d.name = std::string("КОЛЬЦО ") + kStatGen[s] + " " + kRoman[k];
            d.cat = IC_RING; d.sub = s; d.tier = k; d.icon = SP_I_RING;
            d.bonus.at(s) = s < 2 ? 20 + k * 20 : 2 + k * 2;
            it.push_back(d);
        }

    t.unique0 = int(it.size());
    auto uniq = [&](int boss, ItemDef d) {
        d.unique = true;
        t.uniquesOf[boss].push_back(int(it.size()));
        it.push_back(d);
    };
    auto weapon = [&](const char* name, int type, int tier, int dmin, int dmax, int shots, float spread, SpriteId proj,
                      const char* note) {
        ItemDef d;
        d.name = name; d.cat = IC_WEAPON; d.sub = type; d.tier = tier; d.icon = weaponDef(type).icon;
        d.dmgMin = dmin; d.dmgMax = dmax; d.shots = shots; d.spread = spread; d.proj = proj; d.note = note;
        return d;
    };
    auto gear = [&](const char* name, ItemCat cat, int sub, int tier, Stats b, const char* note) {
        ItemDef d;
        d.name = name; d.cat = cat; d.sub = sub; d.tier = tier; d.bonus = b; d.note = note;
        d.icon = cat == IC_RING ? SP_I_RING : kArmorIcon[sub];
        return d;
    };
    uniq(EN_RATKING, gear("КОРОНА КРЫСИНОГО КОРОЛЯ", IC_RING, ST_SPD, 4, mk(40, 0, 0, 0, 6, 0, 0, 0), "БЫСТРЫЕ НОГИ"));
    uniq(EN_RATKING, weapon("ХВОСТОВОЙ КИНЖАЛ", WT_DAGGER, 5, 50, 70, 3, 12, SP_P_DAGGER, "ТРИ КЛИНКА ВЕЕРОМ"));
    uniq(EN_BROODMOTHER, weapon("ЖАЛО МАТКИ", WT_BOW, 8, 90, 130, 2, 5, SP_P_WEB, "ДВЕ ПАУТИННЫЕ СТРЕЛЫ"));
    uniq(EN_BROODMOTHER, gear("ШЕЛКОВАЯ РЯСА", IC_ARMOR, AT_ROBE, 9, mk(0, 120, 0, 18, 0, 6, 0, 8), "ЛЕГКАЯ, НО ПРОЧНАЯ"));
    uniq(EN_CRYPTKEEPER, weapon("КОСА ХРАНИТЕЛЯ", WT_SWORD, 10, 120, 170, 3, 30, SP_P_SLASH, "ШИРОКИЙ ВЗМАХ"));
    uniq(EN_CRYPTKEEPER, weapon("ПОСОХ УТОПЛЕННИКА", WT_STAFF, 10, 70, 110, 3, 0, SP_P_ORB_G, "ТРИ ЗАРЯДА"));
    uniq(EN_FORGELORD, gear("ЛАТЫ ГОРНА", IC_ARMOR, AT_PLATE, 13, mk(80, 0, 4, 55, 0, 0, 6, 0), "ЖАР НЕ БЕРЕТ"));
    uniq(EN_FORGELORD, weapon("АРБАЛЕТ КУЗНЕЦА", WT_XBOW, 11, 200, 280, 2, 6, SP_P_FIRE, "ДВА ОГНЕННЫХ БОЛТА"));
    uniq(EN_THORNLORD, weapon("ТЕРНОВЫЙ ЖЕЗЛ", WT_WAND, 7, 60, 90, 2, 8, SP_P_ORB_G, "ДВА ЗАРЯДА ТЕРНОВ"));
    uniq(EN_THORNLORD, gear("ВЕНЕЦ ТЕРНОВ", IC_RING, ST_VIT, 5, mk(0, 0, 6, 0, 0, 0, 10, 0), "СИЛА ЛЕСА"));
    uniq(EN_COLOSSUS, weapon("КАМЕННОЕ КОПЬЕ", WT_SPEAR, 10, 140, 200, 1, 0, SP_P_SHARD, "ТЯЖЕЛЫЙ УДАР"));
    uniq(EN_COLOSSUS, gear("СЕРДЦЕ ИСПОЛИНА", IC_RING, ST_DEF, 6, mk(100, 0, 0, 12, 0, 0, 0, 0), "НЕСОКРУШИМОСТЬ"));
    uniq(EN_BOSS, weapon("ПРАЩА ПЕПЛА", WT_SLING, 12, 120, 170, 3, 9, SP_P_FIRE, "ТРИ ОГНЕННЫХ КАМНЯ"));
    uniq(EN_BOSS, gear("КОРОНА ПЕПЛА", IC_RING, ST_ATT, 6, mk(40, 40, 4, 4, 4, 4, 4, 4), "ВСЕ ХАРАКТЕРИСТИКИ"));
    uniq(EN_BOSS, gear("ПЛАЩ ПЕПЛА", IC_ARMOR, AT_LEATHER, 13, mk(0, 0, 0, 34, 8, 10, 0, 0), "ЛЕГКОСТЬ ПЕПЛА"));

    t.hppot = int(it.size());
    { ItemDef d; d.name = "ЗЕЛЬЕ ЗДОРОВЬЯ"; d.cat = IC_HPPOT; d.icon = SP_I_HPPOT; it.push_back(d); }
    t.mppot = int(it.size());
    { ItemDef d; d.name = "ЗЕЛЬЕ МАГИИ"; d.cat = IC_MPPOT; d.icon = SP_I_MPPOT; it.push_back(d); }
    t.statpot0 = int(it.size());
    for (int s = 0; s < ST_COUNT; ++s) {
        ItemDef d;
        d.name = std::string("ЭЛИКСИР ") + kStatGen[s];
        d.cat = IC_STATPOT; d.sub = s; d.icon = SP_I_STATPOT;
        d.note = s < 2 ? "+5 НАВСЕГДА" : "+1 НАВСЕГДА";
        it.push_back(d);
    }
    // Items added after the first release go last so the ids in old saves keep their meaning.
    {
        // Reserved: id of a removed bow. The empty slot keeps the ids of every later item unchanged,
        // and validItem() drops it from old saves.
        it.push_back(ItemDef{});
    }
    t.weaponX = int(it.size());
    for (int w = 0; w < WT_COUNT; ++w)
        for (int k = kWeaponTiersV1; k < kWeaponTiers; ++k) it.push_back(makeWeapon(w, k));
    t.abilityX = int(it.size());
    for (int a = 0; a < AB_COUNT; ++a)
        for (int k = kAbilityTiersV1; k < kAbilityTiers; ++k) it.push_back(makeAbility(a, k));
    t.armorX = int(it.size());
    for (int a = 0; a < AT_COUNT; ++a)
        for (int k = kArmorTiersV1; k < kArmorTiers; ++k) it.push_back(makeArmor(a, k));
    // Double-shot bow: added after the extra tiers so existing item ids keep their meaning.
    {
        // Double-shot bow (UT): two arrows at -4.5 and +4.5 degrees from the aim, each piercing, 18.5 tiles/s
        // for 420 ms (7.77 tiles), volleys 1.25x as often as the base attack rate, +7% experience.
        ItemDef d = weapon("ЛУК С ДВОЙНЫМ ВЫСТРЕЛОМ", WT_BOW, 6, 75, 95, 2, 9, SP_P_ARROW_UT, "ДВЕ СТРЕЛЫ НАСКВОЗЬ");
        d.icon = SP_I_BOW_UT;
        d.projSpeed = 18.5f;
        d.projLife = 0.42f;
        d.rateMul = 1.25f;
        d.xpBonus = 7;
        t.doubleShotBow = int(it.size());
        uniq(EN_THORNLORD, d);
    }
    return t;
}

const ItemTable& items() {
    static ItemTable t = buildItems();
    return t;
}

Pattern P(SpriteId spr, int count, float spread, float speed, float life, int dmg, AimMode aim, float rot, float cd,
          float range, float angVel = 0, int phase = -1) {
    return Pattern{spr, count, spread, speed, life, dmg, aim, rot, cd, range, angVel, phase};
}

std::vector<EnemyDef> buildEnemies() {
    std::vector<EnemyDef> e(EN_COUNT);
    auto def = [&](int id, const char* name, SpriteId spr, float size, int hp, int df, float speed, int xp, Behavior b,
                   int zone, std::vector<Pattern> pats, float keep = 0) {
        EnemyDef& d = e[id];
        d.name = name; d.spr = spr; d.size = size; d.hp = hp; d.def = df; d.speed = speed; d.xp = xp; d.beh = b;
        d.zone = zone; d.patterns = pats; d.keepDist = keep;
        d.lootTier = zone >= Z_DUNGEON && zone < Z_REALM_BOSS ? zone - Z_DUNGEON + 1 : zone;
    };
    const Behavior W = Behavior::Wander, C = Behavior::Chase, K = Behavior::Keep, O = Behavior::Orbit,
                   B = Behavior::Boss;
    // Beach.
    def(EN_SLIME, "СЛИЗЕНЬ", SP_SLIME, 0.9f, 40, 0, 1.2f, 4, W, Z_BEACH, {P(SP_P_ORB_G, 1, 0, 5, 0.9f, 8, AIM_TARGET, 0, 1.3f, 5.5f)});
    def(EN_CRAB, "КРАБ", SP_CRAB, 0.9f, 60, 0, 2.0f, 6, C, Z_BEACH, {P(SP_P_SHARD, 3, 20, 6, 0.7f, 10, AIM_TARGET, 0, 1.4f, 5)});
    def(EN_GULL, "ЧАЙКА", SP_GULL, 0.8f, 35, 0, 3.0f, 5, O, Z_BEACH, {P(SP_P_SHARD, 1, 0, 7, 0.7f, 9, AIM_TARGET, 0, 1.0f, 6)}, 3);
    def(EN_WORM, "ПЕСЧАНЫЙ ЧЕРВЬ", SP_WORM, 1.0f, 90, 2, 0.8f, 9, W, Z_BEACH, {P(SP_P_STONE, 6, 60, 4, 1.0f, 10, AIM_RING, 0, 2.2f, 5)});
    // Meadow.
    def(EN_WOLF, "ВОЛК", SP_WOLF, 1.0f, 120, 2, 3.6f, 12, C, Z_MEADOW, {P(SP_P_SHARD, 1, 0, 8, 0.25f, 18, AIM_TARGET, 0, 0.8f, 2.2f)});
    def(EN_GOBLIN, "ГОБЛИН-ЛУЧНИК", SP_GOBLIN, 1.0f, 100, 0, 2.2f, 14, K, Z_MEADOW,
        {P(SP_P_ARROW, 1, 0, 9, 0.8f, 16, AIM_TARGET, 0, 1.0f, 7.5f), P(SP_P_ARROW, 3, 18, 8, 0.8f, 14, AIM_TARGET, 0, 2.6f, 7.5f)}, 5);
    def(EN_BOAR, "КАБАН", SP_BOAR, 1.1f, 180, 4, 3.0f, 16, C, Z_MEADOW, {P(SP_P_SHARD, 2, 25, 7, 0.4f, 20, AIM_TARGET, 0, 1.1f, 3)});
    def(EN_SCARECROW, "ПУГАЛО", SP_SCARECROW, 1.1f, 150, 2, 0.6f, 15, W, Z_MEADOW,
        {P(SP_P_ORB_Y, 8, 45, 4, 1.4f, 14, AIM_SPIN, 15, 1.6f, 7)});
    // Forest.
    def(EN_SHAMAN, "КОЛДУН", SP_SHAMAN, 1.0f, 220, 4, 1.6f, 30, K, Z_FOREST,
        {P(SP_P_ORB_P, 8, 45, 4, 1.6f, 18, AIM_SPIN, 11, 2.0f, 8), P(SP_P_ORB_P, 2, 12, 7, 1.0f, 16, AIM_TARGET, 0, 1.2f, 7.5f)}, 6);
    def(EN_TREANT, "ДРЕВЕНЬ", SP_TREANT, 1.6f, 500, 8, 1.0f, 45, C, Z_FOREST,
        {P(SP_P_ORB_G, 12, 30, 3.5f, 2.0f, 22, AIM_RING, 0, 2.5f, 8), P(SP_P_ORB_G, 3, 10, 6, 1.2f, 20, AIM_TARGET, 0, 1.4f, 7)});
    def(EN_IMP, "БЕС", SP_IMP, 0.9f, 150, 2, 4.0f, 25, O, Z_FOREST, {P(SP_P_ORB_R, 2, 15, 7, 0.9f, 20, AIM_TARGET, 0, 0.9f, 6)}, 3);
    def(EN_SPIDER, "ПАУК", SP_SPIDER, 1.0f, 200, 3, 3.0f, 28, C, Z_FOREST,
        {P(SP_P_WEB, 3, 15, 6, 1.0f, 18, AIM_TARGET, 0, 1.3f, 6.5f)});
    def(EN_WITCH, "ЛЕСНАЯ ВЕДЬМА", SP_WITCH, 1.0f, 260, 3, 1.8f, 35, K, Z_FOREST,
        {P(SP_P_ORB_G, 5, 12, 6, 1.2f, 22, AIM_TARGET, 0, 1.5f, 8, 40), P(SP_P_ORB_P, 10, 36, 4, 1.4f, 18, AIM_RING, 0, 2.8f, 8)}, 6);
    // Highlands.
    def(EN_GOLEM, "ГОЛЕМ", SP_GOLEM, 1.5f, 1200, 15, 1.2f, 90, C, Z_HIGHLAND,
        {P(SP_P_SHARD, 5, 10, 6, 1.2f, 35, AIM_TARGET, 0, 1.6f, 7), P(SP_P_SHARD, 16, 22.5f, 4, 1.4f, 28, AIM_RING, 0, 3.2f, 7)});
    def(EN_DKNIGHT, "ТЕМНЫЙ РЫЦАРЬ", SP_DKNIGHT, 1.2f, 900, 10, 2.6f, 80, C, Z_HIGHLAND,
        {P(SP_P_ORB_P, 3, 12, 8, 1.0f, 40, AIM_TARGET, 0, 1.1f, 7.5f), P(SP_P_ORB_P, 6, 60, 5, 1.2f, 30, AIM_SPIN, 17, 1.8f, 7.5f, 60)});
    def(EN_HARPY, "ГАРПИЯ", SP_HARPY, 1.0f, 600, 6, 4.2f, 70, O, Z_HIGHLAND,
        {P(SP_P_SHARD, 3, 20, 9, 0.8f, 36, AIM_TARGET, 0, 0.9f, 7)}, 4);
    def(EN_OGRE, "ОГР", SP_OGRE, 1.5f, 1500, 12, 1.5f, 100, C, Z_HIGHLAND,
        {P(SP_P_STONE, 7, 12, 6, 1.1f, 45, AIM_TARGET, 0, 2.0f, 7), P(SP_P_STONE, 4, 90, 7, 0.6f, 40, AIM_RING, 0, 1.2f, 3)});
    // Ash wastes.
    def(EN_FIRESPIRIT, "ОГНЕННЫЙ ДУХ", SP_FIRESPIRIT, 1.0f, 900, 8, 3.2f, 110, O, Z_ASH,
        {P(SP_P_FIRE, 4, 90, 6, 1.4f, 45, AIM_SPIN, 23, 0.5f, 8)}, 4);
    def(EN_ASHGUARD, "ПЕПЕЛЬНЫЙ СТРАЖ", SP_ASHGUARD, 1.3f, 2000, 20, 1.8f, 150, C, Z_ASH,
        {P(SP_P_ORB_R, 5, 15, 8, 1.1f, 60, AIM_TARGET, 0, 1.3f, 8), P(SP_P_FIRE, 12, 30, 5, 1.6f, 45, AIM_RING, 0, 2.5f, 8)});
    def(EN_DEMON, "ДЕМОН", SP_DEMON, 1.2f, 1600, 14, 3.0f, 140, K, Z_ASH,
        {P(SP_P_ORB_R, 3, 10, 10, 0.9f, 55, AIM_TARGET, 0, 0.8f, 8), P(SP_P_FIRE, 8, 45, 6, 1.2f, 45, AIM_SPIN, 10, 1.5f, 8, 50)}, 5);
    // Realm bosses.
    def(EN_BOSS, "КОРОЛЬ ПЕПЛА", SP_BOSS, 3.0f, 14000, 20, 1.0f, 1500, B, Z_REALM_BOSS,
        {P(SP_P_ORB_Y, 4, 90, 6, 2.2f, 45, AIM_SPIN, 13, 0.14f, 14, 0, 0), P(SP_P_ORB_R, 7, 9, 9, 1.4f, 55, AIM_TARGET, 0, 1.5f, 14, 0, 0),
         P(SP_P_ORB_R, 24, 15, 5, 2.4f, 50, AIM_RING, 0, 1.2f, 14, 0, 1), P(SP_P_SHARD, 3, 14, 10, 1.2f, 60, AIM_TARGET, 0, 0.7f, 14, 0, 1),
         P(SP_P_ORB_P, 6, 60, 6.5f, 2.2f, 55, AIM_SPIN, 19, 0.1f, 14, 40, 2), P(SP_P_STAR, 5, 7, 13, 1.1f, 70, AIM_TARGET, 0, 0.9f, 14, 0, 2)});
    def(EN_THORNLORD, "ВЛАДЫКА ТЕРНОВ", SP_THORNLORD, 2.4f, 5000, 10, 1.2f, 600, C, Z_REALM_BOSS,
        {P(SP_P_ORB_G, 16, 22.5f, 4, 2.0f, 30, AIM_RING, 0, 1.6f, 11, 0, 0), P(SP_P_WEB, 5, 10, 7, 1.3f, 35, AIM_TARGET, 0, 1.0f, 11, 0, 0),
         P(SP_P_ORB_G, 3, 120, 5, 2.0f, 30, AIM_SPIN, 14, 0.15f, 11, 30, 1), P(SP_P_ORB_G, 20, 18, 5, 1.8f, 35, AIM_RING, 0, 1.4f, 11, 0, 2)});
    def(EN_COLOSSUS, "КАМЕННЫЙ ИСПОЛИН", SP_COLOSSUS, 2.6f, 8000, 25, 0.9f, 900, C, Z_REALM_BOSS,
        {P(SP_P_SHARD, 9, 8, 7, 1.5f, 55, AIM_TARGET, 0, 1.4f, 12, 0, 0), P(SP_P_STONE, 24, 15, 4.5f, 2.0f, 45, AIM_RING, 0, 2.0f, 12, 0, 1),
         P(SP_P_SHARD, 2, 180, 6, 2.0f, 50, AIM_SPIN, 11, 0.12f, 12, 0, 2), P(SP_P_STONE, 5, 12, 9, 1.2f, 60, AIM_TARGET, 0, 0.9f, 12, 0, 2)});
    // Dungeon: rat burrows.
    int d0 = Z_DUNGEON;
    def(EN_RAT, "КРЫСА", SP_RAT, 0.8f, 160, 2, 3.4f, 18, C, d0, {P(SP_P_SHARD, 2, 20, 7, 0.4f, 20, AIM_TARGET, 0, 0.9f, 3)});
    def(EN_BAT, "НЕТОПЫРЬ", SP_BAT, 0.8f, 120, 0, 4.5f, 16, O, d0, {P(SP_P_ORB_P, 1, 0, 8, 0.8f, 18, AIM_TARGET, 0, 0.7f, 6)}, 3);
    def(EN_RATKING, "КРЫСИНЫЙ КОРОЛЬ", SP_RATKING, 2.2f, 4000, 8, 1.4f, 500, B, d0,
        {P(SP_P_SHARD, 8, 45, 6, 1.6f, 30, AIM_SPIN, 12, 0.4f, 11, 0, 0), P(SP_P_STONE, 5, 10, 8, 1.2f, 35, AIM_TARGET, 0, 1.2f, 11, 0, -1),
         P(SP_P_SHARD, 20, 18, 5, 1.6f, 30, AIM_RING, 0, 1.6f, 11, 0, 2)});
    // Dungeon: spider thicket.
    int d1 = Z_DUNGEON + 1;
    def(EN_SPIDERLING, "ПАУЧОК", SP_SPIDERLING, 0.7f, 140, 2, 4.0f, 20, C, d1, {P(SP_P_WEB, 1, 0, 7, 0.7f, 22, AIM_TARGET, 0, 0.9f, 5)});
    def(EN_BROODMOTHER, "ПАУЧЬЯ МАТКА", SP_BROODMOTHER, 2.6f, 7000, 12, 1.2f, 800, B, d1,
        {P(SP_P_WEB, 12, 30, 5, 1.8f, 40, AIM_RING, 0, 1.4f, 12, 0, 0), P(SP_P_WEB, 5, 9, 8, 1.4f, 45, AIM_TARGET, 0, 1.0f, 12, 0, -1),
         P(SP_P_ORB_G, 6, 60, 6, 2.0f, 40, AIM_SPIN, 21, 0.2f, 12, 35, 2)});
    // Dungeon: flooded crypt.
    int d2 = Z_DUNGEON + 2;
    def(EN_SKELETON, "СКЕЛЕТ", SP_SKELETON, 1.0f, 700, 10, 2.6f, 70, C, d2, {P(SP_P_SHARD, 3, 12, 8, 0.9f, 40, AIM_TARGET, 0, 1.1f, 7)});
    def(EN_GHOST, "ПРИЗРАК", SP_GHOST, 1.0f, 500, 0, 3.4f, 65, O, d2, {P(SP_P_ORB_P, 6, 60, 5, 1.2f, 35, AIM_SPIN, 25, 0.9f, 7)}, 4);
    def(EN_DROWNED, "УТОПЛЕННИК", SP_DROWNED, 1.0f, 900, 8, 1.6f, 80, K, d2,
        {P(SP_P_ORB_G, 4, 15, 7, 1.2f, 45, AIM_TARGET, 0, 1.3f, 8, -40)}, 5);
    def(EN_CRYPTKEEPER, "ХРАНИТЕЛЬ СКЛЕПА", SP_CRYPTKEEPER, 2.6f, 12000, 18, 1.0f, 1200, B, d2,
        {P(SP_P_ORB_P, 5, 72, 6, 2.2f, 55, AIM_SPIN, 11, 0.18f, 13, 0, 0), P(SP_P_SHARD, 7, 8, 9, 1.4f, 60, AIM_TARGET, 0, 1.2f, 13, 0, -1),
         P(SP_P_ORB_G, 30, 12, 4.5f, 2.6f, 50, AIM_RING, 0, 1.8f, 13, 0, 2)});
    // Dungeon: fire forge.
    int d3 = Z_DUNGEON + 3;
    def(EN_SMITHGOLEM, "КУЗНЕЧНЫЙ ГОЛЕМ", SP_SMITHGOLEM, 1.4f, 2500, 22, 1.4f, 160, C, d3,
        {P(SP_P_FIRE, 6, 12, 7, 1.2f, 65, AIM_TARGET, 0, 1.5f, 8), P(SP_P_FIRE, 16, 22.5f, 5, 1.4f, 55, AIM_RING, 0, 2.6f, 8)});
    def(EN_FORGESPIRIT, "ДУХ ГОРНА", SP_FIRESPIRIT, 1.0f, 1200, 10, 3.4f, 130, O, d3,
        {P(SP_P_FIRE, 4, 90, 7, 1.3f, 55, AIM_SPIN, 29, 0.45f, 8)}, 4);
    def(EN_FORGELORD, "ВЛАДЫКА ГОРНА", SP_FORGELORD, 3.0f, 20000, 25, 1.0f, 2000, B, d3,
        {P(SP_P_FIRE, 6, 60, 7, 2.2f, 70, AIM_SPIN, 9, 0.12f, 14, 30, 0), P(SP_P_ORB_R, 9, 7, 10, 1.4f, 80, AIM_TARGET, 0, 1.1f, 14, 0, -1),
         P(SP_P_FIRE, 36, 10, 5, 2.6f, 65, AIM_RING, 0, 1.6f, 14, 0, 1), P(SP_P_STAR, 8, 45, 9, 1.6f, 75, AIM_SPIN, 17, 0.2f, 14, -40, 2)});

    for (int i = 0; i < EN_COUNT; ++i) {
        EnemyDef& d = e[i];
        d.boss = d.beh == B || i == EN_THORNLORD || i == EN_COLOSSUS;
        d.uniques = items().uniquesOf[i];
    }
    // Dungeon portals: rare drops from realm monsters, guaranteed from realm bosses.
    for (int i : {EN_SLIME, EN_CRAB, EN_GULL, EN_WORM, EN_WOLF, EN_GOBLIN, EN_BOAR, EN_SCARECROW}) { e[i].portal = 0; e[i].portalChance = 0.015f; }
    for (int i : {EN_SHAMAN, EN_TREANT, EN_IMP, EN_SPIDER, EN_WITCH}) { e[i].portal = 1; e[i].portalChance = 0.02f; }
    for (int i : {EN_GOLEM, EN_DKNIGHT, EN_HARPY, EN_OGRE}) { e[i].portal = 2; e[i].portalChance = 0.02f; }
    for (int i : {EN_FIRESPIRIT, EN_ASHGUARD, EN_DEMON}) { e[i].portal = 3; e[i].portalChance = 0.025f; }
    e[EN_THORNLORD].portal = 1; e[EN_THORNLORD].portalChance = 1;
    e[EN_COLOSSUS].portal = 2; e[EN_COLOSSUS].portalChance = 1;
    e[EN_BOSS].portal = 3; e[EN_BOSS].portalChance = 1;
    e[EN_BOSS].lootTier = 6;
    e[EN_THORNLORD].lootTier = 3;
    e[EN_COLOSSUS].lootTier = 4;
    for (int i : {EN_TREANT, EN_GOLEM, EN_OGRE, EN_ASHGUARD, EN_SMITHGOLEM}) e[i].elite = true;
    return e;
}

}  // namespace

const WeaponDef& weaponDef(int w) {
    static std::vector<WeaponDef> v = buildWeapons();
    return v[w < 0 || w >= WT_COUNT ? 0 : w];
}

const ClassDef& classDef(int c) {
    static std::vector<ClassDef> cl = buildClasses();
    return cl[c < 0 || c >= CL_COUNT ? 0 : c];
}

const ItemDef& itemDef(int id) {
    const auto& it = items().items;
    id = itemBase(id);
    if (id < 0 || id >= int(it.size())) return it[0];
    return it[id];
}

int itemCount() { return int(items().items.size()); }
// Ids of tiers from the first release stay where they were; later tiers come from the appended block.
static int tieredId(int base0, int baseX, int type, int tier, int tiersV1, int tiers) {
    tier = std::max(0, std::min(tier, tiers - 1));
    if (tier < tiersV1) return base0 + type * tiersV1 + tier;
    return baseX + type * (tiers - tiersV1) + (tier - tiersV1);
}
int weaponId(int type, int tier) { return tieredId(items().weapon0, items().weaponX, type, tier, kWeaponTiersV1, kWeaponTiers); }
int abilityId(int kind, int tier) { return tieredId(items().ability0, items().abilityX, kind, tier, kAbilityTiersV1, kAbilityTiers); }
int armorId(int type, int tier) { return tieredId(items().armor0, items().armorX, type, tier, kArmorTiersV1, kArmorTiers); }
int ringId(int stat, int tier) { return items().ring0 + stat * kRingTiers + std::max(0, std::min(tier, kRingTiers - 1)); }
int hpPotId() { return items().hppot; }
int mpPotId() { return items().mppot; }
int statPotId(int stat) { return items().statpot0 + stat; }
int doubleShotBowId() { return items().doubleShotBow; }

int slotForItem(int id) {
    switch (itemDef(id).cat) {
        case IC_WEAPON: return ES_WEAPON;
        case IC_ABILITY: return ES_ABILITY;
        case IC_ARMOR: return ES_ARMOR;
        case IC_RING: return ES_RING;
        default: return -1;
    }
}

bool canEquip(int cls, int id, int slot) {
    if (id <= 0) return true;
    const ItemDef& d = itemDef(id);
    const ClassDef& c = classDef(cls);
    if (slotForItem(id) != slot) return false;
    switch (slot) {
        case ES_WEAPON: return d.sub == c.weapon;
        case ES_ABILITY: return d.sub == c.ability;
        case ES_ARMOR: return d.sub == c.armor;
        case ES_RING: return true;
        default: return false;
    }
}

const std::vector<EnemyDef>& enemyDefs() {
    static std::vector<EnemyDef> e = buildEnemies();
    return e;
}

const std::vector<DungeonDef>& dungeons() {
    static std::vector<DungeonDef> d = {
        {"КРЫСИНЫЕ НОРЫ", TX_DIRT, {EN_RAT, EN_BAT}, EN_RATKING, {0.75f, 0.6f, 0.5f, 1}},
        {"ПАУЧЬЯ ЧАЩА", TX_MOSS, {EN_SPIDERLING, EN_SPIDER}, EN_BROODMOTHER, {0.5f, 0.7f, 0.5f, 1}},
        {"ЗАТОПЛЕННЫЙ СКЛЕП", TX_CRYPT, {EN_SKELETON, EN_GHOST, EN_DROWNED}, EN_CRYPTKEEPER, {0.6f, 0.65f, 0.85f, 1}},
        {"ОГНЕННАЯ КУЗНЯ", TX_FORGE, {EN_SMITHGOLEM, EN_FORGESPIRIT}, EN_FORGELORD, {0.9f, 0.55f, 0.45f, 1}},
    };
    return d;
}

std::vector<int> zoneMonsters(int zone) {
    std::vector<int> out;
    const auto& e = enemyDefs();
    for (int i = 0; i < EN_COUNT; ++i)
        if (e[i].zone == zone && !e[i].boss) out.push_back(i);
    return out;
}

int xpForLevel(int level) { return 40 * level + 18 * level * level; }

const char* statName(int s) { return kStatNames[s < 0 || s >= ST_COUNT ? 0 : s]; }

V4 tierColor(int tier, bool unique) {
    if (unique) return {0.95f, 0.75f, 0.2f, 1};
    if (tier <= 2) return {0.55f, 0.55f, 0.6f, 1};
    if (tier <= 5) return {0.35f, 0.75f, 0.4f, 1};
    if (tier <= 8) return {0.35f, 0.55f, 0.95f, 1};
    if (tier <= 10) return {0.7f, 0.4f, 0.95f, 1};
    return {0.95f, 0.45f, 0.25f, 1};
}

bool validItem(int id) {
    if (id < 0 || itemBase(id) >= itemCount() || itemQuality(id) > kMaxQuality) return false;
    return itemBase(id) == 0 || itemDef(id).cat != IC_NONE;  // reserved empty slots are not items
}

int itemLootCat(int id) {
    const ItemDef& d = itemDef(id);
    if (d.lootCat >= 0) return d.lootCat;
    if (d.unique) return LC_WHITE;
    int t = d.tier;
    switch (d.cat) {
        case IC_HPPOT: case IC_MPPOT: return LC_BROWN;
        case IC_STATPOT: return LC_BLUE;
        case IC_WEAPON: return t >= 13 ? LC_RED : t >= 10 ? LC_CYAN : t >= 7 ? LC_PURPLE : LC_PINK;
        case IC_ARMOR: return t >= 14 ? LC_RED : t >= 10 ? LC_CYAN : t >= 7 ? LC_PURPLE : LC_PINK;
        case IC_ABILITY: return t >= 7 ? LC_RED : t >= 5 ? LC_CYAN : t >= 3 ? LC_PURPLE : LC_PINK;
        case IC_RING: return t >= 6 ? LC_RED : t >= 5 ? LC_CYAN : t >= 2 ? LC_PURPLE : LC_PINK;
        default: return LC_BROWN;
    }
}

int bagSpriteCell(int lootCat) {
    // Cyan, gold and orange borrow cells until they get their own art.
    static const int kCell[LC_COUNT] = {0, 1, 2, 3, 2, 4, 0, 6, 6, 5};
    return kCell[lootCat < 0 || lootCat >= LC_COUNT ? 0 : lootCat];
}

V4 lootCatColor(int lootCat) {
    static const V4 kCol[LC_COUNT] = {{0.8f, 0.6f, 0.4f, 1},  {1, 0.45f, 0.9f, 1},  {0.65f, 0.45f, 1, 1}, {0.4f, 0.85f, 0.45f, 1},
                                      {0.35f, 0.9f, 1, 1},    {0.4f, 0.55f, 1, 1},  {1, 0.82f, 0.25f, 1}, {1, 0.6f, 0.2f, 1},
                                      {1, 0.3f, 0.3f, 1},     {0.92f, 0.95f, 1, 1}};
    return kCol[lootCat < 0 || lootCat >= LC_COUNT ? 0 : lootCat];
}

V4 qualityColor(int q) {
    static const V4 kCol[kMaxQuality + 1] = {{0.7f, 0.7f, 0.75f, 1}, {0.4f, 0.9f, 0.45f, 1}, {0.4f, 0.65f, 1, 1},
                                             {1, 0.65f, 0.2f, 1},    {1, 0.45f, 0.85f, 1}};
    return kCol[std::max(0, std::min(q, kMaxQuality))];
}

namespace {

// ---- Drop chances. All loot balance lives here.
// From the design doc (starting values for this project):
constexpr float kConsumableChance = 0.20f;      // any enemy: one HP or MP potion
constexpr float kStarterGearChance = 0.08f;     // starting-zone enemy: one piece of gear
constexpr float kMidGearChance = 0.05f;         // mid-zone enemy: one piece of gear
constexpr float kEliteStatPotChance = 0.05f;    // elite enemy: one stat potion
constexpr float kBossStatPotChance = 1.0f;      // boss with a guaranteed reward: one stat potion
constexpr float kDungeonBossHighGearChance = 0.15f;  // dungeon boss: one piece of high gear
// Endgame boss: four independent rolls, each picks one top item the hero's class can use.
constexpr float kEndgameWeaponChance = 0.025f;  // T14 weapon
constexpr float kEndgameArmorChance = 0.05f;    // T15 armor
constexpr float kEndgameAbilityChance = 0.009f; // T7 ability
constexpr float kEndgameRingChance = 0.019f;    // T6 ring
constexpr float kEndgameLowerRedChance = 0.20f; // project parameter: T13 weapon or T14 armor
constexpr float kUniqueChance = 0.011f;         // per specific unique of the boss
// Not in the doc: pet eggs (0.5%), set items (2%) and gold rewards (5%) have no items yet.
// Bosses also roll gear of their own level a few times so progression keeps flowing.
constexpr int kBossGearRolls = 3;
constexpr float kBossGearChance = 0.6f;
constexpr float kFavourWeight = 4.0f;  // items the hero's class can use are this much likelier

struct TierRange {
    int lo, hi;
};

LootGroup gearGroup(float chance, TierRange w, TierRange ab, TierRange ar, TierRange rg, int favourCls) {
    LootGroup g{chance, {}};
    const ClassDef* c = favourCls >= 0 ? &classDef(favourCls) : nullptr;
    auto add = [&](float share, int types, TierRange r, int maxTier, int (*id)(int, int), int classType) {
        r.hi = std::max(0, std::min(r.hi, maxTier - 1));
        r.lo = std::max(0, std::min(r.lo, r.hi));
        float each = share / float(types * (r.hi - r.lo + 1));
        for (int t = 0; t < types; ++t)
            for (int k = r.lo; k <= r.hi; ++k)
                g.items.push_back({id(t, k), each * (c && (classType < 0 || t == classType) ? kFavourWeight : 1.0f)});
    };
    add(0.35f, WT_COUNT, w, kWeaponTiers, weaponId, c ? int(c->weapon) : 0);
    add(0.20f, AB_COUNT, ab, kAbilityTiers, abilityId, c ? int(c->ability) : 0);
    add(0.25f, AT_COUNT, ar, kArmorTiers, armorId, c ? int(c->armor) : 0);
    add(0.20f, ST_COUNT, rg, kRingTiers, ringId, -1);
    return g;
}

}  // namespace

std::vector<LootGroup> lootTable(int enemyType, int favourCls) {
    const EnemyDef& d = enemyDefs()[enemyType];
    const int lt = d.lootTier;
    std::vector<LootGroup> t;
    if (!d.boss) {
        t.push_back({kConsumableChance, {{hpPotId(), 0.7f}, {mpPotId(), 0.3f}}});
        // Gear around the zone level; the bag colour follows whatever is picked.
        t.push_back(gearGroup(lt <= 1 ? kStarterGearChance : kMidGearChance, {lt * 2 - 1, lt * 2 + 1}, {lt - 1, lt},
                              {lt * 2 - 1, lt * 2 + 1}, {lt - 1, lt}, favourCls));
        if (d.elite) {
            LootGroup pots{kEliteStatPotChance, {}};
            for (int s = 0; s < ST_COUNT; ++s) pots.items.push_back({statPotId(s), 1});
            t.push_back(pots);
        }
        return t;
    }
    const bool endgame = enemyType == EN_BOSS;
    const bool dungeonBoss = d.zone >= Z_DUNGEON && d.zone < Z_REALM_BOSS;
    // Regular boss gear tops out at cyan (weapon T12, ability T6, armor T13, ring T5);
    // red only comes from the endgame boss's own rows.
    for (int k = 0; k < kBossGearRolls; ++k)
        t.push_back(gearGroup(kBossGearChance, {lt * 2, std::min(lt * 2 + 2, 12)}, {lt, std::min(lt + 1, 6)},
                              {lt * 2, std::min(lt * 2 + 2, 13)}, {lt, std::min(lt + 1, 5)}, favourCls));
    if (endgame || dungeonBoss) {
        LootGroup pots{kBossStatPotChance, {}};
        for (int s = 0; s < ST_COUNT; ++s) pots.items.push_back({statPotId(s), 1});
        t.push_back(pots);
    }
    // High (cyan) gear: weapon T10-T12, ability T5-T6, armor T10-T13, ring T5.
    if (dungeonBoss) t.push_back(gearGroup(kDungeonBossHighGearChance, {10, 12}, {5, 6}, {10, 13}, {5, 5}, favourCls));
    if (endgame) {
        // Only gear the hero's class can use; without a class, any type.
        const ClassDef* c = favourCls >= 0 ? &classDef(favourCls) : nullptr;
        LootGroup wpn{kEndgameWeaponChance, {}}, arm{kEndgameArmorChance, {}}, abl{kEndgameAbilityChance, {}},
            rng{kEndgameRingChance, {}}, lower{kEndgameLowerRedChance, {}};
        for (int w = 0; w < WT_COUNT; ++w)
            if (!c || w == c->weapon) {
                wpn.items.push_back({weaponId(w, 14), 1});
                lower.items.push_back({weaponId(w, 13), 1});
            }
        for (int a = 0; a < AT_COUNT; ++a)
            if (!c || a == c->armor) {
                arm.items.push_back({armorId(a, 15), 1});
                lower.items.push_back({armorId(a, 14), 1});
            }
        for (int a = 0; a < AB_COUNT; ++a)
            if (!c || a == c->ability) abl.items.push_back({abilityId(a, 7), 1});
        for (int s = 0; s < ST_COUNT; ++s) rng.items.push_back({ringId(s, 6), 1});
        for (auto* g : {&wpn, &arm, &abl, &rng, &lower}) t.push_back(*g);
    }
    for (int u : d.uniques) t.push_back({kUniqueChance, {{u, 1}}});
    return t;
}
