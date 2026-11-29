#include "game.h"

#include "../engine/log.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>

namespace {
const V4 kWhite{1, 1, 1, 1};
const V4 kGold{1.0f, 0.82f, 0.3f, 1};
const V4 kGray{0.7f, 0.72f, 0.8f, 1};
const V4 kPanel{0.04f, 0.04f, 0.08f, 0.82f};

float hashf(int x, int y) {
    uint32_t h = uint32_t(x) * 73856093u ^ uint32_t(y) * 19349663u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (h & 0xFFFF) / 65535.0f;
}

int tileTex(uint8_t t, int x, int y) {
    switch (t) {
        case T_DEEP: return TX_WATER;
        case T_SHALLOW: return TX_SHALLOW;
        case T_SAND: return TX_SAND;
        case T_GRASS: return hashf(x, y) < 0.5f ? TX_GRASS : TX_GRASS2;
        case T_FOREST: return TX_FOREST;
        case T_ROCKY: return TX_ROCKY;
        case T_ASH: return TX_ASH;
        case T_STONE: return TX_STONE;
        case T_WALL: return TX_WALL_TOP;
        case T_LAVA: return TX_LAVA;
        case T_DIRT: return TX_DIRT;
        case T_MOSS: return TX_MOSS;
        case T_CRYPT: return TX_CRYPT;
        case T_FORGE: return TX_FORGE;
        case T_COBBLE: return TX_COBBLE;
        default: return TX_GRASS;
    }
}

float tileHeight(uint8_t t) { return t == T_WALL ? 1.0f : 0.0f; }

bool isTailscale(const std::string& ip) {
    unsigned a = 0, b = 0;
    std::sscanf(ip.c_str(), "%u.%u", &a, &b);
    return a == 100 && b >= 64 && b <= 127;
}
}  // namespace

bool Game::init(int w, int h, Audio* audio, bool touchUi, const std::string& dataDir) {
    audio_ = audio;
    touchUi_ = touchUi;
    dataDir_ = dataDir;
    if (!r_.init()) return false;
    r_.resize(w, h);
    atlas_.build();
    sim_.audio = audio;
    account_.load(dataDir_ + "/account.txt");
    std::ifstream f(dataDir_ + "/last_ip.txt");
    std::string ip;
    if (f && std::getline(f, ip) && !ip.empty()) ipText_ = ip;
    return true;
}

void Game::resize(int w, int h) { r_.resize(w, h); }

bool Game::backPressed() {
    bool b = backFlag_;
    backFlag_ = false;
    return b;
}

void Game::saveIp() {
    std::ofstream f(dataDir_ + "/last_ip.txt");
    if (f) f << ipText_ << "\n";
}

void Game::saveAccount() { account_.save(dataDir_ + "/account.txt"); }

void Game::storeChar() {
    Player& p = sim_.me();
    if (!p.active || !p.alive) return;
    CharSave& c = account_.ch;
    c.cls = p.cls; c.level = p.level; c.xp = p.xp; c.totalXp = p.totalXp; c.kills = p.kills;
    c.bossKills = p.bossKills; c.dungeons = p.dungeons; c.hp = p.hp; c.hpPots = p.hpPots; c.mpPots = p.mpPots;
    c.stats = p.stats;
    for (int i = 0; i < ES_COUNT; ++i) c.equip[i] = p.equip[i];
    for (int i = 0; i < kInvSize; ++i) c.inv[i] = p.inv[i];
    account_.hasChar = true;
}

void Game::loadChar() {
    const CharSave& c = account_.ch;
    sim_.spawnLocal(c.cls);
    Player& p = sim_.me();
    p.level = c.level; p.xp = c.xp; p.totalXp = c.totalXp; p.kills = c.kills; p.bossKills = c.bossKills;
    p.dungeons = c.dungeons; p.hpPots = c.hpPots; p.mpPots = c.mpPots; p.stats = c.stats;
    // An item that no longer exists falls back to the starting gear spawnLocal put on.
    for (int i = 0; i < ES_COUNT; ++i) p.equip[i] = validItem(c.equip[i]) ? c.equip[i] : p.equip[i];
    for (int i = 0; i < kInvSize; ++i) p.inv[i] = validItem(c.inv[i]) ? c.inv[i] : 0;
    p.hp = p.maxHp();
    p.mp = float(p.maxMp());
}

void Game::onDeath() {
    Player& p = sim_.me();
    deathFame_ = fameFor(p.totalXp, p.kills, p.bossKills, p.dungeons, p.level);
    account_.fame += deathFame_;
    account_.bestFame = std::max(account_.bestFame, deathFame_);
    account_.deaths++;
    account_.bestLevel[p.cls] = std::max(account_.bestLevel[p.cls], p.level);
    account_.hasChar = false;
    saveAccount();
}

void Game::autoHost(int cls) {
    account_.hasChar = false;
    if (cls >= 0) account_.unlocked |= 1u << cls;
    doAction(A_PLAY);
    if (cls >= 0) doAction(A_CLASS0 + cls);
}

void Game::autoJoin(const std::string& ip, int cls) {
    ipText_ = ip;
    autoClass_ = cls;
    doAction(A_CONNECT);
}

// ------------------------------------------------------------------ input

void Game::key(GKey k, bool down) {
    bool was = keys_[int(k)];
    keys_[int(k)] = down;
    if (!down || was) return;
    switch (k) {
        case GKey::Ability: abilityQueued_ = true; break;
        case GKey::HpPot: hpQueued_ = true; break;
        case GKey::MpPot: mpQueued_ = true; break;
        case GKey::Inventory: if (screen_ == Screen::Play) taps_.push_back(A_INV); break;
        case GKey::Hub: if (screen_ == Screen::Play) taps_.push_back(A_HUB); break;
        case GKey::Dev: if (dev_ && screen_ == Screen::Play) taps_.push_back(A_DEV); break;
        case GKey::Enter: if (screen_ == Screen::Play) taps_.push_back(sim_.world.kind == MAP_HUB && !sim_.portalAt(sim_.me().pos, 1.2f) ? A_VAULT : A_ENTER); break;
        case GKey::Backspace: if (screen_ == Screen::Connect) taps_.push_back(A_KEYDEL); break;
        case GKey::Confirm:
            if (screen_ == Screen::Title) taps_.push_back(menuCursor_ == 0 ? A_PLAY : menuCursor_ == 1 ? A_JOIN : A_QUIT);
            else if (screen_ == Screen::Connect) taps_.push_back(A_CONNECT);
            break;
        case GKey::Up: if (screen_ == Screen::Title) menuCursor_ = (menuCursor_ + 2) % 3; break;
        case GKey::Down: if (screen_ == Screen::Title) menuCursor_ = (menuCursor_ + 1) % 3; break;
        case GKey::Back:
            if (screen_ == Screen::Play) {
                if (devOpen_) devOpen_ = false;
                else if (invOpen_) invOpen_ = false;
                else taps_.push_back(A_PAUSE);
            } else if (screen_ == Screen::Title) {
                backFlag_ = true;
            } else {
                taps_.push_back(A_BACK);
            }
            break;
        default: break;
    }
}

void Game::textInput(char c) {
    if (screen_ != Screen::Connect) return;
    if (c >= '0' && c <= '9') taps_.push_back(A_KEY0 + (c - '0'));
    else if (c == '.') taps_.push_back(A_KEYDOT);
}

void Game::mouse(float x, float y, bool down) {
    mouseX_ = x;
    mouseY_ = y;
    if (down && !mouseDown_) {
        mouseUi_ = false;
        for (const auto& b : ui_)
            if (x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h) {
                taps_.push_back(b.action);
                mouseUi_ = true;
                break;
            }
    }
    mouseDown_ = down;
}

void Game::touch(int id, float x, float y, TouchAction a) {
    if (a == TouchAction::Up) {
        touches_.erase(id);
        return;
    }
    if (a == TouchAction::Move) {
        auto it = touches_.find(id);
        if (it != touches_.end()) { it->second.x = x; it->second.y = y; }
        return;
    }
    TouchPt t{x, y, x, y, 0, 0};
    for (const auto& b : ui_)
        if (x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h) {
            taps_.push_back(b.action);
            t.role = 3;
            t.action = b.action;
            touches_[id] = t;
            return;
        }
    if (screen_ == Screen::Play && !paused_ && !devOpen_ && sim_.me().alive) {
        float w = float(r_.width());
        if (x < w * 0.45f) t.role = 1;
        else if (!invOpen_) t.role = 2;
    }
    touches_[id] = t;
}

bool Game::isHeld(int action) const {
    for (const auto& kv : touches_)
        if (kv.second.role == 3 && kv.second.action == action) return true;
    return false;
}

V2 Game::screenToGround(float sx, float sy) const {
    float w = float(r_.width()), h = float(r_.height());
    float nx = sx / w * 2 - 1, ny = 1 - sy / h * 2;
    float th = std::tan(22.5f * DEG);
    V3 fwd = normalize(camTarget_ - camPos_);
    V3 up = cross(camRight_, fwd);
    V3 dir = normalize(fwd + camRight_ * (nx * th * (w / h)) + up * (ny * th));
    if (dir.y > -1e-4f) return {camTarget_.x, camTarget_.z};
    float t = -camPos_.y / dir.y;
    V3 p = camPos_ + dir * t;
    return {p.x, p.z};
}

bool Game::worldToScreen(V3 p, float& sx, float& sy) const {
    const float* m = vp_.m;
    float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
    float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
    float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
    if (w <= 0.01f) return false;
    sx = (x / w * 0.5f + 0.5f) * r_.width();
    sy = (0.5f - y / w * 0.5f) * r_.height();
    return true;
}

SimInput Game::gatherInput() {
    SimInput in;
    Player& p = sim_.me();
    float w = float(r_.width()), h = float(r_.height());
    V2 right{std::cos(yaw_), std::sin(yaw_)}, fwd{std::sin(yaw_), -std::cos(yaw_)};
    auto toWorld = [&](float dx, float dy) { return right * dx + fwd * dy; };

    float kx = (keys_[int(GKey::Right)] ? 1.0f : 0.0f) - (keys_[int(GKey::Left)] ? 1.0f : 0.0f);
    float ky = (keys_[int(GKey::Up)] ? 1.0f : 0.0f) - (keys_[int(GKey::Down)] ? 1.0f : 0.0f);
    V2 mv = toWorld(kx, ky);
    float stickR = h * 0.12f;
    bool aimTouch = false;
    float aimLen = 0;
    for (const auto& kv : touches_) {
        const TouchPt& t = kv.second;
        if (t.role == 1) {
            float dx = (t.x - t.sx) / stickR, dy = -(t.y - t.sy) / stickR;
            float l = std::hypot(dx, dy);
            if (l > 1) { dx /= l; dy /= l; }
            if (l > 0.15f) mv = toWorld(dx, dy);
        } else if (t.role == 2) {
            aimTouch = true;
            float dx = t.x - t.sx, dy = -(t.y - t.sy);
            aimLen = std::hypot(dx, dy);
            if (aimLen > h * 0.02f) {
                V2 d = toWorld(dx, dy);
                in.aim = std::atan2(d.y, d.x);
            } else {
                // Tap-and-hold without dragging aims at the nearest enemy.
                float best = 9;
                in.aim = p.aim;
                for (const auto& e : sim_.enemies) {
                    float d = std::hypot(e.pos.x - p.pos.x, e.pos.y - p.pos.y);
                    if (d < best) { best = d; in.aim = std::atan2(e.pos.y - p.pos.y, e.pos.x - p.pos.x); }
                }
            }
            in.fire = true;
        }
    }
    in.move = mv;
    V2 mouseGround = screenToGround(mouseX_, mouseY_);
    if (!aimTouch && mouseDown_ && !mouseUi_ && !invOpen_) {
        in.fire = true;
        in.aim = std::atan2(mouseGround.y - p.pos.y, mouseGround.x - p.pos.x);
    }
    if (!in.fire) in.aim = p.aim;
    in.ability = abilityQueued_;
    if (touchUi_ && !mouseDown_) {
        float d = aimTouch ? clampf(aimLen / (h * 0.15f) * 7.0f, 2.5f, 7.0f) : 5.0f;
        float a = aimTouch || in.fire ? in.aim : p.aim;
        // Without an aim drag, cast toward the nearest enemy.
        if (!aimTouch) {
            float best = 9;
            for (const auto& e : sim_.enemies) {
                float dd = std::hypot(e.pos.x - p.pos.x, e.pos.y - p.pos.y);
                if (dd < best) { best = dd; a = std::atan2(e.pos.y - p.pos.y, e.pos.x - p.pos.x); d = std::max(2.5f, dd); }
            }
        }
        in.abilityTarget = p.pos + V2{std::cos(a), std::sin(a)} * d;
        if (in.ability && !in.fire) in.aim = a;
    } else {
        in.abilityTarget = mouseGround;
        if (in.ability && !in.fire) in.aim = std::atan2(mouseGround.y - p.pos.y, mouseGround.x - p.pos.x);
    }
    in.hpPot = hpQueued_;
    in.mpPot = mpQueued_;
    abilityQueued_ = hpQueued_ = mpQueued_ = false;
    (void)w;
    return in;
}

SimInput Game::botInput() {
    SimInput in;
    Player& p = sim_.me();
    float dt = 1.0f / 60.0f;
    botT_ -= dt;
    botLootT_ -= dt;
    auto wants = [&](uint16_t it) {
        const ItemDef& d = itemDef(it);
        if (d.cat == IC_HPPOT || d.cat == IC_MPPOT || d.cat == IC_STATPOT) return true;
        int s = slotForItem(it);
        return s >= 0 && canEquip(p.cls, it, s) &&
               (d.unique || d.tier > itemDef(p.equip[s]).tier || !p.equip[s]);
    };
    // In town: walk into the realm portal.
    if (sim_.world.kind == MAP_HUB) {
        for (const auto& pt : sim_.portals) {
            V2 to{pt.pos.x - p.pos.x, pt.pos.y - p.pos.y};
            float l = std::hypot(to.x, to.y);
            if (l < 1.0f) { if (botT_ <= 0) { botT_ = 1; taps_.push_back(A_ENTER); } }
            else in.move = to * (1.0f / l);
            break;
        }
        return in;
    }
    // Take dungeon portals when strong enough, leave finished dungeons.
    if (Portal* pt = sim_.portalAt(p.pos, 6.0f)) {
        bool go = (pt->kind == MAP_DUNGEON && p.level >= 4 + pt->dungeon * 4) || pt->kind == MAP_HUB;
        if (go && sim_.role == Role::Host) {
            V2 to{pt->pos.x - p.pos.x, pt->pos.y - p.pos.y};
            float l = std::hypot(to.x, to.y);
            if (l < 1.0f) { if (botT_ <= 0) { botT_ = 1; taps_.push_back(A_ENTER); } }
            else { in.move = to * (1.0f / l); return in; }
        }
    }
    const Enemy* tgt = nullptr;
    float best = 11;
    for (const auto& e : sim_.enemies) {
        float d = std::hypot(e.pos.x - p.pos.x, e.pos.y - p.pos.y);
        if (d < best) { best = d; tgt = &e; }
    }
    if (tgt) {
        V2 to{tgt->pos.x - p.pos.x, tgt->pos.y - p.pos.y};
        V2 dir = to * (1.0f / std::max(best, 0.01f));
        int wt = classDef(p.cls).weapon;
        float want = wt == WT_SWORD || wt == WT_DAGGER ? 2.6f : wt == WT_SPEAR ? 3.4f : 5.5f;
        V2 strafe{-dir.y, dir.x};
        if (std::sin(frameNo_ * 0.02f) < 0) strafe = strafe * -1.0f;
        in.move = (best > want + 1 ? dir : best < want - 1 ? dir * -1.0f : V2{0, 0}) + strafe * 0.7f;
        in.aim = std::atan2(to.y, to.x);
        in.fire = true;
        in.abilityTarget = tgt->pos;
        in.ability = p.mp >= p.maxMp() * 0.9f;
    } else if (sim_.world.kind == MAP_DUNGEON) {
        // Breadth-first search over walkable tiles toward the boss room.
        const World& wd = sim_.world;
        int sx = int(p.pos.x), sy = int(p.pos.y), tx = int(wd.boss.x), ty = int(wd.boss.y);
        std::vector<int> prev(size_t(wd.n) * wd.n, -1);
        std::vector<int> q;
        q.push_back(wd.idx(sx, sy));
        prev[wd.idx(sx, sy)] = wd.idx(sx, sy);
        for (size_t qi = 0; qi < q.size(); ++qi) {
            int c = q[qi], cx = c % wd.n, cy = c / wd.n;
            if (cx == tx && cy == ty) break;
            const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; ++k) {
                int nx = cx + dx[k], ny = cy + dy[k];
                if (!wd.inside(nx, ny) || wd.blocksWalk(nx, ny)) continue;
                int ni = wd.idx(nx, ny);
                if (prev[ni] >= 0) continue;
                prev[ni] = c;
                q.push_back(ni);
            }
        }
        int t = wd.idx(tx, ty);
        if (prev[t] >= 0) {
            // Walk back to find the step a few tiles ahead of us.
            std::vector<int> path;
            for (int c = t; c != prev[c]; c = prev[c]) path.push_back(c);
            int step = path.empty() ? t : path[std::max(0, int(path.size()) - 2)];
            V2 goal{step % wd.n + 0.5f, step / wd.n + 0.5f};
            V2 to{goal.x - p.pos.x, goal.y - p.pos.y};
            float l = std::hypot(to.x, to.y);
            if (l > 0.05f) in.move = to * (1.0f / l);
        }
        in.aim = p.aim;
    } else {
        if (botT_ <= 0) {
            botT_ = 3;
            V2 c = sim_.world.boss;
            V2 toC{c.x - p.pos.x, c.y - p.pos.y};
            float l = std::hypot(toC.x, toC.y);
            int zone = sim_.world.zoneAt(p.pos.x, p.pos.y);
            bool deeper = sim_.world.kind == MAP_DUNGEON || p.level >= (4 - std::min(zone, 4)) * 4 + 2;
            float a = botRng_.range(0, 2 * PI);
            botWander_ = V2{std::cos(a), std::sin(a)} * 0.6f;
            if (deeper && l > 1) botWander_ = botWander_ + toC * (0.8f / l);
        }
        in.move = botWander_;
        in.aim = p.aim;
    }
    in.hpPot = p.hp < p.maxHp() * 0.45f;
    if (botLootT_ <= 0) {
        botLootT_ = 0.4f;
        if (Bag* b = sim_.bagAt(p.pos, 0.9f)) {
            for (int k = 0; k < kInvSize; ++k)
                if (b->items[k] && wants(b->items[k])) { sim_.takeFromBag(b->id, k); break; }
        }
        for (int k = 0; k < kInvSize; ++k) {
            uint16_t it = p.inv[k];
            if (!it) continue;
            const ItemDef& d = itemDef(it);
            int s2 = slotForItem(it);
            if (d.cat == IC_STATPOT) { sim_.useInvItem(k); if (p.inv[k]) sim_.dropItem(k); }
            else if (s2 >= 0 && canEquip(p.cls, it, s2) && (d.unique || d.tier > itemDef(p.equip[s2]).tier)) sim_.useInvItem(k);
            else sim_.dropItem(k);
        }
    }
    if (!tgt || best > 7) {
        for (const auto& b : sim_.bags) {
            if (!sim_.canSee(b)) continue;
            float d = std::hypot(b.pos.x - p.pos.x, b.pos.y - p.pos.y);
            bool useful = false;
            for (int k = 0; k < kInvSize; ++k) useful |= b.items[k] && wants(b.items[k]);
            if (useful && d < 8 && d > 0.3f) { in.move = V2{b.pos.x - p.pos.x, b.pos.y - p.pos.y} * (1.0f / d); break; }
        }
    }
    return in;
}

// ------------------------------------------------------------------ actions & update

void Game::doAction(int a) {
    if (a != A_NONE && audio_ && a != A_ROTL && a != A_ROTR) audio_->play(Sfx::Select, 0.4f);
    if (a >= A_KEY0 && a < A_KEY0 + 10) {
        if (ipText_.size() < 21) ipText_ += char('0' + (a - A_KEY0));
        return;
    }
    if (a >= A_CLASS0 && a < A_CLASS0 + CL_COUNT) {
        if (!sim_.worldReady) return;
        int cls = a - A_CLASS0;
        if (!account_.isUnlocked(cls)) return;
        sim_.spawnLocal(cls);
        deathHandled_ = false;
        storeChar();
        saveAccount();
        screen_ = Screen::Play;
        paused_ = invOpen_ = false;
        camTarget_ = {sim_.me().pos.x, 0, sim_.me().pos.y};
        return;
    }
    if (a >= A_LOOT0 && a < A_LOOT0 + 8) {
        if (Bag* b = sim_.bagAt(sim_.me().pos, 0.9f)) sim_.takeFromBag(b->id, a - A_LOOT0);
        return;
    }
    if (a >= A_VSLOT0 && a < A_VSLOT0 + kVaultSize) {
        uint16_t& v = account_.vault[a - A_VSLOT0];
        Player& p = sim_.me();
        for (int k = 0; k < kInvSize && v; ++k)
            if (!p.inv[k]) { p.inv[k] = v; v = 0; }
        storeChar();
        saveAccount();
        return;
    }
    if (a >= A_VINV0 && a < A_VINV0 + kInvSize) {
        Player& p = sim_.me();
        uint16_t& it = p.inv[a - A_VINV0];
        for (int k = 0; k < kVaultSize && it; ++k)
            if (!account_.vault[k]) { account_.vault[k] = it; it = 0; }
        storeChar();
        saveAccount();
        return;
    }
    if (a >= A_DEV && a < A_END) {
        devCommand(a);
        return;
    }
    if (a >= A_EQSLOT0 && a < A_EQSLOT0 + ES_COUNT) return;
    if (a >= A_INVSLOT0 && a < A_INVSLOT0 + 8) {
        int k = a - A_INVSLOT0;
        if (selInv_ == k) { sim_.useInvItem(k); selInv_ = -1; }
        else selInv_ = sim_.me().inv[k] ? k : -1;
        return;
    }
    switch (a) {
        case A_PLAY:
            joining_ = false;
            sim_.startHost(uint32_t(std::time(nullptr)) ^ uint32_t(frameNo_ * 2654435761u));
            meshesBuilt_ = false;
            screen_ = Screen::ClassSelect;
            if (account_.hasChar) {
                loadChar();
                deathHandled_ = false;
                screen_ = Screen::Play;
            }
            break;
        case A_JOIN:
            screen_ = Screen::Connect;
            status_.clear();
            break;
        case A_QUIT: quit_ = true; break;
        case A_BACK:
            if (screen_ == Screen::Connecting) sim_.shutdown();
            if (screen_ == Screen::ClassSelect && sim_.me().active && sim_.me().alive) { screen_ = Screen::Play; break; }
            sim_.shutdown();
            screen_ = Screen::Title;
            break;
        case A_CONNECT:
            saveIp();
            meshesBuilt_ = false;
            if (sim_.startClient(ipText_)) {
                joining_ = true;
                screen_ = Screen::Connecting;
                connectT_ = 0;
                status_.clear();
            } else {
                status_ = "НЕВЕРНЫЙ АДРЕС";
            }
            break;
        case A_KEYDOT: if (ipText_.size() < 21) ipText_ += '.'; break;
        case A_KEYDEL: if (!ipText_.empty()) ipText_.pop_back(); break;
        case A_PAUSE: paused_ = !paused_; break;
        case A_RESUME: paused_ = false; break;
        case A_MENU:
            storeChar();
            saveAccount();
            sim_.shutdown();
            paused_ = invOpen_ = false;
            screen_ = Screen::Title;
            break;
        case A_INV: invOpen_ = !invOpen_; vaultOpen_ = false; selInv_ = -1; break;
        case A_HPPOT: hpQueued_ = true; break;
        case A_MPPOT: mpQueued_ = true; break;
        case A_ABILITY: abilityQueued_ = true; break;
        case A_EQUIP: if (selInv_ >= 0) { sim_.useInvItem(selInv_); selInv_ = -1; } break;
        case A_DROP: if (selInv_ >= 0) { sim_.dropItem(selInv_); selInv_ = -1; } break;
        case A_NEWHERO: screen_ = Screen::ClassSelect; invOpen_ = vaultOpen_ = false; break;
        case A_ENTER:
            if (Portal* pt = sim_.portalAt(sim_.me().pos, 1.2f)) {
                storeChar();
                saveAccount();
                sim_.enterPortal(pt->id);
            }
            break;
        case A_HUB:
            storeChar();
            saveAccount();
            sim_.goHub();
            break;
        case A_VAULT: vaultOpen_ = !vaultOpen_; invOpen_ = false; break;
        default: break;
    }
}

void Game::frame(double dt) {
    if (dt > 0) fps_ += (float(1.0 / dt) - fps_) * 0.05f;
    acc_ += std::min(dt, 0.1) * (devSlow_ ? 0.25 : 1.0);
    int steps = 0;
    while (acc_ >= 1.0 / 60.0 && steps < 4) {
        tick();
        acc_ -= 1.0 / 60.0;
        ++steps;
    }
    if (steps == 4) acc_ = 0;
    render();
}

void Game::tick() {
    ++frameNo_;
    const float dt = 1.0f / 60.0f;
    std::vector<int> taps;
    taps.swap(taps_);
    for (int t : taps) doAction(t);

    if (keys_[int(GKey::RotL)] || isHeld(A_ROTL)) yaw_ -= 1.8f * dt;
    if (keys_[int(GKey::RotR)] || isHeld(A_ROTR)) yaw_ += 1.8f * dt;

    if (screen_ == Screen::Connecting) {
        connectT_ += dt;
        sim_.update(dt, SimInput{});
        if (sim_.worldReady) {
            screen_ = Screen::ClassSelect;
            if (autoClass_ >= 0) {
                account_.unlocked |= 1u << autoClass_;
                doAction(A_CLASS0 + autoClass_);
            } else if (account_.hasChar) {
                loadChar();
                deathHandled_ = false;
                screen_ = Screen::Play;
            }
        } else if (connectT_ > 10) {
            sim_.shutdown();
            status_ = "НЕ УДАЛОСЬ ПОДКЛЮЧИТЬСЯ";
            screen_ = Screen::Connect;
        }
        return;
    }
    if (screen_ == Screen::ClassSelect || screen_ == Screen::Play) {
        if (sim_.worldReady && (!meshesBuilt_ || builtMapVersion_ != sim_.mapVersion)) {
            buildWorldMeshes();
            builtMapVersion_ = sim_.mapVersion;
            vaultOpen_ = false;
            camTarget_ = {sim_.me().pos.x, 0, sim_.me().pos.y};
        }
        Player& me = sim_.me();
        if (screen_ == Screen::Play && me.active) {
            if (me.alive) {
                saveT_ += dt;
                if (saveT_ > 20) {
                    saveT_ = 0;
                    storeChar();
                    saveAccount();
                }
                for (int c = 0; c < CL_COUNT; ++c) {
                    const ClassDef& cd = classDef(c);
                    if (cd.unlockFrom == me.cls && me.level >= cd.unlockLevel && !account_.isUnlocked(c)) {
                        account_.unlocked |= 1u << c;
                        unlockMsg_ = "ОТКРЫТ НОВЫЙ КЛАСС: " + cd.name;
                        unlockT_ = 4;
                        saveAccount();
                    }
                }
            } else if (!deathHandled_) {
                deathHandled_ = true;
                onDeath();
            }
        }
        unlockT_ = std::max(0.0f, unlockT_ - dt);
        bool solo = sim_.role == Role::Host && !sim_.peerConnected;
        if ((paused_ || devOpen_) && solo) return;
        SimInput in;
        if (screen_ == Screen::Play && sim_.me().alive) in = bot_ ? botInput() : gatherInput();
        else abilityQueued_ = hpQueued_ = mpQueued_ = false;
        if (invOpen_ || devOpen_) in.fire = false;
        sim_.update(dt, in);
        if (sim_.debugStrong) {
            if (frameNo_ == 2700) sim_.debugKillBoss();
            if (frameNo_ % 300 == 0) {
                int vis = 0, own = 0;
                for (const auto& b : sim_.bags) {
                    vis += sim_.canSee(b);
                    own += b.owner == sim_.local;
                }
                LOGI("frame %d: bags total=%zu visible=%d mine=%d", frameNo_, sim_.bags.size(), vis, own);
            }
        }
        if (sim_.role == Role::Client && sim_.connectionLost) {
            sim_.shutdown();
            status_ = "СВЯЗЬ С ХОСТОМ ПОТЕРЯНА";
            screen_ = Screen::Connect;
        }
    }
}

// ------------------------------------------------------------------ world meshes

void Game::buildWorldMeshes() {
    for (auto& c : chunks_) destroyTexMesh(c);
    chunks_.clear();
    chunkCenter_.clear();
    const World& wd = sim_.world;
    const int CS = 16;
    auto quad = [](std::vector<TexVert>& v, V3 a, V3 b, V3 c, V3 d, const UvRect& uv, float sh) {
        TexVert A{a.x, a.y, a.z, uv.u0, uv.v1, sh, sh, sh, 1}, B{b.x, b.y, b.z, uv.u1, uv.v1, sh, sh, sh, 1};
        TexVert C{c.x, c.y, c.z, uv.u1, uv.v0, sh, sh, sh, 1}, D{d.x, d.y, d.z, uv.u0, uv.v0, sh, sh, sh, 1};
        v.insert(v.end(), {A, B, C, A, C, D});
    };
    for (int cy = 0; cy < wd.n; cy += CS)
        for (int cx = 0; cx < wd.n; cx += CS) {
            std::vector<TexVert> v;
            for (int y = cy; y < cy + CS && y < wd.n; ++y)
                for (int x = cx; x < cx + CS && x < wd.n; ++x) {
                    uint8_t t = wd.tileAt(x, y);
                    float hgt = tileHeight(t);
                    float sh = 0.9f + 0.1f * hashf(x, y);
                    if (t == T_WALL) {
                        sh *= (wd.wallTint.x + wd.wallTint.y + wd.wallTint.z) / 3.0f;
                        bool interior = true;
                        for (int oy = -1; oy <= 1 && interior; ++oy)
                            for (int ox = -1; ox <= 1 && interior; ++ox)
                                if (wd.inside(x + ox, y + oy) && wd.tileAt(x + ox, y + oy) != T_WALL) interior = false;
                        if (interior && wd.kind != MAP_REALM) sh *= 0.18f;
                    }
                    const UvRect& uv = atlas_.tile[tileTex(t, x, y)];
                    float fx = float(x), fz = float(y);
                    quad(v, {fx, hgt, fz + 1}, {fx + 1, hgt, fz + 1}, {fx + 1, hgt, fz}, {fx, hgt, fz}, uv, sh);
                    // Vertical faces toward lower neighbours give the terrain its depth.
                    const int nx[4] = {0, 1, 0, -1}, ny[4] = {1, 0, -1, 0};
                    for (int k = 0; k < 4; ++k) {
                        uint8_t nt = wd.tileAt(x + nx[k], y + ny[k]);
                        float nh = tileHeight(nt);
                        if (nh >= hgt) continue;
                        const UvRect& suv = t == T_WALL ? atlas_.tile[TX_WALL_SIDE] : uv;
                        float s = (k == 0 ? 0.8f : k == 2 ? 0.55f : 0.68f) * sh;
                        V3 p0, p1;
                        if (k == 0) { p0 = {fx, 0, fz + 1}; p1 = {fx + 1, 0, fz + 1}; }
                        else if (k == 1) { p0 = {fx + 1, 0, fz + 1}; p1 = {fx + 1, 0, fz}; }
                        else if (k == 2) { p0 = {fx + 1, 0, fz}; p1 = {fx, 0, fz}; }
                        else { p0 = {fx, 0, fz}; p1 = {fx, 0, fz + 1}; }
                        quad(v, {p0.x, nh, p0.z}, {p1.x, nh, p1.z}, {p1.x, hgt, p1.z}, {p0.x, hgt, p0.z}, suv, s);
                    }
                }
            chunks_.push_back(makeTexMesh(v));
            chunkCenter_.push_back({cx + CS * 0.5f, cy + CS * 0.5f});
        }
    std::vector<unsigned char> px(size_t(wd.n) * wd.n * 4);
    for (int y = 0; y < wd.n; ++y)
        for (int x = 0; x < wd.n; ++x) {
            uint8_t t = wd.tileAt(x, y);
            V4 c = atlas_.tileColor[tileTex(t, x, y)];
            uint8_t d = wd.deco[wd.idx(x, y)];
            float m = (d == D_TREE || d == D_PINE) ? 0.6f : d == D_ROCK ? 0.8f : 1.0f;
            unsigned char* p = &px[(size_t(y) * wd.n + x) * 4];
            p[0] = (unsigned char)(c.x * m * 255);
            p[1] = (unsigned char)(c.y * m * 255);
            p[2] = (unsigned char)(c.z * m * 255);
            p[3] = 255;
        }
    if (minimap_) glDeleteTextures(1, &minimap_);
    minimap_ = createTextureRGBA(wd.n, wd.n, px.data(), true);
    meshesBuilt_ = true;
}

// ------------------------------------------------------------------ sprites

void Game::billboard(std::vector<TexVert>& out, V3 base, float w, float h, SpriteId s, bool flip, V4 col) {
    const UvRect& uv = atlas_.sprite[s];
    float u0 = flip ? uv.u1 : uv.u0, u1 = flip ? uv.u0 : uv.u1;
    V3 a = base - camRight_ * (w * 0.5f), b = base + camRight_ * (w * 0.5f);
    V3 c = b + camUpB_ * h, d = a + camUpB_ * h;
    TexVert A{a.x, a.y, a.z, u0, uv.v1, col.x, col.y, col.z, col.w}, B{b.x, b.y, b.z, u1, uv.v1, col.x, col.y, col.z, col.w};
    TexVert C{c.x, c.y, c.z, u1, uv.v0, col.x, col.y, col.z, col.w}, D{d.x, d.y, d.z, u0, uv.v0, col.x, col.y, col.z, col.w};
    out.insert(out.end(), {A, B, C, A, C, D});
}

void Game::rotatedSprite(std::vector<TexVert>& out, V3 c, float size, SpriteId s, V2 vel, V4 col) {
    const UvRect& uv = atlas_.sprite[s];
    V3 fwd3{std::sin(yaw_), 0, -std::cos(yaw_)};
    float sx = vel.x * camRight_.x + vel.y * camRight_.z;
    float sy = vel.x * fwd3.x + vel.y * fwd3.z;
    float a = std::atan2(sy, sx);
    float ca = std::cos(a), sa = std::sin(a), hs = size * 0.5f;
    auto corner = [&](float lx, float ly, float u, float v) {
        V3 p = c + camRight_ * (lx * ca - ly * sa) + camUpB_ * (lx * sa + ly * ca);
        return TexVert{p.x, p.y, p.z, u, v, col.x, col.y, col.z, col.w};
    };
    TexVert A = corner(-hs, -hs, uv.u0, uv.v1), B = corner(hs, -hs, uv.u1, uv.v1);
    TexVert C = corner(hs, hs, uv.u1, uv.v0), D = corner(-hs, hs, uv.u0, uv.v0);
    out.insert(out.end(), {A, B, C, A, C, D});
}

void Game::renderWorld() {
    float w = float(r_.width()), h = float(r_.height());
    Lighting L;
    L.fogColor = {0.02f, 0.02f, 0.05f};
    L.fogDensity = 0.012f;
    r_.setLighting(L);
    r_.beginFrame();
    if (!sim_.worldReady || !meshesBuilt_) return;

    Player& p = sim_.me();
    V3 want{p.pos.x, 0, p.pos.y};
    if (!p.active) want = {sim_.world.spawn.x, 0, sim_.world.spawn.y};
    camTarget_ = lerp3(camTarget_, want, 0.2f);
    float aspect = w / h;
    // Straight-down perspective: everything at ground level gets one uniform, integer pixel scale,
    // only tall things (walls) show depth.
    const float fov = 45 * DEG;
    float tilesTall = aspect < 1.2f ? 20.0f : 15.0f;
    float tilePx = std::max(8.0f, std::floor(h / tilesTall / 8.0f) * 8.0f);
    float dist = h / (2.0f * std::tan(fov * 0.5f) * tilePx);
    V3 fwd3{std::sin(yaw_), 0, -std::cos(yaw_)};
    camRight_ = {std::cos(yaw_), 0, std::sin(yaw_)};
    camFwd_ = fwd3;
    camPos_ = camTarget_ + V3{0, dist, 0};
    camUpB_ = fwd3;
    M4 view = lookAt(camPos_, camTarget_, fwd3);
    M4 proj = perspective(fov, aspect, 0.5f, dist + 10.0f);
    vp_ = proj * view;
    r_.setCamera(view, proj, camPos_);

    for (size_t i = 0; i < chunks_.size(); ++i) {
        float dx = chunkCenter_[i].x - camTarget_.x, dz = chunkCenter_[i].y - camTarget_.z;
        if (dx * dx + dz * dz < 34 * 34) r_.drawTexMesh(chunks_[i], atlas_.tex);
    }

    std::vector<TexVert> spr;
    std::vector<Point3D> shadows, glow;
    // Flat sprites are lifted slightly by screen position so lower ones overlap higher ones.
    auto layer = [&](float x, float z) {
        float down = -((x - camTarget_.x) * fwd3.x + (z - camTarget_.z) * fwd3.z);
        return 0.03f + 0.2f * clampf(0.5f + down / 40.0f, 0, 1);
    };
    const World& wd = sim_.world;
    int cx = int(camTarget_.x), cz = int(camTarget_.z), R = 18;
    for (int y = cz - R; y <= cz + R; ++y)
        for (int x = cx - R; x <= cx + R; ++x) {
            if (!wd.inside(x, y)) continue;
            uint8_t d = wd.deco[wd.idx(x, y)];
            if (!d) continue;
            float fx = x + 0.5f, fz = y + 0.5f;
            V3 base = V3{fx, layer(fx, fz), fz} - fwd3 * 0.45f;
            switch (d) {
                case D_TREE: billboard(spr, base, 1.9f, 1.9f, SP_TREE, false, kWhite); break;
                case D_PINE: billboard(spr, base, 2.0f, 2.0f, SP_PINE, false, kWhite); break;
                case D_ROCK: billboard(spr, base, 1.25f, 1.25f, SP_ROCK, false, kWhite); break;
                case D_BUSH: billboard(spr, base, 1.0f, 1.0f, SP_BUSH, false, kWhite); break;
                case D_FLOWER: billboard(spr, base, 0.8f, 0.8f, SP_FLOWER, false, kWhite); break;
                case D_TORCH:
                    billboard(spr, base, 0.9f, 0.9f, SP_TORCH, false, kWhite);
                    glow.push_back({V3{fx, 0.45f, fz} + fwd3 * 0.3f, V4{1, 0.6f, 0.2f, 0.35f + 0.1f * std::sin(frameNo_ * 0.2f + x)}, 0.9f});
                    break;
                case D_BONES: billboard(spr, base, 0.9f, 0.9f, SP_BONES, false, kWhite); break;
                case D_FOUNTAIN: billboard(spr, base - fwd3 * 0.3f, 2.4f, 2.4f, SP_FOUNTAIN, false, kWhite); break;
                case D_CHEST: billboard(spr, base, 1.4f, 1.4f, SP_CHEST, false, kWhite); break;
                default: break;
            }
            if (d == D_TREE || d == D_PINE)
                shadows.push_back({V3{fx, 0.01f, fz}, V4{0, 0, 0, 0.3f}, 0.9f});
        }
    for (const auto& pt : sim_.portals) {
        float pulse = 1.0f + 0.06f * std::sin(frameNo_ * 0.12f + pt.id);
        SpriteId ps = pt.kind == MAP_DUNGEON ? SP_PORTAL2 : SP_PORTAL;
        V3 base = V3{pt.pos.x, layer(pt.pos.x, pt.pos.y), pt.pos.y} - fwd3 * 0.7f;
        billboard(spr, base, 1.6f * pulse, 1.6f * pulse, ps, false, kWhite);
        V4 gc = pt.kind == MAP_DUNGEON ? V4{1, 0.5f, 0.2f, 0.4f} : V4{0.7f, 0.3f, 1, 0.4f};
        glow.push_back({V3{pt.pos.x, 0.4f, pt.pos.y}, gc, 1.6f});
    }
    for (const auto& z : sim_.zones) {
        V3 base = V3{z.pos.x, layer(z.pos.x, z.pos.y), z.pos.y} - fwd3 * 0.4f;
        switch (z.kind) {
            case ZK_TRAP: billboard(spr, base, 0.9f, 0.9f, SP_I_TRAP, false, kWhite); break;
            case ZK_BOMB: billboard(spr, base, 0.9f, 0.9f, SP_I_BOMB, false, V4{1.5f, 1.2f, 1.2f, 1}); break;
            case ZK_TURRET: billboard(spr, base, 1.2f, 1.2f, SP_TURRET, false, kWhite); break;
            case ZK_BANNER:
                billboard(spr, base - fwd3 * 0.2f, 1.4f, 1.4f, SP_I_BANNER, false, kWhite);
                for (int i = 0; i < 24; ++i) {
                    float a = i * 2 * PI / 24 + frameNo_ * 0.01f;
                    glow.push_back({V3{z.pos.x + std::cos(a) * z.r, 0.42f, z.pos.y + std::sin(a) * z.r}, V4{1, 0.9f, 0.4f, 0.4f}, 0.2f});
                }
                break;
            case ZK_POISON:
                for (int i = 0; i < 14; ++i) {
                    float a = i * 2.4f + z.t * 0.6f, rr = z.r * (0.3f + 0.7f * float((i * 37) % 10) / 10.0f);
                    glow.push_back({V3{z.pos.x + std::cos(a) * rr, 0.42f, z.pos.y + std::sin(a) * rr}, V4{0.4f, 1, 0.3f, 0.35f}, 0.9f});
                }
                break;
            case ZK_SPIRITS:
                for (int k = 0; k < 3; ++k) {
                    float a = z.t * 3.0f + k * 2 * PI / 3;
                    V2 o = z.pos + V2{std::cos(a), std::sin(a)} * z.r;
                    billboard(spr, V3{o.x, 0.35f, o.y} - fwd3 * 0.3f, 0.8f, 0.8f, SP_SPIRIT, false, kWhite);
                    glow.push_back({V3{o.x, 0.42f, o.y}, V4{0.5f, 0.9f, 1, 0.4f}, 0.7f});
                }
                break;
        }
    }
    for (const auto& b : sim_.bags) {
        if (!sim_.canSee(b)) continue;
        SpriteId s = SpriteId(SP_BAG_BROWN + bagSpriteCell(b.tier));
        float bob = std::sin(frameNo_ * 0.08f + b.id) * 0.05f;
        V3 base = V3{b.pos.x, layer(b.pos.x, b.pos.y), b.pos.y} - fwd3 * (0.55f - bob);
        billboard(spr, base, 1.4f, 1.4f, s, false, kWhite);
        if (b.tier >= LC_ORANGE) {
            // Orange, red and white bags sparkle so they stand out from a distance.
            V4 gc = lootCatColor(b.tier);
            gc.w = 0.45f;
            glow.push_back({V3{b.pos.x, 0.41f, b.pos.y}, gc, 1.4f + 0.3f * std::sin(frameNo_ * 0.1f + b.id)});
            for (int k = 0; k < 3; ++k) {
                float a = frameNo_ * 0.05f + k * 2.1f + b.id;
                glow.push_back({V3{b.pos.x + std::cos(a) * 0.6f, 0.42f, b.pos.y + std::sin(a) * 0.6f},
                                V4{1, 1, 1, 0.5f + 0.5f * std::sin(frameNo_ * 0.3f + k)}, 0.15f});
            }
        }
        shadows.push_back({V3{b.pos.x, 0.01f, b.pos.y}, V4{0, 0, 0, 0.3f}, 0.5f});
    }
    const auto& defs = enemyDefs();
    for (const auto& e : sim_.enemies) {
        const EnemyDef& d = defs[e.type];
        int frame = int(e.t * 3 + e.id) % 2;
        V4 col = e.flash > 0 ? V4{3, 3, 3, 1} : e.stun > 0 ? V4{0.6f, 0.7f, 1.4f, 1} : kWhite;
        float sz = d.size * 1.25f;
        V3 base = V3{e.pos.x, layer(e.pos.x, e.pos.y), e.pos.y} - fwd3 * (sz * 0.3f);
        billboard(spr, base, sz, sz, SpriteId(d.spr + frame), e.faceLeft, col);
        shadows.push_back({V3{e.pos.x, 0.01f, e.pos.y}, V4{0, 0, 0, 0.35f}, d.size * 0.55f});
    }
    for (int i = 0; i < 2; ++i) {
        const Player& pl = sim_.players[i];
        if (!pl.active || !pl.alive) continue;
        const ClassDef& c = classDef(pl.cls);
        int frame = pl.atkT > 0 ? 3 : pl.moving ? 1 + int(pl.animT * 7) % 2 : 0;
        V2 ad{std::cos(pl.aim), std::sin(pl.aim)};
        bool flip = ad.x * camRight_.x + ad.y * camRight_.z < 0;
        V4 col = pl.hurt > 0 ? V4{2.5f, 0.6f, 0.6f, 1} : kWhite;
        bool invis = i == sim_.local ? pl.invisT > 0 : pl.invis;
        if (invis) col = V4{0.35f, 0.35f, 0.45f, 1};
        if (pl.invulnT > 0) col = V4{0.7f, 1.3f, 1.6f, 1};
        float bob = pl.moving ? std::fabs(std::sin(pl.animT * 10)) * 0.06f : 0.0f;
        V3 base = V3{pl.pos.x, layer(pl.pos.x, pl.pos.y) + 0.01f, pl.pos.y} - fwd3 * (0.4f - bob);
        billboard(spr, base, 1.25f, 1.25f, SpriteId(c.sprite + frame), flip, col);
        shadows.push_back({V3{pl.pos.x, 0.01f, pl.pos.y}, V4{0, 0, 0, 0.35f}, 0.5f});
    }
    for (const auto& b : sim_.bullets) {
        rotatedSprite(spr, V3{b.pos.x, 0.4f, b.pos.y}, b.size * 1.25f, SpriteId(b.spr), b.vel, kWhite);
        if (b.enemy) {
            static const V4 gc[4] = {{1, 0.4f, 0.2f, 0.5f}, {0.8f, 0.3f, 1, 0.5f}, {0.4f, 1, 0.4f, 0.5f}, {1, 0.8f, 0.3f, 0.5f}};
            int gi = b.spr == SP_P_ORB_P ? 1 : b.spr == SP_P_ORB_G ? 2 : b.spr == SP_P_ORB_Y ? 3 : 0;
            glow.push_back({V3{b.pos.x, 0.41f, b.pos.y}, gc[gi], 0.5f});
        }
    }
    r_.drawPoints(shadows, false);
    r_.drawTexBatch(spr, atlas_.tex, false);
    for (const auto& e : sim_.effects) {
        float k = e.t / e.dur;
        float rad = e.radius * (0.3f + 0.7f * k);
        for (int i = 0; i < 40; ++i) {
            float a = i * 2 * PI / 40;
            glow.push_back({V3{e.pos.x + std::cos(a) * rad, 0.42f, e.pos.y + std::sin(a) * rad},
                            V4{e.col.x, e.col.y, e.col.z, (1 - k) * 0.9f}, 0.22f});
        }
    }
    r_.drawPoints(glow, true);
}

// ------------------------------------------------------------------ UI helpers

void Game::shadowText(float x, float y, float px, const std::string& s, V4 c, Align a) {
    float o = std::max(1.5f, px * 0.1f);
    r_.text(x + o, y + o, px, s, V4{0, 0, 0, c.w * 0.85f}, a);
    r_.text(x, y, px, s, c, a);
}

void Game::button(float x, float y, float w, float h, const std::string& label, int action, bool hot, float px) {
    r_.rect(x, y, w, h, hot ? V4{0.55f, 0.18f, 0.12f, 0.95f} : V4{0.08f, 0.08f, 0.14f, 0.88f});
    r_.rect(x, y + h - 3, w, 3, hot ? kGold : V4{0.4f, 0.42f, 0.6f, 0.7f});
    r_.text(x + w * 0.5f, y + (h - px) * 0.5f, px, label, kWhite, Align::Center);
    ui_.push_back({x, y, w, h, action});
}

void Game::icon(float x, float y, float s, SpriteId sp, V4 tint) {
    const UvRect& uv = atlas_.sprite[sp];
    r_.image(x, y, s, s, atlas_.tex, uv.u0, uv.v0, uv.u1, uv.v1, tint);
}

void Game::slot(float x, float y, float s, uint16_t item, int action, bool selected) {
    r_.rect(x, y, s, s, selected ? V4{0.5f, 0.4f, 0.1f, 0.95f} : V4{0.12f, 0.12f, 0.18f, 0.92f});
    if (item) {
        const ItemDef& d = itemDef(item);
        V4 tc = tierColor(d.tier, d.unique);
        bool gear = d.cat >= IC_WEAPON && d.cat <= IC_RING;
        if (gear) {
            r_.rect(x, y, s, 3, tc);
            r_.rect(x, y + s - 3, s, 3, tc);
        }
        V4 tint{1, 1, 1, 1};
        if (d.cat == IC_STATPOT) {
            static const V4 st[8] = {{1, 0.4f, 0.4f, 1}, {0.4f, 0.6f, 1, 1}, {1, 0.6f, 0.3f, 1}, {0.7f, 0.7f, 0.8f, 1},
                                     {0.4f, 1, 0.5f, 1}, {1, 1, 0.4f, 1},    {1, 0.5f, 0.8f, 1}, {0.6f, 0.9f, 1, 1}};
            tint = st[d.sub & 7];
        }
        icon(x + s * 0.08f, y + s * 0.08f, s * 0.84f, d.icon, tint);
        if (d.unique && gear) r_.text(x + s - 3, y + s - s * 0.26f, s * 0.18f, "UT", kGold, Align::Right);
        else if (gear) r_.text(x + s - 3, y + s - s * 0.26f, s * 0.18f, "T" + std::to_string(d.tier), tc, Align::Right);
        // One pip per enchantment slot, in the quality colour.
        int q = itemQuality(item);
        for (int k = 0; k < q; ++k) r_.rect(x + 4 + k * s * 0.11f, y + 6, s * 0.08f, s * 0.08f, qualityColor(q));
    } else {
        r_.rect(x, y, s, 2, V4{0.35f, 0.35f, 0.5f, 1});
    }
    if (action) ui_.push_back({x, y, s, s, action});
}

void Game::bar(float x, float y, float w, float h, float k, V4 col, const std::string& label) {
    r_.rect(x - 2, y - 2, w + 4, h + 4, V4{0, 0, 0, 0.75f});
    r_.rect(x, y, w, h, V4{col.x * 0.25f, col.y * 0.25f, col.z * 0.25f, 0.9f});
    r_.rect(x, y, w * clampf(k, 0, 1), h, col);
    if (!label.empty()) r_.text(x + w * 0.5f, y + h * 0.18f, h * 0.64f, label, kWhite, Align::Center);
}

// ------------------------------------------------------------------ screens

void Game::renderTitle() {
    float w = float(r_.width()), h = float(r_.height());
    r_.begin2D();
    r_.rectGrad(0, 0, w, h, V4{0.04f, 0.03f, 0.10f, 1}, V4{0.10f, 0.05f, 0.12f, 1});
    // Scrolling tile strip as a backdrop.
    float ts = h * 0.08f;
    for (int i = -1; i < int(w / ts) + 2; ++i) {
        float x = i * ts - std::fmod(frameNo_ * 0.4f, ts);
        const UvRect& g = atlas_.tile[i % 3 == 0 ? TX_GRASS2 : TX_GRASS];
        r_.image(x, h - ts, ts, ts, atlas_.tex, g.u0, g.v0, g.u1, g.v1, kWhite);
        const UvRect& s = atlas_.tile[TX_SAND];
        r_.image(x, h - ts * 2, ts, ts, atlas_.tex, s.u0, s.v0, s.u1, s.v1, V4{0.8f, 0.8f, 0.8f, 1});
    }
    shadowText(w * 0.5f, h * 0.08f, h * 0.12f, "REALM MOBILE", kGold, Align::Center);
    shadowText(w * 0.5f, h * 0.08f + h * 0.15f, h * 0.03f, "КООПЕРАТИВНЫЙ ПИКСЕЛЬНЫЙ ШУТЕР", kGray, Align::Center);
    float hs = h * 0.1f;
    for (int i = 0; i < 8; ++i) {
        int f = (frameNo_ / 12 + i) % 2;
        icon(w * 0.5f + (i - 4) * hs * 1.15f + hs * 0.07f, h * 0.32f, hs, SpriteId(classDef(i * 2).sprite + 1 + f));
    }
    const char* items[3] = {"ИГРАТЬ", "ИГРАТЬ С ДРУГОМ", "ВЫХОД"};
    const int acts[3] = {A_PLAY, A_JOIN, A_QUIT};
    float bw = std::min(w * 0.6f, h * 0.8f), bh = h * 0.085f;
    for (int i = 0; i < 3; ++i)
        button(w * 0.5f - bw * 0.5f, h * 0.5f + i * bh * 1.2f, bw, bh, items[i], acts[i], i == menuCursor_, bh * 0.42f);
    if (!status_.empty()) shadowText(w * 0.5f, h * 0.86f, h * 0.03f, status_, V4{1, 0.5f, 0.4f, 1}, Align::Center);
    r_.end2D();
}

void Game::renderClassSelect() {
    float w = float(r_.width()), h = float(r_.height());
    r_.begin2D();
    r_.rect(0, 0, w, h, V4{0.02f, 0.02f, 0.06f, 0.8f});
    shadowText(w * 0.5f, h * 0.03f, h * 0.05f, "ВЫБЕРИ ГЕРОЯ", kGold, Align::Center);
    r_.text(w * 0.97f, h * 0.04f, h * 0.024f, "СЛАВА: " + std::to_string(account_.fame), kGold, Align::Right);
    int cols = 8;
    float gap = w * 0.008f;
    float cw = (w * 0.96f - gap * (cols - 1)) / cols, ch = h * 0.32f;
    float x0 = w * 0.02f, y0 = h * 0.11f;
    for (int c = 0; c < CL_COUNT; ++c) {
        const ClassDef& d = classDef(c);
        bool open = account_.isUnlocked(c);
        float x = x0 + (c % cols) * (cw + gap), y = y0 + (c / cols) * (ch + gap * 2);
        r_.rect(x, y, cw, ch, open ? kPanel : V4{0.03f, 0.03f, 0.05f, 0.85f});
        r_.rect(x, y, cw, 3, open ? kGold : V4{0.3f, 0.3f, 0.35f, 1});
        float s = std::min(cw * 0.62f, ch * 0.45f);
        int f = (frameNo_ / 10 + c) % 2;
        icon(x + cw * 0.5f - s * 0.5f, y + ch * 0.05f, s, SpriteId(d.sprite + (f ? 1 : 2)),
             open ? V4{1, 1, 1, 1} : V4{0.15f, 0.15f, 0.18f, 1});
        float px = std::min(h * 0.024f, cw / 11.0f);
        r_.text(x + cw * 0.5f, y + ch * 0.56f, px * 1.2f, d.name, open ? kGold : kGray, Align::Center);
        if (open) {
            r_.text(x + cw * 0.5f, y + ch * 0.68f, px * 0.75f, d.abilityName, kWhite, Align::Center);
            r_.text(x + cw * 0.5f, y + ch * 0.78f, px * 0.75f,
                    std::string(weaponDef(d.weapon).noun) + " / " + (d.armor == AT_ROBE ? "РЯСА" : d.armor == AT_LEATHER ? "КОЖА" : "ЛАТЫ"),
                    kGray, Align::Center);
            if (account_.bestLevel[c] > 0)
                r_.text(x + cw * 0.5f, y + ch * 0.88f, px * 0.7f, "РЕКОРД " + std::to_string(account_.bestLevel[c]) + " УР.",
                        V4{0.6f, 0.8f, 0.6f, 1}, Align::Center);
            ui_.push_back({x, y, cw, ch, A_CLASS0 + c});
        } else {
            r_.text(x + cw * 0.5f, y + ch * 0.7f, px * 0.75f, "ОТКРОЙ:", kGray, Align::Center);
            r_.text(x + cw * 0.5f, y + ch * 0.8f, px * 0.75f,
                    classDef(d.unlockFrom).name + " " + std::to_string(d.unlockLevel) + " УР.", V4{1, 0.6f, 0.4f, 1},
                    Align::Center);
        }
    }
    float iy = h * 0.82f, px = h * 0.024f;
    if (sim_.role == Role::Host) {
        std::string line;
        for (const auto& ip : sim_.hostIps) {
            if (!line.empty()) line += "   ";
            line += ip + (isTailscale(ip) ? " (TAILSCALE)" : "");
        }
        if (!sim_.listening) line = "СЕТЬ НЕДОСТУПНА";
        r_.text(w * 0.5f, iy, px, "АДРЕС ДЛЯ ДРУГА: " + (line.empty() ? std::string("НЕТ СЕТИ") : line), kWhite, Align::Center);
        r_.text(w * 0.5f, iy + px * 1.7f, px * 0.9f,
                sim_.peerConnected ? "НАПАРНИК ПОДКЛЮЧЕН" : "НАПАРНИК МОЖЕТ ПОДКЛЮЧИТЬСЯ В ЛЮБОЙ МОМЕНТ",
                sim_.peerConnected ? V4{0.5f, 1, 0.6f, 1} : kGray, Align::Center);
    } else {
        r_.text(w * 0.5f, iy, px, "ПОДКЛЮЧЕНО К " + ipText_, V4{0.5f, 1, 0.6f, 1}, Align::Center);
    }
    float bh = h * 0.07f;
    button(w * 0.02f, h * 0.91f, w * 0.15f, bh, "НАЗАД", A_BACK, false, bh * 0.4f);
    r_.end2D();
}

void Game::renderConnect() {
    float w = float(r_.width()), h = float(r_.height());
    r_.begin2D();
    r_.rectGrad(0, 0, w, h, V4{0.04f, 0.03f, 0.10f, 1}, V4{0.08f, 0.05f, 0.12f, 1});
    shadowText(w * 0.5f, h * 0.05f, h * 0.05f, "ИГРА С ДРУГОМ", kGold, Align::Center);
    r_.text(w * 0.5f, h * 0.13f, h * 0.024f, "ВВЕДИ АДРЕС ХОСТА. ОН ПОКАЗАН У ДРУГА НА ЭКРАНЕ ВЫБОРА ГЕРОЯ.", kGray, Align::Center);
    r_.text(w * 0.5f, h * 0.17f, h * 0.024f, "ЧЕРЕЗ TAILSCALE АДРЕС НАЧИНАЕТСЯ С 100.", kGray, Align::Center);
    float fw = h * 0.7f, fh = h * 0.09f;
    r_.rect(w * 0.5f - fw * 0.5f, h * 0.23f, fw, fh, V4{0, 0, 0, 0.7f});
    r_.rect(w * 0.5f - fw * 0.5f, h * 0.23f + fh - 3, fw, 3, kGold);
    std::string shown = ipText_ + ((frameNo_ / 30) % 2 ? "_" : " ");
    r_.text(w * 0.5f, h * 0.23f + fh * 0.25f, fh * 0.5f, shown, kWhite, Align::Center);
    const char* keys[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "<"};
    const int acts[12] = {A_KEY0 + 1, A_KEY0 + 2, A_KEY0 + 3, A_KEY0 + 4, A_KEY0 + 5, A_KEY0 + 6,
                          A_KEY0 + 7, A_KEY0 + 8, A_KEY0 + 9, A_KEYDOT,   A_KEY0,     A_KEYDEL};
    float ks = h * 0.1f, kg = h * 0.015f;
    float kx0 = w * 0.5f - (ks * 3 + kg * 2) * 0.5f, ky0 = h * 0.36f;
    for (int i = 0; i < 12; ++i)
        button(kx0 + (i % 3) * (ks + kg), ky0 + (i / 3) * (ks + kg), ks, ks, keys[i], acts[i], false, ks * 0.4f);
    float bh = h * 0.09f;
    button(w * 0.03f, h * 0.88f, w * 0.18f, bh * 0.9f, "НАЗАД", A_BACK, false, bh * 0.36f);
    button(w * 0.72f, h * 0.86f, w * 0.25f, bh, "ПОДКЛЮЧИТЬСЯ", A_CONNECT, true, bh * 0.36f);
    if (!status_.empty()) shadowText(w * 0.5f, h * 0.9f, h * 0.03f, status_, V4{1, 0.5f, 0.4f, 1}, Align::Center);
    r_.end2D();
}

void Game::renderLoot() {
    Player& p = sim_.me();
    Bag* b = sim_.bagAt(p.pos, 0.9f);
    if (!b) return;
    float w = float(r_.width()), h = float(r_.height());
    float s = h * 0.075f, g = s * 0.12f;
    float tw = 8 * s + 7 * g;
    float x0 = w * 0.43f - tw * 0.5f, y0 = h * 0.81f;
    r_.rect(x0 - g, y0 - h * 0.05f, tw + 2 * g, s + h * 0.05f + g, kPanel);
    r_.text(x0, y0 - h * 0.04f, h * 0.024f,
            b->owner >= 0 ? "ЛИЧНАЯ ДОБЫЧА: ВИДИШЬ ТОЛЬКО ТЫ" : "ДОБЫЧА: НАЖМИ, ЧТОБЫ ВЗЯТЬ", lootCatColor(b->tier));
    for (int k = 0; k < kInvSize; ++k) slot(x0 + k * (s + g), y0, s, b->items[k], b->items[k] ? A_LOOT0 + k : 0, false);
}

void Game::renderInventory() {
    Player& p = sim_.me();
    float w = float(r_.width()), h = float(r_.height());
    float s = h * 0.1f, g = s * 0.12f;
    float pw = 4 * s + 3 * g + 2 * g, ph = h * 0.66f;
    float x0 = w * 0.5f - (pw + w * 0.24f) * 0.5f, y0 = h * 0.13f;
    r_.rect(x0 - h * 0.02f, y0 - h * 0.02f, pw + h * 0.04f + w * 0.24f, ph, kPanel);
    r_.text(x0, y0, h * 0.03f, "СНАРЯЖЕНИЕ", kGold);
    for (int k = 0; k < ES_COUNT; ++k) slot(x0 + k * (s + g), y0 + h * 0.045f, s, p.equip[k], A_EQSLOT0 + k, false);
    r_.text(x0, y0 + h * 0.045f + s + h * 0.02f, h * 0.03f, "СУМКА", kGold);
    float iy = y0 + h * 0.045f + s + h * 0.065f;
    for (int k = 0; k < kInvSize; ++k)
        slot(x0 + (k % 4) * (s + g), iy + (k / 4) * (s + g), s, p.inv[k], A_INVSLOT0 + k, k == selInv_);
    float ix = x0 + pw + h * 0.01f, ty = y0;
    float px = h * 0.022f;
    auto line = [&](const std::string& t, V4 c) {
        r_.text(ix, ty, px * 0.9f, t, c);
        ty += px * 1.55f;
    };
    if (selInv_ >= 0 && p.inv[selInv_]) {
        const ItemDef& d = itemDef(p.inv[selInv_]);
        r_.text(ix, ty, px, d.name, tierColor(d.tier, d.unique));
        ty += px * 1.8f;
        if (slotForItem(p.inv[selInv_]) >= 0) {
            // The main label is the tier (T0, T1, ...) or UT for untiered uniques; quality is just a slot count.
            static const char* kSlotWord[] = {"", "ОРУЖИЕ", "СПОСОБНОСТЬ", "БРОНЯ", "КОЛЬЦО"};
            line((d.unique ? std::string("UT") : "T" + std::to_string(d.tier)) + " - " + kSlotWord[d.cat],
                 d.unique ? kGold : kGray);
            int q = itemQuality(p.inv[selInv_]);
            line("СЛОТЫ ЗАЧАРОВАНИЯ: " + std::to_string(q), q ? qualityColor(q) : kGray);
        }
        if (d.dmgMax) line("УРОН " + std::to_string(d.dmgMin) + "-" + std::to_string(d.dmgMax), kWhite);
        if (d.shots > 1) line("ВЫСТРЕЛОВ: " + std::to_string(d.shots), kWhite);
        if (d.rateMul > 0) line("ТЕМП АТАКИ +" + std::to_string(int(std::lround(d.rateMul * 100 - 100))) + "%", kWhite);
        if (d.projSpeed > 0 && d.projLife > 0) {
            int r100 = int(std::lround(d.projSpeed * d.projLife * 100));
            std::string frac = std::to_string(r100 % 100);
            line("ДАЛЬНОСТЬ " + std::to_string(r100 / 100) + "." + (frac.size() < 2 ? "0" : "") + frac, kWhite);
        }
        if (d.xpBonus) line("ОПЫТ +" + std::to_string(d.xpBonus) + "%", kWhite);
        if (d.cat == IC_ABILITY) line("СИЛА " + std::to_string(d.power) + "  МАНА " + std::to_string(d.mpCost), kWhite);
        for (int k = 0; k < ST_COUNT; ++k)
            if (d.bonus.get(k)) line(std::string(statName(k)) + " +" + std::to_string(d.bonus.get(k)), kWhite);
        if (!d.note.empty()) line(d.note, V4{0.8f, 0.8f, 0.6f, 1});
        float bh = h * 0.07f;
        if (d.cat == IC_STATPOT) {
            int st = d.sub;
            bool maxed = p.stats.get(st) >= classDef(p.cls).maxStats.get(st);
            line(maxed ? "УЖЕ НА МАКСИМУМЕ" : "МОЖНО ВЫПИТЬ", maxed ? V4{1, 0.6f, 0.3f, 1} : V4{0.5f, 1, 0.5f, 1});
            if (!maxed) button(ix, y0 + ph - bh * 2.4f - h * 0.02f, w * 0.2f, bh, "ВЫПИТЬ", A_EQUIP, true, bh * 0.4f);
        } else {
            int sl = slotForItem(p.inv[selInv_]);
            bool ok = sl >= 0 && canEquip(p.cls, p.inv[selInv_], sl);
            if (!ok) line("НЕ ДЛЯ ТВОЕГО КЛАССА", V4{1, 0.5f, 0.4f, 1});
            if (ok) button(ix, y0 + ph - bh * 2.4f - h * 0.02f, w * 0.2f, bh, "НАДЕТЬ", A_EQUIP, true, bh * 0.4f);
        }
        button(ix, y0 + ph - bh * 1.2f - h * 0.02f, w * 0.2f, bh, "ВЫБРОСИТЬ", A_DROP, false, bh * 0.4f);
    } else {
        Stats st = p.total();
        const ClassDef& c = classDef(p.cls);
        r_.text(ix, ty, px, "ХАРАКТЕРИСТИКИ", kGold);
        ty += px * 1.8f;
        int maxed = 0;
        for (int k = 0; k < ST_COUNT; ++k) {
            bool m = p.stats.get(k) >= c.maxStats.get(k);
            maxed += m;
            line(std::string(statName(k)) + " " + std::to_string(st.get(k)) + (m ? "  МАКС" : ""),
                 m ? kGold : kWhite);
        }
        line("МАКСИМУМ: " + std::to_string(maxed) + "/8", kGold);
        line("УБИТО: " + std::to_string(p.kills) + "  БОССОВ: " + std::to_string(p.bossKills), kGray);
        line("ПОДЗЕМЕЛИЙ: " + std::to_string(p.dungeons), kGray);
    }
}

void Game::renderVault() {
    Player& p = sim_.me();
    float w = float(r_.width()), h = float(r_.height());
    float s = h * 0.085f, g = s * 0.12f;
    int cols = 8;
    float pw = cols * s + (cols - 1) * g;
    float x0 = w * 0.5f - pw * 0.5f, y0 = h * 0.12f;
    r_.rect(x0 - h * 0.02f, y0 - h * 0.02f, pw + h * 0.04f, h * 0.68f, kPanel);
    r_.text(x0, y0, h * 0.03f, "ХРАНИЛИЩЕ: ВЕЩИ ПЕРЕЖИВАЮТ СМЕРТЬ ГЕРОЯ", kGold);
    for (int k = 0; k < kVaultSize; ++k)
        slot(x0 + (k % cols) * (s + g), y0 + h * 0.05f + (k / cols) * (s + g), s, account_.vault[k], A_VSLOT0 + k, false);
    float iy = y0 + h * 0.05f + 3 * (s + g) + h * 0.03f;
    r_.text(x0, iy, h * 0.03f, "СУМКА ГЕРОЯ (НАЖМИ, ЧТОБЫ ПЕРЕЛОЖИТЬ)", kGold);
    for (int k = 0; k < kInvSize; ++k) slot(x0 + k * (s + g), iy + h * 0.045f, s, p.inv[k], A_VINV0 + k, false);
    float bh = h * 0.07f;
    button(w * 0.5f - w * 0.1f, iy + h * 0.045f + s + h * 0.03f, w * 0.2f, bh, "ЗАКРЫТЬ", A_VAULT, false, bh * 0.4f);
}

void Game::renderQuest() {
    V2 at;
    std::string name;
    if (!sim_.questTarget(at, name)) return;
    float w = float(r_.width()), h = float(r_.height());
    float sx, sy;
    if (!worldToScreen(V3{at.x, 0.3f, at.y}, sx, sy)) return;
    float m = h * 0.06f;
    bool onScreen = sx > m && sx < w - m && sy > m && sy < h - m;
    if (onScreen) return;
    float cx = w * 0.5f, cy = h * 0.5f;
    float dx = sx - cx, dy = sy - cy;
    // Keep the marker inside a frame that clears the HUD panels.
    float hw = w * 0.3f, hh = h * 0.3f;
    float k = std::min(hw / std::max(1e-3f, std::fabs(dx)), hh / std::max(1e-3f, std::fabs(dy)));
    float ax = cx + dx * k, ay = cy + dy * k;
    float pulse = 0.7f + 0.3f * std::sin(frameNo_ * 0.15f);
    r_.disc(ax, ay, h * 0.022f, V4{0.95f, 0.3f, 0.15f, pulse});
    float l = std::hypot(dx, dy);
    r_.disc(ax - dx / l * h * 0.03f, ay - dy / l * h * 0.03f, h * 0.012f, V4{0.95f, 0.3f, 0.15f, pulse * 0.7f});
    float d = std::hypot(at.x - sim_.me().pos.x, at.y - sim_.me().pos.y);
    float tx = clampf(ax, w * 0.12f, w * 0.88f), ty = ay + (ay < cy ? h * 0.03f : -h * 0.05f);
    shadowText(tx, ty, h * 0.018f, name + " " + std::to_string(int(d)), V4{1, 0.6f, 0.4f, 1}, Align::Center);
}

void Game::renderTouch() {
    if (!touchUi_) return;
    float w = float(r_.width()), h = float(r_.height());
    float stickR = h * 0.12f;
    V2 mc{w * 0.13f, h * 0.74f}, mk = mc;
    V2 ac{w * 0.86f, h * 0.72f}, ak = ac;
    bool aiming = false;
    for (const auto& kv : touches_) {
        const TouchPt& t = kv.second;
        if (t.role == 1) {
            mc = {t.sx, t.sy};
            float dx = t.x - t.sx, dy = t.y - t.sy, l = std::hypot(dx, dy);
            if (l > stickR) { dx *= stickR / l; dy *= stickR / l; }
            mk = {t.sx + dx, t.sy + dy};
        } else if (t.role == 2) {
            aiming = true;
            ac = {t.sx, t.sy};
            float dx = t.x - t.sx, dy = t.y - t.sy, l = std::hypot(dx, dy);
            if (l > stickR) { dx *= stickR / l; dy *= stickR / l; }
            ak = {t.sx + dx, t.sy + dy};
        }
    }
    r_.disc(mc.x, mc.y, stickR, V4{1, 1, 1, 0.08f});
    r_.disc(mk.x, mk.y, stickR * 0.42f, V4{1, 1, 1, 0.28f});
    r_.disc(ac.x, ac.y, stickR, V4{1, 0.4f, 0.3f, aiming ? 0.14f : 0.07f});
    r_.disc(ak.x, ak.y, stickR * 0.42f, V4{1, 0.5f, 0.4f, aiming ? 0.45f : 0.22f});
    if (!aiming) r_.text(ac.x, ac.y - h * 0.012f, h * 0.022f, "ОГОНЬ", V4{1, 1, 1, 0.6f}, Align::Center);

    Player& p = sim_.me();
    auto roundBtn = [&](float x, float y, float r, V4 c, const std::string& label, int action) {
        r_.disc(x, y, r, c);
        r_.text(x, y - r * 0.2f, r * 0.4f, label, kWhite, Align::Center);
        ui_.push_back({x - r, y - r, 2 * r, 2 * r, action});
    };
    const ItemDef& ab = itemDef(p.equip[ES_ABILITY]);
    bool abReady = p.mp >= ab.mpCost;
    roundBtn(w * 0.69f, h * 0.86f, h * 0.07f, V4{0.9f, 0.6f, 0.15f, abReady ? 0.7f : 0.25f}, "УМЕНИЕ", A_ABILITY);
    float pr = h * 0.055f;
    roundBtn(w * 0.95f, h * 0.43f, pr, V4{0.85f, 0.15f, 0.15f, 0.6f}, std::to_string(p.hpPots), A_HPPOT);
    icon(w * 0.95f - pr * 0.45f, h * 0.43f - pr * 1.55f, pr * 0.9f, SP_I_HPPOT);
    roundBtn(w * 0.87f, h * 0.43f, pr, V4{0.2f, 0.35f, 0.9f, 0.6f}, std::to_string(p.mpPots), A_MPPOT);
    icon(w * 0.87f - pr * 0.45f, h * 0.43f - pr * 1.55f, pr * 0.9f, SP_I_MPPOT);
    roundBtn(w * 0.05f, h * 0.45f, pr, V4{0.45f, 0.3f, 0.15f, 0.6f}, "СУМКА", A_INV);
    roundBtn(w * 0.41f, h * 0.06f, h * 0.04f, V4{0.2f, 0.2f, 0.3f, 0.6f}, "<", A_ROTL);
    roundBtn(w * 0.59f, h * 0.06f, h * 0.04f, V4{0.2f, 0.2f, 0.3f, 0.6f}, ">", A_ROTR);
}

void Game::renderHud() {
    float w = float(r_.width()), h = float(r_.height());
    Player& p = sim_.me();
    r_.begin2D();
    // World-space overlays: damage numbers, enemy health, partner tag.
    for (const auto& t : sim_.texts) {
        float sx, sy;
        if (!worldToScreen(V3{t.pos.x, 0.5f, t.pos.y} + camFwd_ * (1.0f + t.t * 1.2f), sx, sy)) continue;
        float a = 1.0f - std::max(0.0f, t.t - 0.6f) / 0.3f;
        shadowText(sx, sy, h * 0.026f, t.s, V4{t.col.x, t.col.y, t.col.z, a}, Align::Center);
    }
    for (const auto& e : sim_.enemies) {
        if (e.type == EN_BOSS || e.hpFrac >= 0.999f) continue;
        float sx, sy;
        if (!worldToScreen(V3{e.pos.x, 0.3f, e.pos.y} - camFwd_ * (enemyDefs()[e.type].size * 0.3f), sx, sy)) continue;
        float bw = h * 0.05f;
        r_.rect(sx - bw * 0.5f, sy + 4, bw, h * 0.008f, V4{0, 0, 0, 0.7f});
        r_.rect(sx - bw * 0.5f, sy + 4, bw * e.hpFrac, h * 0.008f, V4{0.9f, 0.2f, 0.2f, 1});
    }
    Player& o = sim_.partner();
    if (o.active && o.alive) {
        float sx, sy;
        if (worldToScreen(V3{o.pos.x, 0.5f, o.pos.y} + camFwd_ * 1.2f, sx, sy))
            shadowText(sx, sy - h * 0.03f, h * 0.022f, "НАПАРНИК", V4{0.5f, 1, 1, 1}, Align::Center);
    }

    // Player panel.
    float px = h * 0.026f, bw = w * 0.22f, bh = h * 0.03f;
    float x0 = w * 0.015f, y0 = h * 0.02f;
    r_.rect(x0 - 6, y0 - 6, bw + 12, h * 0.19f, kPanel);
    const ClassDef& c = classDef(p.cls);
    shadowText(x0, y0, px, c.name + "  УР. " + std::to_string(p.level), kGold);
    bar(x0, y0 + px * 1.5f, bw, bh, float(p.hp) / std::max(1, p.maxHp()), V4{0.85f, 0.15f, 0.15f, 1},
        std::to_string(p.hp) + "/" + std::to_string(p.maxHp()));
    bar(x0, y0 + px * 1.5f + bh * 1.35f, bw, bh, p.mp / std::max(1, p.maxMp()), V4{0.2f, 0.4f, 0.95f, 1},
        std::to_string(int(p.mp)) + "/" + std::to_string(p.maxMp()));
    float xk = p.level >= kMaxLevel ? 1.0f : float(p.xp) / xpForLevel(p.level);
    bar(x0, y0 + px * 1.5f + bh * 2.7f, bw, bh * 0.6f, xk, V4{0.3f, 0.85f, 0.35f, 1}, "");
    if (!touchUi_) r_.text(x0, y0 + px * 1.5f + bh * 3.6f, px * 0.7f,
                           "ЗЕЛЬЯ: " + std::to_string(p.hpPots) + " / " + std::to_string(p.mpPots), kGray);

    // Minimap centred on the player.
    if (minimap_) {
        float ms = h * 0.26f, mx = w - ms - w * 0.015f, my = h * 0.02f;
        const World& wd = sim_.world;
        float span = 48;
        float u0 = (p.pos.x - span * 0.5f) / wd.n, v0 = (p.pos.y - span * 0.5f) / wd.n;
        r_.rect(mx - 4, my - 4, ms + 8, ms + 8, V4{0, 0, 0, 0.85f});
        r_.image(mx, my, ms, ms, minimap_, u0, v0, u0 + span / wd.n, v0 + span / wd.n, kWhite);
        auto dot = [&](V2 at, V4 col, float sz) {
            float dx = (at.x - p.pos.x) / span + 0.5f, dy = (at.y - p.pos.y) / span + 0.5f;
            dx = clampf(dx, 0.02f, 0.98f);
            dy = clampf(dy, 0.02f, 0.98f);
            r_.rect(mx + dx * ms - sz * 0.5f, my + dy * ms - sz * 0.5f, sz, sz, col);
        };
        for (const auto& e : sim_.enemies)
            if (e.type != EN_BOSS) dot(e.pos, V4{0.9f, 0.2f, 0.2f, 1}, h * 0.006f);
        int bi = sim_.bossIndex();
        dot(bi >= 0 ? sim_.enemies[bi].pos : wd.boss, V4{1, 0.4f, 0.1f, 1}, h * 0.016f);
        if (o.active) dot(o.pos, V4{0.3f, 1, 1, 1}, h * 0.012f);
        dot(p.pos, V4{1, 1, 0.2f, 1}, h * 0.012f);
        float ty = my + ms + h * 0.012f;
        if (sim_.role == Role::Host && !sim_.peerConnected && !sim_.hostIps.empty() && sim_.listening) {
            std::string ip = sim_.hostIps.front();
            for (const auto& s : sim_.hostIps)
                if (isTailscale(s)) ip = s;
            r_.text(mx + ms, ty, px * 0.75f, "ДРУГУ: " + ip, kGray, Align::Right);
        } else if (o.active) {
            r_.text(mx + ms, ty, px * 0.75f, "НАПАРНИК: " + classDef(o.cls).name + " " + std::to_string(o.level) + " УР.",
                    V4{0.5f, 1, 1, 1}, Align::Right);
            if (o.alive) bar(mx, ty + px * 1.2f, ms, h * 0.014f, float(o.hp) / std::max(1, o.netMaxHp),
                             V4{0.85f, 0.15f, 0.15f, 1}, "");
            else r_.text(mx + ms, ty + px * 1.1f, px * 0.75f, "ПОГИБ", V4{1, 0.4f, 0.4f, 1}, Align::Right);
        } else if (sim_.peerConnected) {
            r_.text(mx + ms, ty, px * 0.75f, "НАПАРНИК ВЫБИРАЕТ ГЕРОЯ", kGray, Align::Right);
        }
    }

    // Boss health.
    int bi = sim_.bossIndex();
    if (bi >= 0) {
        const Enemy& b = sim_.enemies[bi];
        if (std::hypot(b.pos.x - p.pos.x, b.pos.y - p.pos.y) < 18) {
            float bw2 = w * 0.36f;
            shadowText(w * 0.5f, h * 0.1f, px, enemyDefs()[b.type].name, V4{1, 0.5f, 0.3f, 1}, Align::Center);
            bar(w * 0.5f - bw2 * 0.5f, h * 0.1f + px * 1.4f, bw2, h * 0.022f, b.hpFrac, V4{0.9f, 0.4f, 0.1f, 1}, "");
        }
    }

    if (sim_.announceT > 0) {
        float a = std::min(1.0f, sim_.announceT);
        shadowText(w * 0.5f, h * 0.2f, h * 0.035f, sim_.announce, V4{1, 0.85f, 0.4f, a}, Align::Center);
    }
    if (unlockT_ > 0)
        shadowText(w * 0.5f, h * 0.26f, h * 0.032f, unlockMsg_, V4{0.5f, 1, 0.6f, std::min(1.0f, unlockT_)}, Align::Center);
    shadowText(w * 0.015f, h * 0.215f, px * 0.75f, sim_.mapName(), kGray);

    if (dev_) renderDevStatus();
    if (p.alive && !paused_ && devOpen_) {
        renderDev();
    } else if (p.alive && !paused_) {
        renderQuest();
        if (vaultOpen_) renderVault();
        else if (invOpen_) renderInventory();
        else renderLoot();
        renderTouch();
        float abw = w * 0.17f, abh = h * 0.07f;
        if (!vaultOpen_ && !invOpen_) {
            if (Portal* pt = sim_.portalAt(p.pos, 1.2f)) {
                std::string dest = pt->kind == MAP_DUNGEON ? dungeons()[pt->dungeon].name
                                   : pt->kind == MAP_HUB   ? std::string("ГОРОД")
                                                           : std::string("ОСТРОВ");
                button(w * 0.5f - abw * 0.75f, h * 0.62f, abw * 1.5f, abh, "ВОЙТИ: " + dest, A_ENTER, true, abh * 0.36f);
            } else if (sim_.world.kind == MAP_HUB &&
                       std::hypot(p.pos.x - sim_.world.chest.x, p.pos.y - sim_.world.chest.y) < 1.8f) {
                button(w * 0.5f - abw * 0.5f, h * 0.62f, abw, abh, "ХРАНИЛИЩЕ", A_VAULT, true, abh * 0.38f);
            }
        }
        if (sim_.world.kind != MAP_HUB)
            button(w * 0.635f, h * 0.025f, w * 0.1f, h * 0.06f, touchUi_ ? "В ГОРОД" : "ГОРОД (H)", A_HUB, false, h * 0.022f);
        if (!touchUi_) {
            float bh2 = h * 0.06f;
            button(w * 0.015f, h * 0.93f - bh2, w * 0.12f, bh2, "СУМКА (I)", A_INV, invOpen_, bh2 * 0.38f);
        }
        float ps = h * 0.06f;
        button(w * 0.5f - ps * 0.5f, h * 0.025f, ps, ps, "II", A_PAUSE, false, ps * 0.45f);
        // Left of the minimap, clear of the camera and city buttons.
        if (dev_) button(w * 0.745f, h * 0.025f, ps * 1.6f, ps, "DEV", A_DEV, false, ps * 0.4f);
    }
    if (!p.alive && p.active) {
        r_.rect(0, 0, w, h, V4{0.15f, 0, 0, 0.55f});
        shadowText(w * 0.5f, h * 0.3f, h * 0.09f, "ВЫ ПОГИБЛИ", V4{1, 0.3f, 0.25f, 1}, Align::Center);
        if (!sim_.lastKiller.empty())
            shadowText(w * 0.5f, h * 0.43f, h * 0.032f, "УБИЙЦА: " + sim_.lastKiller, kWhite, Align::Center);
        shadowText(w * 0.5f, h * 0.49f, h * 0.032f, c.name + ", УРОВЕНЬ " + std::to_string(p.level), kGray, Align::Center);
        shadowText(w * 0.5f, h * 0.54f, h * 0.032f,
                   "СЛАВА +" + std::to_string(deathFame_) + "   ВСЕГО: " + std::to_string(account_.fame), kGold, Align::Center);
        float bw2 = w * 0.3f, bh2 = h * 0.09f;
        button(w * 0.5f - bw2 * 0.5f, h * 0.62f, bw2, bh2, "НОВЫЙ ГЕРОЙ", A_NEWHERO, true, bh2 * 0.4f);
        button(w * 0.5f - bw2 * 0.5f, h * 0.62f + bh2 * 1.25f, bw2, bh2, "В ГЛАВНОЕ МЕНЮ", A_MENU, false, bh2 * 0.4f);
    }
    if (paused_) {
        r_.rect(0, 0, w, h, V4{0, 0, 0, 0.6f});
        shadowText(w * 0.5f, h * 0.22f, h * 0.08f, "ПАУЗА", kGold, Align::Center);
        float bw2 = w * 0.3f, bh2 = h * 0.09f;
        button(w * 0.5f - bw2 * 0.5f, h * 0.4f, bw2, bh2, "ПРОДОЛЖИТЬ", A_RESUME, true, bh2 * 0.4f);
        button(w * 0.5f - bw2 * 0.5f, h * 0.4f + bh2 * 1.25f, bw2, bh2, "В ГЛАВНОЕ МЕНЮ", A_MENU, false, bh2 * 0.4f);
        if (sim_.role == Role::Host) {
            std::string line;
            for (const auto& ip : sim_.hostIps) line += (line.empty() ? "" : "   ") + ip;
            r_.text(w * 0.5f, h * 0.72f, px, "АДРЕС ДЛЯ ДРУГА: " + line, kGray, Align::Center);
        }
        if (!touchUi_)
            r_.text(w * 0.5f, h * 0.8f, px * 0.85f,
                    "WASD - ХОДЬБА, МЫШЬ - ОГОНЬ, ПРОБЕЛ - УМЕНИЕ, 1/2 - ЗЕЛЬЯ, Q/E - ПОВОРОТ, I - СУМКА, F - ВОЙТИ, H - ГОРОД",
                    kGray, Align::Center);
    }
    r_.end2D();
}

void Game::render() {
    ui_.clear();
    switch (screen_) {
        case Screen::Title:
            r_.beginFrame();
            renderTitle();
            return;
        case Screen::Connect:
            r_.beginFrame();
            renderConnect();
            return;
        case Screen::Connecting: {
            r_.beginFrame();
            float w = float(r_.width()), h = float(r_.height());
            r_.begin2D();
            std::string dots(size_t((frameNo_ / 20) % 4), '.');
            shadowText(w * 0.5f, h * 0.4f, h * 0.045f, "ПОДКЛЮЧЕНИЕ К " + ipText_ + dots, kGold, Align::Center);
            float bh = h * 0.08f;
            button(w * 0.5f - w * 0.1f, h * 0.6f, w * 0.2f, bh, "ОТМЕНА", A_BACK, false, bh * 0.4f);
            r_.end2D();
            return;
        }
        case Screen::ClassSelect:
            renderWorld();
            renderClassSelect();
            return;
        case Screen::Play:
            renderWorld();
            renderHud();
            return;
    }
}

// ------------------------------------------------------------------ developer panel
//
// Opened with the DEV button (F1 on desktop) in builds made with -Pdev=ON / --dev. Item and monster lists are
// built from the content tables, so new items and enemies show up here without extra work. When adding a
// feature that is slow to reach in normal play, add a command for it here.

namespace {

enum DevTab { DT_HERO, DT_ITEMS, DT_WORLD, DT_MONSTERS, DT_COUNT };
const char* kDevTabs[DT_COUNT] = {"ГЕРОЙ", "ПРЕДМЕТЫ", "МИР", "МОНСТРЫ"};

enum DevCmd {
    // Hero.
    DC_GOD, DC_DMG, DC_INFMP, DC_SPEED, DC_LVL1, DC_LVL20, DC_MAXSTATS, DC_HEAL, DC_BESTGEAR, DC_UNLOCK, DC_NEWHERO,
    DC_RESETDPS,
    // World.
    DC_HUB, DC_REALM, DC_DUNGEON0, DC_BOSS = DC_DUNGEON0 + 8, DC_KILLALL, DC_FREEZE, DC_SLOW, DC_BAGS, DC_INFO,
    // Items.
    DC_QUALITY, DC_CLEARINV, DC_POTS, DC_PREV, DC_NEXT,
    // Monsters.
    DC_DUMMY,
    DC_COUNT
};
static_assert(DC_COUNT <= 64, "dev commands must fit A_DEVCMD0 range");

const char* kDevCats[] = {"УНИКАЛЬНЫЕ", "ОРУЖИЕ", "БРОНЯ", "УМЕНИЯ", "КОЛЬЦА", "ЗЕЛЬЯ", "ВСЕ ОРУЖИЕ"};
constexpr int kDevCatCount = int(sizeof(kDevCats) / sizeof(kDevCats[0]));
const char* kQualityNames[kMaxQuality + 1] = {"ОБЫЧНОЕ", "НЕОБЫЧНОЕ", "РЕДКОЕ", "ЛЕГЕНДАРНОЕ", "БОЖЕСТВЕННОЕ"};

std::string shortNum(long long v) {
    if (v >= 10000000) return std::to_string(v / 1000000) + "M";
    if (v >= 10000) return std::to_string(v / 1000) + "K";
    return std::to_string(v);
}

}  // namespace

std::vector<int> Game::devItemList() const {
    std::vector<int> out;
    const ClassDef& c = classDef(sim_.players[sim_.local].cls);
    for (int id = 1; id < itemCount(); ++id) {
        const ItemDef& d = itemDef(id);
        bool take = false;
        switch (devCat_) {
            case 0: take = d.unique; break;
            case 1: take = d.cat == IC_WEAPON && !d.unique && d.sub == int(c.weapon); break;
            case 2: take = d.cat == IC_ARMOR && !d.unique && d.sub == int(c.armor); break;
            case 3: take = d.cat == IC_ABILITY && !d.unique && d.sub == int(c.ability); break;
            case 4: take = d.cat == IC_RING && !d.unique; break;
            case 5: take = d.cat == IC_HPPOT || d.cat == IC_MPPOT || d.cat == IC_STATPOT; break;
            case 6: take = d.cat == IC_WEAPON; break;
            default: break;
        }
        if (take) out.push_back(id);
    }
    // Tiered gear reads best in tier order.
    if (devCat_ >= 1 && devCat_ <= 4)
        std::stable_sort(out.begin(), out.end(), [](int a, int b) {
            const ItemDef &x = itemDef(a), &y = itemDef(b);
            return x.sub != y.sub ? x.sub < y.sub : x.tier < y.tier;
        });
    return out;
}

void Game::devCommand(int a) {
    if (!dev_) return;
    Player& p = sim_.me();
    if (a == A_DEV) {
        devOpen_ = !devOpen_;
        invOpen_ = vaultOpen_ = false;
        return;
    }
    if (a >= A_DEVTAB0 && a < A_DEVTAB0 + DT_COUNT) {
        devTab_ = a - A_DEVTAB0;
        return;
    }
    if (a >= A_DEVCAT0 && a < A_DEVCAT0 + kDevCatCount) {
        devCat_ = a - A_DEVCAT0;
        devPage_ = 0;
        return;
    }
    if (a >= A_DEVITEM0 && a < A_DEVITEM0 + 128) {
        int item = a - A_DEVITEM0;
        std::vector<int> list = devItemList();
        int idx = devPage_ * devPerPage_ + item;
        if (idx < int(list.size())) {
            int id = list[idx];
            if (slotForItem(id) >= 0) id = withQuality(id, std::max(devQuality_, itemDef(id).minQuality));
            sim_.devGive(id);
            storeChar();
        }
        return;
    }
    if (a >= A_DEVMON0 && a < A_DEVMON0 + EN_COUNT) {
        sim_.devSpawn(a - A_DEVMON0, devDummy_);
        return;
    }
    int c = a - A_DEVCMD0;
    DevFlags& f = sim_.dev;
    auto travel = [&](MapKind kind, int dungeon) {
        storeChar();
        saveAccount();
        sim_.devGoto(kind, dungeon);
        devOpen_ = false;
    };
    switch (c) {
        case DC_GOD: f.god = !f.god; break;
        case DC_DMG: f.dmgMul = f.dmgMul > 1 ? 1 : 10; break;
        case DC_INFMP: f.infMp = !f.infMp; break;
        case DC_SPEED: f.speedMul = f.speedMul > 1 ? 1 : 2; break;
        case DC_LVL1: sim_.devAddLevels(1); storeChar(); break;
        case DC_LVL20: sim_.devAddLevels(kMaxLevel); storeChar(); break;
        case DC_MAXSTATS: sim_.devMaxStats(); storeChar(); break;
        case DC_HEAL: sim_.devHeal(); break;
        case DC_BESTGEAR: {
            const ClassDef& cd = classDef(p.cls);
            p.equip[ES_WEAPON] = uint16_t(weaponId(cd.weapon, kWeaponTiers - 1));
            p.equip[ES_ABILITY] = uint16_t(abilityId(cd.ability, kAbilityTiers - 1));
            p.equip[ES_ARMOR] = uint16_t(armorId(cd.armor, kArmorTiers - 1));
            p.equip[ES_RING] = uint16_t(ringId(ST_ATT, kRingTiers - 1));
            sim_.devHeal();
            storeChar();
            break;
        }
        case DC_UNLOCK:
            for (int k = 0; k < CL_COUNT; ++k) account_.unlocked |= 1u << k;
            saveAccount();
            break;
        case DC_NEWHERO:
            for (int k = 0; k < CL_COUNT; ++k) account_.unlocked |= 1u << k;
            saveAccount();
            devOpen_ = false;
            screen_ = Screen::ClassSelect;
            break;
        case DC_RESETDPS: sim_.devResetDamage(); break;
        case DC_HUB: devOpen_ = false; doAction(A_HUB); break;
        case DC_REALM: travel(MAP_REALM, 0); break;
        case DC_BOSS: sim_.devToBoss(); devOpen_ = false; break;
        case DC_KILLALL: sim_.devKillAll(); break;
        case DC_FREEZE: f.freeze = !f.freeze; break;
        case DC_SLOW: devSlow_ = !devSlow_; break;
        case DC_BAGS: sim_.devBags(); devOpen_ = false; break;
        case DC_INFO: devInfo_ = !devInfo_; break;
        case DC_QUALITY: devQuality_ = (devQuality_ + 1) % (kMaxQuality + 1); break;
        case DC_CLEARINV: sim_.devClearInv(); storeChar(); break;
        case DC_POTS: p.hpPots += 10; p.mpPots += 10; storeChar(); break;
        case DC_PREV: devPage_ = std::max(0, devPage_ - 1); break;
        case DC_NEXT: ++devPage_; break;
        case DC_DUMMY: devDummy_ = !devDummy_; break;
        default:
            if (c >= DC_DUNGEON0 && c < DC_DUNGEON0 + int(dungeons().size()) && c < DC_BOSS) travel(MAP_DUNGEON, c - DC_DUNGEON0);
            break;
    }
}

void Game::renderDevStatus() {
    float w = float(r_.width()), h = float(r_.height());
    float px = h * 0.02f;
    float y = h * 0.245f;
    const DevFlags& f = sim_.dev;
    std::string flags;
    if (f.god) flags += " БЕССМЕРТИЕ";
    if (f.dmgMul > 1) flags += " УРОНX10";
    if (f.infMp) flags += " МАНА";
    if (f.speedMul > 1) flags += " СКОРОСТЬX2";
    if (f.freeze) flags += " ЗАМОРОЗКА";
    if (devSlow_) flags += " ЗАМЕДЛЕНИЕ";
    shadowText(w * 0.015f, y, px, "DEV" + flags, V4{0.75f, 0.55f, 1, 1});
    shadowText(w * 0.015f, y + px * 1.4f, px,
               "УРОН/С " + std::to_string(int(sim_.devDps())) + "  ВСЕГО " + shortNum(sim_.devDamageTotal), kWhite);
    if (devInfo_) {
        const Player& p = sim_.me();
        shadowText(w * 0.015f, y + px * 2.8f, px,
                   "FPS " + std::to_string(int(fps_ + 0.5f)) + "  X " + std::to_string(int(p.pos.x)) + " Y " +
                       std::to_string(int(p.pos.y)) + "  ВРАГИ " + std::to_string(sim_.enemies.size()) + "  СНАРЯДЫ " +
                       std::to_string(sim_.bullets.size()),
                   kGray);
    }
}

void Game::renderDev() {
    float w = float(r_.width()), h = float(r_.height());
    float x0 = w * 0.04f, y0 = h * 0.04f, pw = w * 0.92f, ph = h * 0.92f;
    float g = h * 0.012f, px = h * 0.024f;
    r_.rect(0, 0, w, h, V4{0, 0, 0, 0.45f});
    r_.rect(x0, y0, pw, ph, V4{0.03f, 0.02f, 0.07f, 0.95f});
    r_.rect(x0, y0, pw, 3, V4{0.65f, 0.45f, 1, 1});
    shadowText(x0 + g, y0 + g, px, "ПАНЕЛЬ РАЗРАБОТЧИКА", V4{0.75f, 0.55f, 1, 1});
    if (!sim_.devHost())
        r_.text(x0 + pw - g, y0 + g, px * 0.8f, "МИР И МОНСТРЫ - ТОЛЬКО У ХОСТА", V4{1, 0.6f, 0.4f, 1}, Align::Right);

    // Tabs and close.
    float th = h * 0.075f, ty = y0 + px * 2.0f;
    float tw = (pw - g * (DT_COUNT + 2)) / (DT_COUNT + 1);
    for (int t = 0; t < DT_COUNT; ++t)
        button(x0 + g + t * (tw + g), ty, tw, th, kDevTabs[t], A_DEVTAB0 + t, devTab_ == t, th * 0.36f);
    button(x0 + g + DT_COUNT * (tw + g), ty, tw, th, "ЗАКРЫТЬ", A_DEV, false, th * 0.36f);

    float cy = ty + th + g * 2, cx = x0 + g, cw = pw - 2 * g;
    // A grid of command buttons, cols per row.
    struct Cmd {
        std::string label;
        int action;
        bool on;
    };
    auto grid = [&](const std::vector<Cmd>& cmds, int cols, float bh, float top) {
        float bw = (cw - g * (cols - 1)) / cols;
        for (size_t i = 0; i < cmds.size(); ++i) {
            float bx = cx + (i % cols) * (bw + g), by = top + (i / cols) * (bh + g);
            float tpx = bh * 0.34f;
            while (tpx > bh * 0.2f && r_.textWidth(tpx, cmds[i].label) > bw - 8) tpx *= 0.9f;
            button(bx, by, bw, bh, cmds[i].label, cmds[i].action, cmds[i].on, tpx);
        }
        return top + ((cmds.size() + cols - 1) / cols) * (bh + g);
    };
    auto cmd = [&](int c) { return A_DEVCMD0 + c; };
    const DevFlags& f = sim_.dev;
    Player& p = sim_.me();
    float bh = h * 0.085f;

    if (devTab_ == DT_HERO) {
        float y = grid({{"БЕССМЕРТИЕ", cmd(DC_GOD), f.god},
                        {"УРОН X10", cmd(DC_DMG), f.dmgMul > 1},
                        {"БЕСКОНЕЧНАЯ МАНА", cmd(DC_INFMP), f.infMp},
                        {"СКОРОСТЬ X2", cmd(DC_SPEED), f.speedMul > 1},
                        {"+1 УРОВЕНЬ", cmd(DC_LVL1), false},
                        {"УРОВЕНЬ 20", cmd(DC_LVL20), false},
                        {"МАКС. ХАРАКТЕРИСТИКИ", cmd(DC_MAXSTATS), false},
                        {"ВЫЛЕЧИТЬ", cmd(DC_HEAL), false},
                        {"ЛУЧШЕЕ СНАРЯЖЕНИЕ", cmd(DC_BESTGEAR), false},
                        {"ОТКРЫТЬ ВСЕ КЛАССЫ", cmd(DC_UNLOCK), false},
                        {"НОВЫЙ ГЕРОЙ", cmd(DC_NEWHERO), false},
                        {"СБРОС СЧЕТЧИКА УРОНА", cmd(DC_RESETDPS), false}},
                       4, bh, cy);
        Stats st = p.total();
        std::string s1 = classDef(p.cls).name + "  УР. " + std::to_string(p.level) + "  ЗДОРОВЬЕ " + std::to_string(p.hp) +
                         "/" + std::to_string(p.maxHp()) + "  МАНА " + std::to_string(int(p.mp)) + "/" +
                         std::to_string(p.maxMp());
        std::string s2 = "АТК " + std::to_string(st.att) + "  ЗАЩ " + std::to_string(st.def) + "  СКОР " +
                         std::to_string(st.spd) + "  ЛОВК " + std::to_string(st.dex) + "  ЖИВ " + std::to_string(st.vit) +
                         "  МУДР " + std::to_string(st.wis);
        r_.text(cx, y + g, px, s1, kWhite);
        r_.text(cx, y + g + px * 1.6f, px, s2, kGray);
        r_.text(cx, y + g + px * 3.2f, px, "ОРУЖИЕ: " + itemDef(p.equip[ES_WEAPON]).name,
                tierColor(itemDef(p.equip[ES_WEAPON]).tier, itemDef(p.equip[ES_WEAPON]).unique));
    } else if (devTab_ == DT_ITEMS) {
        std::vector<Cmd> cats;
        for (int k = 0; k < kDevCatCount; ++k) cats.push_back({kDevCats[k], A_DEVCAT0 + k, devCat_ == k});
        float y = grid(cats, kDevCatCount, h * 0.065f, cy);
        y = grid({{"КАЧЕСТВО: " + std::string(kQualityNames[devQuality_]), cmd(DC_QUALITY), devQuality_ > 0},
                  {"+10 ЗЕЛИЙ", cmd(DC_POTS), false},
                  {"ОЧИСТИТЬ СУМКУ", cmd(DC_CLEARINV), false},
                  {"<", cmd(DC_PREV), false},
                  {">", cmd(DC_NEXT), false}},
                 5, h * 0.065f, y);
        std::vector<int> list = devItemList();
        float s = h * 0.088f;
        int cols = std::max(1, int((cw + g) / (s + g)));
        int rows = std::max(1, int((y0 + ph - y - px * 2.2f + g) / (s + g)));
        devPerPage_ = cols * rows;
        int pages = std::max(1, int((list.size() + devPerPage_ - 1) / devPerPage_));
        devPage_ = std::min(devPage_, pages - 1);
        for (int k = 0; k < devPerPage_; ++k) {
            int idx = devPage_ * devPerPage_ + k;
            if (idx >= int(list.size()) || k >= 128) break;
            int id = list[idx];
            if (slotForItem(id) >= 0) id = withQuality(id, std::max(devQuality_, itemDef(id).minQuality));
            slot(cx + (k % cols) * (s + g), y + (k / cols) * (s + g), s, uint16_t(id), A_DEVITEM0 + k, false);
        }
        r_.text(cx, y0 + ph - g - px, px * 0.85f,
                "НАЖМИ НА ПРЕДМЕТ - ОН ПОЯВИТСЯ В СУМКЕ.  СТРАНИЦА " + std::to_string(devPage_ + 1) + "/" +
                    std::to_string(pages) + "  ВСЕГО " + std::to_string(list.size()),
                kGray);
    } else if (devTab_ == DT_WORLD) {
        std::vector<Cmd> cmds = {{"В ГОРОД", cmd(DC_HUB), false}, {"НА ОСТРОВ", cmd(DC_REALM), false}};
        for (size_t d = 0; d < dungeons().size() && d < 8; ++d)
            cmds.push_back({dungeons()[d].name, cmd(DC_DUNGEON0 + int(d)), false});
        cmds.push_back({"К БОССУ", cmd(DC_BOSS), false});
        cmds.push_back({"УБИТЬ ВСЕХ РЯДОМ", cmd(DC_KILLALL), false});
        cmds.push_back({"ЗАМОРОЗИТЬ ВРАГОВ", cmd(DC_FREEZE), f.freeze});
        cmds.push_back({"ЗАМЕДЛЕНИЕ X0.25", cmd(DC_SLOW), devSlow_});
        cmds.push_back({"МЕШКИ ВСЕХ ВИДОВ", cmd(DC_BAGS), false});
        cmds.push_back({"FPS И КООРДИНАТЫ", cmd(DC_INFO), devInfo_});
        float y = grid(cmds, 4, bh, cy);
        r_.text(cx, y + g, px * 0.85f, "СЕЙЧАС: " + sim_.mapName() + ".  ЗАМЕДЛЕНИЕ ПОМОГАЕТ РАЗГЛЯДЕТЬ СНАРЯДЫ.", kGray);
    } else if (devTab_ == DT_MONSTERS) {
        float y = grid({{"МАНЕКЕН (НЕ ДВИГАЕТСЯ, 100M ЗДОРОВЬЯ)", cmd(DC_DUMMY), devDummy_},
                        {"ЗАМОРОЗИТЬ ВРАГОВ", cmd(DC_FREEZE), f.freeze},
                        {"УБИТЬ ВСЕХ РЯДОМ", cmd(DC_KILLALL), false}},
                       3, h * 0.07f, cy);
        std::vector<Cmd> mons;
        for (int e = 0; e < EN_COUNT; ++e) mons.push_back({enemyDefs()[e].name, A_DEVMON0 + e, enemyDefs()[e].boss});
        int cols = 6;
        float mh = std::min(h * 0.07f, (y0 + ph - y - px * 1.8f) / ((EN_COUNT + cols - 1) / cols) - g);
        y = grid(mons, cols, mh, y);
        r_.text(cx, y0 + ph - g - px, px * 0.85f, "ПОЯВЛЯЕТСЯ В 5 КЛЕТКАХ ПО НАПРАВЛЕНИЮ ВЗГЛЯДА. КРАСНЫЕ - БОССЫ.",
                kGray);
    }
}
