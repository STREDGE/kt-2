#pragma once
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "../engine/audio.h"
#include "../engine/net.h"
#include "content.h"
#include "world.h"

constexpr uint16_t kPort = 27015;

struct Player {
    bool active = false, alive = false;
    int cls = 0;
    V2 pos, target;
    float aim = 0;
    bool moving = false;
    float animT = 0, atkT = 0;
    int level = 1, xp = 0;
    float xpCarry = 0;  // fractional experience left over from % bonuses
    int totalXp = 0, kills = 0, bossKills = 0, dungeons = 0;
    int hp = 0;
    float mp = 0;
    Stats stats;
    uint16_t equip[ES_COUNT] = {};
    uint16_t inv[kInvSize] = {};
    int hpPots = 0, mpPots = 0;
    float fireCd = 0, abilityCd = 0, hurt = 0, regenHp = 0;
    float invulnT = 0, invisT = 0, songT = 0, guardT = 0;
    int songPct = 0, guardDef = 0;
    bool invis = false;  // remote flag
    int netMaxHp = 1;

    Stats total() const;
    int maxHp() const { return total().hp; }
    int maxMp() const { return total().mp; }
};

struct Enemy {
    uint16_t id = 0;
    uint8_t type = 0;
    V2 pos, target, vel;
    int hp = 0;
    float hpFrac = 1;
    float cd[6] = {};
    float rot = 0, t = 0, stun = 0, flash = 0, wanderT = 0, seen = 0, summonT = 0, poisonT = 0, spiritHit = 0;
    int poisonDps = 0;
    V2 wanderDir, home;
    bool faceLeft = false;
    bool dummy = false;  // dev panel training dummy: never moves or shoots
};

struct Bullet {
    V2 pos, vel;
    float life = 0, maxLife = 0, angVel = 0, size = 0.6f;
    float sweetT0 = 0, sweetT1 = 0, sweetMul = 0;  // bonus damage while elapsed time is in [T0, T1]
    int dmg = 0;
    uint8_t spr = 0;
    bool enemy = false, pierce = false, cosmetic = false;
    int srcType = -1;
    std::vector<uint16_t> hit;
};
static_assert(SP_P_REEF < 256, "projectile sprites must fit Bullet::spr");

struct Bag {
    uint16_t id = 0;
    V2 pos;
    uint16_t items[kInvSize] = {};
    uint8_t tier = 0;
    int8_t owner = -1;  // player index for personal boss loot, -1 = anyone
    float life = 0;
};

struct Portal {
    uint16_t id = 0;
    V2 pos;
    uint8_t kind = MAP_REALM;
    uint8_t dungeon = 0;
    float life = 0;  // < 0 means permanent
};

enum ZoneKind { ZK_TRAP, ZK_BOMB, ZK_POISON, ZK_BANNER, ZK_SPIRITS, ZK_TURRET };

struct Area {
    V2 pos;
    float r = 1, t = 0, delay = 0, dur = 1, tick = 0, cd = 0;
    int kind = 0, power = 0;
    bool owner = false;
    int follow = -1;
};

struct FloatText {
    V2 pos;
    float t = 0;
    std::string s;
    V4 col;
};

struct Effect {
    V2 pos;
    float t = 0, dur = 0.5f, radius = 1;
    V4 col;
};

struct SimInput {
    V2 move;
    bool fire = false;
    float aim = 0;
    bool ability = false;
    V2 abilityTarget;
    bool hpPot = false, mpPot = false;
};

enum class Role { Host, Client };

// Developer panel switches (see Game::renderDev). Not saved, not sent over the network.
struct DevFlags {
    bool god = false;     // no damage taken
    bool infMp = false;   // mana always full, no ability cooldown
    bool freeze = false;  // enemies neither move nor shoot (host)
    float dmgMul = 1;     // multiplies all damage the local hero deals
    float speedMul = 1;   // movement speed
};

class Sim {
public:
    World world;
    Player players[2];
    std::vector<Enemy> enemies;
    std::vector<Bullet> bullets;
    std::vector<Bag> bags;
    std::vector<Portal> portals;
    std::vector<Area> zones;
    std::vector<FloatText> texts;
    std::vector<Effect> effects;
    Role role = Role::Host;
    int local = 0;
    Audio* audio = nullptr;
    bool worldReady = false;
    bool peerConnected = false;
    bool connectionLost = false;
    bool listening = false;
    int mapVersion = 0;
    std::string lastKiller;
    std::string announce;
    float announceT = 0;
    std::vector<std::string> hostIps;
    bool debugStrong = false;  // desktop test builds only
    bool debugBow = false;     // desktop: archers start with the double-shot bow

    // Developer panel.
    DevFlags dev;
    float devClock = 0;
    float dpsBucket[20] = {};  // damage dealt by the local hero in 0.25 s slices over the last 5 s
    int dpsSlot = 0;
    long long devDamageTotal = 0;
    float devDps() const;
    void devResetDamage();
    bool devHost() const { return role == Role::Host; }
    void devAddLevels(int n);
    void devMaxStats();
    void devHeal();
    bool devGive(int item);
    void devClearInv();
    void devGoto(MapKind kind, int dungeon);
    void devToBoss();
    void devSpawn(int type, bool dummy);
    int devKillAll();
    void devBags();

    bool startHost(uint32_t seed);
    bool startClient(const std::string& ip);
    void shutdown();
    void spawnLocal(int cls);
    void placeLocalAtSpawn();
    void update(float dt, const SimInput& in);

    Player& me() { return players[local]; }
    Player& partner() { return players[1 - local]; }
    Bag* bagAt(V2 p, float r);
    bool canSee(const Bag& b) const { return b.owner < 0 || b.owner == local; }
    Portal* portalAt(V2 p, float r);
    void takeFromBag(uint16_t bagId, int slot);
    void dropItem(int invSlot);
    void useInvItem(int invSlot);
    void enterPortal(uint16_t id);
    void goHub();
    void debugDungeon(int d) { changeMap(MAP_DUNGEON, d, rng_.next()); }
    void debugKillBoss() {
        int b = bossIndex();
        if (b >= 0 && role == Role::Host) killEnemy(size_t(b));
    }
    int bossIndex() const;
    bool questTarget(V2& out, std::string& name) const;
    std::string mapName() const;

private:
    struct Link {
        std::deque<std::pair<uint32_t, std::vector<uint8_t>>> out;
        uint32_t nextId = 1, lastRecv = 0;
        void reset() { out.clear(); nextId = 1; lastRecv = 0; }
        void push(const Writer& w);
        void write(Writer& pkt, int budget);
        template <class F>
        void read(Reader& r, F apply);
    };

    void netReceive();
    void netSend();
    void handleEvent(Reader& r);
    void writePlayer(Writer& w, const Player& p);
    void readPlayer(Reader& r, Player& p);
    void send(const Writer& w);

    void changeMap(MapKind kind, int dungeon, uint32_t seed);
    void applyMap(MapKind kind, int dungeon, uint32_t seed);
    void updateLocal(float dt, const SimInput& in);
    void useAbility(Player& p, const SimInput& in);
    void updateZones(float dt);
    void updateEnemiesHost(float dt);
    void spawnHost(float dt);
    void spawnEnemy(int type, V2 at);
    void updateBullets(float dt);
    void firePattern(int type, int pat, V2 at, float ang, bool sendEvent);
    void fireWeapon(const Player& p, float aim, bool cosmetic);
    void spawnArrows(V2 at, float aim, int n, float spreadDeg, int dmg, bool cosmetic);
    void hitEnemy(Enemy& e, int dmg, bool showText, V4 col = V4{1, 0.3f, 0.3f, 1});
    void stunArea(V2 at, float r, float t);
    void damageEnemy(Enemy& e, int dmg, bool showText);
    void killEnemy(size_t i);
    void dropLoot(const Enemy& e);
    void spawnBag(V2 at, const std::vector<uint16_t>& items, int owner = -1);
    int rollQuality(int item);
    std::vector<uint16_t> rollLoot(const Enemy& e, int favourCls);
    void sendBag(const Bag& b);
    void spawnPortal(V2 at, int kind, int dungeon, float life);
    void gainXp(int amount);
    void levelUpOnce();
    void healLocal(int amount);
    bool giveItem(uint16_t item);
    Enemy* findEnemy(uint16_t id);
    void text(V2 at, const std::string& s, V4 col);
    void effect(V2 at, float r, V4 col, float dur = 0.45f);
    void say(const std::string& s);
    void sfx(Sfx s, float vol = 1.0f, float pitch = 1.0f);
    bool moveCircle(V2& pos, V2 delta, float r);
    void bulletHitsEnemies(Bullet& b, V2 from, V2 to, float step, bool& dead);
    int localTierBias() const;

    UdpSocket sock_;
    NetAddr peer_;
    Link link_;
    float sinceHeard_ = 0, sendAcc_ = 0, helloAcc_ = 0, spawnAcc_ = 0;
    float kingTimer_ = 0, thornTimer_ = 60, colossusTimer_ = 120;
    uint32_t realmSeed_ = 1;
    uint16_t nextEnemyId_ = 1, nextBagId_ = 1, nextPortalId_ = 2;
    Rng rng_{12345};
};
