// This file is part of Skaar. GPLv2 or later.
// SURF bot: drives the demo (`surf demo`) and the self-test, so the self-test proves what the demo shows.
#pragma once

#include "move.h"
#include "world.h"

namespace surf {

struct BotState {
    int from = -1;  // bhop: the route stop we last stood on
    int ticks = 0;
};

// Fills in this tick's move. Surf maps: hold the strafe key the HUD hint shows and keep a line ~45% down the
// face. Bhop maps: run to the pad's edge, hop, strafe for speed, and steer each landing onto the next block,
// pulling back in the air when too fast.
void BotThink(const Map& m, const MoveParams& mp, const Player& p, BotState& st, MoveInput& in);

}  // namespace surf
