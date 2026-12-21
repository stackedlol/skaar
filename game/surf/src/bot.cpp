// This file is part of Skaar. GPLv2 or later.
#include "bot.h"

#include <algorithm>
#include <cmath>

namespace surf {
namespace {

void SurfThink(const Map& m, const Player& p, MoveInput& in) {
    RampHint h = m.GuideRamp(p.origin);
    if (p.onGround || h.ramp < 0) {
        in.forward = 1;
        in.yaw = m.spawns[0].yaw;
        return;
    }
    // Aim down the slope when higher than the line, up it when lower.
    float line = m.ramps[static_cast<size_t>(h.ramp)].halfWidth * 0.45f;
    in.side = h.side;
    in.yaw = h.ridgeYaw + h.s * Clamp(0.1f + 0.002f * (line - h.lateral), -0.25f, 0.3f);
}

// The route stop under the player, or -1.
int Footprint(const Map& m, const Vec3& pos) {
    for (size_t i = 0; i < m.route.size(); ++i) {
        const Waypoint& w = m.route[i];
        if (std::fabs(pos.x - w.center.x) <= w.half.x + 16 && std::fabs(pos.y - w.center.y) <= w.half.y + 16 &&
            std::fabs(pos.z - w.center.z) < 40) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// Seconds until something at height z rising at vz comes down to height `top`.
float TimeToLand(float z, float vz, float top, float gravity) {
    float d = vz * vz + 2 * gravity * (z - top);
    if (d < 0) return 0.05f;
    return std::max(0.05f, (vz + std::sqrt(d)) / gravity);
}

// Can a strafer at `speed` cover `dist` in `t` seconds? Good strafing adds ~57600 to speed^2 per second;
// count on a bit under that.
bool Reachable(float dist, float speed, float t) {
    float vEnd = std::sqrt(speed * speed + 50000 * t);
    return dist <= t * 0.5f * (speed + vEnd);
}

// Sets the yaw so that holding D pushes along `dir` (radians).
void PushAlong(float dir, float amount, MoveInput& in) {
    in.side = amount;
    in.yaw = dir + kPi / 2;  // right = (sin yaw, -cos yaw) = (cos dir, sin dir)
}

void HopThink(const Map& m, const MoveParams& mp, const Player& p, BotState& st, MoveInput& in) {
    if (p.onGround) {
        int k = Footprint(m, p.origin);
        if (k >= 0) st.from = k;
    }
    int from = std::max(st.from, 0);
    int to = std::min(from + 1, static_cast<int>(m.route.size()) - 1);
    const Waypoint& cur = m.route[static_cast<size_t>(from)];
    const Waypoint& next = m.route[static_cast<size_t>(to)];
    // Aim a little past the centre: the next hop starts closer.
    Vec3 aim = next.center + Vec3{next.half.x * 0.3f, 0, 0};
    Vec3 toNext = aim - p.origin;
    toNext.z = 0;
    float dist = Length(toNext);
    float want = std::atan2(toNext.y, toNext.x);
    float speed = Length2D(p.velocity);
    float vz = p.onGround ? mp.jumpSpeed : p.velocity.z;
    float t = TimeToLand(p.origin.z, vz, next.center.z, mp.gravity);

    in.jump = true;
    if (p.onGround) {
        // Hop now if the next block is in range; otherwise run to the edge of this one first.
        bool atEdge = p.origin.x >= cur.center.x + cur.half.x - 40;
        // Anywhere on the block counts, so measure to its near part.
        bool reach = Reachable(dist - next.half.x * 0.9f, speed, t);
        if (from == to || (!reach && !atEdge)) {
            in.jump = false;
            in.forward = from == to ? 0.0f : 1.0f;
            in.yaw = want;
            return;
        }
    }
    // In the air (or taking off): the velocity that lands on the next block's centre.
    float vx = toNext.x / t, vy = toNext.y / t;
    float need = std::sqrt(vx * vx + vy * vy);
    if (need > speed) {
        // Too slow: strafe for speed at the best angle (cos = 15 / speed for the 30 ups air cap),
        // curving toward the block; weave side to side when already on line.
        float heading = std::atan2(p.velocity.y, p.velocity.x);
        float diff = std::remainder(want - heading, 2 * kPi);
        float s = diff >= 0 ? 1.0f : -1.0f;
        if (std::fabs(diff) < 0.02f) s = (st.ticks / 16) % 2 ? 1.0f : -1.0f;
        float phi = std::acos(Clamp(15.0f / std::max(speed, 15.0f), 0.0f, 1.0f));
        PushAlong(heading + s * phi, 1, in);
    } else {
        // Fast enough: push the velocity toward the one that lands on the centre. Pushing against the
        // velocity brakes hard in the air (up to ~290 ups a tick), so scale the push to half the error.
        float ex = vx - p.velocity.x, ey = vy - p.velocity.y;
        float err = std::sqrt(ex * ex + ey * ey);
        if (err > 1) PushAlong(std::atan2(ey, ex), Clamp(0.5f * err / (mp.airAccelerate * mp.maxSpeed / 128), 0.02f, 1), in);
    }
}

}  // namespace

void BotThink(const Map& m, const MoveParams& mp, const Player& p, BotState& st, MoveInput& in) {
    in = MoveInput{};
    if (!m.route.empty()) {
        HopThink(m, mp, p, st, in);
    } else if (!m.ramps.empty()) {
        SurfThink(m, p, in);
    }
    ++st.ticks;
}

}  // namespace surf
