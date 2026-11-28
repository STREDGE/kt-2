#include "sim.h"

#include <algorithm>
#include <cmath>

namespace {

enum Pkt : uint8_t { PKT_HELLO = 1, PKT_WELCOME = 2, PKT_STATE = 3, PKT_BYE = 4 };
enum Ev : uint8_t {
    E_FIRE = 1, E_KILL, E_GONE, E_BAG, E_BAGGONE, E_GIVE, E_SHOT, E_HIT, E_TAKE, E_DROP, E_STUN, E_HEAL, E_FX
};
constexpr uint16_t kMagic = 0x4D52;
constexpr uint8_t kVersion = 1;
constexpr float kPlayerR = 0.35f;

float angleTo(V2 a, V2 b) { return std::atan2(b.y - a.y, b.x - a.x); }
float dist(V2 a, V2 b) { return std::hypot(b.x - a.x, b.y - a.y); }

bool bagEmpty(const Bag& b) {
    for (int k = 0; k < kInvSize; ++k)
        if (b.items[k]) return false;
    return true;
}

}  // namespace

Stats Player::total() const {
    Stats s = stats;
    for (int i = 0; i < ES_COUNT; ++i) {
        if (!equip[i]) continue;
        const Stats& b = itemDef(equip[i]).bonus;
        s.hp += b.hp; s.mp += b.mp; s.att += b.att; s.def += b.def;
        s.spd += b.spd; s.dex += b.dex; s.vit += b.vit; s.wis += b.wis;
    }
    return s;
}

// ------------------------------------------------------------------ reliable events

void Sim::Link::push(const Writer& w) {
    out.push_back({nextId++, w.b});
    if (out.size() > 6000) out.pop_front();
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

// ------------------------------------------------------------------ setup

bool Sim::startHost(uint32_t seed) {
    shutdown();
    role = Role::Host;
    local = 0;
    world.generate(seed);
    worldReady = true;
    rng_ = Rng(seed ^ 0xA5A5u);
    listening = sock_.open(kPort);
    hostIps = localAddresses();
    bossTimer_ = 0;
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
    texts.clear();
    effects.clear();
}

void Sim::spawnLocal(int cls) {
    Player& p = players[local];
    p = Player{};
    p.active = p.alive = true;
    p.cls = cls;
    const ClassDef& c = classDef(cls);
    p.stats = c.base;
    p.pos = p.target = world.spawn + V2{local == 0 ? -0.6f : 0.6f, 0};
    p.equip[ES_WEAPON] = uint16_t(itemId(c.weapon, 0));
    p.equip[ES_ABILITY] = uint16_t(itemId(c.ability, 0));
    p.equip[ES_ARMOR] = uint16_t(itemId(c.armor, 0));
    p.hp = p.maxHp();
    p.mp = float(p.maxMp());
    p.hpPots = 2;
    p.mpPots = 1;
    p.aim = -PI / 2;
}

void Sim::sfx(Sfx s, float vol, float pitch) {
    if (audio) audio->play(s, vol, pitch);
}

void Sim::text(V2 at, const std::string& s, V4 col) {
    if (texts.size() < 120) texts.push_back({at, 0, s, col});
}

void Sim::effect(V2 at, float r, V4 col, float dur) { effects.push_back({at, 0, dur, r, col}); }

Enemy* Sim::findEnemy(uint16_t id) {
    for (auto& e : enemies)
        if (e.id == id) return &e;
    return nullptr;
}

int Sim::bossIndex() const {
    for (size_t i = 0; i < enemies.size(); ++i)
        if (enemies[i].type == EN_BOSS) return int(i);
    return -1;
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
    updateLocal(dt, in);
    if (role == Role::Host) {
        updateEnemiesHost(dt);
        spawnHost(dt);
        for (size_t i = 0; i < bags.size();) {
            bags[i].life -= dt;
            if (bags[i].life <= 0) {
                Writer w;
                w.u8(E_BAGGONE);
                w.u16(bags[i].id);
                if (peerConnected) link_.push(w);
                bags[i] = bags.back();
                bags.pop_back();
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
    const ClassDef& c = classDef(p.cls);
    Stats st = p.total();
    float speed = 4.0f + 5.6f * st.spd / 75.0f;
    V2 mv = in.move;
    float ml = std::hypot(mv.x, mv.y);
    if (ml > 1) mv = mv * (1.0f / ml);
    p.moving = ml > 0.1f;
    if (p.moving) moveCircle(p.pos, mv * (speed * dt), kPlayerR);
    p.target = p.pos;
    p.animT += dt;
    p.atkT = std::max(0.0f, p.atkT - dt);
    p.hurt = std::max(0.0f, p.hurt - dt);

    p.fireCd -= dt;
    if (in.fire) {
        p.aim = in.aim;
        if (p.fireCd <= 0) {
            float rate = (1.5f + 6.5f * st.dex / 75.0f) * c.rateMul;
            p.fireCd = 1.0f / rate;
            fireWeapon(p, p.aim, false);
            p.atkT = 0.18f;
            Writer w;
            w.u8(E_SHOT);
            w.f32(p.pos.x); w.f32(p.pos.y); w.f32(p.aim);
            w.u8(uint8_t(p.cls)); w.u8(0);
            if (peerConnected) link_.push(w);
        }
    } else if (p.moving) {
        p.aim = std::atan2(mv.y, mv.x);
    }

    p.abilityCd -= dt;
    const ItemDef& ab = itemDef(p.equip[ES_ABILITY]);
    if (in.ability && p.abilityCd <= 0 && p.equip[ES_ABILITY] && p.mp >= ab.mpCost) {
        p.mp -= ab.mpCost;
        p.abilityCd = 0.5f;
        int power = int(ab.power * (0.5f + st.wis / 60.0f));
        Writer fx;
        if (p.cls == CL_MAGE) {
            V2 t = in.abilityTarget;
            float d = dist(p.pos, t);
            if (d > 7) t = p.pos + (t - p.pos) * (7.0f / d);
            for (auto& e : enemies)
                if (dist(e.pos, t) < 2.8f + enemyDefs()[e.type].size * 0.3f) {
                    if (role == Role::Host) damageEnemy(e, power, true);
                    else {
                        Writer w;
                        w.u8(E_HIT); w.u16(e.id); w.u16(uint16_t(power));
                        link_.push(w);
                        text(e.pos, std::to_string(std::max(power / 7, power - enemyDefs()[e.type].def)), V4{1, 0.6f, 0.2f, 1});
                        e.flash = 0.15f;
                    }
                }
            effect(t, 2.8f, V4{1.0f, 0.55f, 0.15f, 1});
            fx.u8(E_FX); fx.f32(t.x); fx.f32(t.y); fx.u8(0);
            sfx(Sfx::Zap, 0.9f, 0.6f);
        } else if (p.cls == CL_ARCHER) {
            archerVolley(p, in.aim, power, false);
            Writer w;
            w.u8(E_SHOT); w.f32(p.pos.x); w.f32(p.pos.y); w.f32(in.aim); w.u8(uint8_t(p.cls)); w.u8(1);
            if (peerConnected) link_.push(w);
            sfx(Sfx::Shoot, 0.9f, 0.7f);
        } else if (p.cls == CL_KNIGHT) {
            for (auto& e : enemies)
                if (dist(e.pos, p.pos) < 3.2f) {
                    if (role == Role::Host) {
                        damageEnemy(e, power, true);
                        if (e.type != EN_BOSS) e.stun = 2.0f;
                    } else {
                        Writer w;
                        w.u8(E_HIT); w.u16(e.id); w.u16(uint16_t(power));
                        link_.push(w);
                        text(e.pos, std::to_string(std::max(power / 7, power - enemyDefs()[e.type].def)), V4{1, 1, 1, 1});
                    }
                }
            if (role == Role::Client) {
                Writer w;
                w.u8(E_STUN); w.f32(p.pos.x); w.f32(p.pos.y); w.f32(3.2f); w.f32(2.0f);
                link_.push(w);
            }
            effect(p.pos, 3.2f, V4{0.9f, 0.9f, 1.0f, 1});
            fx.u8(E_FX); fx.f32(p.pos.x); fx.f32(p.pos.y); fx.u8(1);
            sfx(Sfx::HitHeavy, 0.8f, 1.3f);
        } else {
            healLocal(power);
            Player& o = partner();
            if (o.active && o.alive && dist(o.pos, p.pos) < 6) {
                Writer w;
                w.u8(E_HEAL); w.u16(uint16_t(power));
                if (peerConnected) link_.push(w);
                text(o.pos, "+" + std::to_string(power), V4{0.4f, 1, 0.4f, 1});
            }
            effect(p.pos, 6.0f, V4{1.0f, 0.95f, 0.5f, 1}, 0.6f);
            fx.u8(E_FX); fx.f32(p.pos.x); fx.f32(p.pos.y); fx.u8(2);
            sfx(Sfx::LevelUp, 0.5f, 1.5f);
        }
        if (!fx.b.empty() && peerConnected) link_.push(fx);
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

void Sim::healLocal(int amount) {
    Player& p = me();
    if (!p.alive) return;
    p.hp = std::min(p.maxHp(), p.hp + amount);
    text(p.pos, "+" + std::to_string(amount), V4{0.4f, 1, 0.4f, 1});
    sfx(Sfx::Loot, 0.6f, 1.2f);
}

void Sim::fireWeapon(Player& p, float aim, bool cosmetic) {
    const ClassDef& c = classDef(p.cls);
    const ItemDef& w = itemDef(p.equip[ES_WEAPON]);
    Stats st = p.total();
    V2 dir{std::cos(aim), std::sin(aim)}, side{-dir.y, dir.x};
    for (int s = 0; s < c.shots; ++s) {
        Bullet b;
        float off = (s - (c.shots - 1) * 0.5f) * c.shotGap;
        b.pos = p.pos + dir * 0.3f + side * off;
        b.vel = dir * c.projSpeed;
        b.life = b.maxLife = c.projLife;
        b.spr = uint8_t(c.proj);
        b.size = c.projSize;
        b.pierce = c.pierce;
        b.cosmetic = cosmetic;
        int base = w.dmgMax > 0 ? w.dmgMin + int(rng_.f01() * (w.dmgMax - w.dmgMin + 1)) : 10;
        b.dmg = int(base * (0.5f + st.att / 50.0f));
        bullets.push_back(b);
    }
    if (!cosmetic) sfx(p.cls == CL_ARCHER ? Sfx::Whoosh : Sfx::Shoot, 0.35f, 0.9f + rng_.f01() * 0.2f);
}

void Sim::archerVolley(Player& p, float aim, int dmg, bool cosmetic) {
    for (int k = 0; k < 5; ++k) {
        float a = aim + (k - 2) * 10 * DEG;
        Bullet b;
        b.pos = p.pos;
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

// ------------------------------------------------------------------ host: enemies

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
    if (sendEvent && peerConnected) {
        Writer w;
        w.u8(E_FIRE); w.u8(uint8_t(type)); w.u8(uint8_t(pat)); w.f32(at.x); w.f32(at.y); w.f32(ang);
        link_.push(w);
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
        // Nearest living player.
        int tgt = -1;
        float best = 16.0f;
        for (int k = 0; k < 2; ++k) {
            const Player& p = players[k];
            if (!p.active || !p.alive) continue;
            float dd = dist(p.pos, e.pos);
            if (dd < best) { best = dd; tgt = k; }
        }
        if (e.stun > 0) {
            e.stun -= dt;
            e.target = e.pos;
            continue;
        }
        V2 tp = tgt >= 0 ? players[tgt].pos : e.pos;
        V2 move{0, 0};
        float sp = d.speed;
        switch (d.beh) {
            case Behavior::Wander:
                e.wanderT -= dt;
                if (e.wanderT <= 0) {
                    e.wanderT = rng_.range(0.8f, 2.0f);
                    float a = rng_.range(0, 2 * PI);
                    e.wanderDir = rng_.chance(0.3f) ? V2{0, 0} : V2{std::cos(a), std::sin(a)};
                }
                move = e.wanderDir;
                if (tgt >= 0 && best < 6) move = (tp - e.pos) * (1.0f / std::max(best, 0.01f));
                sp *= 0.8f;
                break;
            case Behavior::Chase:
                if (tgt >= 0 && best > 0.8f) move = (tp - e.pos) * (1.0f / best);
                else if (tgt < 0) {
                    e.wanderT -= dt;
                    if (e.wanderT <= 0) {
                        e.wanderT = rng_.range(1.0f, 2.5f);
                        float a = rng_.range(0, 2 * PI);
                        e.wanderDir = V2{std::cos(a), std::sin(a)} * 0.5f;
                    }
                    move = e.wanderDir;
                }
                break;
            case Behavior::Keep:
                if (tgt >= 0) {
                    V2 dir = (tp - e.pos) * (1.0f / std::max(best, 0.01f));
                    if (best < d.keepDist - 1) move = dir * -1.0f;
                    else if (best > d.keepDist + 1) move = dir;
                    else move = V2{-dir.y, dir.x} * (std::sin(e.t * 0.7f + e.id) > 0 ? 0.6f : -0.6f);
                }
                break;
            case Behavior::Orbit:
                if (tgt >= 0) {
                    float a = angleTo(tp, e.pos) + dt * 1.4f;
                    V2 want = tp + V2{std::cos(a), std::sin(a)} * d.keepDist;
                    V2 dv = want - e.pos;
                    float l = std::hypot(dv.x, dv.y);
                    if (l > 0.05f) move = dv * (1.0f / l);
                }
                break;
            case Behavior::Boss: {
                float a = e.t * 0.35f;
                V2 want = world.boss + V2{std::cos(a), std::sin(a)} * 2.5f;
                V2 dv = want - e.pos;
                float l = std::hypot(dv.x, dv.y);
                if (l > 0.05f) move = dv * (1.0f / l);
                break;
            }
        }
        if (move.x != 0 || move.y != 0) {
            moveCircle(e.pos, move * (sp * dt), std::min(0.45f, d.size * 0.35f));
            if (std::fabs(move.x) > 0.1f) e.faceLeft = move.x < 0;
        }
        e.target = e.pos;
        e.hpFrac = float(e.hp) / d.hp;

        int phase = e.hpFrac > 0.66f ? 0 : e.hpFrac > 0.33f ? 1 : 2;
        if (d.beh == Behavior::Boss && phase == 1) {
            e.summonT -= dt;
            if (e.summonT <= 0 && enemies.size() < 140) {
                e.summonT = 8.0f;
                V2 bossPos = e.pos;
                for (int k = 0; k < 2; ++k) {
                    Enemy m;
                    m.id = nextEnemyId_++;
                    if (!nextEnemyId_) nextEnemyId_ = 1;
                    m.type = EN_IMP;
                    m.pos = m.target = bossPos + V2{rng_.range(-2.0f, 2.0f), rng_.range(-2.0f, 2.0f)};
                    m.hp = defs[EN_IMP].hp;
                    enemies.push_back(m);
                }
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
            ee.cd[k] = pt.cooldown * (d.beh == Behavior::Boss ? 1.0f : rng_.range(0.85f, 1.15f));
            firePattern(ee.type, int(k), ee.pos, ang, true);
            if (std::cos(ang) < -0.2f) ee.faceLeft = true;
            else if (std::cos(ang) > 0.2f) ee.faceLeft = false;
        }
    }
}

void Sim::spawnHost(float dt) {
    spawnAcc_ += dt;
    bossTimer_ -= dt;
    if (spawnAcc_ < 1.0f) return;
    spawnAcc_ = 0;
    const auto& defs = enemyDefs();
    if (bossIndex() < 0 && bossTimer_ <= 0) {
        Enemy b;
        b.id = nextEnemyId_++;
        b.type = EN_BOSS;
        b.pos = b.target = world.boss;
        b.hp = defs[EN_BOSS].hp;
        b.summonT = 3;
        enemies.push_back(b);
        bossTimer_ = 1e9f;
    }
    // Despawn far enemies.
    for (size_t i = 0; i < enemies.size();) {
        Enemy& e = enemies[i];
        bool near = false;
        for (const auto& p : players)
            if (p.active && p.alive && dist(p.pos, e.pos) < 36) near = true;
        if (!near && e.type != EN_BOSS) {
            Writer w;
            w.u8(E_GONE); w.u16(e.id);
            if (peerConnected) link_.push(w);
            enemies[i] = enemies.back();
            enemies.pop_back();
        } else {
            ++i;
        }
    }
    static const int byTier[5][3] = {{EN_SLIME, EN_CRAB, EN_SLIME}, {EN_WOLF, EN_GOBLIN, EN_GOBLIN},
                                     {EN_SHAMAN, EN_TREANT, EN_IMP},  {EN_GOLEM, EN_DKNIGHT, EN_DKNIGHT},
                                     {EN_DKNIGHT, EN_IMP, EN_GOLEM}};
    for (const auto& p : players) {
        if (!p.active || !p.alive) continue;
        int count = 0;
        for (const auto& e : enemies)
            if (dist(e.pos, p.pos) < 24) ++count;
        if (count >= 14 || enemies.size() > 150) continue;
        V2 spot = world.randomSpot(rng_, p.pos, 12, 22, -1);
        if (spot.x < 0) continue;
        int z = std::min(world.zoneAt(spot.x, spot.y), world.zoneAt(p.pos.x, p.pos.y));
        if (z == 4 && dist(spot, world.boss) < 11) continue;
        int type = byTier[z][rng_.irange(0, 2)];
        int group = z <= 1 ? rng_.irange(2, 4) : z == 2 ? rng_.irange(1, 3) : rng_.irange(1, 2);
        for (int g = 0; g < group; ++g) {
            V2 at = spot + V2{rng_.range(-1.5f, 1.5f), rng_.range(-1.5f, 1.5f)};
            if (!world.walkable(at, 0.4f)) at = spot;
            Enemy e;
            e.id = nextEnemyId_++;
            if (!nextEnemyId_) nextEnemyId_ = 1;
            e.type = uint8_t(type);
            e.pos = e.target = at;
            e.hp = defs[type].hp;
            for (int k = 0; k < 6; ++k) e.cd[k] = rng_.range(0.5f, 2.0f);
            enemies.push_back(e);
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
    sfx(e.type == EN_BOSS ? Sfx::KO : Sfx::Thud, e.type == EN_BOSS ? 1.0f : 0.5f, 1.3f);
    Player& p = me();
    if (p.alive && dist(p.pos, e.pos) < 20) gainXp(d.xp);
    if (peerConnected) {
        Writer w;
        w.u8(E_KILL); w.u16(e.id); w.f32(e.pos.x); w.f32(e.pos.y); w.u16(uint16_t(d.xp)); w.u8(e.type);
        link_.push(w);
    }
    dropLoot(e);
    if (e.type == EN_BOSS) bossTimer_ = 90.0f;
}

void Sim::dropLoot(const Enemy& e) {
    const EnemyDef& d = enemyDefs()[e.type];
    bool boss = e.type == EN_BOSS;
    float chance = boss ? 1.0f : 0.12f + d.tier * 0.07f;
    if (!rng_.chance(chance)) return;
    std::vector<uint16_t> items;
    int n = boss ? 6 : rng_.irange(1, 2);
    for (int k = 0; k < n; ++k) {
        if (!boss && rng_.chance(0.4f)) {
            items.push_back(uint16_t(itemId(rng_.chance(0.7f) ? IK_HPPOT : IK_MPPOT, 0)));
            continue;
        }
        int kind = rng_.irange(0, IK_RING);
        int tier = boss ? rng_.irange(5, 6) : clampf(float(d.tier + rng_.irange(0, 1)), 0, 5);
        items.push_back(uint16_t(itemId(ItemKind(kind), tier)));
    }
    spawnBag(e.pos, items);
}

void Sim::spawnBag(V2 at, const std::vector<uint16_t>& items) {
    Bag b;
    b.id = nextBagId_++;
    if (!nextBagId_) nextBagId_ = 1;
    b.pos = at;
    b.life = 40.0f;
    int maxTier = 0;
    for (size_t k = 0; k < items.size() && k < kInvSize; ++k) {
        b.items[k] = items[k];
        const ItemDef& d = itemDef(items[k]);
        if (d.kind < IK_HPPOT) maxTier = std::max(maxTier, d.tier);
    }
    b.tier = uint8_t(maxTier <= 2 ? 0 : maxTier <= 4 ? 1 : 2);
    bags.push_back(b);
    sendBag(b);
    sfx(Sfx::Loot, 0.4f, b.tier == 2 ? 0.7f : 1.0f);
}

void Sim::sendBag(const Bag& b) {
    if (role != Role::Host || !peerConnected) return;
    Writer w;
    w.u8(E_BAG); w.u16(b.id); w.f32(b.pos.x); w.f32(b.pos.y); w.u8(b.tier);
    for (int k = 0; k < kInvSize; ++k) w.u16(b.items[k]);
    link_.push(w);
}

void Sim::gainXp(int amount) {
    Player& p = me();
    if (!p.alive || p.level >= kMaxLevel) return;
    p.xp += amount;
    text(p.pos + V2{0, -0.6f}, "+" + std::to_string(amount) + " ОПЫТА", V4{0.5f, 1, 0.5f, 1});
    const ClassDef& c = classDef(p.cls);
    while (p.level < kMaxLevel && p.xp >= xpForLevel(p.level)) {
        p.xp -= xpForLevel(p.level);
        p.level++;
        Stats& s = p.stats;
        const Stats& g = c.perLevel;
        s.hp += g.hp; s.mp += g.mp; s.att += g.att; s.def += g.def;
        s.spd += g.spd; s.dex += g.dex; s.vit += g.vit; s.wis += g.wis;
        p.hp = p.maxHp();
        p.mp = float(p.maxMp());
        text(p.pos + V2{0, -1.2f}, "УРОВЕНЬ " + std::to_string(p.level) + "!", V4{1, 0.9f, 0.3f, 1});
        effect(p.pos, 1.5f, V4{1, 0.9f, 0.3f, 1}, 0.6f);
        sfx(Sfx::LevelUp, 0.7f);
    }
    if (p.level >= kMaxLevel) p.xp = 0;
}

// ------------------------------------------------------------------ bullets

void Sim::updateBullets(float dt) {
    Player& p = me();
    for (size_t i = 0; i < bullets.size();) {
        Bullet& b = bullets[i];
        bool dead = false;
        if (b.angVel != 0) {
            float c = std::cos(b.angVel * dt), s = std::sin(b.angVel * dt);
            b.vel = {b.vel.x * c - b.vel.y * s, b.vel.x * s + b.vel.y * c};
        }
        b.pos = b.pos + b.vel * dt;
        b.life -= dt;
        if (b.life <= 0 || world.blocksShot(int(std::floor(b.pos.x)), int(std::floor(b.pos.y)))) dead = true;
        if (!dead && b.enemy) {
            if (p.alive && p.active && dist(b.pos, p.pos) < 0.45f) {
                int dmg = std::max(b.dmg * 15 / 100, b.dmg - p.total().def);
                p.hp -= dmg;
                p.hurt = 0.2f;
                text(p.pos, std::to_string(dmg), V4{1, 0.2f, 0.2f, 1});
                sfx(Sfx::Hurt, 0.6f, 0.9f + rng_.f01() * 0.2f);
                dead = true;
                if (p.hp <= 0) {
                    p.hp = 0;
                    p.alive = false;
                    lastKiller = b.srcType >= 0 ? enemyDefs()[b.srcType].name : "";
                    effect(p.pos, 2.0f, V4{1, 0.2f, 0.2f, 1}, 0.8f);
                    sfx(Sfx::KO, 0.8f, 1.2f);
                }
            }
        } else if (!dead) {
            for (size_t k = 0; k < enemies.size(); ++k) {
                Enemy& e = enemies[k];
                float r = 0.3f + enemyDefs()[e.type].size * 0.35f;
                if (dist(b.pos, e.pos) > r) continue;
                bool already = false;
                for (uint16_t h : b.hit) already |= h == e.id;
                if (already) continue;
                b.hit.push_back(e.id);
                if (!b.cosmetic) {
                    if (role == Role::Host) {
                        damageEnemy(e, b.dmg, true);
                        if (e.hp <= 0) {
                            killEnemy(k);
                            if (!b.pierce) dead = true;
                            break;
                        }
                    } else {
                        Writer w;
                        w.u8(E_HIT); w.u16(e.id); w.u16(uint16_t(b.dmg));
                        link_.push(w);
                        int actual = std::max(b.dmg * 15 / 100, b.dmg - enemyDefs()[e.type].def);
                        text(e.pos, std::to_string(actual), V4{1, 0.3f, 0.3f, 1});
                        e.flash = 0.12f;
                        sfx(Sfx::HitLight, 0.25f, 1.6f);
                    }
                }
                if (!b.pierce) { dead = true; break; }
            }
        }
        if (dead) {
            bullets[i] = bullets.back();
            bullets.pop_back();
        } else {
            ++i;
        }
    }
}

// ------------------------------------------------------------------ loot & inventory

Bag* Sim::bagAt(V2 p, float r) {
    Bag* best = nullptr;
    float bd = r;
    for (auto& b : bags) {
        float d = dist(b.pos, p);
        if (d < bd) { bd = d; best = &b; }
    }
    return best;
}

bool Sim::giveItem(uint16_t item) {
    Player& p = me();
    const ItemDef& d = itemDef(item);
    if (d.kind == IK_HPPOT) { p.hpPots++; return true; }
    if (d.kind == IK_MPPOT) { p.mpPots++; return true; }
    for (int k = 0; k < kInvSize; ++k)
        if (!p.inv[k]) { p.inv[k] = item; return true; }
    return false;
}

void Sim::takeFromBag(uint16_t bagId, int slot) {
    Bag* b = nullptr;
    for (auto& x : bags)
        if (x.id == bagId) b = &x;
    if (!b || slot < 0 || slot >= kInvSize || !b->items[slot]) return;
    uint16_t item = b->items[slot];
    Player& p = me();
    const ItemDef& d = itemDef(item);
    bool potion = d.kind == IK_HPPOT || d.kind == IK_MPPOT;
    bool room = potion;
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
    int slot = slotForKind(itemDef(item).kind);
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

// ------------------------------------------------------------------ networking

void Sim::writePlayer(Writer& w, const Player& p) {
    w.u8(p.active ? 1 : 0);
    w.u8(p.alive ? 1 : 0);
    w.u8(uint8_t(p.cls));
    w.u8(uint8_t(p.level));
    w.f32(p.pos.x);
    w.f32(p.pos.y);
    w.f32(p.aim);
    w.u8(uint8_t((p.moving ? 1 : 0) | (p.atkT > 0 ? 2 : 0)));
    w.u16(uint16_t(std::max(0, p.hp)));
    w.u16(uint16_t(p.maxHp()));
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
    p.hp = r.u16();
    p.netMaxHp = std::max<int>(1, r.u16());
    if (!r.bad) p.target = {x, y};
}

void Sim::netReceive() {
    if (!sock_.isOpen()) return;
    uint8_t buf[2048];
    NetAddr from;
    int n;
    float dtGuess = 1.0f / 60.0f;
    sinceHeard_ += dtGuess;
    while ((n = sock_.recv(from, buf, sizeof(buf))) > 0) {
        Reader r(buf, n);
        if (r.u16() != kMagic) continue;
        uint8_t type = r.u8();
        if (role == Role::Host) {
            if (type == PKT_HELLO) {
                uint8_t ver = r.u8();
                if (ver != kVersion) continue;
                if (!peerConnected || !(from == peer_)) {
                    if (peerConnected && !(from == peer_)) continue;  // only one partner
                    peer_ = from;
                    peerConnected = true;
                    link_.reset();
                    players[1] = Player{};
                    for (const auto& b : bags) sendBag(b);
                    text(me().pos + V2{0, -1}, "НАПАРНИК ПОДКЛЮЧИЛСЯ", V4{0.5f, 1, 1, 1});
                }
                sinceHeard_ = 0;
                Writer w;
                w.u16(kMagic); w.u8(PKT_WELCOME); w.u32(world.seed);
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
                text(me().pos + V2{0, -1}, "НАПАРНИК ВЫШЕЛ", V4{1, 0.6f, 0.4f, 1});
            }
        } else {
            if (!(from == peer_)) continue;
            sinceHeard_ = 0;
            if (type == PKT_WELCOME) {
                uint32_t seed = r.u32();
                if (!worldReady) {
                    world.generate(seed);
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
            text(me().pos + V2{0, -1}, "СВЯЗЬ С НАПАРНИКОМ ПОТЕРЯНА", V4{1, 0.6f, 0.4f, 1});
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
            effect(at, t < enemyDefs().size() ? enemyDefs()[t].size * 0.9f : 1.0f, V4{1, 1, 1, 1}, 0.3f);
            sfx(t == EN_BOSS ? Sfx::KO : Sfx::Thud, t == EN_BOSS ? 1.0f : 0.5f, 1.3f);
            if (me().alive && dist(me().pos, at) < 20) gainXp(xp);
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
            for (int k = 0; k < kInvSize; ++k) b.items[k] = r.u16();
            b.life = 60;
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
            uint8_t cls = r.u8() % CL_COUNT, ab = r.u8();
            if (r.bad) break;
            Player tmp = partner();
            tmp.pos = {x, y};
            tmp.cls = cls;
            if (!tmp.equip[ES_WEAPON]) tmp.equip[ES_WEAPON] = uint16_t(itemId(classDef(cls).weapon, 0));
            partner().aim = a;
            partner().atkT = 0.18f;
            if (ab) archerVolley(tmp, a, 0, true);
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
                if (b.id == bagId && b.items[slot] == item && item) {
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
            if (role == Role::Host && item && !r.bad) spawnBag({x, y}, {item});
            break;
        }
        case E_STUN: {
            float x = r.f32(), y = r.f32(), rad = r.f32(), t = r.f32();
            if (role != Role::Host) break;
            for (auto& e : enemies)
                if (e.type != EN_BOSS && dist(e.pos, {x, y}) < rad) e.stun = t;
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
            static const V4 cols[3] = {{1.0f, 0.55f, 0.15f, 1}, {0.9f, 0.9f, 1.0f, 1}, {1.0f, 0.95f, 0.5f, 1}};
            static const float rad[3] = {2.8f, 3.2f, 6.0f};
            if (k < 3) effect({x, y}, rad[k], cols[k]);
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
        // Enemies near the partner, nearest first, fill the rest of the packet.
        std::vector<std::pair<float, const Enemy*>> near;
        V2 at = partner().active ? partner().pos : me().pos;
        for (const auto& e : enemies) {
            float d = dist(e.pos, at);
            if (d < 22 || e.type == EN_BOSS) near.push_back({d, &e});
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
