#pragma once
#include <cstdint>
#include <string>

#include "content.h"

constexpr int kVaultSize = 24;

struct CharSave {
    int cls = 0, level = 1, xp = 0, totalXp = 0, kills = 0, bossKills = 0, dungeons = 0;
    int hp = 0, hpPots = 0, mpPots = 0;
    Stats stats;
    uint16_t equip[ES_COUNT] = {};
    uint16_t inv[kInvSize] = {};
};

struct Account {
    int fame = 0, deaths = 0, bestFame = 0;
    uint32_t unlocked = 0;
    int bestLevel[CL_COUNT] = {};
    uint16_t vault[kVaultSize] = {};
    bool hasChar = false;
    CharSave ch;

    bool isUnlocked(int cls) const { return (unlocked >> cls) & 1u; }
    void ensureStarters();
    void load(const std::string& path);
    void save(const std::string& path) const;
};

// Fame earned for a fallen hero.
int fameFor(int totalXp, int kills, int bossKills, int dungeons, int level);
