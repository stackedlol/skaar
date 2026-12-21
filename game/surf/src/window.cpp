// This file is part of Skaar. GPLv2 or later.
// SURF window frontend: a small borderless window that stays on top of everything (your IDE, your terminal).
// Click it to play (the mouse is captured); Tab or switching away frees the mouse and pauses. While the mouse is
// free, drag anywhere on it to move it.
#include "frontends.h"

#ifdef SURF_HAVE_SDL

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#define SDL_MAIN_HANDLED  // our own main(); no SDL2main on Windows
#include "SDL.h"

namespace surf {
namespace {

struct WinState {
    bool captured = false;
};

// Borderless window: resize from the edges. Moving is done by hand (see the drag below) so a click still plays.
SDL_HitTestResult SDLCALL HitTest(SDL_Window* win, const SDL_Point* p, void* data) {
    const WinState* st = static_cast<const WinState*>(data);
    if (st->captured) return SDL_HITTEST_NORMAL;
    int w = 0, h = 0;
    SDL_GetWindowSize(win, &w, &h);
    const int e = 8;
    bool l = p->x < e, r = p->x >= w - e, t = p->y < e, b = p->y >= h - e;
    if (t && l) return SDL_HITTEST_RESIZE_TOPLEFT;
    if (t && r) return SDL_HITTEST_RESIZE_TOPRIGHT;
    if (b && l) return SDL_HITTEST_RESIZE_BOTTOMLEFT;
    if (b && r) return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
    if (l) return SDL_HITTEST_RESIZE_LEFT;
    if (r) return SDL_HITTEST_RESIZE_RIGHT;
    if (b) return SDL_HITTEST_RESIZE_BOTTOM;
    if (t) return SDL_HITTEST_RESIZE_TOP;
    return SDL_HITTEST_NORMAL;
}

}  // namespace

bool WindowAvailable() { return true; }

int RunWindow(Game& game, const FrontOptions& fo) {
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_MODE_WARP, "0");
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "surf: SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Rect usable{0, 0, 1280, 800};
    SDL_GetDisplayUsableBounds(0, &usable);
    int ww = std::min(fo.width, usable.w), wh = std::min(fo.height, usable.h);
    WinState st;
    SDL_Window* win = SDL_CreateWindow("SURF", usable.x + usable.w - ww - 24, usable.y + 24, ww, wh,
                                       SDL_WINDOW_ALWAYS_ON_TOP | SDL_WINDOW_RESIZABLE | SDL_WINDOW_BORDERLESS |
                                           SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) {
        std::fprintf(stderr, "surf: can't open a window: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowMinimumSize(win, 320, 180);
    SDL_SetWindowHitTest(win, HitTest, &st);
    float opacity = fo.opacity;
    SDL_SetWindowOpacity(win, opacity);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) {
        std::fprintf(stderr, "surf: no renderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    SDL_Texture* tex = nullptr;
    Framebuffer fb;
    int scale = fo.pixelScale;
    const float radPerCount = 0.022f * fo.sens * kDeg;  // Source m_yaw / m_pitch
    bool wasMenu = game.InMenu();
    auto setCapture = [&](bool on) {
        st.captured = on;
        SDL_SetRelativeMouseMode(on ? SDL_TRUE : SDL_FALSE);
        game.Pause(!on && !game.InMenu() && !game.Demo());
    };
    game.SetStatus("CLICK TO PLAY  DRAG TO MOVE");
    // Press and move more than a few points: drag the window. Press and let go: a click.
    bool pressing = false, dragging = false;
    int pressX = 0, pressY = 0, winX0 = 0, winY0 = 0;
    auto followDrag = [&] {
        int gx = 0, gy = 0;
        Uint32 buttons = SDL_GetGlobalMouseState(&gx, &gy);
        if (!(buttons & SDL_BUTTON_LMASK)) {
            pressing = dragging = false;  // let go outside the window
            return;
        }
        int dx = gx - pressX, dy = gy - pressY;
        if (!dragging && std::abs(dx) + std::abs(dy) > 4) dragging = true;
        if (dragging) SDL_SetWindowPosition(win, winX0 + dx, winY0 + dy);
    };

    Uint64 freq = SDL_GetPerformanceFrequency();
    Uint64 last = SDL_GetPerformanceCounter();
    int frames = 0;
    bool running = true;
    while (running) {
        Input in;
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_QUIT:
                    running = false;
                    break;
                case SDL_WINDOWEVENT:
                    if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST && st.captured) setCapture(false);
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    if (!st.captured && ev.button.button == SDL_BUTTON_LEFT) {
                        pressing = true;
                        dragging = false;
                        SDL_GetGlobalMouseState(&pressX, &pressY);
                        SDL_GetWindowPosition(win, &winX0, &winY0);
                    }
                    break;
                case SDL_MOUSEBUTTONUP:
                    if (pressing && ev.button.button == SDL_BUTTON_LEFT) {
                        if (!dragging) {
                            if (game.InMenu()) {
                                game.Click();
                            } else if (!game.Demo()) {
                                setCapture(true);
                            }
                        }
                        pressing = dragging = false;
                    }
                    break;
                case SDL_MOUSEMOTION:
                    if (st.captured) {
                        in.yaw -= static_cast<float>(ev.motion.xrel) * radPerCount;
                        in.pitch -= static_cast<float>(ev.motion.yrel) * radPerCount;
                    } else if (pressing) {
                        followDrag();
                    }
                    break;
                case SDL_KEYDOWN: {
                    if (ev.key.repeat) break;
                    SDL_Keycode k = ev.key.keysym.sym;
                    bool cmd = (ev.key.keysym.mod & (KMOD_GUI | KMOD_CTRL)) != 0;
                    if (cmd && (k == SDLK_q || k == SDLK_w || k == SDLK_c)) {
                        running = false;
                        break;
                    }
                    switch (k) {
                        case SDLK_ESCAPE: in.back = true; break;
                        case SDLK_TAB:
                        case SDLK_BACKQUOTE:
                            if (st.captured) setCapture(false);
                            break;
                        case SDLK_r: in.restart = true; break;
                        case SDLK_q: in.nextItem = true; break;
                        case SDLK_f: in.inspect = true; break;
                        case SDLK_h: in.hudStyle = true; break;
                        case SDLK_RETURN:
                        case SDLK_KP_ENTER:
                        case SDLK_SPACE: in.confirm = true; break;
                        case SDLK_UP:
                        case SDLK_w: in.up = true; break;
                        case SDLK_DOWN:
                        case SDLK_s: in.down = true; break;
                        case SDLK_LEFTBRACKET:
                            opacity = std::max(0.25f, opacity - 0.1f);
                            SDL_SetWindowOpacity(win, opacity);
                            break;
                        case SDLK_RIGHTBRACKET:
                            opacity = std::min(1.0f, opacity + 0.1f);
                            SDL_SetWindowOpacity(win, opacity);
                            break;
                        case SDLK_MINUS: scale = std::min(4, scale + 1); break;
                        case SDLK_EQUALS: scale = std::max(1, scale - 1); break;
                        default:
                            if (k >= SDLK_1 && k <= SDLK_9) in.pick = static_cast<int>(k - SDLK_1);
                            break;
                    }
                    break;
                }
                default:
                    break;
            }
        }
        if (pressing && !st.captured) followDrag();
        const Uint8* ks = SDL_GetKeyboardState(nullptr);
        in.hold[kForward] = ks[SDL_SCANCODE_W];
        in.hold[kBack] = ks[SDL_SCANCODE_S];
        in.hold[kLeft] = ks[SDL_SCANCODE_A];
        in.hold[kRight] = ks[SDL_SCANCODE_D];
        in.hold[kJump] = ks[SDL_SCANCODE_SPACE] || (st.captured && (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_RMASK));
        in.hold[kTurnLeft] = ks[SDL_SCANCODE_LEFT];
        in.hold[kTurnRight] = ks[SDL_SCANCODE_RIGHT];
        in.hold[kLookUp] = ks[SDL_SCANCODE_UP] && !game.InMenu();
        in.hold[kLookDown] = ks[SDL_SCANCODE_DOWN] && !game.InMenu();
        if (game.InMenu()) in.hold[kJump] = false;

        Uint64 now = SDL_GetPerformanceCounter();
        double dt = static_cast<double>(now - last) / static_cast<double>(freq);
        last = now;
        game.Update(dt, in);
        if (game.Quit()) running = false;
        // Starting a map captures the mouse; going back to the menu frees it.
        if (wasMenu && !game.InMenu() && !game.Demo()) setCapture(true);
        if (!wasMenu && game.InMenu()) setCapture(false);
        wasMenu = game.InMenu();

        int pw = 0, ph = 0;
        SDL_GetWindowSize(win, &pw, &ph);
        int fw = std::max(160, pw / scale), fh = std::max(90, ph / scale);
        if (fw != fb.w || fh != fb.h) {
            fb.Resize(fw, fh);
            if (tex) SDL_DestroyTexture(tex);
            tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, fw, fh);
        }
        SceneView sv;
        game.View(sv);
        RenderScene(game.CurrentMap(), sv, fb);
        Hud hud;
        game.BuildHud(hud);
        if (!game.InMenu() && !st.captured && !game.Paused() && !game.Demo()) game.Pause(true);
        DrawHud(hud, fb, true);
        PostProcess(fb, fo.dither);
        SDL_UpdateTexture(tex, nullptr, fb.color.data(), fb.w * 4);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, nullptr, nullptr);
        SDL_RenderPresent(ren);
        if (fo.frames > 0 && ++frames >= fo.frames) running = false;
    }
    SDL_SetRelativeMouseMode(SDL_FALSE);
    if (tex) SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}

}  // namespace surf

#else

namespace surf {
bool WindowAvailable() { return false; }
int RunWindow(Game&, const FrontOptions&) { return 1; }
}  // namespace surf

#endif
