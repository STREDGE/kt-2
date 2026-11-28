#pragma once
#include <map>
#include <string>
#include <vector>

#include "../engine/audio.h"
#include "../engine/renderer.h"
#include "ai.h"
#include "match.h"
#include "stage.h"

enum class GKey { Up, Down, Left, Right, B1, B2, B3, B4, Confirm, Back, Count };
enum class TouchAction { Down, Move, Up };

class Game {
public:
    bool init(int w, int h, Audio* audio, bool touchUi);
    void resize(int w, int h);
    // Advances the simulation by real time dt (seconds) and renders a frame.
    void frame(double dt);
    void tick();
    void render();
    void touch(int id, float x, float y, TouchAction a);
    void key(int player, GKey k, bool down);
    void padAxes(int player, int dir);
    bool quitRequested() const { return quit_; }
    bool backPressed();
    // Test helpers.
    void startDemo(int c0, int c1, int stage);
    void startVsCpu(int c0, int c1, int stage);
    void openSelect();

private:
    enum class Screen { Title, Select, Fight };
    enum class Mode { VsCpu, Versus, Training, Demo };
    enum class Phase { Intro, Ready, Fight, KO, TimeUp, RoundEnd, MatchEnd };
    enum Action {
        A_NONE, A_VS_CPU, A_VS_2P, A_TRAINING, A_DIFF, A_QUIT, A_RESUME, A_RESTART, A_TO_MENU, A_MOVES,
        A_REMATCH, A_TO_SELECT, A_CARD0, A_CARD1, A_CARD2, A_STAGE_PREV, A_STAGE_NEXT, A_GO, A_BACK, A_CLOSE,
        A_PAUSE
    };
    struct UiButton {
        float x, y, w, h;
        int action;
    };
    struct TouchPt {
        float x, y;
        int role;  // 0 none, 1 stick, 2 buttons
        int player;
    };
    struct Layout {
        V2 stick;
        float stickR;
        V2 btn[6];
        float btnR, comboR;
    };

    void startMatch();
    void startRound(bool first);
    void doAction(int a);
    void updateFight();
    Pad buildPad(int player);
    Layout layoutFor(int player) const;
    int touchDir(int player) const;
    int touchButtons(int player) const;

    void renderWorld(bool withFighters);
    void renderFighter(const Fighter& f);
    void renderTitle();
    void renderSelect();
    void renderHud();
    void renderTouch();
    void renderMenuList(const std::vector<std::pair<std::string, int>>& items, float cx, float y0, float itemH,
                        int cursor);
    void renderMoves();
    void button(float x, float y, float w, float h, const std::string& label, int action, bool hot, float px);
    void shadowText(float x, float y, float px, const std::string& s, V4 c, Align a = Align::Center);
    std::vector<std::pair<std::string, int>> currentMenu() const;
    std::string moveInput(const CharDef& c, int i) const;

    Renderer r_;
    Audio* audio_ = nullptr;
    bool touchUi_ = false;
    bool quit_ = false;
    double acc_ = 0;
    float slowAcc_ = 0;
    int frameNo_ = 0;

    Screen screen_ = Screen::Title;
    Mode mode_ = Mode::VsCpu;
    int difficulty_ = 1;
    int menuCursor_ = 0;
    bool paused_ = false;
    bool showMoves_ = false;
    bool resultMenu_ = false;

    int selPhase_ = 0;
    int selCursor_[2] = {0, 1};
    int selChar_[2] = {0, 1};
    int stageIdx_ = 0;

    Stage stage_;
    int builtStage_ = -1;
    Match match_;
    AI ai_[2];
    Phase phase_ = Phase::Intro;
    int phaseT_ = 0;
    int round_ = 1;
    int timer_ = 0;
    int roundWinner_ = -1;
    std::string banner_;
    std::string subBanner_;
    int trainingIdle_ = 0;

    V3 camPos_{0, 1.4f, 6}, camAt_{0, 1, 0};

    bool keys_[2][int(GKey::Count)] = {};
    int padDir_[2] = {5, 5};
    std::map<int, TouchPt> touches_;
    std::vector<UiButton> ui_;
    std::vector<int> pendingTaps_;
    int pendingNav_ = 0;
    bool pendingConfirm_ = false;
    bool pendingBack_ = false;
    bool backFlag_ = false;
};
