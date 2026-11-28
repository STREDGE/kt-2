#include "sprites.h"

#include <cstring>
#include <vector>

namespace {

struct Pal {
    char c;
    unsigned char r, g, b;
};

const Pal kPal[] = {
    {'k', 20, 16, 24},    {'w', 240, 240, 232}, {'s', 240, 190, 150}, {'S', 196, 140, 108},
    {'r', 214, 52, 52},   {'R', 128, 26, 32},   {'o', 242, 142, 42},  {'y', 250, 222, 72},
    {'Y', 186, 146, 40},  {'g', 84, 190, 72},   {'G', 36, 112, 46},   {'l', 164, 232, 92},
    {'b', 64, 112, 222},  {'B', 32, 52, 132},   {'c', 96, 212, 232},  {'p', 152, 72, 204},
    {'P', 82, 32, 122},   {'n', 142, 92, 52},   {'N', 86, 56, 30},    {'a', 152, 152, 164},
    {'A', 86, 86, 98},    {'m', 232, 102, 172}, {'h', 62, 42, 30},    {'e', 255, 70, 40},
    {'t', 60, 180, 170},  {'T', 30, 100, 96},
};

struct Art {
    SpriteId id;
    const char* rows[8];
};

// Original pixel art, 8x8, facing right.
const Art kArt[] = {
    {SP_MAGE, {"..BBB...", ".BBBBB.c", ".BsskB.w", "..bbbb.n", ".bbbbbsn", ".bbbbb.n", ".bbbbb.n", ".NN.NN.n"}},
    {SP_MAGE_W1, {"..BBB...", ".BBBBB.c", ".BsskB.w", "..bbbb.n", ".bbbbbsn", ".bbbbb.n", ".bbbb..n", "NN...NNn"}},
    {SP_MAGE_W2, {"..BBB...", ".BBBBB.c", ".BsskB.w", "..bbbb.n", ".bbbbbsn", ".bbbbb.n", "..bbbb.n", "..NNNN.n"}},
    {SP_MAGE_ATK, {"..BBB.cw", ".BBBBBn.", ".BsskBn.", "..bbbs..", ".bbbbb..", ".bbbbb..", ".bbbbb..", ".NN.NN.."}},

    {SP_ARCHER, {"..GGG...", ".GGGGGn.", ".GsskG.n", "..gggg.n", ".gggsg.n", "..gggg.n", "..g..gn.", ".NN..NN."}},
    {SP_ARCHER_W1, {"..GGG...", ".GGGGGn.", ".GsskG.n", "..gggg.n", ".gggsg.n", "..gggg.n", ".g...gn.", "NN....N."}},
    {SP_ARCHER_W2, {"..GGG...", ".GGGGGn.", ".GsskG.n", "..gggg.n", ".gggsg.n", "..gggg.n", "...gg.n.", "..NNN..."}},
    {SP_ARCHER_ATK, {"..GGG.n.", ".GGGGG.n", ".GsskGsn", "..ggggan", ".gggg..n", "..gggg.n", "..g..gn.", ".NN..NN."}},

    {SP_KNIGHT, {"..ar....", ".aaaa..w", ".aAkA.w.", ".aaaaw..", "aaRaas..", ".aRRa...", ".a..a...", ".AA.AA.."}},
    {SP_KNIGHT_W1, {"..ar....", ".aaaa..w", ".aAkA.w.", ".aaaaw..", "aaRaas..", ".aRRa...", "a....a..", "AA...AA."}},
    {SP_KNIGHT_W2, {"..ar....", ".aaaa..w", ".aAkA.w.", ".aaaaw..", "aaRaas..", ".aRRa...", "..aa....", "..AAA..."}},
    {SP_KNIGHT_ATK, {"..ar....", ".aaaa...", ".aAkA...", ".aaaasww", "aaRaa.ww", ".aRRa...", ".a..a...", ".AA.AA.."}},

    {SP_PRIEST, {"..yyy...", ".yssy..y", ".yskY.Yw", ".wwww.Y.", "wwYwwsY.", ".wwYw...", ".wwwww..", ".YY.YY.."}},
    {SP_PRIEST_W1, {"..yyy...", ".yssy..y", ".yskY.Yw", ".wwww.Y.", "wwYwwsY.", ".wwYw...", "wwwww...", "YY...YY."}},
    {SP_PRIEST_W2, {"..yyy...", ".yssy..y", ".yskY.Yw", ".wwww.Y.", "wwYwwsY.", ".wwYw...", "..www...", "..YYY..."}},
    {SP_PRIEST_ATK, {"..yyy.yw", ".yssy.Y.", ".yskYY..", ".wwwws..", "wwYww...", ".wwYw...", ".wwwww..", ".YY.YY.."}},

    {SP_SLIME, {"........", "........", "..llll..", ".llllll.", ".lkllkl.", "llllllll", "GGGGGGGG", "........"}},
    {SP_SLIME2, {"........", "........", "........", "..llll..", ".lkllkl.", "llllllll", "GGGGGGGG", "GGGGGGGG"}},
    {SP_CRAB, {"........", "r.....r.", "rr...rr.", ".rrrrr..", "rrkrkrr.", ".rrrrr..", "r.r.r.r.", "........"}},
    {SP_CRAB2, {"........", "........", "rr...rr.", "rrrrrrr.", ".rkrkr..", ".rrrrr..", ".r.r.r..", "r.....r."}},
    {SP_WOLF, {"........", "......a.", ".....aaa", "a...aaek", ".aaaaaa.", ".aaaaa..", ".a..a.a.", ".A..A.A."}},
    {SP_WOLF2, {"........", "......a.", "a....aaa", ".a..aaek", ".aaaaaa.", ".aaaaa..", "a.a...a.", "A..A...A"}},
    {SP_GOBLIN, {"........", "..ggg...", ".gkgg.n.", "g.ggg..n", ".nnnnsn.", ".nnnn..n", ".n..n.n.", ".N..N..."}},
    {SP_GOBLIN2, {"........", "..ggg...", ".gkgg.n.", "g.ggg..n", ".nnnnsn.", ".nnnn..n", "n....nn.", "N....N.."}},
    {SP_SHAMAN, {"..ppp..y", ".pwwp..n", ".pkwk..n", ".ppppp.n", "pppppppn", ".ppppp.n", ".ppppp.n", ".PP.PP.n"}},
    {SP_SHAMAN2, {"..ppp.y.", ".pwwp.yn", ".pkwk..n", ".ppppp.n", "pppppppn", ".ppppp.n", "pppppp.n", "PP...PPn"}},
    {SP_TREANT, {".GgGgG..", "GgGgGgG.", ".GnnnG..", "..nene..", ".nnnnnn.", "n.nnnn.n", "..nnnn..", ".NN..NN."}},
    {SP_TREANT2, {"GgGgGg..", ".GgGgGG.", ".GnnnG..", "..nene..", "nnnnnnn.", "..nnnn..", "..nnnn..", "NN....NN"}},
    {SP_GOLEM, {"..AAA...", ".AaeaA..", "AAaaaAA.", "aAaaaAa.", "aAaaaAa.", ".AaaaA..", ".AA.AA..", "AAA.AAA."}},
    {SP_GOLEM2, {"..AAA...", ".AaeaA..", "AAaaaAA.", "aAaaaAa.", "aAaaaAa.", ".AaaaA..", "AA...AA.", "AA...AA."}},
    {SP_DKNIGHT, {"..PPP...", ".PAAAP..", ".AeAe..p", ".PAAAP.p", "PAAAAAsp", ".PAAAP..", ".A...A..", "AA...AA."}},
    {SP_DKNIGHT2, {"..PPP..p", ".PAAAP.p", ".AeAe.p.", ".PAAAPs.", "PAAAAA..", ".PAAAP..", "..A.A...", ".AA.AA.."}},
    {SP_BOSS, {".y.y.y..", ".yyyyy..", ".AeAeA..", "oAAAAAo.", "AAoAoAA.", ".AAAAA..", "AAAAAAA.", "A.A.A.A."}},
    {SP_BOSS2, {"y.y.y.y.", ".yyyyy..", ".AeAeA..", "oAAAAAo.", "AoAAAoA.", "AAAAAAA.", ".AAAAA..", ".A.A.A.."}},
    {SP_IMP, {"........", ".r...r..", ".rrrrr..", ".reree..", "..rrr..r", ".rrrrrr.", "..r.r...", ".R...R.."}},
    {SP_IMP2, {".r...r..", ".rrrrr..", ".reree..", "..rrr...", ".rrrrrrr", "..rrr...", ".r...r..", "R.....R."}},

    {SP_P_BOLT, {"........", "........", "..bcc...", ".bcwwc..", ".bcwwc..", "..bcc...", "........", "........"}},
    {SP_P_ARROW, {"........", "........", "........", "n.....a.", "nnnnnnaa", "n.....a.", "........", "........"}},
    {SP_P_SLASH, {"....ww..", "......w.", ".......w", ".......w", ".......w", "......w.", "....ww..", "........"}},
    {SP_P_HOLY, {"........", "...y....", "..yyy...", ".yywyy..", "..yyy...", "...y....", "........", "........"}},
    {SP_P_ORB_R, {"........", "..rrrr..", ".rrooro.", ".rowwor.", ".rowwor.", ".rrooro.", "..rrrr..", "........"}},
    {SP_P_ORB_P, {"........", "..pppp..", ".ppmmpp.", ".pmwwmp.", ".pmwwmp.", ".ppmmpp.", "..pppp..", "........"}},
    {SP_P_ORB_G, {"........", "..GGGG..", ".GGllGG.", ".GlwwlG.", ".GlwwlG.", ".GGllGG.", "..GGGG..", "........"}},
    {SP_P_ORB_Y, {"........", "..oooo..", ".ooyyoo.", ".oywwyo.", ".oywwyo.", ".ooyyoo.", "..oooo..", "........"}},
    {SP_P_SHARD, {"........", "........", "...aa...", "..aAAa..", ".aAAAAa.", "..aAAa..", "...aa...", "........"}},
    {SP_P_STAR, {"...t....", "...t....", "..ttt...", "tttwttt.", "..ttt...", "...t....", "...t....", "........"}},

    {SP_I_STAFF, {"......cw", ".....nc.", "....n...", "...n....", "..n.....", ".n......", "n.......", "........"}},
    {SP_I_BOW, {"..nn....", "....n...", ".....n..", "a....n..", ".....n..", "....n...", "..nn....", "........"}},
    {SP_I_SWORD, {"......w.", ".....w..", "....w...", "...w....", ".Yw.....", "..Y.....", ".n.Y....", "n......."}},
    {SP_I_WAND, {"......y.", ".....yw.", ".....Y..", "....Y...", "...n....", "..n.....", ".n......", "........"}},
    {SP_I_ROBE, {"..b..b..", ".bbbbbb.", "bbbbbbbb", "b.bbbb.b", "..bbbb..", "..bbbb..", ".bbbbbb.", ".bbbbbb."}},
    {SP_I_LEATHER, {"........", ".nn..nn.", "nnnnnnnn", "n.nNnn.n", "..nNnn..", "..nnnn..", "..nnnn..", "........"}},
    {SP_I_PLATE, {"........", ".aa..aa.", "aaaaaaaa", "a.aAAa.a", "..aAAa..", "..aaaa..", "..aaaa..", "........"}},
    {SP_I_RING, {"........", "...cc...", "..cwwc..", "..y..y..", ".y....y.", ".y....y.", "..yyyy..", "........"}},
    {SP_I_ORB, {"........", "..pppp..", ".pmmppp.", ".pmwppp.", ".ppppp..", "..pppp..", "..YYYY..", ".YYYYYY."}},
    {SP_I_QUIVER, {"..a.a...", "..n.n...", ".NNNN...", ".NnnN...", ".NnnN...", ".NnnN...", ".NNNN...", "........"}},
    {SP_I_SHIELD, {"........", ".aaaaaa.", ".arrrra.", ".arwwra.", ".arrrra.", "..arra..", "...aa...", "........"}},
    {SP_I_TOME, {"........", ".YYYYYY.", ".YwwwwnY", ".YwrrwnY", ".YwwwwnY", ".YYYYYY.", "........", "........"}},
    {SP_I_HPPOT, {"...aa...", "...nn...", "..wrrw..", ".wrrrrw.", ".rrrrrr.", ".rrrrrr.", "..rrrr..", "........"}},
    {SP_I_MPPOT, {"...aa...", "...nn...", "..wbbw..", ".wbbbbw.", ".bbbbbb.", ".bbbbbb.", "..bbbb..", "........"}},

    {SP_BAG_BROWN, {"........", "...nn...", "..N..N..", ".nnnnnn.", "nnnnnnnn", "nnnyynnn", ".nnnnnn.", "........"}},
    {SP_BAG_PURPLE, {"........", "...pp...", "..P..P..", ".pppppp.", "pppppppp", "pppyyppp", ".pppppp.", "........"}},
    {SP_BAG_WHITE, {"........", "...ww...", "..a..a..", ".wwwwww.", "wwwwwwww", "wwwyywww", ".wwwwww.", "........"}},
    {SP_TREE, {"..GgG...", ".GgggGG.", "GggGgggG", "GgggGggG", ".GGgGGG.", "...nn...", "...nn...", "..NNNN.."}},
    {SP_PINE, {"...G....", "..GgG...", ".GgGgG..", "..GgG...", ".GgGgG..", "GgGgGgG.", "...n....", "..NNN..."}},
    {SP_ROCK, {"........", "........", "........", "..aaa...", ".aaaAa..", "aaAaaAa.", "AAAAAAA.", "........"}},
    {SP_BUSH, {"........", "........", "........", "..gGg...", ".gGgGg..", "gGgrgGg.", ".GGGGG..", "........"}},
    {SP_FLOWER, {"........", "........", "........", "........", "..y.m...", ".yoymwm.", "..G.G...", "..G.G..."}},
    {SP_PORTAL, {"..pppp..", ".pmmmmp.", "pmPPPPmp", "pmPkkPmp", "pmPkkPmp", "pmPPPPmp", ".pmmmmp.", "..pppp.."}},
};

constexpr int kAtlasSize = 512;
constexpr int kCell = 10;

void setPx(std::vector<unsigned char>& px, int x, int y, unsigned char r, unsigned char g, unsigned char b,
           unsigned char a) {
    unsigned char* p = &px[(size_t(y) * kAtlasSize + x) * 4];
    p[0] = r; p[1] = g; p[2] = b; p[3] = a;
}

bool lookup(char c, unsigned char& r, unsigned char& g, unsigned char& b) {
    for (const auto& p : kPal)
        if (p.c == c) { r = p.r; g = p.g; b = p.b; return true; }
    return false;
}

}  // namespace

void Atlas::build() {
    std::vector<unsigned char> px(size_t(kAtlasSize) * kAtlasSize * 4, 0);
    const int perRow = kAtlasSize / kCell;
    for (int i = 0; i < SP_COUNT; ++i) sprite[i] = {0, 0, 0, 0};
    int n = int(sizeof(kArt) / sizeof(kArt[0]));
    for (int i = 0; i < n; ++i) {
        const Art& art = kArt[i];
        int cx = (int(art.id) % perRow) * kCell, cy = (int(art.id) / perRow) * kCell;
        bool solid[8][8] = {};
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                unsigned char r, g, b;
                if (lookup(art.rows[y][x], r, g, b)) {
                    solid[y][x] = true;
                    setPx(px, cx + 1 + x, cy + 1 + y, r, g, b, 255);
                }
            }
        // Black outline around opaque pixels, like classic pixel RPG sprites.
        for (int y = -1; y <= 8; ++y)
            for (int x = -1; x <= 8; ++x) {
                bool inside = x >= 0 && y >= 0 && x < 8 && y < 8;
                if (inside && solid[y][x]) continue;
                bool near = false;
                for (int dy = -1; dy <= 1 && !near; ++dy)
                    for (int dx = -1; dx <= 1 && !near; ++dx) {
                        if (dx != 0 && dy != 0) continue;
                        int nx = x + dx, ny = y + dy;
                        if (nx >= 0 && ny >= 0 && nx < 8 && ny < 8 && solid[ny][nx]) near = true;
                    }
                if (near) setPx(px, cx + 1 + x, cy + 1 + y, 10, 8, 14, 255);
            }
        sprite[art.id] = {float(cx) / kAtlasSize, float(cy) / kAtlasSize, float(cx + kCell) / kAtlasSize,
                          float(cy + kCell) / kAtlasSize};
    }

    // Procedural 8x8 ground textures, placed below the sprite cells.
    struct TileDef {
        unsigned char r, g, b;
        int noise;
        int pattern;
    };
    const TileDef defs[TX_COUNT] = {
        {84, 160, 70, 18, 0},   {96, 172, 76, 18, 1},   {48, 112, 52, 16, 0},   {222, 204, 140, 14, 0},
        {84, 170, 210, 10, 2},  {40, 90, 180, 10, 2},   {120, 116, 104, 18, 0}, {132, 128, 136, 10, 3},
        {96, 92, 104, 12, 3},   {150, 146, 156, 10, 0}, {70, 62, 64, 14, 0},    {220, 90, 30, 30, 2},
    };
    Rng rng(9001);
    int ty0 = ((SP_COUNT + perRow - 1) / perRow) * kCell + 4;
    for (int t = 0; t < TX_COUNT; ++t) {
        int cx = 4 + t * 10, cy = ty0;
        const TileDef& d = defs[t];
        long sr = 0, sg = 0, sb = 0;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                int v = int(rng.range(-1.0f, 1.0f) * d.noise);
                if (d.pattern == 1 && ((x + y * 3) % 7 == 0)) v += 22;
                if (d.pattern == 2 && ((y == 2 && x > 1 && x < 5) || (y == 6 && x > 3 && x < 7))) v += 40;
                if (d.pattern == 3 && (y == 0 || y == 4 || (y < 4 && x == 0) || (y >= 4 && x == 4))) v -= 34;
                int r = clampf(float(d.r + v), 0, 255), g = clampf(float(d.g + v), 0, 255), b = clampf(float(d.b + v), 0, 255);
                sr += r; sg += g; sb += b;
                // Duplicate a 1px border so nearest sampling never bleeds.
                for (int oy = (y == 0 ? -1 : 0); oy <= (y == 7 ? 1 : 0); ++oy)
                    for (int ox = (x == 0 ? -1 : 0); ox <= (x == 7 ? 1 : 0); ++ox)
                        setPx(px, cx + x + ox, cy + y + oy, (unsigned char)r, (unsigned char)g, (unsigned char)b, 255);
            }
        float e = 0.01f / kAtlasSize;
        tile[t] = {float(cx) / kAtlasSize + e, float(cy) / kAtlasSize + e, float(cx + 8) / kAtlasSize - e,
                   float(cy + 8) / kAtlasSize - e};
        tileColor[t] = {sr / 64.0f / 255.0f, sg / 64.0f / 255.0f, sb / 64.0f / 255.0f, 1};
    }
    tex = createTextureRGBA(kAtlasSize, kAtlasSize, px.data(), true);
}
