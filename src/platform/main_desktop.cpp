#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../engine/audio.h"
#include "../engine/gl.h"
#include "../game/game.h"

namespace {
Audio gAudio;

void audioCallback(void*, Uint8* stream, int len) {
    gAudio.mix(reinterpret_cast<float*>(stream), len / int(sizeof(float) * 2));
}

bool mapKey(SDL_Keycode k, GKey& g) {
    switch (k) {
        case SDLK_w: g = GKey::Up; return true;
        case SDLK_s: g = GKey::Down; return true;
        case SDLK_a: g = GKey::Left; return true;
        case SDLK_d: g = GKey::Right; return true;
        case SDLK_UP: g = GKey::Up; return true;
        case SDLK_DOWN: g = GKey::Down; return true;
        case SDLK_LEFT: g = GKey::Left; return true;
        case SDLK_RIGHT: g = GKey::Right; return true;
        case SDLK_SPACE: g = GKey::Ability; return true;
        case SDLK_1: g = GKey::HpPot; return true;
        case SDLK_2: g = GKey::MpPot; return true;
        case SDLK_q: g = GKey::RotL; return true;
        case SDLK_e: g = GKey::RotR; return true;
        case SDLK_i: case SDLK_TAB: g = GKey::Inventory; return true;
        case SDLK_h: g = GKey::Hub; return true;
        case SDLK_f: g = GKey::Enter; return true;
        case SDLK_RETURN: g = GKey::Confirm; return true;
        case SDLK_ESCAPE: g = GKey::Back; return true;
        case SDLK_BACKSPACE: g = GKey::Backspace; return true;
        case SDLK_F1: g = GKey::Dev; return true;
        default: return false;
    }
}

void writePPM(const std::string& path, int w, int h) {
    std::vector<unsigned char> px(size_t(w) * h * 4);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = h - 1; y >= 0; --y)
        for (int x = 0; x < w; ++x) std::fwrite(&px[(size_t(y) * w + x) * 4], 1, 3, f);
    std::fclose(f);
}
}  // namespace

int main(int argc, char** argv) {
    int W = 1480, H = 924;
    bool touchUi = false, bot = false, strong = false, bow = false, devPanel = false;
    int hostCls = -1, joinCls = -1, dungeon = -1;
    std::string joinIp, shotDir;
    int frames = 0, every = 60;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--touch") touchUi = true;
        else if (a == "--bot") bot = true;
        else if (a == "--classes") hostCls = -2;
        else if (a == "--strong") strong = true;
        else if (a == "--bow") bow = true;
        else if (a == "--dev") devPanel = true;
        else if (a == "--dungeon" && i + 1 < argc) dungeon = std::atoi(argv[++i]);
        else if (a == "--host" && i + 1 < argc) hostCls = std::atoi(argv[++i]);
        else if (a == "--join" && i + 2 < argc) { joinIp = argv[++i]; joinCls = std::atoi(argv[++i]); }
        else if (a == "--shots" && i + 1 < argc) shotDir = argv[++i];
        else if (a == "--frames" && i + 1 < argc) frames = std::atoi(argv[++i]);
        else if (a == "--every" && i + 1 < argc) every = std::atoi(argv[++i]);
        else if (a == "--size" && i + 1 < argc) std::sscanf(argv[++i], "%dx%d", &W, &H);
    }
    bool headless = !shotDir.empty();

    SDL_SetHint(SDL_HINT_VIDEO_X11_FORCE_EGL, "1");
    if (SDL_Init(SDL_INIT_VIDEO | (headless ? 0 : SDL_INIT_AUDIO)) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_Window* win = SDL_CreateWindow("Realm Mobile", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H,
                                       SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (!win) return 1;
    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    if (!ctx) return 1;
    SDL_GL_SetSwapInterval(headless ? 0 : 1);

    SDL_AudioDeviceID dev = 0;
    if (!headless) {
        SDL_AudioSpec want{}, have{};
        want.freq = Audio::kRate;
        want.format = AUDIO_F32SYS;
        want.channels = 2;
        want.samples = 512;
        want.callback = audioCallback;
        dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (dev) SDL_PauseAudioDevice(dev, 0);
    }

    Game game;
    int dw, dh;
    SDL_GL_GetDrawableSize(win, &dw, &dh);
    if (!game.init(dw, dh, &gAudio, touchUi, ".")) return 1;
    game.setBot(bot);
    if (bow) game.debugBow();  // before autoHost, which creates the hero
    if (devPanel) game.enableDev();
    if (hostCls >= 0 || hostCls == -2) game.autoHost(hostCls < 0 ? -1 : hostCls);
    if (joinCls >= 0) game.autoJoin(joinIp, joinCls);
    if (dungeon >= 0) game.debugDungeon(dungeon);
    if (strong) game.debugStrong();
    SDL_StartTextInput();

    Uint64 last = SDL_GetPerformanceCounter();
    int frame = 0;
    bool running = true;
    while (running && !game.quitRequested()) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
                case SDL_QUIT: running = false; break;
                case SDL_WINDOWEVENT:
                    if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                        SDL_GL_GetDrawableSize(win, &dw, &dh);
                        game.resize(dw, dh);
                    }
                    break;
                case SDL_KEYDOWN:
                case SDL_KEYUP: {
                    if (e.key.repeat) break;
                    GKey k;
                    if (mapKey(e.key.keysym.sym, k)) game.key(k, e.type == SDL_KEYDOWN);
                    break;
                }
                case SDL_TEXTINPUT:
                    for (const char* c = e.text.text; *c; ++c) game.textInput(*c);
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    if (touchUi) game.touch(999, float(e.button.x), float(e.button.y), TouchAction::Down);
                    else game.mouse(float(e.button.x), float(e.button.y), true);
                    break;
                case SDL_MOUSEBUTTONUP:
                    if (touchUi) game.touch(999, float(e.button.x), float(e.button.y), TouchAction::Up);
                    else game.mouse(float(e.button.x), float(e.button.y), false);
                    break;
                case SDL_MOUSEMOTION:
                    if (touchUi) {
                        if (e.motion.state & SDL_BUTTON_LMASK)
                            game.touch(999, float(e.motion.x), float(e.motion.y), TouchAction::Move);
                    } else {
                        game.mouse(float(e.motion.x), float(e.motion.y), (e.motion.state & SDL_BUTTON_LMASK) != 0);
                    }
                    break;
                default: break;
            }
        }
        if (game.backPressed()) running = false;
        if (headless) {
            game.tick();
            game.render();
            ++frame;
            if (frame % every == 0) {
                char name[512];
                std::snprintf(name, sizeof(name), "%s/shot_%05d.ppm", shotDir.c_str(), frame);
                writePPM(name, dw, dh);
            }
            if (frames > 0 && frame >= frames) running = false;
        } else {
            Uint64 now = SDL_GetPerformanceCounter();
            double dt = double(now - last) / double(SDL_GetPerformanceFrequency());
            last = now;
            game.frame(dt);
        }
        SDL_GL_SwapWindow(win);
    }
    if (dev) SDL_CloseAudioDevice(dev);
    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
