#include "game.h"

#include <cmath>

namespace {
const V4 kWhite{1, 1, 1, 1};
const V4 kGold{1.0f, 0.82f, 0.3f, 1};
const V4 kRed{0.95f, 0.2f, 0.15f, 1};
const V4 kDim{0, 0, 0, 0.55f};
const char* kDiffNames[3] = {"ЛЕГКО", "НОРМА", "ТЯЖЕЛО"};
constexpr int kRoundFrames = 60 * 60;
constexpr int kWinsNeeded = 2;
}  // namespace

bool Game::init(int w, int h, Audio* audio, bool touchUi) {
    audio_ = audio;
    touchUi_ = touchUi;
    if (!r_.init()) return false;
    r_.resize(w, h);
    match_.audio = audio;
    stage_.build(0);
    builtStage_ = 0;
    if (audio_) audio_->setAmbience(1.0f);
    return true;
}

void Game::resize(int w, int h) { r_.resize(w, h); }

bool Game::backPressed() {
    bool b = backFlag_;
    backFlag_ = false;
    return b;
}

void Game::key(int player, GKey k, bool down) {
    if (player < 0 || player > 1) return;
    bool was = keys_[player][int(k)];
    keys_[player][int(k)] = down;
    if (!down || was) return;
    if (k == GKey::Up) pendingNav_ = -1;
    if (k == GKey::Down) pendingNav_ = 1;
    if (k == GKey::Left) pendingNav_ = -2;
    if (k == GKey::Right) pendingNav_ = 2;
    if (k == GKey::Confirm || (k == GKey::B1 && screen_ != Screen::Fight)) pendingConfirm_ = true;
    if (k == GKey::B1 && screen_ == Screen::Fight && (paused_ || resultMenu_)) pendingConfirm_ = true;
    if (k == GKey::Back || (k == GKey::B2 && screen_ != Screen::Fight)) pendingBack_ = true;
}

void Game::padAxes(int player, int dir) {
    if (player < 0 || player > 1) return;
    if (dir != padDir_[player]) {
        int old = padDir_[player];
        padDir_[player] = dir;
        auto vert = [](int d) { return d >= 7 ? -1 : (d <= 3 ? 1 : 0); };
        auto hor = [](int d) { return (d % 3 == 1) ? -1 : (d % 3 == 0 ? 1 : 0); };
        if (vert(dir) != 0 && vert(dir) != vert(old)) pendingNav_ = vert(dir);
        else if (hor(dir) != 0 && hor(dir) != hor(old)) pendingNav_ = 2 * hor(dir);
    }
}

void Game::touch(int id, float x, float y, TouchAction a) {
    if (a == TouchAction::Up) {
        touches_.erase(id);
        return;
    }
    if (a == TouchAction::Move) {
        auto it = touches_.find(id);
        if (it != touches_.end()) {
            it->second.x = x;
            it->second.y = y;
        }
        return;
    }
    TouchPt t{x, y, 0, 0};
    for (const auto& b : ui_) {
        if (x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h) {
            pendingTaps_.push_back(b.action);
            touches_[id] = t;
            return;
        }
    }
    if (screen_ == Screen::Fight && !paused_ && !resultMenu_) {
        int players = mode_ == Mode::Versus ? 2 : 1;
        int p = (players == 2 && x > r_.width() * 0.5f) ? 1 : 0;
        Layout L = layoutFor(p);
        float ds = std::hypot(x - L.stick.x, y - L.stick.y);
        float db = std::hypot(x - L.btn[0].x * 0.5f - L.btn[3].x * 0.5f, y - L.btn[0].y * 0.5f - L.btn[3].y * 0.5f);
        t.player = p;
        t.role = ds < db ? 1 : 2;
    }
    touches_[id] = t;
}

Game::Layout Game::layoutFor(int player) const {
    float w = float(r_.width()), h = float(r_.height());
    Layout L;
    L.stickR = h * 0.13f;
    L.btnR = h * 0.068f;
    L.comboR = h * 0.042f;
    float s = h * 0.085f;
    V2 c;
    if (mode_ == Mode::Versus) {
        bool p1 = player == 0;
        L.stick = {p1 ? w * 0.09f : w * 0.91f, h * 0.74f};
        c = {p1 ? w * 0.33f : w * 0.67f, h * 0.72f};
        L.stickR = h * 0.11f;
        L.btnR = h * 0.058f;
        s = h * 0.072f;
    } else {
        L.stick = {w * 0.12f, h * 0.73f};
        c = {w * 0.85f, h * 0.70f};
    }
    L.btn[0] = {c.x - s, c.y - s};
    L.btn[1] = {c.x + s, c.y - s};
    L.btn[2] = {c.x - s, c.y + s};
    L.btn[3] = {c.x + s, c.y + s};
    L.btn[4] = {c.x - s * 2.15f, c.y};  // 1+3
    L.btn[5] = {c.x + s * 2.15f, c.y};  // 2+4
    return L;
}

int Game::touchDir(int player) const {
    Layout L = layoutFor(player);
    for (const auto& kv : touches_) {
        const TouchPt& t = kv.second;
        if (t.role != 1 || t.player != player) continue;
        float dx = t.x - L.stick.x, dy = t.y - L.stick.y;
        float d = std::hypot(dx, dy);
        if (d < L.stickR * 0.28f) return 5;
        float ang = std::atan2(-dy, dx) / PI * 180.0f;  // 0 right, 90 up
        if (ang < 0) ang += 360;
        int sector = int((ang + 22.5f) / 45.0f) % 8;
        static const int dirs[8] = {6, 9, 8, 7, 4, 1, 2, 3};
        return dirs[sector];
    }
    return 5;
}

int Game::touchButtons(int player) const {
    Layout L = layoutFor(player);
    int mask = 0;
    static const int bits[6] = {B1, B2, B3, B4, B1 | B3, B2 | B4};
    for (const auto& kv : touches_) {
        const TouchPt& t = kv.second;
        if (t.role != 2 || t.player != player) continue;
        int best = -1;
        float bestD = 1e9f;
        for (int i = 0; i < 6; ++i) {
            float r = i < 4 ? L.btnR * 1.25f : L.comboR * 1.3f;
            float d = std::hypot(t.x - L.btn[i].x, t.y - L.btn[i].y);
            if (d < r && d < bestD) { bestD = d; best = i; }
        }
        if (best >= 0) mask |= bits[best];
    }
    return mask;
}

Pad Game::buildPad(int player) {
    Pad p;
    const bool* k = keys_[player];
    int h = (k[int(GKey::Right)] ? 1 : 0) - (k[int(GKey::Left)] ? 1 : 0);
    int v = (k[int(GKey::Up)] ? 1 : 0) - (k[int(GKey::Down)] ? 1 : 0);
    int dir = 5 + h + 3 * v;
    if (dir == 5) dir = padDir_[player];
    if (dir == 5 && touchUi_) dir = touchDir(player);
    p.dir = dir;
    if (k[int(GKey::B1)]) p.btn |= B1;
    if (k[int(GKey::B2)]) p.btn |= B2;
    if (k[int(GKey::B3)]) p.btn |= B3;
    if (k[int(GKey::B4)]) p.btn |= B4;
    if (touchUi_) p.btn |= touchButtons(player);
    return p;
}

void Game::openSelect() {
    screen_ = Screen::Select;
    selPhase_ = 0;
    paused_ = false;
    resultMenu_ = false;
    showMoves_ = false;
}

void Game::startDemo(int c0, int c1, int stage) {
    mode_ = Mode::Demo;
    selChar_[0] = c0;
    selChar_[1] = c1;
    stageIdx_ = stage;
    startMatch();
}

void Game::startVsCpu(int c0, int c1, int stage) {
    mode_ = Mode::VsCpu;
    selChar_[0] = c0;
    selChar_[1] = c1;
    stageIdx_ = stage;
    startMatch();
}

void Game::startMatch() {
    const auto& ros = roster();
    screen_ = Screen::Fight;
    paused_ = false;
    resultMenu_ = false;
    showMoves_ = false;
    if (builtStage_ != stageIdx_) {
        stage_.build(stageIdx_);
        builtStage_ = stageIdx_;
    }
    for (int i = 0; i < 2; ++i) {
        match_.f[i].init(&ros[selChar_[i]], i, i == 0 ? -1.5f : 1.5f);
        match_.f[i].winVariant = selChar_[i];
        match_.f[i].training = false;
        match_.f[i].noBlock = false;
        ai_[i].reset(mode_ == Mode::Demo ? 1 : difficulty_, 77u + unsigned(i) * 31u + unsigned(frameNo_));
    }
    if (mode_ == Mode::Training) {
        match_.f[1].training = true;
        match_.f[1].noBlock = true;
        match_.f[0].training = true;
    }
    round_ = 1;
    startRound(true);
}

void Game::startRound(bool first) {
    for (int i = 0; i < 2; ++i) {
        match_.f[i].resetForRound(i == 0 ? -1.5f : 1.5f);
        if (!first || mode_ == Mode::Training) match_.f[i].setState(St::Stand);
    }
    match_.sparks.clear();
    match_.slowFrames = 0;
    match_.popTimer[0] = match_.popTimer[1] = 0;
    slowAcc_ = 0;
    timer_ = kRoundFrames;
    roundWinner_ = -1;
    banner_.clear();
    subBanner_.clear();
    phase_ = mode_ == Mode::Training ? Phase::Fight : (first ? Phase::Intro : Phase::Ready);
    phaseT_ = 0;
}

std::vector<std::pair<std::string, int>> Game::currentMenu() const {
    std::vector<std::pair<std::string, int>> m;
    if (screen_ == Screen::Title) {
        m.push_back({"ПРОТИВ КОМПЬЮТЕРА", A_VS_CPU});
        m.push_back({"ДВА ИГРОКА", A_VS_2P});
        m.push_back({"ТРЕНИРОВКА", A_TRAINING});
        m.push_back({std::string("СЛОЖНОСТЬ: ") + kDiffNames[difficulty_], A_DIFF});
        m.push_back({"ВЫХОД", A_QUIT});
    } else if (screen_ == Screen::Fight && paused_) {
        m.push_back({"ПРОДОЛЖИТЬ", A_RESUME});
        m.push_back({"СПИСОК ПРИЕМОВ", A_MOVES});
        m.push_back({"ЗАНОВО", A_RESTART});
        m.push_back({"ВЫБОР БОЙЦОВ", A_TO_SELECT});
        m.push_back({"В ГЛАВНОЕ МЕНЮ", A_TO_MENU});
    } else if (screen_ == Screen::Fight && resultMenu_) {
        m.push_back({"РЕВАНШ", A_REMATCH});
        m.push_back({"ВЫБОР БОЙЦОВ", A_TO_SELECT});
        m.push_back({"В ГЛАВНОЕ МЕНЮ", A_TO_MENU});
    }
    return m;
}

void Game::doAction(int a) {
    if (a != A_NONE && audio_) audio_->play(Sfx::Select, 0.5f);
    switch (a) {
        case A_VS_CPU: mode_ = Mode::VsCpu; openSelect(); break;
        case A_VS_2P: mode_ = Mode::Versus; openSelect(); break;
        case A_TRAINING: mode_ = Mode::Training; openSelect(); break;
        case A_DIFF: difficulty_ = (difficulty_ + 1) % 3; break;
        case A_QUIT: quit_ = true; break;
        case A_RESUME: paused_ = false; showMoves_ = false; break;
        case A_PAUSE:
            if (!resultMenu_) { paused_ = !paused_; menuCursor_ = 0; showMoves_ = false; }
            break;
        case A_MOVES: showMoves_ = true; break;
        case A_CLOSE: showMoves_ = false; break;
        case A_RESTART:
        case A_REMATCH:
            if (mode_ == Mode::Demo) mode_ = Mode::VsCpu;
            startMatch();
            break;
        case A_TO_SELECT: openSelect(); break;
        case A_TO_MENU:
            screen_ = Screen::Title;
            paused_ = resultMenu_ = showMoves_ = false;
            menuCursor_ = 0;
            break;
        case A_CARD0:
        case A_CARD1:
        case A_CARD2: {
            int c = a - A_CARD0;
            if (selPhase_ < 2) {
                selCursor_[selPhase_] = c;
                selChar_[selPhase_] = c;
                selPhase_++;
            }
            break;
        }
        case A_STAGE_PREV: stageIdx_ = (stageIdx_ + stageCount() - 1) % stageCount(); break;
        case A_STAGE_NEXT: stageIdx_ = (stageIdx_ + 1) % stageCount(); break;
        case A_GO: startMatch(); break;
        case A_BACK:
            if (screen_ == Screen::Select) {
                if (selPhase_ > 0) selPhase_--;
                else { screen_ = Screen::Title; menuCursor_ = 0; }
            }
            break;
        default: break;
    }
}

void Game::frame(double dt) {
    acc_ += std::min(dt, 0.1);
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
    stage_.update(1.0f / 60.0f, camAt_.x);

    std::vector<int> taps;
    taps.swap(pendingTaps_);
    int nav = pendingNav_;
    bool confirm = pendingConfirm_, back = pendingBack_;
    pendingNav_ = 0;
    pendingConfirm_ = pendingBack_ = false;
    for (int t : taps) doAction(t);

    if (back) {
        backFlag_ = false;
        if (screen_ == Screen::Fight) {
            if (showMoves_) showMoves_ = false;
            else if (!resultMenu_) doAction(A_PAUSE);
        } else if (screen_ == Screen::Select) {
            doAction(A_BACK);
        } else {
            backFlag_ = true;
        }
    }

    auto menu = currentMenu();
    if (!menu.empty() && !showMoves_) {
        if (nav == -1 || nav == 1) {
            menuCursor_ = (menuCursor_ + nav + int(menu.size())) % int(menu.size());
            if (audio_) audio_->play(Sfx::Select, 0.3f, 1.3f);
        }
        if (confirm) doAction(menu[std::min(menuCursor_, int(menu.size()) - 1)].second);
    } else if (showMoves_ && confirm) {
        showMoves_ = false;
    }

    if (screen_ == Screen::Select) {
        if (selPhase_ < 2) {
            int& c = selCursor_[selPhase_];
            if (nav == -2 || nav == -1) c = (c + 2) % 3;
            if (nav == 2 || nav == 1) c = (c + 1) % 3;
            if (nav && audio_) audio_->play(Sfx::Select, 0.3f, 1.3f);
            if (confirm) doAction(A_CARD0 + c);
        } else {
            if (nav == -2) doAction(A_STAGE_PREV);
            if (nav == 2) doAction(A_STAGE_NEXT);
            if (confirm) doAction(A_GO);
        }
    }

    if (screen_ == Screen::Fight && !paused_) updateFight();
}

void Game::updateFight() {
    Fighter& f0 = match_.f[0];
    Fighter& f1 = match_.f[1];
    ++phaseT_;

    Pad p0, p1;
    if (mode_ == Mode::Demo) p0 = ai_[0].think(f0, f1);
    else p0 = buildPad(0);
    if (mode_ == Mode::Versus) p1 = buildPad(1);
    else if (mode_ == Mode::Training) p1 = Pad{};
    else p1 = ai_[1].think(f1, f0);

    bool active = phase_ == Phase::Fight;

    // KO slow motion.
    bool doStep = true;
    if (match_.slowFrames > 0) {
        --match_.slowFrames;
        slowAcc_ += 0.35f;
        doStep = slowAcc_ >= 1.0f;
        if (doStep) slowAcc_ -= 1.0f;
    }
    if (doStep) match_.step(p0, p1, active);

    switch (phase_) {
        case Phase::Intro:
            if (phaseT_ >= 150) { phase_ = Phase::Ready; phaseT_ = 0; }
            break;
        case Phase::Ready:
            if (phaseT_ == 1) {
                for (int i = 0; i < 2; ++i) match_.f[i].setState(St::Stand);
            }
            if (phaseT_ < 60) banner_ = round_ == 1 ? "РАУНД 1" : "РАУНД " + std::to_string(round_);
            if (round_ > 1 && f0.wins == kWinsNeeded - 1 && f1.wins == kWinsNeeded - 1 && phaseT_ < 60)
                banner_ = "ФИНАЛЬНЫЙ РАУНД";
            if (phaseT_ == 60) {
                banner_ = "БОЙ!";
                if (audio_) audio_->play(Sfx::Bell, 0.8f);
            }
            if (phaseT_ >= 95) { banner_.clear(); phase_ = Phase::Fight; phaseT_ = 0; }
            break;
        case Phase::Fight:
            if (mode_ == Mode::Training) {
                if (f1.comboHits == 0 && f1.actionable()) {
                    if (++trainingIdle_ > 60) { f1.hp = f1.def->maxHp; f0.hp = f0.def->maxHp; }
                } else {
                    trainingIdle_ = 0;
                }
                break;
            }
            if (timer_ > 0) --timer_;
            if (f0.hp <= 0 || f1.hp <= 0) {
                phase_ = Phase::KO;
                phaseT_ = 0;
                bool dbl = f0.hp <= 0 && f1.hp <= 0;
                banner_ = dbl ? "ДВОЙНОЙ НОКАУТ" : "НОКАУТ!";
                roundWinner_ = dbl ? -1 : (f0.hp > 0 ? 0 : 1);
                if (roundWinner_ >= 0 && match_.f[roundWinner_].hp == match_.f[roundWinner_].def->maxHp)
                    subBanner_ = "ИДЕАЛЬНО!";
            } else if (timer_ == 0) {
                phase_ = Phase::TimeUp;
                phaseT_ = 0;
                banner_ = "ВРЕМЯ ВЫШЛО!";
                float r0 = float(f0.hp) / f0.def->maxHp, r1 = float(f1.hp) / f1.def->maxHp;
                roundWinner_ = std::fabs(r0 - r1) < 1e-3f ? -1 : (r0 > r1 ? 0 : 1);
            }
            break;
        case Phase::KO:
        case Phase::TimeUp:
            if (phaseT_ == 110 && roundWinner_ >= 0) {
                Fighter& w = match_.f[roundWinner_];
                if (w.actionable() || w.st == St::Land) w.setState(St::Win);
                banner_ = "ПОБЕДА: " + w.def->name;
            }
            if (phaseT_ >= 200) {
                if (roundWinner_ >= 0) match_.f[roundWinner_].wins++;
                else { f0.wins++; f1.wins++; }
                phase_ = Phase::RoundEnd;
                phaseT_ = 0;
            }
            break;
        case Phase::RoundEnd:
            if (f0.wins >= kWinsNeeded || f1.wins >= kWinsNeeded) {
                phase_ = Phase::MatchEnd;
                phaseT_ = 0;
                int w = f0.wins > f1.wins ? 0 : (f1.wins > f0.wins ? 1 : -1);
                banner_ = w < 0 ? "НИЧЬЯ" : match_.f[w].def->name + " ПОБЕЖДАЕТ!";
                subBanner_.clear();
                if (w >= 0) match_.f[w].setState(St::Win);
            } else {
                ++round_;
                startRound(false);
            }
            break;
        case Phase::MatchEnd:
            if (phaseT_ == 90) {
                if (mode_ == Mode::Demo) {
                    startDemo((selChar_[0] + 1) % 3, (selChar_[1] + 2) % 3, (stageIdx_ + 1) % stageCount());
                } else {
                    resultMenu_ = true;
                    menuCursor_ = 0;
                }
            }
            break;
    }
}

// ---------------------------------------------------------------- rendering

void Game::renderFighter(const Fighter& f) {
    if (!f.displayInit) {
        const_cast<Fighter&>(f).display = f.targetPose();
        const_cast<Fighter&>(f).displayInit = true;
    }
    Fighter& mf = const_cast<Fighter&>(f);
    if (f.hitstop == 0 || f.st == St::Hitstun) mf.display = lerpPose(f.display, f.targetPose(), 0.5f);
    Skeleton s = computeSkeleton(f.def->dims, f.display, f.pos, f.facingRight);
    float glow = 0;
    V3 gc{0, 0, 0};
    if (f.rage()) {
        glow = 0.25f + 0.15f * std::sin(frameNo_ * 0.25f);
        gc = {0.9f, 0.1f, 0.05f};
    }
    if (f.hitstop > 0 && (f.st == St::Hitstun || f.st == St::Air || f.st == St::KO)) {
        glow = 0.6f;
        gc = {1, 1, 1};
    }
    drawBody(r_, f.meshes, f.def->dims, f.def->look, s, glow, gc);
    float hgt = std::max(0.0f, f.pos.y);
    r_.drawShadow(V3{f.pos.x, 0, 0}, 0.55f / (1.0f + hgt), 0.55f / (1.0f + hgt));
}

void Game::renderWorld(bool withFighters) {
    float w = float(r_.width()), h = float(r_.height());
    r_.setLighting(stage_.light);
    r_.beginFrame();
    r_.begin2D();
    r_.rectGrad(0, 0, w, h, stage_.skyTop, stage_.skyBottom);
    r_.end2D();
    glClear(GL_DEPTH_BUFFER_BIT);

    M4 view = lookAt(camPos_, camAt_, V3{0, 1, 0});
    M4 proj = perspective(38 * DEG, w / h, 0.1f, 200.0f);
    r_.setCamera(view, proj, camPos_);
    stage_.draw(r_);
    if (withFighters) {
        renderFighter(match_.f[0]);
        renderFighter(match_.f[1]);
        std::vector<Point3D> pts;
        pts.reserve(match_.sparks.size());
        for (const auto& p : match_.sparks) {
            float k = p.life / p.maxLife;
            pts.push_back({p.p, V4{p.c.x, p.c.y, p.c.z, p.c.w * k}, p.size * (0.5f + 0.5f * k)});
        }
        r_.drawPoints(pts, true);
    }
    r_.drawPoints(stage_.snow, false);
}

void Game::shadowText(float x, float y, float px, const std::string& s, V4 c, Align a) {
    float o = std::max(2.0f, px * 0.08f);
    r_.text(x + o, y + o, px, s, V4{0, 0, 0, c.w * 0.8f}, a);
    r_.text(x, y, px, s, c, a);
}

void Game::button(float x, float y, float w, float h, const std::string& label, int action, bool hot, float px) {
    r_.rect(x, y, w, h, hot ? V4{0.85f, 0.2f, 0.12f, 0.92f} : V4{0.05f, 0.06f, 0.1f, 0.75f});
    r_.rect(x, y + h - 3, w, 3, hot ? kGold : V4{0.5f, 0.55f, 0.7f, 0.6f});
    r_.text(x + w * 0.5f, y + (h - px) * 0.5f, px, label, hot ? kWhite : V4{0.85f, 0.88f, 0.95f, 1}, Align::Center);
    ui_.push_back({x, y, w, h, action});
}

void Game::renderMenuList(const std::vector<std::pair<std::string, int>>& items, float cx, float y0, float itemH,
                          int cursor) {
    float bw = std::min(r_.width() * 0.8f, itemH * 9.0f);
    for (size_t i = 0; i < items.size(); ++i) {
        float y = y0 + i * itemH * 1.18f;
        button(cx - bw * 0.5f, y, bw, itemH, items[i].first, items[i].second, int(i) == cursor, itemH * 0.42f);
    }
}

void Game::renderTitle() {
    float w = float(r_.width()), h = float(r_.height());
    float t = frameNo_ * 0.004f;
    camAt_ = {std::sin(t) * 1.5f, 1.4f, 0};
    camPos_ = {std::sin(t) * 3.0f, 2.2f, 7.5f};
    renderWorld(false);
    // Lineup of the roster on the title screen.
    const auto& ros = roster();
    static BodyMeshes meshes[3];
    static bool built = false;
    if (!built) {
        for (int i = 0; i < 3; ++i) meshes[i].build(ros[i].dims);
        built = true;
    }
    for (int i = 0; i < 3; ++i) {
        Pose p = poseIntro(i, float(frameNo_ + i * 40));
        Skeleton s = computeSkeleton(ros[i].dims, p, V3{-1.6f + i * 1.6f, 0, -0.8f}, i < 1);
        drawBody(r_, meshes[i], ros[i].dims, ros[i].look, s, 0, V3{0, 0, 0});
        r_.drawShadow(V3{-1.6f + i * 1.6f, 0, -0.8f}, 0.5f, 0.5f);
    }
    r_.begin2D();
    r_.rect(0, 0, w, h, V4{0, 0, 0.02f, 0.35f});
    float tp = h * 0.11f;
    shadowText(w * 0.5f, h * 0.08f, tp, "ТОМСКИЙ КУЛАК", kGold);
    shadowText(w * 0.5f, h * 0.08f + tp * 1.35f, h * 0.03f, "УЛИЧНЫЙ ФАЙТИНГ ПОД МИНУС СОРОК", V4{0.8f, 0.85f, 1, 1});
    auto menu = currentMenu();
    renderMenuList(menu, w * 0.5f, h * 0.42f, h * 0.085f, menuCursor_);
    r_.end2D();
}

void Game::renderSelect() {
    float w = float(r_.width()), h = float(r_.height());
    const auto& ros = roster();
    camAt_ = {0, 1.15f, 0};
    camPos_ = {0, 1.5f, 6.3f};
    renderWorld(false);
    static BodyMeshes meshes[3];
    static bool built = false;
    if (!built) {
        for (int i = 0; i < 3; ++i) meshes[i].build(ros[i].dims);
        built = true;
    }
    int hot = selPhase_ < 2 ? selCursor_[selPhase_] : -1;
    for (int i = 0; i < 3; ++i) {
        float x = -2.0f + i * 2.0f;
        bool chosen = (selPhase_ > 0 && selChar_[0] == i) || (selPhase_ > 1 && selChar_[1] == i);
        Pose p = (i == hot) ? poseIntro(i, float(frameNo_)) : poseStance();
        Skeleton s = computeSkeleton(ros[i].dims, p, V3{x, 0, 0}, true);
        float g = i == hot ? 0.18f + 0.08f * std::sin(frameNo_ * 0.15f) : (chosen ? 0.1f : 0.0f);
        drawBody(r_, meshes[i], ros[i].dims, ros[i].look, s, g, V3{1.0f, 0.75f, 0.3f});
        r_.drawShadow(V3{x, 0, 0}, 0.5f, 0.5f);
    }
    r_.begin2D();
    std::string title;
    if (selPhase_ == 0) title = mode_ == Mode::Versus ? "ИГРОК 1: ВЫБЕРИ БОЙЦА" : "ВЫБЕРИ БОЙЦА";
    else if (selPhase_ == 1)
        title = mode_ == Mode::Versus ? "ИГРОК 2: ВЫБЕРИ БОЙЦА"
                                      : (mode_ == Mode::Training ? "ВЫБЕРИ МАНЕКЕН" : "ВЫБЕРИ СОПЕРНИКА");
    else title = "ВЫБЕРИ АРЕНУ";
    shadowText(w * 0.5f, h * 0.05f, h * 0.05f, title, kGold);
    float cw = w * 0.26f, chh = h * 0.62f, gap = w * 0.03f;
    float x0 = w * 0.5f - cw * 1.5f - gap;
    for (int i = 0; i < 3; ++i) {
        float x = x0 + i * (cw + gap), y = h * 0.16f;
        bool isHot = i == hot;
        r_.rect(x, y, cw, 4, isHot ? kGold : V4{1, 1, 1, 0.2f});
        r_.rect(x, y + chh - 4, cw, 4, isHot ? kGold : V4{1, 1, 1, 0.2f});
        r_.rect(x, y + chh - h * 0.17f, cw, h * 0.17f - 4, V4{0, 0, 0, 0.55f});
        r_.text(x + cw * 0.5f, y + chh - h * 0.155f, h * 0.045f, ros[i].name, isHot ? kGold : kWhite, Align::Center);
        r_.text(x + cw * 0.5f, y + chh - h * 0.095f, h * 0.022f, ros[i].nick, V4{0.8f, 0.85f, 1, 1}, Align::Center);
        r_.text(x + cw * 0.5f, y + chh - h * 0.055f, h * 0.02f, "СТИЛЬ: " + ros[i].style, V4{0.7f, 0.7f, 0.75f, 1},
                Align::Center);
        if (selPhase_ > 0 && selChar_[0] == i) r_.text(x + 12, y + 14, h * 0.03f, "1", kRed);
        if (selPhase_ > 1 && selChar_[1] == i)
            r_.text(x + cw - 12, y + 14, h * 0.03f, mode_ == Mode::Versus ? "2" : "ЦПУ", V4{0.4f, 0.6f, 1, 1}, Align::Right);
        if (selPhase_ < 2) ui_.push_back({x, y, cw, chh, A_CARD0 + i});
    }
    float by = h * 0.83f, bh = h * 0.09f;
    button(w * 0.03f, by, w * 0.16f, bh, "НАЗАД", A_BACK, false, bh * 0.4f);
    if (selPhase_ == 2) {
        button(w * 0.24f, by, bh, bh, "<", A_STAGE_PREV, false, bh * 0.5f);
        r_.rect(w * 0.24f + bh, by, w * 0.36f - bh, bh, V4{0, 0, 0, 0.6f});
        r_.text(w * 0.42f + bh * 0.5f, by + bh * 0.3f, bh * 0.4f, stage_.name, kWhite, Align::Center);
        button(w * 0.6f, by, bh, bh, ">", A_STAGE_NEXT, false, bh * 0.5f);
        button(w * 0.72f, by, w * 0.25f, bh, "В БОЙ!", A_GO, true, bh * 0.45f);
    }
    r_.end2D();
    if (selPhase_ == 2 && builtStage_ != stageIdx_) {
        stage_.build(stageIdx_);
        builtStage_ = stageIdx_;
    }
}

std::string Game::moveInput(const CharDef& c, int i) const {
    const MoveDef& m = c.moves[i];
    std::string prefix;
    if (m.chainFrom >= 0) prefix = moveInput(c, m.chainFrom) + ", ";
    std::string btn;
    if (m.btn == (B1 | B3)) btn = "1+3";
    else if (m.btn == (B2 | B4)) btn = "2+4";
    else if (m.dir == 0) btn = "3 ИЛИ 4";
    else btn = std::string(1, char('0' + (m.btn == B1 ? 1 : m.btn == B2 ? 2 : m.btn == B3 ? 3 : 4)));
    if (m.chainFrom >= 0) return prefix + btn;
    std::string d;
    switch (m.dir) {
        case 0: d = "В ПРЫЖКЕ "; break;
        case 6: d = "ВПЕРЕД+"; break;
        case 4: d = "НАЗАД+"; break;
        case 2: d = "ВНИЗ+"; break;
        case 3: d = "ВНИЗ-ВПЕРЕД+"; break;
        default: break;
    }
    return d + btn;
}

void Game::renderMoves() {
    float w = float(r_.width()), h = float(r_.height());
    const CharDef& c = *match_.f[0].def;
    r_.rect(0, 0, w, h, V4{0, 0, 0.03f, 0.88f});
    shadowText(w * 0.5f, h * 0.04f, h * 0.045f, "ПРИЕМЫ: " + c.name, kGold);
    r_.text(w * 0.5f, h * 0.11f, h * 0.022f, "1 - ЛЕВАЯ РУКА   2 - ПРАВАЯ РУКА   3 - ЛЕВАЯ НОГА   4 - ПРАВАЯ НОГА",
            V4{0.8f, 0.85f, 1, 1}, Align::Center);
    float px = h * 0.024f, lh = px * 2.0f;
    int n = int(c.moves.size()), half = (n + 1) / 2;
    for (int i = 0; i < n; ++i) {
        const MoveDef& m = c.moves[i];
        float x = i < half ? w * 0.05f : w * 0.53f;
        float y = h * 0.17f + (i % half) * lh;
        const char* lvl = m.lvl == Lvl::High ? "ВЕРХ" : m.lvl == Lvl::Mid ? "СЕРЕДИНА" : m.lvl == Lvl::Low ? "НИЗ" : "БРОСОК";
        r_.text(x, y, px, m.name, kWhite);
        r_.text(x + w * 0.19f, y, px, moveInput(c, i), kGold);
        r_.text(x + w * 0.34f, y, px * 0.8f, lvl, V4{0.6f, 0.7f, 0.9f, 1});
        r_.text(x + w * 0.42f, y, px * 0.8f, std::to_string(m.dmg), V4{0.9f, 0.5f, 0.4f, 1});
    }
    float ty = h * 0.17f + half * lh + lh * 0.5f;
    r_.text(w * 0.05f, ty, px * 0.85f,
            "НАЗАД - БЛОК (СТОЯ БЛОКИРУЕТ ВЕРХ И СЕРЕДИНУ), ВНИЗ-НАЗАД - БЛОК НИЗА. ДВАЖДЫ ВПЕРЕД - РЫВОК.",
            V4{0.75f, 0.78f, 0.85f, 1});
    r_.text(w * 0.05f, ty + lh, px * 0.85f, "ПРИ ЗАХВАТЕ ЖМИ 1 ИЛИ 2, ЧТОБЫ ВЫРВАТЬСЯ. МАЛО ЗДОРОВЬЯ - ЯРОСТЬ, УДАРЫ СИЛЬНЕЕ.",
            V4{0.75f, 0.78f, 0.85f, 1});
    float bh = h * 0.08f;
    button(w * 0.5f - w * 0.12f, h * 0.88f, w * 0.24f, bh, "ЗАКРЫТЬ", A_CLOSE, true, bh * 0.42f);
}

void Game::renderHud() {
    float w = float(r_.width()), h = float(r_.height());
    float barW = w * 0.38f, barH = h * 0.032f, top = h * 0.045f;
    float pulse = 0.5f + 0.5f * std::sin(frameNo_ * 0.3f);
    for (int i = 0; i < 2; ++i) {
        const Fighter& f = match_.f[i];
        float x = i == 0 ? w * 0.06f : w * 0.94f - barW;
        float k = float(f.hp) / f.def->maxHp, kt = f.hpTrail / f.def->maxHp;
        r_.rect(x - 3, top - 3, barW + 6, barH + 6, V4{0, 0, 0, 0.7f});
        r_.rect(x, top, barW, barH, V4{0.15f, 0.05f, 0.05f, 0.9f});
        // Bars drain toward the outer edge.
        float tw = barW * kt, hw = barW * k;
        V4 hc = f.rage() ? V4{0.95f, 0.25f + 0.2f * pulse, 0.1f, 1} : V4{1.0f, 0.85f, 0.2f, 1};
        if (i == 0) {
            r_.rect(x + barW - tw, top, tw, barH, V4{0.85f, 0.1f, 0.1f, 1});
            r_.rectGrad(x + barW - hw, top, hw, barH, hc, V4{hc.x * 0.7f, hc.y * 0.6f, hc.z * 0.5f, 1});
        } else {
            r_.rect(x, top, tw, barH, V4{0.85f, 0.1f, 0.1f, 1});
            r_.rectGrad(x, top, hw, barH, hc, V4{hc.x * 0.7f, hc.y * 0.6f, hc.z * 0.5f, 1});
        }
        float ny = top + barH + h * 0.012f;
        float nx = i == 0 ? x : x + barW;
        shadowText(nx, ny, h * 0.03f, f.def->name, kWhite, i == 0 ? Align::Left : Align::Right);
        if (f.rage()) {
            float rx = i == 0 ? nx + r_.textWidth(h * 0.03f, f.def->name) + h * 0.03f
                              : nx - r_.textWidth(h * 0.03f, f.def->name) - h * 0.03f;
            shadowText(rx, ny + h * 0.005f, h * 0.022f, "ЯРОСТЬ", V4{1, 0.3f, 0.2f, 0.6f + 0.4f * pulse},
                       i == 0 ? Align::Left : Align::Right);
        }
        if (mode_ != Mode::Training) {
            for (int k2 = 0; k2 < kWinsNeeded; ++k2) {
                float s = h * 0.022f;
                float rx = i == 0 ? x + barW - (k2 + 1) * s * 1.6f : x + k2 * s * 1.6f + s * 0.6f;
                V4 c = k2 < f.wins ? kGold : V4{1, 1, 1, 0.2f};
                r_.rect(rx, ny + h * 0.005f, s, s, c);
            }
        }
        if (match_.popTimer[i] > 0) {
            float al = std::min(1.0f, match_.popTimer[i] / 20.0f);
            float py = h * 0.2f;
            shadowText(i == 0 ? w * 0.06f : w * 0.94f, py, h * 0.04f, match_.pop[i], V4{1, 0.8f, 0.3f, al},
                       i == 0 ? Align::Left : Align::Right);
        }
    }
    if (mode_ != Mode::Training) {
        int secs = (timer_ + 59) / 60;
        float tw = h * 0.1f;
        r_.rect(w * 0.5f - tw * 0.5f, top - h * 0.012f, tw, h * 0.075f, V4{0, 0, 0, 0.6f});
        shadowText(w * 0.5f, top, h * 0.05f, std::to_string(secs), secs <= 10 ? kRed : kWhite);
    } else {
        float px = h * 0.024f;
        r_.rect(w * 0.06f, h * 0.2f, w * 0.3f, px * 4.5f, V4{0, 0, 0, 0.5f});
        r_.text(w * 0.07f, h * 0.2f + px * 0.6f, px, "ТРЕНИРОВКА", kGold);
        std::string last = match_.lastMove[0].empty() ? "-" : match_.lastMove[0] + "  " + std::to_string(match_.lastDamage[0]);
        r_.text(w * 0.07f, h * 0.2f + px * 2.4f, px, "ПОСЛЕДНИЙ: " + last, kWhite);
    }
    if (!banner_.empty()) {
        float bp = h * 0.11f;
        float al = 1.0f;
        if (phase_ == Phase::Ready) al = std::min(1.0f, phaseT_ % 60 / 8.0f + (phaseT_ >= 60 ? 0.3f : 0.0f));
        r_.rect(0, h * 0.38f, w, bp * 1.5f, V4{0, 0, 0, 0.35f * al});
        shadowText(w * 0.5f, h * 0.38f + bp * 0.25f, bp, banner_, V4{kGold.x, kGold.y, kGold.z, al});
        if (!subBanner_.empty())
            shadowText(w * 0.5f, h * 0.38f + bp * 1.7f, bp * 0.45f, subBanner_, kWhite);
    }
}

void Game::renderTouch() {
    if (!touchUi_) return;
    float w = float(r_.width()), h = float(r_.height());
    int players = mode_ == Mode::Versus ? 2 : 1;
    static const char* labels[6] = {"1", "2", "3", "4", "1+3", "2+4"};
    for (int p = 0; p < players; ++p) {
        Layout L = layoutFor(p);
        r_.disc(L.stick.x, L.stick.y, L.stickR, V4{1, 1, 1, 0.1f});
        r_.disc(L.stick.x, L.stick.y, L.stickR * 0.96f, V4{0, 0, 0, 0.18f});
        V2 knob = L.stick;
        for (const auto& kv : touches_)
            if (kv.second.role == 1 && kv.second.player == p) {
                float dx = kv.second.x - L.stick.x, dy = kv.second.y - L.stick.y;
                float d = std::hypot(dx, dy), m = L.stickR * 0.6f;
                if (d > m) { dx *= m / d; dy *= m / d; }
                knob = {L.stick.x + dx, L.stick.y + dy};
            }
        r_.disc(knob.x, knob.y, L.stickR * 0.42f, V4{1, 1, 1, 0.35f});
        int held = touchButtons(p);
        static const int bits[6] = {B1, B2, B3, B4, B1 | B3, B2 | B4};
        for (int i = 0; i < 6; ++i) {
            float rr = i < 4 ? L.btnR : L.comboR;
            bool on = (held & bits[i]) == bits[i];
            V4 c = i < 2 ? V4{0.9f, 0.55f, 0.2f, on ? 0.75f : 0.3f} : V4{0.3f, 0.6f, 0.95f, on ? 0.75f : 0.3f};
            if (i >= 4) c = V4{0.7f, 0.7f, 0.75f, on ? 0.7f : 0.25f};
            r_.disc(L.btn[i].x, L.btn[i].y, rr, c);
            float px = rr * (i < 4 ? 0.75f : 0.55f);
            r_.text(L.btn[i].x, L.btn[i].y - px * 0.5f, px, labels[i], V4{1, 1, 1, 0.9f}, Align::Center);
        }
    }
    float ps = h * 0.07f;
    float px0 = w * 0.5f - ps * 0.5f, py0 = h * 0.12f;
    r_.rect(px0, py0, ps, ps, V4{0, 0, 0, 0.4f});
    r_.rect(px0 + ps * 0.3f, py0 + ps * 0.25f, ps * 0.12f, ps * 0.5f, V4{1, 1, 1, 0.8f});
    r_.rect(px0 + ps * 0.58f, py0 + ps * 0.25f, ps * 0.12f, ps * 0.5f, V4{1, 1, 1, 0.8f});
    ui_.push_back({px0 - ps * 0.3f, py0 - ps * 0.3f, ps * 1.6f, ps * 1.6f, A_PAUSE});
}

void Game::render() {
    ui_.clear();
    float w = float(r_.width()), h = float(r_.height());
    r_.setFlash(V3{0, 0, 0});
    if (screen_ == Screen::Title) {
        renderTitle();
        return;
    }
    if (screen_ == Screen::Select) {
        renderSelect();
        return;
    }

    const Fighter& a = match_.f[0];
    const Fighter& b = match_.f[1];
    float mid = (a.pos.x + b.pos.x) * 0.5f;
    float sep = std::fabs(a.pos.x - b.pos.x);
    float aspect = w / h;
    float dist = clampf(2.6f + sep * 1.25f / std::max(1.0f, aspect / 1.6f), 4.2f, 9.0f);
    mid = clampf(mid, -kWall + 2.2f, kWall - 2.2f);
    V3 targetAt{mid, 1.05f, 0};
    V3 targetPos{mid, 1.45f, dist};
    if (phase_ == Phase::Intro) {
        float k = smooth01(phaseT_ / 150.0f);
        float ang = (1.0f - k) * 0.9f;
        float d = lerpf(3.2f, dist, k);
        targetPos = {mid + std::sin(ang) * d, lerpf(1.0f, 1.45f, k), std::cos(ang) * d};
        targetAt = {mid, lerpf(1.3f, 1.05f, k), 0};
        camPos_ = targetPos;
        camAt_ = targetAt;
    } else if (phase_ == Phase::KO && phaseT_ < 100) {
        int loser = a.hp <= 0 ? 0 : 1;
        const Fighter& l = match_.f[loser];
        targetAt = {l.pos.x, 0.9f + l.pos.y * 0.5f, 0};
        targetPos = {l.pos.x + (loser == 0 ? -1.0f : 1.0f), 1.2f, 3.4f};
        camPos_ = lerp3(camPos_, targetPos, 0.06f);
        camAt_ = lerp3(camAt_, targetAt, 0.08f);
    } else {
        camPos_ = lerp3(camPos_, targetPos, 0.12f);
        camAt_ = lerp3(camAt_, targetAt, 0.15f);
    }
    V3 savePos = camPos_, saveAt = camAt_;
    if (match_.shake > 0.002f) {
        float s = match_.shake;
        V3 off{std::sin(frameNo_ * 1.7f) * s, std::cos(frameNo_ * 2.3f) * s, 0};
        camPos_ += off;
        camAt_ += off;
    }
    renderWorld(true);
    camPos_ = savePos;
    camAt_ = saveAt;

    r_.begin2D();
    if (phase_ != Phase::Intro) renderHud();
    else {
        shadowText(w * 0.25f, h * 0.75f, h * 0.06f, a.def->name, kWhite);
        shadowText(w * 0.75f, h * 0.75f, h * 0.06f, b.def->name, kWhite);
        shadowText(w * 0.5f, h * 0.76f, h * 0.045f, "ПРОТИВ", kGold);
        shadowText(w * 0.5f, h * 0.88f, h * 0.03f, stage_.name, V4{0.8f, 0.85f, 1, 1});
    }
    if (!paused_ && !resultMenu_ && mode_ != Mode::Demo) renderTouch();
    if (paused_ || resultMenu_) {
        if (showMoves_) {
            renderMoves();
        } else {
            r_.rect(0, 0, w, h, kDim);
            shadowText(w * 0.5f, h * 0.18f, h * 0.07f, paused_ ? "ПАУЗА" : banner_, kGold);
            renderMenuList(currentMenu(), w * 0.5f, h * 0.34f, h * 0.085f, menuCursor_);
        }
    }
    r_.end2D();
}
