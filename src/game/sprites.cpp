#include "sprites.h"

#include "png_art.h"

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
    {'u', 176, 124, 74},  {'U', 62, 40, 24},   {'v', 196, 130, 236}, {'q', 236, 120, 186},
    {'Q', 150, 48, 108},  {'j', 255, 196, 226}, {'z', 232, 38, 42},   {'Z', 124, 14, 22},
    {'i', 255, 128, 104}, {'f', 176, 206, 255}, {'F', 52, 96, 222},   {'d', 116, 150, 214},
};

struct Art {
    SpriteId id;
    const char* rows[8];
};

// Original pixel art, 8x8, facing right.
const Art kArt[] = {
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

    {SP_GULL, {"........", "........", "w.....w.", "ww...ww.", ".wwwww..", "..wkwo..", "...ww...", "........"}},
    {SP_WORM, {"........", "....oo..", "...okeo.", "...ooo..", "..oo....", ".oo.....", "oo......", "Y.Y.Y.Y."}},
    {SP_BOAR, {"........", "........", "......n.", ".nnnnnnn", "nnnnnkwn", ".nnnnnn.", ".n.n.n..", ".N.N.N.."}},
    {SP_SCARECROW, {"..yyy...", ".nnnnn..", "..sks...", "nnnnnnn.", "y.nnn.y.", "..nnn...", "...n....", "...n...."}},
    {SP_SPIDER, {"........", "k.k..k.k", ".k.kk.k.", "..kPPk..", "kkPePPkk", "..kPPk..", ".k.kk.k.", "k......k"}},
    {SP_WITCH, {"...k....", "..kkk...", ".kkkkk..", "..gkg..l", ".PPPPP.n", "PPPPPPsn", ".PPPP..n", ".kk.kk.n"}},
    {SP_HARPY, {"........", "a.....a.", "aa.s.aa.", ".aassaa.", "..aska..", "..aaa...", "..y.y...", "........"}},
    {SP_OGRE, {".GGGG...", "GgkgkG..", "GggggG..", "nnnnnnn.", "GnnnnnG.", "GnnnnnG.", ".nn.nn..", ".GG.GG.."}},
    {SP_FIRESPIRIT, {"...o....", "..oyo...", ".oyyyo..", ".oywyo..", "oyekeyo.", ".oyyyo..", "..ooo...", "...o...."}},
    {SP_ASHGUARD, {"..AAA...", ".AoAoA..", ".AAAAA.R", "RAAAAAR.", "RARRRAs.", ".ARRRA..", ".A...A..", "AA...AA."}},
    {SP_DEMON, {"r.....r.", ".r...r..", ".rrrrr..", "rrerery.", "RrrrrrR.", ".rrrrr..", ".r...r..", "RR...RR."}},
    {SP_THORNLORD, {"G.G.G.G.", ".GgGgG..", "GgeggeG.", "GnnnnnG.", "nnnGnnnn", "GnnnnnG.", ".nn.nn..", "nn...nn."}},
    {SP_COLOSSUS, {"..aaaa..", ".aAeeAa.", "aaAAAAaa", "aAaaaaAa", "aAaaaaAa", ".aAaaAa.", ".aa..aa.", "aaa..aaa"}},
    {SP_RAT, {"........", "........", "........", "....aa..", ".aaaaake", "aaaaaa..", "m.a..a..", "........"}},
    {SP_BAT, {"........", "P.....P.", "PP.k.PP.", "PPPkPPP.", ".PkekP..", "..PPP...", "........", "........"}},
    {SP_RATKING, {".y.y.y..", ".yyyyy..", ".aaaaa..", "aakaakaa", "aaaaaaae", ".aaaaaa.", "maa..aa.", "........"}},
    {SP_SPIDERLING, {"........", "........", "........", "..k..k..", ".kkPPkk.", "..kPek..", ".k.kk.k.", "........"}},
    {SP_BROODMOTHER, {"k.k..k.k", ".kPPPPk.", "kPPePePk", ".PPPPPP.", "kPPlPPPk", ".kPPPPk.", "k.k..k.k", "k......k"}},
    {SP_SKELETON, {"..www...", ".wkwkw..", "..www...", "..w.w...", ".wwwwwa.", "..w.w..a", ".w...w..", ".w...w.."}},
    {SP_GHOST, {"..ccc...", ".cwwwc..", ".wkwkw..", ".wwwww..", ".cwwwc..", ".cwwwwc.", ".c.c.c..", "........"}},
    {SP_DROWNED, {"..ttt...", ".tsskt..", ".tssst..", ".TTTT...", "TTTTTs..", ".TTTT...", ".T..T...", ".T..T..."}},
    {SP_CRYPTKEEPER, {".PPPPP..", "PwwwwwP.", "PwkwkwP.", ".PwwwP..", "PPPPPPPy", "PPpPPPPn", ".PPPPP.n", "PP...PPn"}},
    {SP_SMITHGOLEM, {"..AAA...", ".AoooA..", "AAAAAAA.", "AoAAAoA.", "AAAAAAA.", ".AAAAA..", ".AA.AA..", "AAA.AAA."}},
    {SP_FORGELORD, {"o.o.o.o.", ".RRRRR..", "RReReRR.", "RRRRRRRo", "RoRRRoRo", ".RRRRRo.", ".RR.RR..", "RRR.RRR."}},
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

    {SP_P_DAGGER, {"........", "........", "....w...", "nnaaaww.", "....w...", "........", "........", "........"}},
    {SP_P_SPEAR, {"........", "........", "........", "nnnnnnaw", "........", "........", "........", "........"}},
    {SP_P_XBOLT, {"........", "........", "......a.", "NNNNNaaa", "......a.", "........", "........", "........"}},
    {SP_P_STONE, {"........", "........", "...aa...", "..aAAa..", "..aAAa..", "...aa...", "........", "........"}},
    {SP_P_WEB, {"........", "w.w.w...", ".www....", "wwwww...", ".www....", "w.w.w...", "........", "........"}},
    {SP_P_FIRE, {"........", "...o....", "..oyo...", ".oywyoo.", "..oyo...", "...o....", "........", "........"}},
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

    {SP_I_DAGGER, {"........", "......w.", ".....w..", "....w...", "..Yw....", "...Y....", "..n.....", ".n......"}},
    {SP_I_SPEAR, {".......w", "......a.", ".....n..", "....n...", "...n....", "..n.....", ".n......", "n......."}},
    {SP_I_XBOW, {"........", "n.....n.", ".n...n..", "..nnn...", "aaanaaa.", "...n....", "...n....", "...N...."}},
    {SP_I_SLING, {"........", "..n.n...", "..n.n...", "...n....", "...n....", "...N....", "..aa....", "..aa...."}},
    {SP_I_SEED, {"........", "...n....", "..NNN...", ".NNNNN..", ".nnnnn..", ".nnnnn..", "..nnn...", "...n...."}},
    {SP_I_TRAP, {"........", "........", "a.a.a.a.", "aaaaaaa.", "a.....a.", "aaaaaaa.", "a.a.a.a.", "........"}},
    {SP_I_RELIC, {"...y....", "..yYy...", "...y....", ".yyyyy..", "...y....", "...y....", "..YYY...", ".YYYYY.."}},
    {SP_I_MIRROR, {"..YYY...", ".YcccY..", ".YcwcY..", ".YcccY..", "..YYY...", "...n....", "...n....", "..NNN..."}},
    {SP_I_CLOAK, {"..AA....", ".AAAA...", "AAkkAA..", "AAAAAA..", "AArrAA..", "AAAAAA..", "AAAAAAA.", "A.A.A.A."}},
    {SP_I_FLASK, {"...aa...", "...nn...", "...ll...", "..llll..", ".llllll.", ".lllkll.", "..llll..", "........"}},
    {SP_I_SPURS, {"........", "....y...", "...yyy..", "aaaay...", "a.......", "aaaaaa..", "......y.", "........"}},
    {SP_I_BANNER, {"n.......", "nrrrr...", "nrYrr...", "nrrrr...", "nrr.....", "n.......", "n.......", "N......."}},
    {SP_I_BOMB, {"....o...", "...n....", "..AAA...", ".AAAAA..", ".AwAAA..", ".AAAAA..", "..AAA...", "........"}},
    {SP_I_GEAR, {"...a....", ".a.a.a..", "..aaa...", "aaaAaaa.", "..aaa...", ".a.a.a..", "...a....", "........"}},
    {SP_I_PIPE, {"........", "......n.", ".....n..", "....n...", "...n.k..", "..n.....", ".n.k....", "n......."}},
    {SP_I_TOTEM, {"..www...", ".wkwkw..", "..www...", "..nnn...", "..non...", "..nnn...", "..non...", "..NNN..."}},
    {SP_I_STATPOT, {"...aa...", "...nn...", "..wyyw..", ".wyyyyw.", ".yyyyyy.", ".yyyyyy.", "..yyyy..", "........"}},
    {SP_TREE, {"..GgG...", ".GgggGG.", "GggGgggG", "GgggGggG", ".GGgGGG.", "...nn...", "...nn...", "..NNNN.."}},
    {SP_PINE, {"...G....", "..GgG...", ".GgGgG..", "..GgG...", ".GgGgG..", "GgGgGgG.", "...n....", "..NNN..."}},
    {SP_ROCK, {"........", "........", "........", "..aaa...", ".aaaAa..", "aaAaaAa.", "AAAAAAA.", "........"}},
    {SP_BUSH, {"........", "........", "........", "..gGg...", ".gGgGg..", "gGgrgGg.", ".GGGGG..", "........"}},
    {SP_FLOWER, {"........", "........", "........", "........", "..y.m...", ".yoymwm.", "..G.G...", "..G.G..."}},
    {SP_PORTAL, {"..pppp..", ".pmmmmp.", "pmPPPPmp", "pmPkkPmp", "pmPkkPmp", "pmPPPPmp", ".pmmmmp.", "..pppp.."}},
    {SP_PORTAL2, {"..oooo..", ".oyyyyo.", "oyRRRRyo", "oyRkkRyo", "oyRkkRyo", "oyRRRRyo", ".oyyyyo.", "..oooo.."}},
    {SP_CHEST, {"........", ".nnnnnn.", "nNNNNNNn", "nnnyynnn", "nNNyyNNn", "nNNNNNNn", "nnnnnnnn", "........"}},
    {SP_FOUNTAIN, {"...c....", "..cwc...", "...c....", ".aacaa..", "acccccca", "aacccaa.", ".aaaaaa.", "........"}},
    {SP_TURRET, {"........", "...aaa..", "..aAAaaa", "..aAAa..", "...aa...", "..nnnn..", ".n....n.", "n......n"}},
    {SP_SPIRIT, {"........", "..ccc...", ".cwwwc..", ".cwkwc..", ".cwwwc..", "..ccc...", "...c....", "........"}},
    {SP_TORCH, {"...o....", "..oyo...", "...o....", "...n....", "...n....", "...n....", "...n....", "..NNN..."}},
    {SP_BONES, {"........", "........", "........", "w...w...", ".www....", "w...w.ww", "...wwww.", "........"}},
};


struct ClassArt {
    const char* idle[8];
    const char* atk[8];
};

// Original hero designs, in ClassId order.
const ClassArt kClassArt[16] = {
    {{"..BBB...", ".BBBBB.c", ".BsskB.w", "..bbbb.n", ".bbbbbsn", ".bbbbb.n", ".bbbbb.n", ".NN.NN.n"},
     {"..BBB.cw", ".BBBBBn.", ".BsskBn.", "..bbbs..", ".bbbbb..", ".bbbbb..", ".bbbbb..", ".NN.NN.."}},
    {{"..NNN...", ".NNNNNg.", ".NsskN.G", "..GGGG.n", ".GGGGGsn", ".GgGGG.n", ".GGGGG.n", ".NN.NN.n"},
     {"..NNN.gG", ".NNNNNn.", ".NsskNn.", "..GGGs..", ".GGGGG..", ".GgGGG..", ".GGGGG..", ".NN.NN.."}},
    {{"..GGG...", ".GGGGGn.", ".GsskG.n", "..gggg.n", ".gggsg.n", "..gggg.n", "..g..gn.", ".NN..NN."},
     {"..GGG.n.", ".GGGGG.n", ".GsskGsn", "..ggggan", ".gggg..n", "..gggg.n", "..g..gn.", ".NN..NN."}},
    {{"..nnn...", ".nnnnnn.", ".TsskTn.", "..tttt.n", ".tttst.n", "..tttt.n", "..t..tn.", ".NN..NN."},
     {"..nnn.n.", ".nnnnn.n", ".TsskTsn", "..ttttan", ".tttt..n", "..tttt.n", "..t..tn.", ".NN..NN."}},
    {{"..ar....", ".aaaa..w", ".aAkA.w.", ".aaaaw..", "aaRaas..", ".aRRa...", ".a..a...", ".AA.AA.."},
     {"..ar....", ".aaaa...", ".aAkA...", ".aaaasww", "aaRaa.ww", ".aRRa...", ".a..a...", ".AA.AA.."}},
    {{"..YYY...", ".YyyY..w", ".YskY.w.", ".wwwyw..", "wwyyws..", ".wwyw...", ".w..w...", ".YY.YY.."},
     {"..YYY...", ".YyyY...", ".YskY...", ".wwwwsww", "wwyyw.ww", ".wwyw...", ".w..w...", ".YY.YY.."}},
    {{"..yyy...", ".yssy..y", ".yskY.Yw", ".wwww.Y.", "wwYwwsY.", ".wwYw...", ".wwwww..", ".YY.YY.."},
     {"..yyy.yw", ".yssy.Y.", ".yskYY..", ".wwwws..", "wwYww...", ".wwYw...", ".wwwww..", ".YY.YY.."}},
    {{"..ppp...", ".ppppp.c", ".pwwkp.w", "..cccc.Y", ".ccccsY.", ".cpccc..", ".ccccc..", ".PP.PP.."},
     {"..ppp.cw", ".ppppp.Y", ".pwwkpY.", "..cccs..", ".ccccc..", ".cpccc..", ".ccccc..", ".PP.PP.."}},
    {{"..AAA...", ".AAAAA..", ".AsskA..", "..rrrr..", ".AAAAsa.", ".AAAA...", ".A..A...", ".kk.kk.."},
     {"..AAA...", ".AAAAA..", ".AsskA..", "..rrrrsa", ".AAAA..a", ".AAAA...", ".A..A...", ".kk.kk.."}},
    {{"..GGG...", ".GGGGG..", ".GsskG..", ".PPPP...", "PPPPPsl.", ".PPPP.l.", ".P..P...", ".NN.NN.."},
     {"..GGG...", ".GGGGG..", ".GsskG..", ".PPPPs.l", "PPPPP..l", ".PPPP...", ".P..P...", ".NN.NN.."}},
    {{"..bB...w", ".aaaa..a", ".aAkA.a.", ".aaaaa..", "aaBaas..", ".aBBa...", ".a..a...", ".BB.BB.."},
     {".bB.....", ".aaaa...", ".aAkA...", ".aaasaaw", "aaBaa...", ".aBBa...", ".a..a...", ".BB.BB.."}},
    {{"..GGG..Y", ".GaaaG.a", ".GAkA.a.", "GGGGGa..", "GYGGsa..", "GYGGG...", ".G..G...", ".NN.NN.."},
     {"..GGG...", ".GaaaG..", ".GAkA...", "GGGGGsaa", "GYGGG..a", "GYGGG...", ".G..G...", ".NN.NN.."}},
    {{".nnnnn..", "..nnn...", ".Ssskn..", ".RRRR...", "RRRRsnn.", ".RRRR.n.", ".R..R...", ".NN.NN.."},
     {".nnnnn..", "..nnn...", ".Ssskn..", ".RRRRsnn", "RRRR..na", ".RRRR...", ".R..R...", ".NN.NN.."}},
    {{"..hhh...", ".hcckh..", ".hsssh..", ".oooo...", "ooaooso.", ".oooo.a.", ".o..o...", ".AA.AA.."},
     {"..hhh...", ".hcckh..", ".hsssh..", ".oooosaa", "ooaoo..a", ".oooo...", ".o..o...", ".AA.AA.."}},
    {{".YYYYY..", "..yyy...", ".ssksh..", "..llll..", ".lllls.n", "..llll.a", "..l..l..", ".NN..NN."},
     {".YYYYY..", "..yyy..a", ".ssksh.n", "..lllls.", ".llll...", "..llll..", "..l..l..", ".NN..NN."}},
    {{"..www...", ".wkwkw.y", ".wwww..n", "..RRRR.n", ".RRRRRsn", ".RoRRR.n", ".RRRRR.n", ".NN.NN.n"},
     {"..www.yo", ".wkwkwn.", ".wwwwn..", "..RRRs..", ".RRRRR..", ".RoRRR..", ".RRRRR..", ".NN.NN.."}},
};

struct BigArt {
    SpriteId id;
    const char* rows[16];
};

// Detailed 16x16 loot bags, one per value tier.
const BigArt kBigArt[] = {
    {SP_BAG_BROWN, {"................", "......NN........", ".....NuuN.......", "......NN..N.....", ".....nnnnN......", "....nuunnnn.....", "...nunnnnnnn....", "..nunnnnUUnnn...", "..nnnnnUuuUnn...", ".nnnnnnUuuUnnn..", ".nnUnnnnUUnnnn..", ".nnnnnnnnnnnUn..", "..nnnUnnnnnnnn..", "..UnnnnnnnUnnU..", "...UUnnnnnnUU...", ".....UUUUUU....."}},
    {SP_BAG_PURPLE, {"................", "......PPPP......", ".....PvvvvP.....", "......PyyP......", ".....PppppP.....", "....PvppppppP...", "...PvpppppppP...", "..PvppPpppPppP..", "..PpppPpppPppP..", "..PpppPpppPppP..", "..PpppPpppPppP..", "..PppppPPPpppP..", "...PpppppppppP..", "....PPpppppPP...", "......PPPPP.....", "................"}},
    {SP_BAG_PINK, {"................", ".....QQ..QQ.....", "....QjjQQjjQ....", ".....QQjjQQ.....", "......QqqQ......", ".....QqqqqQ.....", "....QjqqqqqQ....", "...QjqqqqqqqQ...", "..QjqqqyyqqqqQ..", "..QqqqyYYyqqqQ..", "..QqqqqyyqqqqQ..", "..QqqqqqqqqqqQ..", "...QqqqqqqqqQ...", "....QQqqqqQQ....", "......QQQQ......", "................"}},
    {SP_BAG_RED, {"................", "......YYYY......", ".....YyyyyY.....", "......ZzzZ......", ".....ZzzzzZ.....", "....ZizzzzzZ....", "...ZizzzzzzzZ...", "..ZizzYYYYzzzZ..", "..ZzzYyiiyYzzZ..", "..ZzzYizziYzzZ..", "..ZzzYyiiyYzzZ..", "..ZzzzYYYYzzzZ..", "...ZzzzzzzzzZ...", "....ZZzzzzZZ....", "......ZZZZ......", "................"}},
    {SP_BAG_WHITE, {".......f........", "......fwf.......", ".....dFFFd......", "......FwwF......", ".....dwwwwd.....", "....dwwwwwwd....", "...dwfwwwwwwd...", "..dwfwwFFwwwwd..", "..dwwwFccFwwwd..", "..dwwFcwwcFwwd..", "..dwwwFccFwwwd..", "..dwwwwFFwwwwd..", "...dwwwwwwwwd...", "....ddwwwwdd....", "......dddd......", "................"}},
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
    bool placed[SP_COUNT] = {};
    auto place = [&](int id, const char* const* rows) {
        int cx = (id % perRow) * kCell, cy = (id / perRow) * kCell;
        bool solid[8][8] = {};
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                unsigned char r, g, b;
                if (lookup(rows[y][x], r, g, b)) {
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
        sprite[id] = {float(cx) / kAtlasSize, float(cy) / kAtlasSize, float(cx + kCell) / kAtlasSize,
                      float(cy + kCell) / kAtlasSize};
        placed[id] = true;
    };
    int n = int(sizeof(kArt) / sizeof(kArt[0]));
    for (int i = 0; i < n; ++i) place(kArt[i].id, kArt[i].rows);
    // Second animation frame for monsters drawn with a single frame: a one-pixel squash.
    for (int i = 0; i < n; ++i) {
        int id = kArt[i].id;
        if (id >= SP_P_BOLT || (id % 2) != 0 || placed[id + 1]) continue;
        const char* rows2[8];
        rows2[0] = "........";
        for (int y = 1; y < 8; ++y) rows2[y] = kArt[i].rows[y - 1];
        rows2[7] = kArt[i].rows[7];
        place(id + 1, rows2);
    }
    // Heroes: idle, two walk frames made by shifting the feet, attack.
    static char walk[16][2][8][9];
    for (int c = 0; c < 16; ++c) {
        int base = SP_CLASS0 + c * 4;
        place(base, kClassArt[c].idle);
        place(base + 3, kClassArt[c].atk);
        for (int f = 0; f < 2; ++f) {
            const char* rows[8];
            for (int y = 0; y < 8; ++y) {
                std::memcpy(walk[c][f][y], kClassArt[c].idle[y], 9);
                if (y == 7) {
                    char* r = walk[c][f][y];
                    if (f == 0) { std::memmove(r, r + 1, 7); r[7] = '.'; }
                    else { std::memmove(r + 1, r, 7); r[0] = '.'; }
                }
                rows[y] = walk[c][f][y];
            }
            place(base + 1 + f, rows);
        }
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
        {112, 84, 60, 16, 0},   {66, 96, 60, 16, 1},    {78, 84, 98, 10, 3},    {96, 60, 50, 14, 3},
        {150, 140, 120, 10, 3},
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
    // Large sprites live in their own row of 18x18 cells below the tiles.
    int by0 = ty0 + 16;
    for (size_t i = 0; i < sizeof(kBigArt) / sizeof(kBigArt[0]); ++i) {
        const BigArt& art = kBigArt[i];
        int cx = 4 + int(i) * 20, cy = by0;
        bool solid[16][16] = {};
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
                unsigned char r, g, b;
                if (lookup(art.rows[y][x], r, g, b)) {
                    solid[y][x] = true;
                    setPx(px, cx + 1 + x, cy + 1 + y, r, g, b, 255);
                }
            }
        for (int y = -1; y <= 16; ++y)
            for (int x = -1; x <= 16; ++x) {
                if (x >= 0 && y >= 0 && x < 16 && y < 16 && solid[y][x]) continue;
                bool near = false;
                for (int k = 0; k < 4 && !near; ++k) {
                    int nx = x + (k == 0) - (k == 1), ny = y + (k == 2) - (k == 3);
                    near = nx >= 0 && ny >= 0 && nx < 16 && ny < 16 && solid[ny][nx];
                }
                if (near) setPx(px, cx + 1 + x, cy + 1 + y, 10, 8, 14, 255);
            }
        sprite[art.id] = {float(cx) / kAtlasSize, float(cy) / kAtlasSize, float(cx + 18) / kAtlasSize,
                          float(cy + 18) / kAtlasSize};
    }
    // Full-colour 32x32 PNG sprites (assets/sprites) in their own row below the large sprites.
    struct PngArt {
        SpriteId id;
        const unsigned char* rgba;
    };
    const PngArt pngArt[] = {{SP_I_BOW_UT, kDoubleShotBowPng}, {SP_P_ARROW_UT, kDoubleShotArrowPng}};
    int py0 = by0 + 22;
    for (size_t i = 0; i < sizeof(pngArt) / sizeof(pngArt[0]); ++i) {
        int cx = 4 + int(i) * (kPngArtSize + 4), cy = py0;
        for (int y = 0; y < kPngArtSize; ++y)
            for (int x = 0; x < kPngArtSize; ++x) {
                const unsigned char* s = pngArt[i].rgba + (size_t(y) * kPngArtSize + x) * 4;
                if (s[3]) setPx(px, cx + x, cy + y, s[0], s[1], s[2], s[3]);
            }
        sprite[pngArt[i].id] = {float(cx) / kAtlasSize, float(cy) / kAtlasSize, float(cx + kPngArtSize) / kAtlasSize,
                                float(cy + kPngArtSize) / kAtlasSize};
    }
    tex = createTextureRGBA(kAtlasSize, kAtlasSize, px.data(), true);
}
