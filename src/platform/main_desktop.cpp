#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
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

bool mapKey(SDL_Keycode k, int& player, GKey& key) {
    struct M { SDL_Keycode k; int p; GKey g; };
    static const M map[] = {
        {SDLK_w, 0, GKey::Up}, {SDLK_s, 0, GKey::Down}, {SDLK_a, 0, GKey::Left}, {SDLK_d, 0, GKey::Right},
        {SDLK_u, 0, GKey::B1}, {SDLK_i, 0, GKey::B2}, {SDLK_j, 0, GKey::B3}, {SDLK_k, 0, GKey::B4},
        {SDLK_RETURN, 0, GKey::Confirm}, {SDLK_ESCAPE, 0, GKey::Back},
        {SDLK_UP, 1, GKey::Up}, {SDLK_DOWN, 1, GKey::Down}, {SDLK_LEFT, 1, GKey::Left}, {SDLK_RIGHT, 1, GKey::Right},
        {SDLK_KP_4, 1, GKey::B1}, {SDLK_KP_5, 1, GKey::B2}, {SDLK_KP_1, 1, GKey::B3}, {SDLK_KP_2, 1, GKey::B4},
    };
    for (const auto& m : map)
        if (m.k == k) { player = m.p; key = m.g; return true; }
    return false;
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
    bool demo = false, touchUi = false, select = false, fight = false;
    std::string shotDir;
    int frames = 0, every = 60;
    std::vector<std::pair<int, std::string>> script;  // frame -> key name, for tests
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--demo") demo = true;
        else if (a == "--touch") touchUi = true;
        else if (a == "--select") select = true;
        else if (a == "--fight") fight = true;
        else if (a == "--shots" && i + 1 < argc) shotDir = argv[++i];
        else if (a == "--frames" && i + 1 < argc) frames = std::atoi(argv[++i]);
        else if (a == "--every" && i + 1 < argc) every = std::atoi(argv[++i]);
        else if (a == "--size" && i + 1 < argc) std::sscanf(argv[++i], "%dx%d", &W, &H);
    }
    bool headless = !shotDir.empty();

    SDL_SetHint(SDL_HINT_VIDEO_X11_FORCE_EGL, "1");
    if (SDL_Init(SDL_INIT_VIDEO | (headless ? 0 : SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER)) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_Window* win = SDL_CreateWindow("Томский кулак", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H,
                                       SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (!win) {
        std::fprintf(stderr, "window failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    if (!ctx) {
        std::fprintf(stderr, "GL context failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetSwapInterval(headless ? 0 : 1);
    std::printf("GL: %s | %s\n", (const char*)glGetString(GL_VERSION), (const char*)glGetString(GL_RENDERER));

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
    if (!game.init(dw, dh, &gAudio, touchUi)) return 1;
    if (demo) game.startDemo(0, 2, 0);
    if (select) game.openSelect();
    if (fight) game.startVsCpu(1, 2, 1);

    SDL_GameController* pad = nullptr;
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
                    int p;
                    GKey k;
                    if (mapKey(e.key.keysym.sym, p, k)) game.key(p, k, e.type == SDL_KEYDOWN);
                    break;
                }
                case SDL_MOUSEBUTTONDOWN:
                    game.touch(999, float(e.button.x), float(e.button.y), TouchAction::Down);
                    break;
                case SDL_MOUSEMOTION:
                    if (e.motion.state & SDL_BUTTON_LMASK)
                        game.touch(999, float(e.motion.x), float(e.motion.y), TouchAction::Move);
                    break;
                case SDL_MOUSEBUTTONUP:
                    game.touch(999, float(e.button.x), float(e.button.y), TouchAction::Up);
                    break;
                case SDL_CONTROLLERDEVICEADDED:
                    if (!pad) pad = SDL_GameControllerOpen(e.cdevice.which);
                    break;
                case SDL_CONTROLLERBUTTONDOWN:
                case SDL_CONTROLLERBUTTONUP: {
                    bool d = e.type == SDL_CONTROLLERBUTTONDOWN;
                    switch (e.cbutton.button) {
                        case SDL_CONTROLLER_BUTTON_X: game.key(0, GKey::B1, d); break;
                        case SDL_CONTROLLER_BUTTON_Y: game.key(0, GKey::B2, d); break;
                        case SDL_CONTROLLER_BUTTON_A: game.key(0, GKey::B3, d); break;
                        case SDL_CONTROLLER_BUTTON_B: game.key(0, GKey::B4, d); break;
                        case SDL_CONTROLLER_BUTTON_START: game.key(0, GKey::Confirm, d); break;
                        case SDL_CONTROLLER_BUTTON_BACK: game.key(0, GKey::Back, d); break;
                        case SDL_CONTROLLER_BUTTON_DPAD_UP: game.key(0, GKey::Up, d); break;
                        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: game.key(0, GKey::Down, d); break;
                        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: game.key(0, GKey::Left, d); break;
                        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: game.key(0, GKey::Right, d); break;
                        default: break;
                    }
                    break;
                }
                default: break;
            }
        }
        if (pad) {
            float ax = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f;
            float ay = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f;
            int h = ax > 0.5f ? 1 : (ax < -0.5f ? -1 : 0);
            int v = ay < -0.5f ? 1 : (ay > 0.5f ? -1 : 0);
            game.padAxes(0, 5 + h + 3 * v);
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
