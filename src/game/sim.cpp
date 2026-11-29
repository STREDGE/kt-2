#include "sim.h"

#include <algorithm>
#include <cmath>

namespace {

enum Pkt : uint8_t { PKT_HELLO = 1, PKT_WELCOME = 2, PKT_STATE = 3, PKT_BYE = 4 };
enum Ev : uint8_t {
    E_FIRE = 1, E_KILL, E_GONE, E_BAG, E_BAGGONE, E_GIVE, E_SHOT, E_HIT, E_TAKE, E_DROP, E_STUN, E_HEAL, E_FX,
    E_MAP, E_PORTAL, E_PORTALGONE, E_ENTER, E_ZONE, E_BUFF, E_SAY, E_POISON
};
enum Buff : uint8_t { BF_AEGIS, BF_SONG, BF_GUARD };
constexpr uint16_t kMagic = 0x4D52;
constexpr uint8_t kVersion = 7;
constexpr float kPlayerR = 0.35f;
constexpr int kDummyHp = 100000000;  // dev panel training dummy

float angleTo(V2 a, V2 b) { return std::atan2(b.y - a.y, b.x - a.x); }
float dist(V2 a, V2 b) { return std::hypot(b.x - a.x, b.y - a.y); }

bool bagEmpty(const Bag& b) {
    for (int k = 0; k < kInvSize; ++k)
        if (b.items[k]) return false;
    return true;
}

const V4 kFxColors[6] = {{1.0f, 0.55f, 0.15f, 1}, {0.9f, 0.9f, 1.0f, 1}, {1.0f, 0.95f, 0.5f, 1},
                         {0.4f, 0.9f, 0.3f, 1},   {0.6f, 0.4f, 1.0f, 1}, {0.4f, 0.8f, 1.0f, 1}};

}  // namespace

Stats Player::total() const {
    Stats s = stats;
    for (int i = 0; i < ES_COUNT; ++i) {
        if (!equip[i]) continue;
        const Stats& b = itemDef(equip[i]).bonus;
        for (int k = 0; k < ST_COUNT; ++k) s.at(k) += b.get(k);
    }
    s.def += guardT > 0 ? guardDef : 0;
    if (songT > 0) s.spd += s.spd * songPct / 100;
    return s;
}

// ------------------------------------------------------------------ reliable events

void Sim::Link::push(const Writer& w) {
    out.push_back({nextId++, w.b});
    if (out.size() > 8000) out.pop_front();
}

void Sim::Link::write(Writer& pkt, int budget) {
    pkt.u32(lastRecv);
    pkt.u32(out.empty() ? nextId : out.front().first);
    size_t countPos = pkt.b.size();
    pkt.u16(0);
    int used = 0, count = 0;
    for (const auto& e : out) {
        int sz = int(e.second.size()) + 2;
        if (used + sz > budget || count >= 400) break;
        pkt.u16(uint16_t(e.second.size()));
        pkt.bytes(e.second);
        used += sz;
        ++count;
    }
    pkt.b[countPos] = uint8_t(count);
    pkt.b[countPos + 1] = uint8_t(count >> 8);
}

template <class F>
void Sim::Link::read(Reader& r, F apply) {
    uint32_t ack = r.u32();
    while (!out.empty() && out.front().first <= ack) out.pop_front();
    uint32_t first = r.u32();
    uint16_t cnt = r.u16();
    for (uint32_t k = 0; k < cnt && !r.bad; ++k) {
        uint16_t len = r.u16();
        if (!r.has(len)) break;
        const uint8_t* data = r.p + r.i;
        r.i += len;
        uint32_t id = first + k;
        if (id == lastRecv + 1) {
            Reader er(data, len);
            apply(er);
            lastRecv = id;
        }
    }
}

void Sim::send(const Writer& w) {
    if (peerConnected) link_.push(w);
}

// ------------------------------------------------------------------ setup & maps

bool Sim::startHost(uint32_t seed) {
    shutdown();
    role = Role::Host;
    local = 0;
    rng_ = Rng(seed ^ 0xA5A5u);
    realmSeed_ = seed;
    listening = sock_.open(kPort);
    hostIps = localAddresses();
    changeMap(MAP_HUB, 0, seed);
    worldReady = true;
    return true;
}

bool Sim::startClient(const std::string& ip) {
    shutdown();
    role = Role::Client;
    local = 1;
    worldReady = false;
    if (!parseAddr(ip, kPort, peer_)) return false;
    if (!sock_.open(0)) return false;
    helloAcc_ = 1.0f;
    return true;
}

void Sim::shutdown() {
    if (sock_.isOpen() && peerConnected) {
        Writer w;
        w.u16(kMagic);
        w.u8(PKT_BYE);
        for (int i = 0; i < 3; ++i) sock_.send(peer_, w.b.data(), int(w.b.size()));
    }
    sock_.close();
    link_.reset();
    peerConnected = connectionLost = listening = false;
    worldReady = false;
    sinceHeard_ = 0;
    players[0] = Player{};
    players[1] = Player{};
    enemies.clear();
    bullets.clear();
    bags.clear();
    portals.clear();
    zones.clear();
    texts.clear();
    effects.clear();
    announce.clear();
}

void Sim::applyMap(MapKind kind, int dungeon, uint32_t seed) {
    world.generate(kind, dungeon, seed);
    enemies.clear();
    bullets.clear();
    bags.clear();
    portals.clear();
    zones.clear();
    effects.clear();
    texts.clear();
    ++mapVersion;
    placeLocalAtSpawn();
    say(mapName());
}

void Sim::placeLocalAtSpawn() {
    Player& p = me();
    p.pos = p.target = world.spawn + V2{local == 0 ? -0.6f : 0.6f, 0};
    if (!world.walkable(p.pos, kPlayerR)) p.pos = p.target = world.spawn;
}

void Sim::changeMap(MapKind kind, int dungeon, uint32_t seed) {
    if (kind == MAP_REALM) seed = realmSeed_;
    applyMap(kind, dungeon, seed);
    if (kind == MAP_HUB) spawnPortal(world.hubPortal, MAP_REALM, 0, -1);
    if (kind == MAP_REALM) {
        kingTimer_ = 0;
        thornTimer_ = 60;
        colossusTimer_ = 120;
    }
    if (kind == MAP_DUNGEON) {
        const DungeonDef& dd = dungeons()[dungeon];
        for (size_t r = 1; r + 1 < world.rooms.size(); ++r) {
            int count = rng_.irange(3, 5);
            for (int k = 0; k < count; ++k) {
                V2 at = world.rooms[r] + V2{rng_.range(-2.5f, 2.5f), rng_.range(-2.5f, 2.5f)};
                if (!world.walkable(at, 0.4f)) at = world.rooms[r];
                spawnEnemy(dd.monsters[rng_.irange(0, int(dd.monsters.size()) - 1)], at);
            }
        }
        spawnEnemy(dd.boss, world.boss);
    }
    Writer w;
    w.u8(E_MAP); w.u8(kind); w.u8(uint8_t(dungeon)); w.u32(seed);
    send(w);
    for (const auto& p : portals) {
        Writer pw;
        pw.u8(E_PORTAL); pw.u16(p.id); pw.f32(p.pos.x); pw.f32(p.pos.y); pw.u8(p.kind); pw.u8(p.dungeon);
        send(pw);
    }
}

std::string Sim::mapName() const {
    if (world.kind == MAP_HUB) return "ГОРОД";
    if (world.kind == MAP_DUNGEON) return dungeons()[world.dungeon].name;
    return "ОСТРОВ";
}

void Sim::spawnLocal(int cls) {
    Player& p = players[local];
    p = Player{};
    p.active = p.alive = true;
    p.cls = cls;
    const ClassDef& c = classDef(cls);
    p.stats = c.base;
    p.equip[ES_WEAPON] = uint16_t(weaponId(c.weapon, 0));
    if (debugBow && canEquip(cls, doubleShotBowId(), ES_WEAPON)) p.equip[ES_WEAPON] = uint16_t(doubleShotBowId());
    p.equip[ES_ABILITY] = uint16_t(abilityId(c.ability, 0));
    p.equip[ES_ARMOR] = uint16_t(armorId(c.armor, 0));
    p.hp = p.maxHp();
    p.mp = float(p.maxMp());
    p.hpPots = 2;
    p.mpPots = 1;
    p.aim = -PI / 2;
    placeLocalAtSpawn();
}

void Sim::sfx(Sfx s, float vol, float pitch) {
    if (audio) audio->play(s, vol, pitch);
}

void Sim::text(V2 at, const std::string& s, V4 col) {
    if (texts.size() < 140) texts.push_back({at, 0, s, col});
}

void Sim::effect(V2 at, float r, V4 col, float dur) { effects.push_back({at, 0, dur, r, col}); }

void Sim::say(const std::string& s) {
    announce = s;
    announceT = 3.5f;
}

Enemy* Sim::findEnemy(uint16_t id) {
    for (auto& e : enemies)
        if (e.id == id) return &e;
    return nullptr;
}

int Sim::bossIndex() const {
    int best = -1;
    for (size_t i = 0; i < enemies.size(); ++i)
        if (enemyDefs()[enemies[i].type].boss) {
            if (best < 0 || enemyDefs()[enemies[i].type].hp > enemyDefs()[enemies[best].type].hp) best = int(i);
        }
    return best;
}

bool Sim::questTarget(V2& out, std::string& name) const {
    const Player& p = players[local];
    float best = 1e9f;
    int bestTier = -1;
    for (const auto& e : enemies) {
        const EnemyDef& d = enemyDefs()[e.type];
        int tier = d.boss ? 100 : d.lootTier;
        float dd = dist(e.pos, p.pos);
        if (tier > bestTier || (tier == bestTier && dd < best)) {
            bestTier = tier;
            best = dd;
            out = e.pos;
            name = d.name;
        }
    }
    if (bestTier < 0 && world.kind == MAP_REALM) {
        out = world.boss;
        name = "ЦИТАДЕЛЬ";
        return true;
    }
    return bestTier >= 0;
}

bool Sim::moveCircle(V2& pos, V2 delta, float r) {
    bool ok = true;
    V2 nx{pos.x + delta.x, pos.y};
    if (world.walkable(nx, r)) pos = nx;
    else ok = false;
    V2 ny{pos.x, pos.y + delta.y};
    if (world.walkable(ny, r)) pos = ny;
    else ok = false;
    return ok;
}

// ------------------------------------------------------------------ main update

void Sim::update(float dt, const SimInput& in) {
    netReceive();
    if (!worldReady) {
        netSend();
        return;
    }
    announceT = std::max(0.0f, announceT - dt);
    devClock += dt;
    int slot = int(devClock / 0.25f) % 20;
    while (dpsSlot != slot) {
        dpsSlot = (dpsSlot + 1) % 20;
        dpsBucket[dpsSlot] = 0;
    }
    updateLocal(dt, in);
    if (role == Role::Host) {
        updateEnemiesHost(dt);
        spawnHost(dt);
        for (size_t i = 0; i < bags.size();) {
            bags[i].life -= dt;
            if (bags[i].life <= 0) {
                Writer w;
                w.u8(E_BAGGONE); w.u16(bags[i].id);
                send(w);
                bags[i] = bags.back();
                bags.pop_back();
            } else {
                ++i;
            }
        }
        for (size_t i = 0; i < portals.size();) {
            if (portals[i].life >= 0) portals[i].life -= dt;
            if (portals[i].life < 0 && portals[i].life > -0.5f && portals[i].life != -1) {
                Writer w;
                w.u8(E_PORTALGONE); w.u16(portals[i].id);
                send(w);
                portals[i] = portals.back();
                portals.pop_back();
            } else {
                ++i;
            }
        }
    } else {
        for (size_t i = 0; i < bags.size();) {
            if (bags[i].life <= 0 || bagEmpty(bags[i])) { bags[i] = bags.back(); bags.pop_back(); }
            else ++i;
        }
        for (size_t i = 0; i < enemies.size();) {
            Enemy& e = enemies[i];
            e.seen += dt;
            float d = dist(e.pos, e.target);
            if (d > 5) e.pos = e.target;
            else e.pos = e.pos + (e.target - e.pos) * 0.25f;
            e.t += dt;
            e.flash = std::max(0.0f, e.flash - dt);
            if (e.seen > 1.2f) {
                enemies[i] = enemies.back();
                enemies.pop_back();
            } else {
                ++i;
            }
        }
    }
    Player& o = partner();
    if (o.active) {
        if (dist(o.pos, o.target) > 4) o.pos = o.target;
        else o.pos = o.pos + (o.target - o.pos) * 0.3f;
        o.animT += dt;
        o.atkT = std::max(0.0f, o.atkT - dt);
    }
    updateZones(dt);
    updateBullets(dt);
    for (size_t i = 0; i < texts.size();) {
        texts[i].t += dt;
        if (texts[i].t > 0.9f) { texts[i] = texts.back(); texts.pop_back(); }
        else ++i;
    }
    for (size_t i = 0; i < effects.size();) {
        effects[i].t += dt;
        if (effects[i].t > effects[i].dur) { effects[i] = effects.back(); effects.pop_back(); }
        else ++i;
    }
    netSend();
}

void Sim::updateLocal(float dt, const SimInput& in) {
    Player& p = me();
    if (!p.active || !p.alive) return;
    p.invulnT = std::max(0.0f, p.invulnT - dt);
    p.invisT = std::max(0.0f, p.invisT - dt);
    p.songT = std::max(0.0f, p.songT - dt);
    p.guardT = std::max(0.0f, p.guardT - dt);
    const ClassDef& c = classDef(p.cls);
    Stats st = p.total();
    float speed = (4.0f + 5.6f * std::min(st.spd, 75) / 75.0f + std::max(0, st.spd - 75) * 0.02f) * dev.speedMul;
    if (dev.infMp) p.mp = float(p.maxMp());
    V2 mv = in.move;
    float ml = std::hypot(mv.x, mv.y);
    if (ml > 1) mv = mv * (1.0f / ml);
    p.moving = ml > 0.1f;
    if (p.moving) moveCircle(p.pos, mv * (speed * dt), kPlayerR);
    p.target = p.pos;
    p.animT += dt;
    p.atkT = std::max(0.0f, p.atkT - dt);
    p.hurt = std::max(0.0f, p.hurt - dt);

    if (world.kind == MAP_HUB) {
        p.hp = p.maxHp();
        p.mp = float(p.maxMp());
    }

    p.fireCd -= dt;
    bool firing = in.fire && world.kind != MAP_HUB;
    // While the trigger is released the cooldown only runs down to zero, so no burst builds up.
    if (!firing) p.fireCd = std::max(0.0f, p.fireCd);
    if (firing) {
        p.aim = in.aim;
        if (p.fireCd <= 0) {
            const WeaponDef& wd = weaponDef(c.weapon);
            const ItemDef& wi = itemDef(p.equip[ES_WEAPON]);
            // Base attacks per second from DEX, times the weapon's multiplier. For multi-shot weapons this is the
            // volley rate: every shot of a volley leaves at once.
            float rate = (1.5f + 6.5f * std::min(st.dex, 75) / 75.0f + std::max(0, st.dex - 75) * 0.03f) *
                         (wi.rateMul > 0 ? wi.rateMul : wd.rateMul);
            if (p.songT > 0) rate *= 1.0f + p.songPct / 100.0f;
            // Keep the part of the frame that overshot the cooldown: otherwise the interval is rounded up to whole
            // frames and the real rate drops (e.g. 7.29 volleys/s would become 6.67 at 60 FPS).
            p.fireCd = std::max(0.0f, p.fireCd + 1.0f / rate);
            fireWeapon(p, p.aim, false);
            p.atkT = 0.18f;
            Writer w;
            w.u8(E_SHOT); w.f32(p.pos.x); w.f32(p.pos.y); w.f32(p.aim); w.u8(uint8_t(p.cls));
            w.u16(p.equip[ES_WEAPON]); w.u8(0);
            send(w);
        }
    } else if (p.moving) {
        p.aim = std::atan2(mv.y, mv.x);
    }

    p.abilityCd -= dt;
    const ItemDef& ab = itemDef(p.equip[ES_ABILITY]);
    if (in.ability && world.kind != MAP_HUB && p.abilityCd <= 0 && p.equip[ES_ABILITY] && p.mp >= ab.mpCost) {
        p.mp -= ab.mpCost;
        p.abilityCd = 0.5f;
        useAbility(p, in);
    }

    if (in.hpPot && p.hpPots > 0 && p.hp < p.maxHp()) {
        p.hpPots--;
        healLocal(100);
    }
    if (in.mpPot && p.mpPots > 0 && p.mp < p.maxMp()) {
        p.mpPots--;
        p.mp = std::min(float(p.maxMp()), p.mp + 100);
        text(p.pos, "+100", V4{0.4f, 0.6f, 1, 1});
        sfx(Sfx::Loot, 0.6f, 1.4f);
    }

    p.regenHp += (1.0f + 0.12f * st.vit) * dt;
    if (p.regenHp >= 1) {
        int a = int(p.regenHp);
        p.hp = std::min(p.maxHp(), p.hp + a);
        p.regenHp -= a;
    }
    p.mp = std::min(float(p.maxMp()), p.mp + (0.5f + 0.06f * st.wis) * dt);
}

void Sim::useAbility(Player& p, const SimInput& in) {
    const ItemDef& ab = itemDef(p.equip[ES_ABILITY]);
    Stats st = p.total();
    int power = int(ab.power * (0.5f + st.wis / 60.0f));
    V2 t = in.abilityTarget;
    float d = dist(p.pos, t);
    if (d > 7.5f) t = p.pos + (t - p.pos) * (7.5f / d);
    auto fx = [&](V2 at, int kind, float r) {
        effect(at, r, kFxColors[kind]);
        Writer w;
        w.u8(E_FX); w.f32(at.x); w.f32(at.y); w.u8(uint8_t(kind)); w.f32(r);
        send(w);
    };
    auto zone = [&](int kind, V2 at, float r, float delay, float dur, int pw, int follow) {
        Area z;
        z.kind = kind; z.pos = at; z.r = r; z.delay = delay; z.dur = dur; z.power = pw; z.owner = true; z.follow = follow;
        zones.push_back(z);
        Writer w;
        w.u8(E_ZONE); w.u8(uint8_t(kind)); w.f32(at.x); w.f32(at.y); w.f32(r); w.f32(delay); w.f32(dur);
        w.u8(follow >= 0 ? 1 : 0);
        send(w);
    };
    auto buffPartner = [&](int kind, float dur, int value, float radius) {
        Player& o = partner();
        if (o.active && o.alive && dist(o.pos, p.pos) < radius) {
            Writer w;
            w.u8(E_BUFF); w.u8(uint8_t(kind)); w.f32(dur); w.u16(uint16_t(value));
            send(w);
        }
    };
    switch (itemDef(p.equip[ES_ABILITY]).sub) {
        case AB_FIREBURST:
            for (auto& e : enemies)
                if (dist(e.pos, t) < 2.8f + enemyDefs()[e.type].size * 0.3f) hitEnemy(e, power, true, V4{1, 0.6f, 0.2f, 1});
            fx(t, 0, 2.8f);
            sfx(Sfx::Zap, 0.9f, 0.6f);
            break;
        case AB_ROOTS:
            for (auto& e : enemies)
                if (dist(e.pos, t) < 2.6f) hitEnemy(e, power, true, V4{0.5f, 1, 0.4f, 1});
            stunArea(t, 2.6f, 1.5f + ab.tier * 0.15f);
            fx(t, 3, 2.6f);
            sfx(Sfx::Thud, 0.8f, 1.4f);
            break;
        case AB_VOLLEY:
            spawnArrows(p.pos, in.aim, 5, 10, power, false);
            {
                Writer w;
                w.u8(E_SHOT); w.f32(p.pos.x); w.f32(p.pos.y); w.f32(in.aim); w.u8(uint8_t(p.cls)); w.u16(0); w.u8(1);
                send(w);
            }
            sfx(Sfx::Shoot, 0.9f, 0.7f);
            break;
        case AB_TRAP:
            zone(ZK_TRAP, t, 2.5f, 0.7f, 0.7f, power, -1);
            sfx(Sfx::Block, 0.7f, 0.8f);
            break;
        case AB_SHIELDBASH:
            for (auto& e : enemies)
                if (dist(e.pos, p.pos) < 3.2f) hitEnemy(e, power, true, V4{1, 1, 1, 1});
            stunArea(p.pos, 3.2f, 2.0f);
            fx(p.pos, 1, 3.2f);
            sfx(Sfx::HitHeavy, 0.8f, 1.3f);
            break;
        case AB_CONSECRATE:
            for (auto& e : enemies)
                if (dist(e.pos, p.pos) < 4.0f) hitEnemy(e, power, true, V4{1, 0.95f, 0.5f, 1});
            healLocal(power * 6 / 10);
            if (partner().active && dist(partner().pos, p.pos) < 4.0f) {
                Writer w;
                w.u8(E_HEAL); w.u16(uint16_t(power * 6 / 10));
                send(w);
            }
            fx(p.pos, 2, 4.0f);
            sfx(Sfx::Zap, 0.8f, 1.2f);
            break;
        case AB_HEAL:
            healLocal(power);
            if (partner().active && partner().alive && dist(partner().pos, p.pos) < 6) {
                Writer w;
                w.u8(E_HEAL); w.u16(uint16_t(power));
                send(w);
                text(partner().pos, "+" + std::to_string(power), V4{0.4f, 1, 0.4f, 1});
            }
            fx(p.pos, 2, 6.0f);
            sfx(Sfx::LevelUp, 0.5f, 1.5f);
            break;
        case AB_AEGIS: {
            float dur = ab.power / 1000.0f;
            p.invulnT = dur;
            buffPartner(BF_AEGIS, dur, 0, 5);
            fx(p.pos, 5, 5.0f);
            text(p.pos, "ЗАСЛОН", V4{0.6f, 0.9f, 1, 1});
            sfx(Sfx::Bell, 0.6f, 1.4f);
            break;
        }
        case AB_VANISH:
            p.invisT = ab.power / 1000.0f;
            fx(p.pos, 4, 1.5f);
            text(p.pos, "НЕВИДИМОСТЬ", V4{0.7f, 0.7f, 0.8f, 1});
            sfx(Sfx::Whoosh, 0.8f, 0.6f);
            break;
        case AB_POISON:
            zone(ZK_POISON, t, 2.4f, 0, 3.0f, power, -1);
            sfx(Sfx::Whoosh, 0.6f, 1.5f);
            break;
        case AB_DASH: {
            V2 dir{std::cos(in.aim), std::sin(in.aim)};
            V2 start = p.pos;
            for (int s = 0; s < 18; ++s) moveCircle(p.pos, dir * 0.25f, kPlayerR);
            p.invulnT = std::max(p.invulnT, 0.35f);
            for (auto& e : enemies) {
                V2 ab2 = p.pos - start;
                float len2 = ab2.x * ab2.x + ab2.y * ab2.y;
                float k = len2 > 0 ? clampf(((e.pos.x - start.x) * ab2.x + (e.pos.y - start.y) * ab2.y) / len2, 0, 1) : 0;
                V2 q = start + ab2 * k;
                if (dist(q, e.pos) < 1.2f) hitEnemy(e, power, true, V4{1, 1, 1, 1});
            }
            fx(p.pos, 1, 1.4f);
            sfx(Sfx::Whoosh, 0.9f, 0.8f);
            break;
        }
        case AB_BANNER:
            zone(ZK_BANNER, p.pos, 4.0f, 0, 6.0f, ab.power, -1);
            sfx(Sfx::Bell, 0.5f, 0.9f);
            break;
        case AB_BOMB:
            zone(ZK_BOMB, t, 3.0f, 1.0f, 1.0f, power, -1);
            sfx(Sfx::Block, 0.7f, 0.6f);
            break;
        case AB_TURRET:
            zone(ZK_TURRET, t, 0.5f, 0, 8.0f, power, -1);
            sfx(Sfx::Block, 0.8f, 1.2f);
            break;
        case AB_WINDSONG:
            p.songT = 5.0f;
            p.songPct = ab.power;
            buffPartner(BF_SONG, 5.0f, ab.power, 6);
            fx(p.pos, 5, 6.0f);
            text(p.pos, "ПЕСНЬ ВЕТРА", V4{0.6f, 1, 0.9f, 1});
            sfx(Sfx::LevelUp, 0.5f, 1.2f);
            break;
        case AB_SPIRITS:
            zone(ZK_SPIRITS, p.pos, 1.6f, 0, 6.0f, power, local);
            sfx(Sfx::Zap, 0.6f, 0.8f);
            break;
        default: break;
    }
}

void Sim::updateZones(float dt) {
    for (size_t i = 0; i < zones.size();) {
        Area& z = zones[i];
        if (z.follow >= 0) {
            const Player& fp = players[z.follow];
            z.pos = fp.pos;
        }
        z.t += dt;
        bool done = false;
        switch (z.kind) {
            case ZK_TRAP:
            case ZK_BOMB:
                if (z.t >= z.delay) {
                    if (z.owner) {
                        for (auto& e : enemies)
                            if (dist(e.pos, z.pos) < z.r) hitEnemy(e, z.power, true, V4{1, 0.7f, 0.3f, 1});
                        if (z.kind == ZK_TRAP) stunArea(z.pos, z.r, 1.0f);
                    }
                    effect(z.pos, z.r, kFxColors[0], 0.4f);
                    sfx(Sfx::HitHeavy, 0.7f, 0.7f);
                    done = true;
                }
                break;
            case ZK_POISON:
                z.tick -= dt;
                if (z.owner && z.tick <= 0) {
                    z.tick = 0.5f;
                    for (auto& e : enemies)
                        if (dist(e.pos, z.pos) < z.r) hitEnemy(e, z.power / 6, true, V4{0.5f, 1, 0.3f, 1});
                }
                done = z.t >= z.dur;
                break;
            case ZK_BANNER: {
                Player& p = me();
                if (p.alive && dist(p.pos, z.pos) < z.r) {
                    p.guardT = 0.3f;
                    p.guardDef = 10;
                    p.regenHp += z.power * dt;
                }
                done = z.t >= z.dur;
                break;
            }
            case ZK_SPIRITS:
                if (z.owner) {
                    z.tick -= dt;
                    if (z.tick <= 0) {
                        z.tick = 0.4f;
                        for (int k = 0; k < 3; ++k) {
                            float a = z.t * 3.0f + k * 2 * PI / 3;
                            V2 orb = z.pos + V2{std::cos(a), std::sin(a)} * z.r;
                            for (auto& e : enemies)
                                if (dist(e.pos, orb) < 0.6f + enemyDefs()[e.type].size * 0.3f)
                                    hitEnemy(e, z.power, true, V4{0.6f, 0.9f, 1, 1});
                        }
                    }
                }
                done = z.t >= z.dur;
                break;
            case ZK_TURRET:
                z.cd -= dt;
                if (z.cd <= 0) {
                    const Enemy* best = nullptr;
                    float bd = 8;
                    for (const auto& e : enemies) {
                        float d = dist(e.pos, z.pos);
                        if (d < bd) { bd = d; best = &e; }
                    }
                    if (best) {
                        z.cd = 0.25f;
                        float a = angleTo(z.pos, best->pos);
                        Bullet b;
                        b.pos = z.pos;
                        b.vel = V2{std::cos(a), std::sin(a)} * 16.0f;
                        b.life = b.maxLife = 0.55f;
                        b.spr = SP_P_XBOLT;
                        b.size = 0.55f;
                        b.cosmetic = !z.owner;
                        b.dmg = z.power;
                        bullets.push_back(b);
                    }
                }
                done = z.t >= z.dur;
                break;
        }
        if (done) {
            zones[i] = zones.back();
            zones.pop_back();
        } else {
            ++i;
        }
    }
}

void Sim::healLocal(int amount) {
    Player& p = me();
    if (!p.alive) return;
    p.hp = std::min(p.maxHp(), p.hp + amount);
    text(p.pos, "+" + std::to_string(amount), V4{0.4f, 1, 0.4f, 1});
    sfx(Sfx::Loot, 0.6f, 1.2f);
}

void Sim::fireWeapon(const Player& p, float aim, bool cosmetic) {
    const ClassDef& c = classDef(p.cls);
    const WeaponDef& wd = weaponDef(c.weapon);
    const ItemDef& w = itemDef(p.equip[ES_WEAPON]);
    Stats st = p.total();
    int shots = w.shots > 0 ? w.shots : wd.shots;
    float spread = w.shots > 0 ? w.spread : wd.spread;
    float gap = w.shots > 0 ? (w.spread == 0 ? 0.25f : 0.0f) : wd.gap;
    SpriteId proj = w.proj != SP_COUNT ? w.proj : wd.proj;
    V2 dir{std::cos(aim), std::sin(aim)}, side{-dir.y, dir.x};
    if (w.special == WS_CONVERGE) {
        // Two arrows leave 20 degrees apart and curve back along circular arcs, crossing 5 tiles ahead.
        // Forward distance after t seconds is R * (sin(th) - sin(th - om * t)), which gives the
        // times for the 4.3-5.7 tile bonus window and the 7 tile range.
        const float th = 20 * DEG, cross = 5.0f, speed = 15.0f, range = 7.0f;
        const float R = cross / (2 * std::sin(th)), om = speed / R;
        auto timeAt = [&](float fwd) { return (th - std::asin(std::sin(th) - fwd / R)) / om; };
        for (int s = 0; s < 2; ++s) {
            float sg = s == 0 ? -1.0f : 1.0f;
            Bullet b;
            b.pos = p.pos + dir * 0.3f;
            b.vel = V2{std::cos(aim + sg * th), std::sin(aim + sg * th)} * speed;
            b.angVel = -sg * om;
            b.life = b.maxLife = timeAt(range);
            b.sweetT0 = timeAt(4.3f);
            b.sweetT1 = timeAt(5.7f);
            b.sweetMul = 1.3f;
            b.spr = uint8_t(proj);
            b.size = 0.8f;
            b.pierce = true;
            b.cosmetic = cosmetic;
            int base = w.dmgMin + int(rng_.f01() * (w.dmgMax - w.dmgMin + 1));
            b.dmg = int(base * (0.5f + st.att / 50.0f)) * (debugStrong ? 40 : 1);
            bullets.push_back(b);
        }
        if (!cosmetic) sfx(Sfx::Whoosh, 0.35f, 0.9f + rng_.f01() * 0.2f);
        return;
    }
    for (int s = 0; s < shots; ++s) {
        float k = s - (shots - 1) * 0.5f;
        float a = aim + k * spread * DEG;
        V2 d2{std::cos(a), std::sin(a)};
        Bullet b;
        b.pos = p.pos + dir * 0.3f + side * (k * gap);
        b.vel = d2 * (w.projSpeed > 0 ? w.projSpeed : wd.speed);
        b.life = b.maxLife = w.projLife > 0 ? w.projLife : wd.life;
        b.spr = uint8_t(proj);
        b.size = wd.size;
        b.pierce = wd.pierce;
        b.cosmetic = cosmetic;
        int base = w.dmgMax > 0 ? w.dmgMin + int(rng_.f01() * (w.dmgMax - w.dmgMin + 1)) : 10;
        b.dmg = int(base * (0.5f + st.att / 50.0f)) * (debugStrong ? 40 : 1);
        bullets.push_back(b);
    }
    if (!cosmetic) sfx(c.weapon == WT_BOW || c.weapon == WT_XBOW ? Sfx::Whoosh : Sfx::Shoot, 0.35f, 0.9f + rng_.f01() * 0.2f);
}

void Sim::spawnArrows(V2 at, float aim, int n, float spreadDeg, int dmg, bool cosmetic) {
    for (int k = 0; k < n; ++k) {
        float a = aim + (k - (n - 1) * 0.5f) * spreadDeg * DEG;
        Bullet b;
        b.pos = at;
        b.vel = V2{std::cos(a), std::sin(a)} * 16.0f;
        b.life = b.maxLife = 0.7f;
        b.spr = SP_P_ARROW;
        b.size = 0.7f;
        b.pierce = true;
        b.cosmetic = cosmetic;
        b.dmg = dmg;
        bullets.push_back(b);
    }
}

void Sim::hitEnemy(Enemy& e, int dmg, bool showText, V4 col) {
    if (dev.dmgMul != 1) dmg = int(dmg * dev.dmgMul);
    {
        int actual = std::max(dmg * 15 / 100, dmg - enemyDefs()[e.type].def);
        dpsBucket[dpsSlot] += float(actual);
        devDamageTotal += actual;
    }
    if (role == Role::Host) {
        damageEnemy(e, dmg, showText);
    } else {
        Writer w;
        w.u8(E_HIT); w.u16(e.id); w.u16(uint16_t(std::min(dmg, 65535)));
        link_.push(w);
        int actual = std::max(dmg * 15 / 100, dmg - enemyDefs()[e.type].def);
        if (showText) text(e.pos, std::to_string(actual), col);
        e.flash = 0.12f;
        sfx(Sfx::HitLight, 0.25f, 1.6f);
    }
}

void Sim::stunArea(V2 at, float r, float t) {
    if (role == Role::Host) {
        for (auto& e : enemies)
            if (!enemyDefs()[e.type].boss && dist(e.pos, at) < r) e.stun = std::max(e.stun, t);
    } else {
        Writer w;
        w.u8(E_STUN); w.f32(at.x); w.f32(at.y); w.f32(r); w.f32(t);
        link_.push(w);
    }
}

// ------------------------------------------------------------------ host: enemies

void Sim::spawnEnemy(int type, V2 at) {
    Enemy e;
    e.id = nextEnemyId_++;
    if (!nextEnemyId_) nextEnemyId_ = 1;
    e.type = uint8_t(type);
    e.pos = e.target = e.home = at;
    e.hp = enemyDefs()[type].hp;
    e.summonT = 3;
    for (int k = 0; k < 6; ++k) e.cd[k] = rng_.range(0.5f, 2.0f);
    enemies.push_back(e);
}

void Sim::firePattern(int type, int pat, V2 at, float ang, bool sendEvent) {
    const Pattern& pt = enemyDefs()[type].patterns[pat];
    for (int k = 0; k < pt.count; ++k) {
        float a = ang + (k - (pt.count - 1) * 0.5f) * pt.spread * DEG;
        Bullet b;
        b.pos = at;
        b.vel = V2{std::cos(a), std::sin(a)} * pt.speed;
        b.life = b.maxLife = pt.life;
        b.angVel = pt.angVel * DEG;
        b.dmg = pt.dmg;
        b.spr = uint8_t(pt.spr);
        b.size = pt.spr == SP_P_ARROW ? 0.7f : 0.55f;
        b.enemy = true;
        b.srcType = type;
        bullets.push_back(b);
    }
    if (sendEvent) {
        Writer w;
        w.u8(E_FIRE); w.u8(uint8_t(type)); w.u8(uint8_t(pat)); w.f32(at.x); w.f32(at.y); w.f32(ang);
        send(w);
    }
}

void Sim::updateEnemiesHost(float dt) {
    const auto& defs = enemyDefs();
    for (size_t i = enemies.size(); i-- > 0;)
        if (enemies[i].hp <= 0) killEnemy(i);
    for (size_t i = 0; i < enemies.size(); ++i) {
        Enemy& e = enemies[i];
        const EnemyDef& d = defs[e.type];
        e.t += dt;
        e.flash = std::max(0.0f, e.flash - dt);
        int tgt = -1;
        float best = d.boss ? 18.0f : 16.0f;
        for (int k = 0; k < 2; ++k) {
            const Player& p = players[k];
            if (!p.active || !p.alive) continue;
            bool invisible = k == local ? p.invisT > 0 : p.invis;
            if (invisible) continue;
            float dd = dist(p.pos, e.pos);
            if (dd < best) { best = dd; tgt = k; }
        }
        if (dev.freeze || e.dummy) {
            e.target = e.pos;
            e.hpFrac = clampf(float(e.hp) / (e.dummy ? kDummyHp : d.hp), 0, 1);
            continue;
        }
        if (e.stun > 0) {
            e.stun -= dt;
            e.target = e.pos;
            continue;
        }
        V2 tp = tgt >= 0 ? players[tgt].pos : e.pos;
        V2 move{0, 0};
        float sp = d.speed;
        auto wander = [&](float scale) {
            e.wanderT -= dt;
            if (e.wanderT <= 0) {
                e.wanderT = rng_.range(0.8f, 2.2f);
                float a = rng_.range(0, 2 * PI);
                e.wanderDir = rng_.chance(0.3f) ? V2{0, 0} : V2{std::cos(a), std::sin(a)} * scale;
            }
            return e.wanderDir;
        };
        switch (d.beh) {
            case Behavior::Wander:
                move = wander(1.0f);
                if (tgt >= 0 && best < 6) move = (tp - e.pos) * (1.0f / std::max(best, 0.01f));
                sp *= 0.8f;
                break;
            case Behavior::Chase:
                if (tgt >= 0 && best > 0.8f) move = (tp - e.pos) * (1.0f / best);
                else if (tgt < 0) move = wander(0.5f);
                break;
            case Behavior::Keep:
                if (tgt >= 0) {
                    V2 dir = (tp - e.pos) * (1.0f / std::max(best, 0.01f));
                    if (best < d.keepDist - 1) move = dir * -1.0f;
                    else if (best > d.keepDist + 1) move = dir;
                    else move = V2{-dir.y, dir.x} * (std::sin(e.t * 0.7f + e.id) > 0 ? 0.6f : -0.6f);
                } else {
                    move = wander(0.5f);
                }
                break;
            case Behavior::Orbit:
                if (tgt >= 0) {
                    float a = angleTo(tp, e.pos) + dt * 1.4f;
                    V2 want = tp + V2{std::cos(a), std::sin(a)} * d.keepDist;
                    V2 dv = want - e.pos;
                    float l = std::hypot(dv.x, dv.y);
                    if (l > 0.05f) move = dv * (1.0f / l);
                } else {
                    move = wander(0.7f);
                }
                break;
            case Behavior::Boss: {
                float a = e.t * 0.35f;
                V2 want = e.home + V2{std::cos(a), std::sin(a)} * 2.5f;
                V2 dv = want - e.pos;
                float l = std::hypot(dv.x, dv.y);
                if (l > 0.05f) move = dv * (1.0f / l);
                break;
            }
            case Behavior::Still: break;
        }
        if (move.x != 0 || move.y != 0) {
            moveCircle(e.pos, move * (sp * dt), std::min(0.45f, d.size * 0.35f));
            if (std::fabs(move.x) > 0.1f) e.faceLeft = move.x < 0;
        }
        e.target = e.pos;
        e.hpFrac = float(e.hp) / d.hp;

        int phase = e.hpFrac > 0.66f ? 0 : e.hpFrac > 0.33f ? 1 : 2;
        if (d.boss && phase >= 1 && (e.type == EN_BOSS || e.type == EN_BROODMOTHER || e.type == EN_RATKING)) {
            e.summonT -= dt;
            if (e.summonT <= 0 && enemies.size() < 160) {
                e.summonT = 8.0f;
                V2 bossPos = e.pos;
                int minion = e.type == EN_BOSS ? EN_IMP : e.type == EN_BROODMOTHER ? EN_SPIDERLING : EN_RAT;
                for (int k = 0; k < 2; ++k)
                    spawnEnemy(minion, bossPos + V2{rng_.range(-2.0f, 2.0f), rng_.range(-2.0f, 2.0f)});
            }
        }
        if (tgt < 0) continue;
        Enemy& ee = enemies[i];
        for (size_t k = 0; k < d.patterns.size() && k < 6; ++k) {
            const Pattern& pt = d.patterns[k];
            if (pt.phase >= 0 && pt.phase != phase) continue;
            ee.cd[k] -= dt;
            if (ee.cd[k] > 0 || best > pt.range) continue;
            float ang = 0;
            if (pt.aim == AIM_TARGET) ang = angleTo(ee.pos, tp);
            else if (pt.aim == AIM_SPIN) { ee.rot += pt.rotStep * DEG; ang = ee.rot; }
            else ang = rng_.range(0, 2 * PI);
            ee.cd[k] = pt.cooldown * (d.boss ? 1.0f : rng_.range(0.85f, 1.15f));
            firePattern(ee.type, int(k), ee.pos, ang, true);
            if (std::cos(ang) < -0.2f) ee.faceLeft = true;
            else if (std::cos(ang) > 0.2f) ee.faceLeft = false;
        }
    }
}

void Sim::spawnHost(float dt) {
    if (world.kind != MAP_REALM) return;
    spawnAcc_ += dt;
    kingTimer_ -= dt;
    thornTimer_ -= dt;
    colossusTimer_ -= dt;
    if (spawnAcc_ < 1.0f) return;
    spawnAcc_ = 0;
    bool hasKing = false, hasThorn = false, hasColossus = false;
    for (const auto& e : enemies) {
        hasKing |= e.type == EN_BOSS;
        hasThorn |= e.type == EN_THORNLORD;
        hasColossus |= e.type == EN_COLOSSUS;
    }
    if (!hasKing && kingTimer_ <= 0) {
        spawnEnemy(EN_BOSS, world.boss);
        kingTimer_ = 1e9f;
    }
    auto eventBoss = [&](int type, int zone, float& timer, bool alive, const char* msg) {
        if (alive || timer > 0) return;
        V2 at = world.randomSpot(rng_, world.boss, 25, 60, zone);
        if (at.x < 0) return;
        spawnEnemy(type, at);
        timer = 1e9f;
        say(msg);
        Writer w;
        w.u8(E_SAY); w.u8(uint8_t(type));
        send(w);
    };
    eventBoss(EN_THORNLORD, Z_FOREST, thornTimer_, hasThorn, "ВЛАДЫКА ТЕРНОВ ПРОБУДИЛСЯ В ЛЕСУ!");
    eventBoss(EN_COLOSSUS, Z_HIGHLAND, colossusTimer_, hasColossus, "КАМЕННЫЙ ИСПОЛИН ВСТАЛ НА ПЛОСКОГОРЬЕ!");
    for (size_t i = 0; i < enemies.size();) {
        Enemy& e = enemies[i];
        bool near = false;
        for (const auto& p : players)
            if (p.active && p.alive && dist(p.pos, e.pos) < 36) near = true;
        if (!near && !enemyDefs()[e.type].boss && !e.dummy) {
            Writer w;
            w.u8(E_GONE); w.u16(e.id);
            send(w);
            enemies[i] = enemies.back();
            enemies.pop_back();
        } else {
            ++i;
        }
    }
    for (const auto& p : players) {
        if (!p.active || !p.alive) continue;
        int count = 0;
        for (const auto& e : enemies)
            if (dist(e.pos, p.pos) < 24) ++count;
        if (count >= 14 || enemies.size() > 160) continue;
        V2 spot = world.randomSpot(rng_, p.pos, 12, 22, -1);
        if (spot.x < 0) continue;
        int z = std::min(world.zoneAt(spot.x, spot.y), world.zoneAt(p.pos.x, p.pos.y));
        if (z == Z_ASH && dist(spot, world.boss) < 11) continue;
        auto list = zoneMonsters(z);
        if (list.empty()) continue;
        int type = list[rng_.irange(0, int(list.size()) - 1)];
        int group = z <= 1 ? rng_.irange(2, 4) : z == 2 ? rng_.irange(1, 3) : rng_.irange(1, 2);
        for (int g = 0; g < group; ++g) {
            V2 at = spot + V2{rng_.range(-1.5f, 1.5f), rng_.range(-1.5f, 1.5f)};
            if (!world.walkable(at, 0.4f)) at = spot;
            spawnEnemy(type, at);
        }
    }
}

void Sim::damageEnemy(Enemy& e, int dmg, bool showText) {
    const EnemyDef& d = enemyDefs()[e.type];
    int actual = std::max(dmg * 15 / 100, dmg - d.def);
    e.hp -= actual;
    e.flash = 0.12f;
    if (showText) text(e.pos, std::to_string(actual), V4{1, 0.3f, 0.3f, 1});
    sfx(Sfx::HitLight, 0.25f, 1.6f);
}

void Sim::killEnemy(size_t i) {
    Enemy e = enemies[i];
    const EnemyDef& d = enemyDefs()[e.type];
    enemies[i] = enemies.back();
    enemies.pop_back();
    effect(e.pos, d.size * 0.9f, V4{1, 1, 1, 1}, 0.3f);
    sfx(d.boss ? Sfx::KO : Sfx::Thud, d.boss ? 1.0f : 0.5f, 1.3f);
    Player& p = me();
    if (p.alive && dist(p.pos, e.pos) < 20) {
        gainXp(d.xp);
        p.kills++;
        if (d.boss) p.bossKills++;
        if (d.boss && world.kind == MAP_DUNGEON) p.dungeons++;
    }
    Writer w;
    w.u8(E_KILL); w.u16(e.id); w.f32(e.pos.x); w.f32(e.pos.y); w.u16(uint16_t(d.xp)); w.u8(e.type);
    send(w);
    dropLoot(e);
    if (d.portal >= 0 && world.kind == MAP_REALM && rng_.chance(d.portalChance)) {
        spawnPortal(e.pos + V2{0.8f, 0.8f}, MAP_DUNGEON, d.portal, 40);
        say("ОТКРЫЛСЯ ПОРТАЛ: " + dungeons()[d.portal].name);
    }
    if (d.boss && world.kind == MAP_DUNGEON) {
        spawnPortal(e.pos, MAP_HUB, 0, 120);
        say("ПОДЗЕМЕЛЬЕ ПРОЙДЕНО!");
    }
    if (e.type == EN_BOSS) kingTimer_ = 120.0f;
    if (e.type == EN_THORNLORD) thornTimer_ = 150.0f;
    if (e.type == EN_COLOSSUS) colossusTimer_ = 180.0f;
}

int Sim::localTierBias() const { return 0; }

int Sim::rollQuality(int item) {
    // Each step up is tried only after the previous one succeeded: 50%, 37.5%, 25%, 12.5%.
    static const float kStep[kMaxQuality] = {0.5f, 0.375f, 0.25f, 0.125f};
    if (slotForItem(item) < 0) return item;
    int q = std::min(itemDef(item).minQuality, kMaxQuality);
    while (q < kMaxQuality && rng_.chance(kStep[q])) ++q;
    return withQuality(item, q);
}

std::vector<uint16_t> Sim::rollLoot(const Enemy& e, int favourCls) {
    std::vector<uint16_t> items;
    for (const LootGroup& g : lootTable(e.type, favourCls)) {
        if (g.items.empty() || !rng_.chance(g.chance)) continue;
        float total = 0;
        for (const auto& it : g.items) total += it.weight;
        float r = rng_.f01() * total;
        int pick = g.items.back().item;
        for (const auto& it : g.items) {
            if (r < it.weight) { pick = it.item; break; }
            r -= it.weight;
        }
        items.push_back(uint16_t(rollQuality(pick)));
    }
    return items;
}

void Sim::dropLoot(const Enemy& e) {
    const EnemyDef& d = enemyDefs()[e.type];
    auto place = [&](const std::vector<uint16_t>& items, V2 base, int owner) {
        for (size_t at = 0; at < items.size(); at += kInvSize) {
            std::vector<uint16_t> chunk(items.begin() + at, items.begin() + std::min(items.size(), at + kInvSize));
            spawnBag(base + V2{float(at / kInvSize) * 0.8f, 0}, chunk, owner);
        }
    };
    if (d.boss) {
        // Personal loot: every hero who took part gets their own roll, seen only by them.
        for (int k = 0; k < 2; ++k) {
            const Player& p = players[k];
            if (!p.active || !p.alive || dist(p.pos, e.pos) > 25) continue;
            place(rollLoot(e, p.cls), e.pos + V2{k == 0 ? -0.5f : 0.5f, 0.3f}, k);
        }
        return;
    }
    // Regular monsters: one hero is favoured; brown and pink items are shared, the rest is theirs alone.
    int who = players[1].active && (!players[0].active || rng_.chance(0.5f)) ? 1 : 0;
    std::vector<uint16_t> items = rollLoot(e, players[who].active ? players[who].cls : -1), shared, personal;
    for (uint16_t it : items) (itemLootCat(it) <= LC_PINK ? shared : personal).push_back(it);
    if (!shared.empty()) place(shared, e.pos, -1);
    if (!personal.empty()) place(personal, e.pos + V2{shared.empty() ? 0.0f : 0.7f, 0}, who);
}

void Sim::spawnBag(V2 at, const std::vector<uint16_t>& items, int owner) {
    Bag b;
    b.id = nextBagId_++;
    if (!nextBagId_) nextBagId_ = 1;
    b.pos = at;
    b.owner = int8_t(owner);
    b.life = owner >= 0 ? 90.0f : 45.0f;
    // The bag takes the highest-priority loot category among its items.
    int rank = LC_BROWN;
    for (size_t k = 0; k < items.size() && k < kInvSize; ++k) {
        b.items[k] = items[k];
        rank = std::max(rank, itemLootCat(items[k]));
    }
    b.tier = uint8_t(rank);
    bags.push_back(b);
    sendBag(b);
    if (canSee(b)) sfx(Sfx::Loot, 0.4f + b.tier * 0.05f, 1.1f - b.tier * 0.045f);
}

void Sim::sendBag(const Bag& b) {
    if (role != Role::Host) return;
    Writer w;
    w.u8(E_BAG); w.u16(b.id); w.f32(b.pos.x); w.f32(b.pos.y); w.u8(b.tier); w.u8(uint8_t(b.owner));
    for (int k = 0; k < kInvSize; ++k) w.u16(b.items[k]);
    send(w);
}

void Sim::spawnPortal(V2 at, int kind, int dungeon, float life) {
    Portal p;
    p.id = kind == MAP_REALM && world.kind == MAP_HUB ? 1 : nextPortalId_++;
    p.pos = at;
    p.kind = uint8_t(kind);
    p.dungeon = uint8_t(dungeon);
    p.life = life;
    portals.push_back(p);
    Writer w;
    w.u8(E_PORTAL); w.u16(p.id); w.f32(at.x); w.f32(at.y); w.u8(p.kind); w.u8(p.dungeon);
    send(w);
}

void Sim::gainXp(int amount) {
    Player& p = me();
    if (!p.alive) return;
    int bonus = 0;
    for (int k = 0; k < ES_COUNT; ++k)
        if (p.equip[k]) bonus += itemDef(p.equip[k]).xpBonus;
    if (bonus) {
        // Percentage bonuses keep their fractional part so small kills still add up.
        float exact = amount * (100 + bonus) / 100.0f + p.xpCarry;
        amount = int(exact);
        p.xpCarry = exact - amount;
    }
    if (amount <= 0) return;
    p.totalXp += amount;
    if (p.level >= kMaxLevel) return;
    p.xp += amount;
    text(p.pos + V2{0, -0.6f}, "+" + std::to_string(amount) + " ОПЫТА", V4{0.5f, 1, 0.5f, 1});
    while (p.level < kMaxLevel && p.xp >= xpForLevel(p.level)) {
        p.xp -= xpForLevel(p.level);
        levelUpOnce();
    }
    if (p.level >= kMaxLevel) p.xp = 0;
}

void Sim::levelUpOnce() {
    Player& p = me();
    const ClassDef& c = classDef(p.cls);
    if (p.level >= kMaxLevel) return;
    p.level++;
    for (int k = 0; k < ST_COUNT; ++k) {
        int add = c.perLevel.get(k);
        if (k == ST_DEF && c.defPerLevelChance > 0 && rng_.chance(c.defPerLevelChance)) ++add;
        p.stats.at(k) = std::min(c.maxStats.get(k), p.stats.get(k) + add);
    }
    p.hp = p.maxHp();
    p.mp = float(p.maxMp());
    text(p.pos + V2{0, -1.2f}, "УРОВЕНЬ " + std::to_string(p.level) + "!", V4{1, 0.9f, 0.3f, 1});
    effect(p.pos, 1.5f, V4{1, 0.9f, 0.3f, 1}, 0.6f);
    sfx(Sfx::LevelUp, 0.7f);
}

// ------------------------------------------------------------------ developer panel

float Sim::devDps() const {
    float sum = 0;
    for (float b : dpsBucket) sum += b;
    return sum / 5.0f;
}

void Sim::devResetDamage() {
    for (float& b : dpsBucket) b = 0;
    devDamageTotal = 0;
}

void Sim::devAddLevels(int n) {
    Player& p = me();
    for (int k = 0; k < n && p.level < kMaxLevel; ++k) levelUpOnce();
    p.xp = 0;
}

void Sim::devMaxStats() {
    Player& p = me();
    p.stats = classDef(p.cls).maxStats;
    devHeal();
    text(p.pos + V2{0, -1.2f}, "МАКСИМУМ ХАРАКТЕРИСТИК", V4{0.5f, 0.8f, 1, 1});
}

void Sim::devHeal() {
    Player& p = me();
    p.hp = p.maxHp();
    p.mp = float(p.maxMp());
}

bool Sim::devGive(int item) {
    if (!validItem(item) || itemBase(item) == 0) return false;
    bool ok = giveItem(uint16_t(item));
    Player& p = me();
    text(p.pos + V2{0, -1.2f}, ok ? "+ " + itemDef(item).name : std::string("СУМКА ПОЛНА"),
         ok ? tierColor(itemDef(item).tier, itemDef(item).unique) : V4{1, 0.4f, 0.3f, 1});
    return ok;
}

void Sim::devClearInv() {
    for (auto& it : me().inv) it = 0;
}

void Sim::devGoto(MapKind kind, int dungeon) {
    if (role != Role::Host) return;
    changeMap(kind, dungeon, rng_.next());
}

void Sim::devToBoss() {
    Player& p = me();
    int b = bossIndex();
    V2 at = b >= 0 ? enemies[b].pos : world.boss;
    // Stand a few tiles away, on the first walkable spot around the boss.
    for (float r : {6.0f, 5.0f, 7.0f, 4.0f, 8.0f, 3.0f})
        for (int k = 0; k < 16; ++k) {
            float a = k * PI / 8;
            V2 q = at + V2{std::cos(a), std::sin(a)} * r;
            if (world.walkable(q, kPlayerR)) {
                p.pos = p.target = q;
                return;
            }
        }
}

void Sim::devSpawn(int type, bool dummy) {
    if (role != Role::Host || type < 0 || type >= EN_COUNT) return;
    Player& p = me();
    V2 dir{std::cos(p.aim), std::sin(p.aim)};
    V2 at = p.pos + dir * 5.0f;
    for (float d : {5.0f, 4.0f, 3.0f, 6.0f, 2.0f})
        if (world.walkable(p.pos + dir * d, 0.4f)) { at = p.pos + dir * d; break; }
    spawnEnemy(type, at);
    if (dummy) {
        Enemy& e = enemies.back();
        e.dummy = true;
        e.hp = kDummyHp;
    }
    effect(at, 1.0f, V4{0.6f, 0.4f, 1, 1}, 0.4f);
}

int Sim::devKillAll() {
    if (role != Role::Host) return 0;
    int n = 0;
    for (size_t i = enemies.size(); i-- > 0;)
        if (dist(enemies[i].pos, me().pos) < 30) {
            killEnemy(i);
            ++n;
        }
    return n;
}

void Sim::devBags() {
    if (role != Role::Host) return;
    // One bag of every loot category that has items, in a row next to the hero.
    std::vector<int> pick(LC_COUNT, 0);
    for (int id = 1; id < itemCount(); ++id) {
        int c = itemLootCat(id);
        if (c >= 0 && c < LC_COUNT && !pick[c]) pick[c] = id;
    }
    V2 at = me().pos + V2{-3.5f, 1.5f};
    for (int c = 0; c < LC_COUNT; ++c) {
        if (!pick[c]) continue;
        spawnBag(at, {uint16_t(pick[c])}, -1);
        at.x += 1.0f;
    }
}

// ------------------------------------------------------------------ bullets

void Sim::updateBullets(float dt) {
    Player& p = me();
    for (size_t i = 0; i < bullets.size();) {
        Bullet& b = bullets[i];
        bool dead = false;
        // The last step is cut to the remaining lifetime so a projectile flies exactly speed * life tiles.
        float step = std::min(dt, std::max(0.0f, b.life));
        if (b.angVel != 0) {
            float c = std::cos(b.angVel * step), s = std::sin(b.angVel * step);
            b.vel = {b.vel.x * c - b.vel.y * s, b.vel.x * s + b.vel.y * c};
        }
        V2 from = b.pos;
        b.pos = b.pos + b.vel * step;
        b.life -= dt;
        bool expired = b.life <= 0;
        if (world.blocksShot(int(std::floor(b.pos.x)), int(std::floor(b.pos.y)))) dead = true;
        if (!dead && b.enemy) {
            if (p.alive && p.active && dist(b.pos, p.pos) < 0.45f) {
                dead = true;
                if (p.invulnT <= 0 && !debugStrong && !dev.god) {
                    int dmg = std::max(b.dmg * 15 / 100, b.dmg - p.total().def);
                    p.hp -= dmg;
                    p.hurt = 0.2f;
                    text(p.pos, std::to_string(dmg), V4{1, 0.2f, 0.2f, 1});
                    sfx(Sfx::Hurt, 0.6f, 0.9f + rng_.f01() * 0.2f);
                    if (p.hp <= 0) {
                        p.hp = 0;
                        p.alive = false;
                        lastKiller = b.srcType >= 0 ? enemyDefs()[b.srcType].name : "";
                        effect(p.pos, 2.0f, V4{1, 0.2f, 0.2f, 1}, 0.8f);
                        sfx(Sfx::KO, 0.8f, 1.2f);
                    }
                }
            }
        } else if (!dead) {
            bulletHitsEnemies(b, from, b.pos, step, dead);
        }
        if (expired) dead = true;
        if (dead) {
            bullets[i] = bullets.back();
            bullets.pop_back();
        } else {
            ++i;
        }
    }
}

// Player projectiles test the whole segment travelled this step, so fast arrows cannot skip over a target.
// Each projectile keeps its own list of enemies it already struck: a piercing shot hits every enemy once,
// and enemies are hit in the order the shot reaches them.
void Sim::bulletHitsEnemies(Bullet& b, V2 from, V2 to, float step, bool& dead) {
    // Flight time at the end of this step (the last step is clipped to the lifetime).
    float elapsedEnd = std::min(b.maxLife, b.maxLife - b.life);
    V2 seg = to - from;
    float len2 = seg.x * seg.x + seg.y * seg.y;
    struct Cand {
        float t;
        uint16_t id;
    };
    std::vector<Cand> cands;
    for (const Enemy& e : enemies) {
        if (std::find(b.hit.begin(), b.hit.end(), e.id) != b.hit.end()) continue;
        float r = 0.3f + enemyDefs()[e.type].size * 0.35f;
        V2 rel = e.pos - from;
        float t = len2 > 0 ? clampf((rel.x * seg.x + rel.y * seg.y) / len2, 0.0f, 1.0f) : 0.0f;
        if (dist(from + seg * t, e.pos) > r) continue;
        cands.push_back({t, e.id});
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& c) { return a.t < c.t; });
    for (const Cand& c : cands) {
        b.hit.push_back(c.id);
        if (!b.cosmetic) {
            for (size_t k = 0; k < enemies.size(); ++k) {
                if (enemies[k].id != c.id) continue;
                // Defence is applied to every hit separately. Bonus window (e.g. converging arrows) is checked
                // at the moment along this step where the projectile reaches the enemy.
                float elapsed = elapsedEnd - step * (1 - c.t);
                bool sweet = b.sweetMul > 0 && elapsed >= b.sweetT0 && elapsed <= b.sweetT1;
                if (sweet) hitEnemy(enemies[k], int(b.dmg * b.sweetMul), true, V4{1, 0.55f, 0.8f, 1});
                else hitEnemy(enemies[k], b.dmg, true);
                if (role == Role::Host && enemies[k].hp <= 0) killEnemy(k);
                break;
            }
        }
        if (!b.pierce) {
            b.pos = from + seg * c.t;
            dead = true;
            break;
        }
    }
}

// ------------------------------------------------------------------ loot & inventory

Bag* Sim::bagAt(V2 p, float r) {
    Bag* best = nullptr;
    float bd = r;
    for (auto& b : bags) {
        if (!canSee(b)) continue;
        float d = dist(b.pos, p);
        if (d < bd) { bd = d; best = &b; }
    }
    return best;
}

Portal* Sim::portalAt(V2 p, float r) {
    for (auto& pt : portals)
        if (dist(pt.pos, p) < r) return &pt;
    return nullptr;
}

bool Sim::giveItem(uint16_t item) {
    Player& p = me();
    const ItemDef& d = itemDef(item);
    if (d.cat == IC_HPPOT) { p.hpPots++; return true; }
    if (d.cat == IC_MPPOT) { p.mpPots++; return true; }
    for (int k = 0; k < kInvSize; ++k)
        if (!p.inv[k]) { p.inv[k] = item; return true; }
    return false;
}

void Sim::takeFromBag(uint16_t bagId, int slot) {
    Bag* b = nullptr;
    for (auto& x : bags)
        if (x.id == bagId) b = &x;
    if (!b || !canSee(*b) || slot < 0 || slot >= kInvSize || !b->items[slot]) return;
    uint16_t item = b->items[slot];
    Player& p = me();
    const ItemDef& d = itemDef(item);
    bool room = d.cat == IC_HPPOT || d.cat == IC_MPPOT;
    for (int k = 0; k < kInvSize; ++k) room |= p.inv[k] == 0;
    if (!room) {
        text(p.pos, "СУМКА ПОЛНА", V4{1, 0.5f, 0.3f, 1});
        return;
    }
    if (role == Role::Host) {
        b->items[slot] = 0;
        giveItem(item);
        sendBag(*b);
    } else {
        Writer w;
        w.u8(E_TAKE); w.u16(bagId); w.u8(uint8_t(slot)); w.u16(item);
        link_.push(w);
        b->items[slot] = 0;
    }
    if (bagEmpty(*b)) b->life = 0;
    sfx(Sfx::Loot, 0.6f);
}

void Sim::dropItem(int invSlot) {
    Player& p = me();
    if (invSlot < 0 || invSlot >= kInvSize || !p.inv[invSlot]) return;
    uint16_t item = p.inv[invSlot];
    p.inv[invSlot] = 0;
    if (role == Role::Host) {
        Bag* b = bagAt(p.pos, 0.8f);
        bool merged = false;
        if (b)
            for (int k = 0; k < kInvSize && !merged; ++k)
                if (!b->items[k]) { b->items[k] = item; merged = true; sendBag(*b); }
        if (!merged) spawnBag(p.pos, {item});
    } else {
        Writer w;
        w.u8(E_DROP); w.u16(item); w.f32(p.pos.x); w.f32(p.pos.y);
        link_.push(w);
    }
}

void Sim::useInvItem(int invSlot) {
    Player& p = me();
    if (invSlot < 0 || invSlot >= kInvSize || !p.inv[invSlot]) return;
    uint16_t item = p.inv[invSlot];
    const ItemDef& d = itemDef(item);
    if (d.cat == IC_STATPOT) {
        const ClassDef& c = classDef(p.cls);
        int s = d.sub, add = s < 2 ? 5 : 1;
        if (p.stats.get(s) >= c.maxStats.get(s)) {
            text(p.pos, "УЖЕ НА МАКСИМУМЕ", V4{1, 0.8f, 0.3f, 1});
            return;
        }
        p.stats.at(s) = std::min(c.maxStats.get(s), p.stats.get(s) + add);
        p.inv[invSlot] = 0;
        text(p.pos, std::string(statName(s)) + " +" + std::to_string(add), V4{1, 0.9f, 0.4f, 1});
        sfx(Sfx::LevelUp, 0.6f, 1.3f);
        return;
    }
    int slot = slotForItem(item);
    if (slot < 0 || !canEquip(p.cls, item, slot)) {
        text(p.pos, "НЕ ДЛЯ ЭТОГО КЛАССА", V4{1, 0.5f, 0.3f, 1});
        return;
    }
    int oldMax = p.maxHp();
    std::swap(p.inv[invSlot], p.equip[slot]);
    if (p.maxHp() > oldMax) p.hp += p.maxHp() - oldMax;
    p.hp = std::min(p.hp, p.maxHp());
    p.mp = std::min(p.mp, float(p.maxMp()));
    sfx(Sfx::Select, 0.5f);
}

void Sim::enterPortal(uint16_t id) {
    Portal* pt = nullptr;
    for (auto& p : portals)
        if (p.id == id) pt = &p;
    if (!pt) return;
    if (role == Role::Host) {
        MapKind k = MapKind(pt->kind);
        int dg = pt->dungeon;
        changeMap(k, dg, rng_.next());
    } else {
        Writer w;
        w.u8(E_ENTER); w.u16(id);
        link_.push(w);
    }
    sfx(Sfx::Zap, 0.8f, 0.5f);
}

void Sim::goHub() {
    if (world.kind == MAP_HUB) return;
    if (role == Role::Host) changeMap(MAP_HUB, 0, rng_.next());
    else {
        Writer w;
        w.u8(E_ENTER); w.u16(0);
        link_.push(w);
    }
}

// ------------------------------------------------------------------ networking

void Sim::writePlayer(Writer& w, const Player& p) {
    w.u8(p.active ? 1 : 0);
    w.u8(p.alive ? 1 : 0);
    w.u8(uint8_t(p.cls));
    w.u8(uint8_t(p.level));
    w.f32(p.pos.x);
    w.f32(p.pos.y);
    w.f32(p.aim);
    w.u8(uint8_t((p.moving ? 1 : 0) | (p.atkT > 0 ? 2 : 0) | (p.invisT > 0 ? 4 : 0) | (p.invulnT > 0 ? 8 : 0)));
    w.u16(uint16_t(std::max(0, p.hp)));
    w.u16(uint16_t(p.maxHp()));
    w.u8(uint8_t(mapVersion));
}

void Sim::readPlayer(Reader& r, Player& p) {
    p.active = r.u8() != 0;
    p.alive = r.u8() != 0;
    p.cls = r.u8() % CL_COUNT;
    p.level = r.u8();
    float x = r.f32(), y = r.f32();
    p.aim = r.f32();
    uint8_t fl = r.u8();
    p.moving = fl & 1;
    if (fl & 2) p.atkT = 0.18f;
    p.invis = (fl & 4) != 0;
    p.invulnT = (fl & 8) ? 0.1f : 0.0f;
    p.hp = r.u16();
    p.netMaxHp = std::max<int>(1, r.u16());
    r.u8();
    if (!r.bad) p.target = {x, y};
}

void Sim::netReceive() {
    if (!sock_.isOpen()) return;
    uint8_t buf[2048];
    NetAddr from;
    int n;
    sinceHeard_ += 1.0f / 60.0f;
    while ((n = sock_.recv(from, buf, sizeof(buf))) > 0) {
        Reader r(buf, n);
        if (r.u16() != kMagic) continue;
        uint8_t type = r.u8();
        if (role == Role::Host) {
            if (type == PKT_HELLO) {
                uint8_t ver = r.u8();
                if (ver != kVersion) continue;
                if (peerConnected && !(from == peer_)) continue;  // only one partner
                if (!peerConnected) {
                    peer_ = from;
                    peerConnected = true;
                    link_.reset();
                    players[1] = Player{};
                    for (const auto& b : bags) sendBag(b);
                    for (const auto& p : portals) {
                        Writer pw;
                        pw.u8(E_PORTAL); pw.u16(p.id); pw.f32(p.pos.x); pw.f32(p.pos.y); pw.u8(p.kind); pw.u8(p.dungeon);
                        send(pw);
                    }
                    say("НАПАРНИК ПОДКЛЮЧИЛСЯ");
                }
                sinceHeard_ = 0;
                Writer w;
                w.u16(kMagic); w.u8(PKT_WELCOME); w.u32(world.seed); w.u8(world.kind); w.u8(uint8_t(world.dungeon));
                sock_.send(peer_, w.b.data(), int(w.b.size()));
            } else if (type == PKT_STATE && peerConnected && from == peer_) {
                sinceHeard_ = 0;
                bool wasActive = players[1].active;
                readPlayer(r, players[1]);
                if (!wasActive && players[1].active) players[1].pos = players[1].target;
                link_.read(r, [this](Reader& er) { handleEvent(er); });
            } else if (type == PKT_BYE && from == peer_) {
                peerConnected = false;
                players[1] = Player{};
                say("НАПАРНИК ВЫШЕЛ");
            }
        } else {
            if (!(from == peer_)) continue;
            sinceHeard_ = 0;
            if (type == PKT_WELCOME) {
                uint32_t seed = r.u32();
                uint8_t kind = r.u8(), dg = r.u8();
                if (!worldReady && !r.bad) {
                    applyMap(MapKind(kind % 3), dg % 4, seed);
                    worldReady = true;
                    peerConnected = true;
                    link_.reset();
                }
            } else if (type == PKT_STATE && worldReady) {
                bool wasActive = players[0].active;
                readPlayer(r, players[0]);
                if (!wasActive && players[0].active) players[0].pos = players[0].target;
                link_.read(r, [this](Reader& er) { handleEvent(er); });
                uint8_t cnt = r.u8();
                for (int k = 0; k < cnt && !r.bad; ++k) {
                    uint16_t id = r.u16();
                    uint8_t t = r.u8();
                    float x = r.i16() / 64.0f, y = r.i16() / 64.0f;
                    float hp = r.u8() / 255.0f;
                    uint8_t fl = r.u8();
                    if (r.bad || t >= enemyDefs().size()) break;
                    Enemy* e = findEnemy(id);
                    if (!e) {
                        Enemy ne;
                        ne.id = id;
                        ne.type = t;
                        ne.pos = {x, y};
                        enemies.push_back(ne);
                        e = &enemies.back();
                    }
                    e->target = {x, y};
                    e->hpFrac = hp;
                    e->faceLeft = fl & 1;
                    e->stun = (fl & 2) ? 0.1f : 0.0f;
                    e->seen = 0;
                }
            } else if (type == PKT_BYE) {
                connectionLost = true;
                peerConnected = false;
            }
        }
    }
    if (peerConnected && sinceHeard_ > 6.0f) {
        if (role == Role::Host) {
            peerConnected = false;
            players[1] = Player{};
            say("СВЯЗЬ С НАПАРНИКОМ ПОТЕРЯНА");
        } else {
            connectionLost = true;
            peerConnected = false;
        }
    }
}

void Sim::handleEvent(Reader& r) {
    uint8_t type = r.u8();
    switch (type) {
        case E_FIRE: {
            uint8_t t = r.u8(), pat = r.u8();
            float x = r.f32(), y = r.f32(), a = r.f32();
            if (!r.bad && t < enemyDefs().size() && pat < enemyDefs()[t].patterns.size())
                firePattern(t, pat, {x, y}, a, false);
            break;
        }
        case E_KILL: {
            uint16_t id = r.u16();
            float x = r.f32(), y = r.f32();
            uint16_t xp = r.u16();
            uint8_t t = r.u8();
            for (size_t i = 0; i < enemies.size(); ++i)
                if (enemies[i].id == id) { enemies[i] = enemies.back(); enemies.pop_back(); break; }
            V2 at{x, y};
            bool boss = t < enemyDefs().size() && enemyDefs()[t].boss;
            effect(at, t < enemyDefs().size() ? enemyDefs()[t].size * 0.9f : 1.0f, V4{1, 1, 1, 1}, 0.3f);
            sfx(boss ? Sfx::KO : Sfx::Thud, boss ? 1.0f : 0.5f, 1.3f);
            Player& p = me();
            if (p.alive && dist(p.pos, at) < 20) {
                gainXp(xp);
                p.kills++;
                if (boss) p.bossKills++;
                if (boss && world.kind == MAP_DUNGEON) p.dungeons++;
            }
            break;
        }
        case E_GONE: {
            uint16_t id = r.u16();
            for (size_t i = 0; i < enemies.size(); ++i)
                if (enemies[i].id == id) { enemies[i] = enemies.back(); enemies.pop_back(); break; }
            break;
        }
        case E_BAG: {
            Bag b;
            b.id = r.u16();
            b.pos.x = r.f32();
            b.pos.y = r.f32();
            b.tier = r.u8();
            b.owner = int8_t(r.u8());
            for (int k = 0; k < kInvSize; ++k) b.items[k] = r.u16();
            b.life = 45;
            if (r.bad) break;
            bool found = false;
            for (auto& x : bags)
                if (x.id == b.id) { x = b; found = true; }
            if (!found) bags.push_back(b);
            break;
        }
        case E_BAGGONE: {
            uint16_t id = r.u16();
            for (size_t i = 0; i < bags.size(); ++i)
                if (bags[i].id == id) { bags[i] = bags.back(); bags.pop_back(); break; }
            break;
        }
        case E_GIVE: {
            uint16_t item = r.u16();
            if (!giveItem(item)) {
                Writer w;
                w.u8(E_DROP); w.u16(item); w.f32(me().pos.x); w.f32(me().pos.y);
                link_.push(w);
            }
            break;
        }
        case E_SHOT: {
            float x = r.f32(), y = r.f32(), a = r.f32();
            uint8_t cls = r.u8() % CL_COUNT;
            uint16_t weapon = r.u16();
            uint8_t ab = r.u8();
            if (r.bad) break;
            Player tmp = partner();
            tmp.pos = {x, y};
            tmp.cls = cls;
            tmp.equip[ES_WEAPON] = weapon ? weapon : uint16_t(weaponId(classDef(cls).weapon, 0));
            partner().aim = a;
            partner().atkT = 0.18f;
            if (ab) spawnArrows({x, y}, a, 5, 10, 0, true);
            else fireWeapon(tmp, a, true);
            break;
        }
        case E_HIT: {
            uint16_t id = r.u16(), dmg = r.u16();
            if (role != Role::Host) break;
            for (size_t i = 0; i < enemies.size(); ++i)
                if (enemies[i].id == id) {
                    damageEnemy(enemies[i], dmg, false);
                    if (enemies[i].hp <= 0) killEnemy(i);
                    break;
                }
            break;
        }
        case E_TAKE: {
            uint16_t bagId = r.u16();
            uint8_t slot = r.u8();
            uint16_t item = r.u16();
            if (role != Role::Host || slot >= kInvSize) break;
            for (auto& b : bags)
                if (b.id == bagId && b.items[slot] == item && item && (b.owner < 0 || b.owner == 1)) {
                    b.items[slot] = 0;
                    Writer w;
                    w.u8(E_GIVE); w.u16(item);
                    link_.push(w);
                    sendBag(b);
                    if (bagEmpty(b)) b.life = 0;
                    break;
                }
            break;
        }
        case E_DROP: {
            uint16_t item = r.u16();
            float x = r.f32(), y = r.f32();
            if (role == Role::Host && item && validItem(item) && !r.bad) spawnBag({x, y}, {item});
            break;
        }
        case E_STUN: {
            float x = r.f32(), y = r.f32(), rad = r.f32(), t = r.f32();
            if (role != Role::Host) break;
            for (auto& e : enemies)
                if (!enemyDefs()[e.type].boss && dist(e.pos, {x, y}) < rad) e.stun = std::max(e.stun, t);
            break;
        }
        case E_HEAL: {
            uint16_t a = r.u16();
            healLocal(a);
            break;
        }
        case E_FX: {
            float x = r.f32(), y = r.f32();
            uint8_t k = r.u8();
            float rad = r.f32();
            if (k < 6 && !r.bad) effect({x, y}, rad, kFxColors[k]);
            break;
        }
        case E_MAP: {
            uint8_t kind = r.u8(), dg = r.u8();
            uint32_t seed = r.u32();
            if (!r.bad && role == Role::Client) applyMap(MapKind(kind % 3), dg % 4, seed);
            break;
        }
        case E_PORTAL: {
            Portal p;
            p.id = r.u16();
            p.pos.x = r.f32();
            p.pos.y = r.f32();
            p.kind = r.u8();
            p.dungeon = r.u8();
            p.life = 1;
            if (r.bad) break;
            bool found = false;
            for (auto& x : portals)
                if (x.id == p.id) { x = p; found = true; }
            if (!found) portals.push_back(p);
            break;
        }
        case E_PORTALGONE: {
            uint16_t id = r.u16();
            for (size_t i = 0; i < portals.size(); ++i)
                if (portals[i].id == id) { portals[i] = portals.back(); portals.pop_back(); break; }
            break;
        }
        case E_ENTER: {
            uint16_t id = r.u16();
            if (role != Role::Host) break;
            if (id == 0) changeMap(MAP_HUB, 0, rng_.next());
            else enterPortal(id);
            break;
        }
        case E_ZONE: {
            Area z;
            z.kind = r.u8();
            z.pos.x = r.f32();
            z.pos.y = r.f32();
            z.r = r.f32();
            z.delay = r.f32();
            z.dur = r.f32();
            bool follow = r.u8() != 0;
            if (r.bad) break;
            z.owner = false;
            z.follow = follow ? 1 - local : -1;
            if (z.kind == ZK_BANNER) z.power = 0;
            zones.push_back(z);
            break;
        }
        case E_BUFF: {
            uint8_t k = r.u8();
            float dur = r.f32();
            uint16_t v = r.u16();
            Player& p = me();
            if (k == BF_AEGIS) { p.invulnT = std::max(p.invulnT, dur); text(p.pos, "ЗАСЛОН", V4{0.6f, 0.9f, 1, 1}); }
            if (k == BF_SONG) { p.songT = dur; p.songPct = v; text(p.pos, "ПЕСНЬ ВЕТРА", V4{0.6f, 1, 0.9f, 1}); }
            break;
        }
        case E_SAY: {
            uint8_t t = r.u8();
            if (t == EN_THORNLORD) say("ВЛАДЫКА ТЕРНОВ ПРОБУДИЛСЯ В ЛЕСУ!");
            else if (t == EN_COLOSSUS) say("КАМЕННЫЙ ИСПОЛИН ВСТАЛ НА ПЛОСКОГОРЬЕ!");
            break;
        }
        default: break;
    }
}

void Sim::netSend() {
    if (!sock_.isOpen()) return;
    if (role == Role::Client && !worldReady) {
        helloAcc_ += 1.0f / 60.0f;
        if (helloAcc_ >= 0.5f) {
            helloAcc_ = 0;
            Writer w;
            w.u16(kMagic); w.u8(PKT_HELLO); w.u8(kVersion);
            sock_.send(peer_, w.b.data(), int(w.b.size()));
        }
        return;
    }
    if (!peerConnected) return;
    sendAcc_ += 1.0f / 60.0f;
    if (sendAcc_ < 1.0f / 30.0f) return;
    sendAcc_ = 0;
    Writer w;
    w.u16(kMagic);
    w.u8(PKT_STATE);
    writePlayer(w, me());
    if (role == Role::Host) {
        std::vector<std::pair<float, const Enemy*>> near;
        V2 at = partner().active ? partner().pos : me().pos;
        for (const auto& e : enemies) {
            float d = dist(e.pos, at);
            if (d < 22 || enemyDefs()[e.type].boss) near.push_back({d, &e});
        }
        std::sort(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        if (near.size() > 70) near.resize(70);
        Writer ev;
        link_.write(ev, 1150 - int(w.b.size()) - 12 - int(near.size()) * 9);
        w.bytes(ev.b);
        w.u8(uint8_t(near.size()));
        for (const auto& ne : near) {
            const Enemy& e = *ne.second;
            w.u16(e.id);
            w.u8(e.type);
            w.i16(int16_t(e.pos.x * 64));
            w.i16(int16_t(e.pos.y * 64));
            w.u8(uint8_t(clampf(e.hpFrac, 0, 1) * 255));
            w.u8(uint8_t((e.faceLeft ? 1 : 0) | (e.stun > 0 ? 2 : 0)));
        }
    } else {
        link_.write(w, 1150 - int(w.b.size()) - 12);
    }
    sock_.send(peer_, w.b.data(), int(w.b.size()));
}
