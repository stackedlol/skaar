// This file is part of Skaar. GPLv2 or later.
#pragma once

#include "game.h"

namespace surf {

struct FrontOptions {
    float sens = 2.0f;           // mouse: degrees per count = 0.022 * sens (Source m_yaw)
    float termMouseSens = 1.0f;  // terminal mouse, multiplier
    bool halfBlock = false;      // terminal: force half-block characters even if kitty graphics work
    bool dither = true;
    int width = 400, height = 460;  // window size: small, a little taller than wide
    float opacity = 1.0f;
    int pixelScale = 2;          // window: screen pixels per game pixel
    int frames = 0;              // quit after this many frames (smoke tests); 0 = run until quit
};

int RunTerminal(Game& game, const FrontOptions& fo);
int RunWindow(Game& game, const FrontOptions& fo);
bool WindowAvailable();

}  // namespace surf
