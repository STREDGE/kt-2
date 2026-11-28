#include "account.h"

#include <cstdio>
#include <fstream>
#include <sstream>

void Account::ensureStarters() {
    for (int c = 0; c < CL_COUNT; ++c)
        if (classDef(c).unlockFrom < 0) unlocked |= 1u << c;
}

void Account::load(const std::string& path) {
    *this = Account{};
    std::ifstream f(path);
    std::string key;
    while (f >> key) {
        if (key == "fame") f >> fame;
        else if (key == "deaths") f >> deaths;
        else if (key == "bestfame") f >> bestFame;
        else if (key == "unlocked") f >> unlocked;
        else if (key == "best") for (int i = 0; i < CL_COUNT; ++i) f >> bestLevel[i];
        else if (key == "vault") for (int i = 0; i < kVaultSize; ++i) f >> vault[i];
        else if (key == "char") {
            hasChar = true;
            f >> ch.cls >> ch.level >> ch.xp >> ch.totalXp >> ch.kills >> ch.bossKills >> ch.dungeons >> ch.hp >>
                ch.hpPots >> ch.mpPots;
            for (int i = 0; i < ST_COUNT; ++i) f >> ch.stats.at(i);
            for (int i = 0; i < ES_COUNT; ++i) f >> ch.equip[i];
            for (int i = 0; i < kInvSize; ++i) f >> ch.inv[i];
            if (ch.cls < 0 || ch.cls >= CL_COUNT) hasChar = false;
        }
    }
    for (auto& v : vault)
        if (v >= itemCount()) v = 0;
    ensureStarters();
}

void Account::save(const std::string& path) const {
    std::ostringstream o;
    o << "fame " << fame << "\ndeaths " << deaths << "\nbestfame " << bestFame << "\nunlocked " << unlocked << "\nbest";
    for (int i = 0; i < CL_COUNT; ++i) o << ' ' << bestLevel[i];
    o << "\nvault";
    for (int i = 0; i < kVaultSize; ++i) o << ' ' << vault[i];
    o << "\n";
    if (hasChar) {
        o << "char " << ch.cls << ' ' << ch.level << ' ' << ch.xp << ' ' << ch.totalXp << ' ' << ch.kills << ' '
          << ch.bossKills << ' ' << ch.dungeons << ' ' << ch.hp << ' ' << ch.hpPots << ' ' << ch.mpPots;
        for (int i = 0; i < ST_COUNT; ++i) o << ' ' << ch.stats.get(i);
        for (int i = 0; i < ES_COUNT; ++i) o << ' ' << ch.equip[i];
        for (int i = 0; i < kInvSize; ++i) o << ' ' << ch.inv[i];
        o << "\n";
    }
    std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp);
        if (!f) return;
        f << o.str();
    }
    std::rename(tmp.c_str(), path.c_str());
}

int fameFor(int totalXp, int kills, int bossKills, int dungeons, int level) {
    return totalXp / 20 + kills / 5 + bossKills * 40 + dungeons * 25 + (level >= kMaxLevel ? 100 : 0);
}
