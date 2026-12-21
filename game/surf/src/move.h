// This file is part of Skaar. GPLv2 or later.
// SURF movement: QW/Source-style ground and air movement with surf ramps and auto-hop.
#pragma once

#include <cmath>

#include "world.h"

namespace surf {

struct MoveParams {
    float gravity = 800;
    float maxSpeed = 250;       // ground wish speed
    float accelerate = 10;
    float airAccelerate = 150;  // the surf / bhop server value
    float airWishCap = 30;      // QW/Source: wish speed is capped at 30 in the air
    float friction = 4;
    float stopSpeed = 75;
    float jumpSpeed = 301.99f;  // sqrt(2 * 800 * 57): a 57 unit jump
    float maxVelocity = 3500;   // per axis
    float stepSize = 18;
    float groundMinNormalZ = 0.7f;  // steeper than ~45.6 degrees is a surf ramp, not ground
    bool autohop = true;
};

struct MoveInput {
    float forward = 0;  // -1..1
    float side = 0;     // -1..1, +1 = right
    bool jump = false;
    float yaw = 0;      // radians, 0 = +X, counter-clockwise
};

struct Player {
    static constexpr Vec3 kMins{-16, -16, 0};
    static constexpr Vec3 kMaxs{16, 16, 72};
    static constexpr float kEyeHeight = 64;

    Vec3 origin;
    Vec3 velocity;
    bool onGround = false;
    Vec3 groundNormal{0, 0, 1};
    bool surfing = false;    // touching a steep plane this tick
    bool jumpHeld = false;   // for manual hopping (autohop off)
    float landSpeed = 0;     // downward speed at the last landing, for the view dip
    int jumps = 0;
};

// The movement settings a map asks for. The jump stays 57 units high whatever the gravity.
inline MoveParams ParamsFor(const Map& m) {
    MoveParams mp;
    mp.airAccelerate = m.airAccelerate;
    mp.autohop = m.autohop;
    mp.gravity = m.gravity;
    mp.jumpSpeed = std::sqrt(2.0f * m.gravity * 57.0f);
    return mp;
}

// Advance one fixed tick.
void PlayerMove(const Map& map, const MoveParams& mp, const MoveInput& in, float dt, Player& pl);

}  // namespace surf
