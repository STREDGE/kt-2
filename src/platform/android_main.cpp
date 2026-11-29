#include <EGL/egl.h>
#include <aaudio/AAudio.h>
#include <android/input.h>
#include <android_native_app_glue.h>

#include <cmath>
#include <ctime>

#include "../engine/audio.h"
#include "../engine/gl.h"
#include "../engine/log.h"
#include "../game/game.h"

namespace {

struct Engine {
    android_app* app = nullptr;
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLConfig config = nullptr;
    EGLContext context = EGL_NO_CONTEXT;
    EGLSurface surface = EGL_NO_SURFACE;
    int width = 0, height = 0;
    bool focused = false;
    bool gameReady = false;
    Game game;
    Audio audio;
    AAudioStream* stream = nullptr;
    double lastTime = 0;
    bool dpad[4] = {};  // up, down, left, right

    bool animating() const { return surface != EGL_NO_SURFACE && focused; }
};

double now() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

aaudio_data_callback_result_t audioCallback(AAudioStream*, void* user, void* data, int32_t frames) {
    static_cast<Audio*>(user)->mix(static_cast<float*>(data), frames);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void startAudio(Engine& e) {
    if (e.stream) {
        AAudioStream_requestStart(e.stream);
        return;
    }
    AAudioStreamBuilder* b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, Audio::kRate);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(b, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setDataCallback(b, audioCallback, &e.audio);
    if (AAudioStreamBuilder_openStream(b, &e.stream) != AAUDIO_OK) e.stream = nullptr;
    AAudioStreamBuilder_delete(b);
    if (e.stream) AAudioStream_requestStart(e.stream);
}

void pauseAudio(Engine& e) {
    if (e.stream) AAudioStream_requestPause(e.stream);
}

bool initDisplay(Engine& e) {
    if (e.display == EGL_NO_DISPLAY) {
        e.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        eglInitialize(e.display, nullptr, nullptr);
        const EGLint attribs[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                                  EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 24,
                                  EGL_NONE};
        EGLint num = 0;
        eglChooseConfig(e.display, attribs, &e.config, 1, &num);
        if (num < 1) {
            const EGLint fallback[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                                       EGL_DEPTH_SIZE, 16, EGL_NONE};
            eglChooseConfig(e.display, fallback, &e.config, 1, &num);
        }
        if (num < 1) {
            LOGE("no EGL config");
            return false;
        }
        const EGLint ctxAttribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
        e.context = eglCreateContext(e.display, e.config, EGL_NO_CONTEXT, ctxAttribs);
        if (e.context == EGL_NO_CONTEXT) {
            LOGE("eglCreateContext failed");
            return false;
        }
    }
    e.surface = eglCreateWindowSurface(e.display, e.config, e.app->window, nullptr);
    if (e.surface == EGL_NO_SURFACE || !eglMakeCurrent(e.display, e.surface, e.surface, e.context)) {
        LOGE("surface setup failed");
        return false;
    }
    eglSwapInterval(e.display, 1);
    eglQuerySurface(e.display, e.surface, EGL_WIDTH, &e.width);
    eglQuerySurface(e.display, e.surface, EGL_HEIGHT, &e.height);
    if (!e.gameReady) {
        const char* dir = e.app->activity->internalDataPath;
        e.gameReady = e.game.init(e.width, e.height, &e.audio, true, dir ? dir : ".");
#ifdef REALM_DEMO_BOW
        e.game.debugBow();  // demo build: new archers start with the double-shot bow
#endif
#ifdef REALM_DEV
        e.game.enableDev();  // dev build: DEV button with the developer panel
#endif
    } else {
        e.game.resize(e.width, e.height);
    }
    e.lastTime = now();
    return true;
}

void termSurface(Engine& e) {
    if (e.display != EGL_NO_DISPLAY) {
        eglMakeCurrent(e.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (e.surface != EGL_NO_SURFACE) eglDestroySurface(e.display, e.surface);
    }
    e.surface = EGL_NO_SURFACE;
}

void drawFrame(Engine& e) {
    if (!e.gameReady || e.surface == EGL_NO_SURFACE) return;
    int w = 0, h = 0;
    eglQuerySurface(e.display, e.surface, EGL_WIDTH, &w);
    eglQuerySurface(e.display, e.surface, EGL_HEIGHT, &h);
    if (w != e.width || h != e.height) {
        e.width = w;
        e.height = h;
        e.game.resize(w, h);
    }
    double t = now();
    double dt = t - e.lastTime;
    e.lastTime = t;
    e.game.frame(dt);
    eglSwapBuffers(e.display, e.surface);
    if (e.game.backPressed() || e.game.quitRequested()) ANativeActivity_finish(e.app->activity);
}

void updatePadDir(Engine& e, float ax, float ay) {
    bool up = ay < -0.5f || e.dpad[0], down = ay > 0.5f || e.dpad[1];
    bool left = ax < -0.5f || e.dpad[2], right = ax > 0.5f || e.dpad[3];
    e.game.key(GKey::Up, up);
    e.game.key(GKey::Down, down);
    e.game.key(GKey::Left, left);
    e.game.key(GKey::Right, right);
}

int32_t handleInput(android_app* app, AInputEvent* ev) {
    Engine& e = *static_cast<Engine*>(app->userData);
    if (!e.gameReady) return 0;
    int32_t type = AInputEvent_getType(ev);
    int32_t source = AInputEvent_getSource(ev);
    if (type == AINPUT_EVENT_TYPE_MOTION) {
        if ((source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK) {
            float ax = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_X, 0);
            float ay = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_Y, 0);
            float hx = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_HAT_X, 0);
            float hy = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_HAT_Y, 0);
            if (std::fabs(hx) > std::fabs(ax)) ax = hx;
            if (std::fabs(hy) > std::fabs(ay)) ay = hy;
            updatePadDir(e, ax, ay);
            return 1;
        }
        int32_t action = AMotionEvent_getAction(ev);
        int32_t masked = action & AMOTION_EVENT_ACTION_MASK;
        size_t idx = size_t((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
        size_t count = AMotionEvent_getPointerCount(ev);
        switch (masked) {
            case AMOTION_EVENT_ACTION_DOWN:
            case AMOTION_EVENT_ACTION_POINTER_DOWN:
                e.game.touch(AMotionEvent_getPointerId(ev, idx), AMotionEvent_getX(ev, idx), AMotionEvent_getY(ev, idx),
                             TouchAction::Down);
                break;
            case AMOTION_EVENT_ACTION_UP:
            case AMOTION_EVENT_ACTION_POINTER_UP:
                e.game.touch(AMotionEvent_getPointerId(ev, idx), AMotionEvent_getX(ev, idx), AMotionEvent_getY(ev, idx),
                             TouchAction::Up);
                break;
            case AMOTION_EVENT_ACTION_CANCEL:
                for (size_t i = 0; i < count; ++i)
                    e.game.touch(AMotionEvent_getPointerId(ev, i), 0, 0, TouchAction::Up);
                break;
            case AMOTION_EVENT_ACTION_MOVE:
                for (size_t i = 0; i < count; ++i)
                    e.game.touch(AMotionEvent_getPointerId(ev, i), AMotionEvent_getX(ev, i), AMotionEvent_getY(ev, i),
                                 TouchAction::Move);
                break;
            default: break;
        }
        return 1;
    }
    if (type == AINPUT_EVENT_TYPE_KEY) {
        int32_t code = AKeyEvent_getKeyCode(ev);
        int32_t act = AKeyEvent_getAction(ev);
        if (act != AKEY_EVENT_ACTION_DOWN && act != AKEY_EVENT_ACTION_UP) return 0;
        bool down = act == AKEY_EVENT_ACTION_DOWN;
        if (down && AKeyEvent_getRepeatCount(ev) > 0) return 1;
        switch (code) {
            case AKEYCODE_BACK: e.game.key(GKey::Back, down); return 1;
            case AKEYCODE_BUTTON_A: e.game.key(GKey::Ability, down); return 1;
            case AKEYCODE_BUTTON_X: e.game.key(GKey::HpPot, down); return 1;
            case AKEYCODE_BUTTON_Y: e.game.key(GKey::MpPot, down); return 1;
            case AKEYCODE_BUTTON_B: e.game.key(GKey::Back, down); return 1;
            case AKEYCODE_BUTTON_L1: e.game.key(GKey::RotL, down); return 1;
            case AKEYCODE_BUTTON_R1: e.game.key(GKey::RotR, down); return 1;
            case AKEYCODE_BUTTON_START: e.game.key(GKey::Confirm, down); return 1;
            case AKEYCODE_BUTTON_SELECT: e.game.key(GKey::Inventory, down); return 1;
            case AKEYCODE_DPAD_UP: e.dpad[0] = down; updatePadDir(e, 0, 0); return 1;
            case AKEYCODE_DPAD_DOWN: e.dpad[1] = down; updatePadDir(e, 0, 0); return 1;
            case AKEYCODE_DPAD_LEFT: e.dpad[2] = down; updatePadDir(e, 0, 0); return 1;
            case AKEYCODE_DPAD_RIGHT: e.dpad[3] = down; updatePadDir(e, 0, 0); return 1;
            default: return 0;
        }
    }
    return 0;
}

void handleCmd(android_app* app, int32_t cmd) {
    Engine& e = *static_cast<Engine*>(app->userData);
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            if (app->window) initDisplay(e);
            break;
        case APP_CMD_TERM_WINDOW:
            termSurface(e);
            break;
        case APP_CMD_GAINED_FOCUS:
            e.focused = true;
            e.lastTime = now();
            startAudio(e);
            break;
        case APP_CMD_LOST_FOCUS:
            e.focused = false;
            pauseAudio(e);
            break;
        case APP_CMD_PAUSE:
            pauseAudio(e);
            break;
        default: break;
    }
}

}  // namespace

void android_main(android_app* app) {
    static Engine engine;
    engine.app = app;
    app->userData = &engine;
    app->onAppCmd = handleCmd;
    app->onInputEvent = handleInput;

    for (;;) {
        int events = 0;
        android_poll_source* source = nullptr;
        while (ALooper_pollOnce(engine.animating() ? 0 : -1, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) {
                termSurface(engine);
                if (engine.stream) {
                    AAudioStream_requestStop(engine.stream);
                    AAudioStream_close(engine.stream);
                    engine.stream = nullptr;
                }
                return;
            }
        }
        if (engine.animating()) drawFrame(engine);
    }
}
