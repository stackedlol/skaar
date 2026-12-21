// This file is part of Skaar. GPLv2 or later.
// Movement order and formulas follow the GPL Quake movement code (QuakeWorld pmove.c; Quake 3
// code/game/bg_pmove.c and bg_slidemove.c in this repo, id Software, GPLv2): ground friction,
// accelerate, air accelerate with a 30 ups wish cap, multi-plane slide move and step move.
// Surf values (air accelerate 150, friction 4, stop speed 75, 57 unit jump) are public server settings.
#include "move.h"

namespace surf {
namespace {

constexpr float kStopEpsilon = 0.1f;
constexpr int kMaxClipPlanes = 5;
constexpr float kNonJumpVelocity = 140;  // moving up faster than this never counts as on ground

Vec3 ClipVelocity(const Vec3& in, const Vec3& n, float overbounce) {
    Vec3 out = in - n * (Dot(in, n) * overbounce);
    for (int i = 0; i < 3; ++i) {
        if (out[i] > -kStopEpsilon && out[i] < kStopEpsilon) out[i] = 0;
    }
    float adjust = Dot(out, n);
    if (adjust < 0) out -= n * adjust;
    return out;
}

void Accelerate(Player& pl, const Vec3& wishDir, float wishSpeed, float accel, float dt) {
    float add = wishSpeed - Dot(pl.velocity, wishDir);
    if (add <= 0) return;
    pl.velocity += wishDir * std::min(add, accel * dt * wishSpeed);
}

void AirAccelerate(Player& pl, const MoveParams& mp, const Vec3& wishDir, float wishSpeed, float dt) {
    float capped = std::min(wishSpeed, mp.airWishCap);
    float add = capped - Dot(pl.velocity, wishDir);
    if (add <= 0) return;
    pl.velocity += wishDir * std::min(add, mp.airAccelerate * wishSpeed * dt);
}

void Friction(Player& pl, const MoveParams& mp, float dt) {
    float speed = Length(pl.velocity);
    if (speed < 0.1f) return;
    float control = std::max(speed, mp.stopSpeed);
    float newSpeed = std::max(0.0f, speed - control * mp.friction * dt);
    pl.velocity *= newSpeed / speed;
}

// Port of Q3's PM_SlideMove: clip against every plane touched this move, slide along creases,
// stop dead only at a three-plane corner. Overbounce is 1.0 (Source surf feel) instead of Q3's 1.001;
// re-hitting the same plane is handled by nudging off it, as Q3 does for non-axial planes.
void SlideMove(const Map& map, const MoveParams& mp, Player& pl, float dt) {
    constexpr float kOverclip = 1.0f;
    Vec3 planes[kMaxClipPlanes + 2];
    int numPlanes = 0;
    if (pl.onGround) planes[numPlanes++] = pl.groundNormal;  // never turn against the ground plane
    if (Dot(pl.velocity, pl.velocity) > 0) planes[numPlanes++] = Normalize(pl.velocity);  // nor against the original velocity
    float timeLeft = dt;
    // The ramp under us, if we're surfing: for the seam retry below.
    Vec3 surfN;
    bool onRamp = false;
    if (!pl.onGround) {
        Trace below = map.TraceBox(pl.origin, pl.origin - Vec3{0, 0, 4}, Player::kMins, Player::kMaxs);
        onRamp = below.fraction < 1 && !below.startSolid && below.plane.n.z > 0.3f && below.plane.n.z < mp.groundMinNormalZ;
        surfN = below.plane.n;
    }
    for (int bump = 0; bump < 4; ++bump) {
        Trace tr = map.TraceBox(pl.origin, pl.origin + pl.velocity * timeLeft, Player::kMins, Player::kMaxs);
        if (tr.allSolid) {
            pl.velocity.z = 0;  // stuck in a brush: don't build up falling speed
            return;
        }
        // Curved ramps are built from pieces. Sliding across the seam between two, the box can catch the next piece's
        // back edge head-on and lose nearly all its speed (the surf "ramp bug"). When a surf move runs into something
        // head-on, try the same move from a hair above the ramp, and take it if it gets further. A real wall still
        // stops you: the lifted move hits it too.
        if (onRamp && tr.fraction < 1 && Dot(tr.plane.n, surfN) < 0.99f && Dot(tr.plane.n, Normalize(pl.velocity)) < -0.3f) {
            for (float lift : {1.0f, 2.0f, 4.0f}) {
                Vec3 from = pl.origin + surfN * lift;
                Trace again = map.TraceBox(from, from + pl.velocity * timeLeft, Player::kMins, Player::kMaxs);
                if (!again.startSolid && again.fraction > tr.fraction + 0.01f) {
                    tr = again;
                    break;
                }
            }
        }
        if (tr.fraction > 0) pl.origin = tr.end;
        if (tr.fraction == 1) break;
        if (tr.plane.n.z > 0.01f && tr.plane.n.z < mp.groundMinNormalZ) pl.surfing = true;
        timeLeft -= timeLeft * tr.fraction;
        if (numPlanes >= kMaxClipPlanes) {
            pl.velocity = {};
            return;
        }
        int i = 0;
        for (; i < numPlanes; ++i) {
            if (Dot(tr.plane.n, planes[i]) > 0.99f) {
                // The same plane again, or a near-parallel neighbour (the next piece of a curved ramp, a degree or two
                // round): slide along this one and nudge off it. Q3 only nudges, which leaves the velocity running into
                // the neighbour, and you stop dead at the seam.
                if (Dot(pl.velocity, tr.plane.n) < 0) pl.velocity = ClipVelocity(pl.velocity, tr.plane.n, kOverclip);
                pl.velocity += tr.plane.n;
                break;
            }
        }
        if (i < numPlanes) continue;
        planes[numPlanes++] = tr.plane.n;

        for (i = 0; i < numPlanes; ++i) {
            if (Dot(pl.velocity, planes[i]) >= 0.1f) continue;  // not moving into this plane
            Vec3 clipVel = ClipVelocity(pl.velocity, planes[i], kOverclip);
            bool stop = false;
            for (int j = 0; j < numPlanes && !stop; ++j) {
                if (j == i || Dot(clipVel, planes[j]) >= 0.1f) continue;
                clipVel = ClipVelocity(clipVel, planes[j], kOverclip);
                if (Dot(clipVel, planes[i]) >= 0) continue;
                // Slide along the crease of the two planes.
                Vec3 dir = Normalize(Cross(planes[i], planes[j]));
                clipVel = dir * Dot(dir, pl.velocity);
                for (int k = 0; k < numPlanes; ++k) {
                    if (k == i || k == j || Dot(clipVel, planes[k]) >= 0.1f) continue;
                    stop = true;  // a corner of three planes
                    break;
                }
            }
            if (stop) {
                pl.velocity = {};
                return;
            }
            pl.velocity = clipVel;
            break;
        }
    }
}

void StepMove(const Map& map, const MoveParams& mp, Player& pl, float dt) {
    Vec3 start = pl.origin, startVel = pl.velocity;
    SlideMove(map, mp, pl, dt);
    Vec3 downPos = pl.origin, downVel = pl.velocity;

    pl.origin = start;
    pl.velocity = startVel;
    Trace up = map.TraceBox(start, start + Vec3{0, 0, mp.stepSize}, Player::kMins, Player::kMaxs);
    if (!up.allSolid) pl.origin = up.end;
    SlideMove(map, mp, pl, dt);
    Trace down = map.TraceBox(pl.origin, pl.origin - Vec3{0, 0, mp.stepSize}, Player::kMins, Player::kMaxs);
    if (!down.allSolid) pl.origin = down.end;
    if (down.fraction == 1 || down.plane.n.z < mp.groundMinNormalZ) {
        pl.origin = downPos;
        pl.velocity = downVel;
        return;
    }
    Vec3 dDown = downPos - start, dUp = pl.origin - start;
    if (dDown.x * dDown.x + dDown.y * dDown.y > dUp.x * dUp.x + dUp.y * dUp.y) {
        pl.origin = downPos;
        pl.velocity = downVel;
    } else {
        pl.velocity.z = downVel.z;
    }
}

void CategorizePosition(const Map& map, const MoveParams& mp, Player& pl) {
    pl.onGround = false;
    if (pl.velocity.z > kNonJumpVelocity) return;
    Trace tr = map.TraceBox(pl.origin, pl.origin - Vec3{0, 0, 2}, Player::kMins, Player::kMaxs);
    if (tr.fraction == 1 || tr.allSolid) return;
    if (tr.plane.n.z < mp.groundMinNormalZ) {
        if (tr.plane.n.z > 0.01f) pl.surfing = true;
        return;
    }
    pl.onGround = true;
    pl.groundNormal = tr.plane.n;
    if (!tr.startSolid) pl.origin = tr.end;
}

// If a respawn or a precision slip left us inside a brush, nudge out.
void Unstick(const Map& map, Player& pl) {
    Trace t = map.TraceBox(pl.origin, pl.origin, Player::kMins, Player::kMaxs);
    if (!t.startSolid) return;
    static const Vec3 kNudges[] = {{0, 0, 1}, {0, 0, 2}, {0, 0, 4}, {0, 0, 8}, {1, 0, 0}, {-1, 0, 0},
                                   {0, 1, 0}, {0, -1, 0}, {0, 0, -1}, {0, 0, 16}, {0, 0, 32}};
    for (const Vec3& n : kNudges) {
        Trace u = map.TraceBox(pl.origin + n, pl.origin + n, Player::kMins, Player::kMaxs);
        if (!u.startSolid) {
            pl.origin += n;
            return;
        }
    }
}

}  // namespace

void PlayerMove(const Map& map, const MoveParams& mp, const MoveInput& in, float dt, Player& pl) {
    pl.surfing = false;
    Unstick(map, pl);
    CategorizePosition(map, mp, pl);

    Vec3 fwd{std::cos(in.yaw), std::sin(in.yaw), 0};
    Vec3 right{std::sin(in.yaw), -std::cos(in.yaw), 0};
    Vec3 wishVel = fwd * (in.forward * mp.maxSpeed) + right * (in.side * mp.maxSpeed);
    float wishSpeed = std::min(Length(wishVel), mp.maxSpeed);
    Vec3 wishDir = Normalize(wishVel);

    if (!pl.onGround) pl.velocity.z -= mp.gravity * dt * 0.5f;

    if (in.jump) {
        if (pl.onGround && (mp.autohop || !pl.jumpHeld)) {
            pl.velocity.z = mp.jumpSpeed;
            pl.onGround = false;
            ++pl.jumps;
        }
        pl.jumpHeld = true;
    } else {
        pl.jumpHeld = false;
    }

    if (pl.onGround) {
        Friction(pl, mp, dt);
        pl.velocity.z = 0;
        Accelerate(pl, wishDir, wishSpeed, mp.accelerate, dt);
        pl.velocity.z = 0;
        StepMove(map, mp, pl, dt);
    } else {
        AirAccelerate(pl, mp, wishDir, wishSpeed, dt);
        SlideMove(map, mp, pl, dt);
    }

    float vzBefore = pl.velocity.z;
    bool wasGround = pl.onGround;
    CategorizePosition(map, mp, pl);
    if (!pl.onGround) pl.velocity.z -= mp.gravity * dt * 0.5f;
    if (pl.onGround) {
        if (!wasGround) pl.landSpeed = -vzBefore;
        pl.velocity.z = 0;
    }
    for (int i = 0; i < 3; ++i) pl.velocity[i] = Clamp(pl.velocity[i], -mp.maxVelocity, mp.maxVelocity);
}

}  // namespace surf
