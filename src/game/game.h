#pragma once
#include <map>
#include <string>
#include <vector>

#include "../engine/audio.h"
#include "../engine/renderer.h"
#include "account.h"
#include "sim.h"
#include "sprites.h"

enum class GKey { Up, Down, Left, Right, Ability, HpPot, MpPot, RotL, RotR, Inventory, Confirm, Back, Backspace, Hub, Enter, Dev, Count };
enum class TouchAction { Down, Move, Up };

class Game {
public:
    bool init(int w, int h, Audio* audio, bool touchUi, const std::string& dataDir);
    void resize(int w, int h);
    void frame(double dt);
    void tick();
    void render();
    void touch(int id, float x, float y, TouchAction a);
    void key(GKey k, bool down);
    void textInput(char c);
    void mouse(float x, float y, bool down);
    bool quitRequested() const { return quit_; }
    bool backPressed();
    // Test helpers.
    void autoHost(int cls);
    void autoJoin(const std::string& ip, int cls);
    void setBot(bool b) { bot_ = b; }
    void debugDungeon(int d) { sim_.debugDungeon(d); }
    void debugStrong() { sim_.debugStrong = true; }
    void debugBow() { sim_.debugBow = true; }
    // Developer panel: a DEV button in game (F1 on desktop) with cheats and test tools.
    void enableDev() { dev_ = true; }

private:
    enum class Screen { Title, ClassSelect, Connect, Connecting, Play };
    enum Action {
        A_NONE, A_PLAY, A_JOIN, A_QUIT, A_BACK, A_CONNECT, A_KEY0, A_KEYDOT = A_KEY0 + 10, A_KEYDEL, A_PAUSE,
        A_RESUME, A_MENU, A_INV, A_HPPOT, A_MPPOT, A_ABILITY, A_ROTL, A_ROTR, A_DROP, A_NEWHERO, A_EQUIP, A_ENTER,
        A_HUB, A_VAULT, A_CLASS0, A_LOOT0 = A_CLASS0 + 16, A_INVSLOT0 = A_LOOT0 + 8, A_EQSLOT0 = A_INVSLOT0 + 8,
        A_VSLOT0 = A_EQSLOT0 + 4, A_VINV0 = A_VSLOT0 + 24, A_DEV = A_VINV0 + 8, A_DEVTAB0, A_DEVCMD0 = A_DEVTAB0 + 8,
        A_DEVCAT0 = A_DEVCMD0 + 64, A_DEVITEM0 = A_DEVCAT0 + 16, A_DEVMON0 = A_DEVITEM0 + 128,
        A_END = A_DEVMON0 + 128
    };
    struct UiButton {
        float x, y, w, h;
        int action;
    };
    struct TouchPt {
        float x, y, sx, sy;
        int role;  // 0 none, 1 move, 2 aim, 3 held button
        int action;
    };

    void doAction(int a);
    void buildWorldMeshes();
    SimInput gatherInput();
    SimInput botInput();
    V2 screenToGround(float sx, float sy) const;
    bool worldToScreen(V3 p, float& sx, float& sy) const;
    void billboard(std::vector<TexVert>& out, V3 base, float w, float h, SpriteId s, bool flip, V4 col);
    void rotatedSprite(std::vector<TexVert>& out, V3 c, float size, SpriteId s, V2 vel, V4 col);

    void renderWorld();
    void renderHud();
    void renderTitle();
    void renderClassSelect();
    void renderConnect();
    void renderTouch();
    void renderInventory();
    void renderLoot();
    void button(float x, float y, float w, float h, const std::string& label, int action, bool hot, float px);
    void icon(float x, float y, float s, SpriteId sp, V4 tint = V4{1, 1, 1, 1});
    void slot(float x, float y, float s, uint16_t item, int action, bool selected);
    void bar(float x, float y, float w, float h, float k, V4 col, const std::string& label);
    void shadowText(float x, float y, float px, const std::string& s, V4 c, Align a = Align::Left);
    bool isHeld(int action) const;
    void saveIp();
    void saveAccount();
    void storeChar();
    void loadChar();
    void onDeath();
    void renderVault();
    void renderQuest();
    void renderDev();
    void renderDevStatus();
    void devCommand(int c);
    std::vector<int> devItemList() const;

    Renderer r_;
    Atlas atlas_;
    Audio* audio_ = nullptr;
    Sim sim_;
    bool touchUi_ = false;
    bool quit_ = false, backFlag_ = false, bot_ = false;
    std::string dataDir_;
    double acc_ = 0;
    int frameNo_ = 0;

    Screen screen_ = Screen::Title;
    bool joining_ = false;
    bool paused_ = false, invOpen_ = false, vaultOpen_ = false, deathHandled_ = false;
    Account account_;
    int builtMapVersion_ = -1, deathFame_ = 0;
    float saveT_ = 0;
    std::string unlockMsg_;
    float unlockT_ = 0;
    int selInv_ = -1;
    std::string ipText_ = "192.168.1.";
    std::string status_;
    float connectT_ = 0;
    int menuCursor_ = 0;

    std::vector<TexMesh> chunks_;
    std::vector<V2> chunkCenter_;
    GLuint minimap_ = 0;
    bool meshesBuilt_ = false;

    float yaw_ = 0;
    V3 camTarget_, camPos_, camRight_, camFwd_, camUpB_;
    M4 vp_ = M4::identity();

    bool keys_[int(GKey::Count)] = {};
    std::map<int, TouchPt> touches_;
    std::vector<UiButton> ui_;
    std::vector<int> taps_;
    float mouseX_ = 0, mouseY_ = 0;
    bool mouseDown_ = false, mouseUi_ = false;
    bool abilityQueued_ = false, hpQueued_ = false, mpQueued_ = false;
    Rng botRng_{7};
    float botT_ = 0, botLootT_ = 0;
    int autoClass_ = -1;
    V2 botWander_;

    // Developer panel state.
    bool dev_ = false, devOpen_ = false, devDummy_ = false, devSlow_ = false, devInfo_ = false;
    int devTab_ = 0, devCat_ = 0, devPage_ = 0, devQuality_ = 0, devPerPage_ = 1;
    float fps_ = 60;
};
