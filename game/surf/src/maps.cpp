// This file is part of Skaar. GPLv2 or later.
// SURF built-in maps. Original layouts: X is the way forward, Z is up.
#include "maps.h"

#include <cmath>

namespace surf {
namespace {

// A low-poly pine: an octagonal cone on a short trunk. Decoration only.
void Pine(MapBuilder& b, const Vec3& base, float height, float radius, int leaves, int trunk) {
    b.Box(base + Vec3{-10, -10, 0}, base + Vec3{10, 10, height * 0.25f}, trunk, false);
    for (int tier = 0; tier < 3; ++tier) {
        float z0 = base.z + height * (0.2f + 0.22f * static_cast<float>(tier));
        float r = radius * (1.0f - 0.28f * static_cast<float>(tier));
        std::vector<Vec3> pts;
        for (int i = 0; i < 8; ++i) {
            float a = static_cast<float>(i) * kPi / 4 + 0.3f * static_cast<float>(tier);
            pts.push_back({base.x + std::cos(a) * r, base.y + std::sin(a) * r, z0});
        }
        pts.push_back({base.x, base.y, z0 + height * 0.42f});
        b.Hull(pts, leaves, false);
    }
}

// An octagonal column (tank, tower, silo).
void Column(MapBuilder& b, const Vec3& base, float radius, float height, int mat, bool solid, bool coneTop = false) {
    std::vector<Vec3> pts;
    for (int i = 0; i < 8; ++i) {
        float a = static_cast<float>(i) * kPi / 4 + kPi / 8;
        pts.push_back({base.x + std::cos(a) * radius, base.y + std::sin(a) * radius, base.z});
        pts.push_back({base.x + std::cos(a) * radius, base.y + std::sin(a) * radius, base.z + height});
    }
    b.Hull(pts, mat, solid);
    if (coneTop) {
        std::vector<Vec3> cone;
        for (int i = 0; i < 8; ++i) {
            float a = static_cast<float>(i) * kPi / 4 + kPi / 8;
            cone.push_back({base.x + std::cos(a) * radius * 1.05f, base.y + std::sin(a) * radius * 1.05f, base.z + height});
        }
        cone.push_back({base.x, base.y, base.z + height + radius * 0.6f});
        b.Hull(cone, mat, solid);
    }
}

// A highway sign gantry across the corridor: two posts and a beam with a light strip underneath.
void Gantry(MapBuilder& b, float x, float y0, float y1, float zBase, float zTop, int steel, int light, int sign) {
    b.Box({x - 24, y0 - 24, zBase}, {x + 24, y0 + 24, zTop}, steel);
    b.Box({x - 24, y1 - 24, zBase}, {x + 24, y1 + 24, zTop}, steel);
    b.Box({x - 32, y0 - 24, zTop}, {x + 32, y1 + 24, zTop + 48}, steel);
    b.Box({x - 20, y0 + 40, zTop - 6}, {x + 20, y1 - 40, zTop}, light, false);
    float mid = (y0 + y1) / 2;
    b.Box({x - 6, mid - 220, zTop + 48}, {x + 6, mid + 220, zTop + 200}, sign, false);
}

Map BuildHaze() {
    Map m;
    m.id = "surf_haze";
    m.title = "HAZE";
    m.blurb = "overpass at dawn. seven ramps, banked into bends.";
    m.pal.fog = MakeRgb(176, 164, 218);
    m.pal.skyTop = MakeRgb(126, 112, 192);
    m.pal.sun = MakeRgb(255, 238, 226);
    m.pal.sunDir = Normalize(Vec3{0.8f, -0.35f, 0.32f});
    m.pal.fogStart = 250;
    m.pal.fogEnd = 6200;
    m.pal.ambient = 0.58f;
    m.airAccelerate = 150;
    m.gravity = 1000;  // surf runs a bit heavier than walking: faster down every ramp
    m.autohop = true;
    m.killZ = -5500;
    const float floorZ = -5600;  // water level; ramps and pillars stand on it

    MapBuilder b(m);
    int ramp = b.Mat({MakeRgb(196, 188, 226), MakeRgb(150, 138, 205), MatKind::Grid, 128});
    int concrete = b.Mat({MakeRgb(128, 120, 168), MakeRgb(100, 92, 140), MatKind::Concrete, 16});
    int deck = b.Mat({MakeRgb(92, 84, 132), MakeRgb(70, 62, 110), MatKind::Concrete, 12});
    int magenta = b.Mat({MakeRgb(240, 70, 190), MakeRgb(255, 200, 240), MatKind::Light, 64});
    int stripe = b.Mat({MakeRgb(120, 170, 255), MakeRgb(90, 225, 230), MatKind::Stripe, 24, true});
    int panel = b.Mat({MakeRgb(255, 250, 240), MakeRgb(255, 255, 255), MatKind::Light, 64});
    int water = b.Mat({MakeRgb(70, 60, 120), MakeRgb(110, 100, 170), MatKind::Water, 256});
    int pine = b.Mat({MakeRgb(70, 62, 112), MakeRgb(60, 52, 100), MatKind::Plain, 64});
    int trunk = b.Mat({MakeRgb(60, 52, 96), MakeRgb(60, 52, 96), MatKind::Plain, 64});
    int steel = b.Mat({MakeRgb(84, 78, 120), MakeRgb(60, 56, 96), MatKind::Plain, 64});
    int fence = b.Mat({MakeRgb(60, 54, 96), MakeRgb(60, 54, 96), MatKind::Fence, 24});
    int finish = b.Mat({MakeRgb(90, 225, 230), MakeRgb(240, 70, 190), MatKind::Stripe, 48, true});

    // Start: a deck on a concrete pier, low walls, a light panel and the first stripe.
    b.Box({-420, -260, 1900}, {200, 260, 2048}, deck);
    b.Box({-420, -260, 2048}, {-400, 260, 2112}, concrete);
    b.Box({-420, -280, 2048}, {200, -260, 2064}, concrete);
    b.Box({-420, 260, 2048}, {200, 280, 2064}, concrete);
    b.Box({-200, -60, floorZ}, {0, 60, 1900}, concrete);
    b.Box({-400, -250, 2400}, {200, 250, 2440}, steel);
    b.Box({-300, -100, 2394}, {100, 100, 2400}, panel, false);
    b.Box({-400, 250, 2400}, {200, 262, 2440}, magenta, false);
    b.Box({-400, -262, 2400}, {200, -250, 2440}, stripe, false);
    b.Zone({-400, -260, 2040}, {200, 260, 2200}, ZoneKind::Start);
    b.AddSpawn({-260, 0, 2049}, 0);

    // The line you ride, from the end of the start deck: straight down the first ramp, then arcs. Every ramp after the
    // first is a banked curve that turns toward the face you're on, so the course snakes left and right. The ridges
    // alternate sides of the line, 300 units out, and fall 0.21 units per unit of line; 150 units of air between ramps.
    struct Leg {
        float len, turn;  // length along the line, and how far its heading turns over it (radians, + is left)
    };
    const Leg legs[] = {{2850, 0}, {2700, -0.5f}, {2900, 1.0f}, {2900, -1.0f}, {2900, 1.0f}, {2800, -0.85f}, {2700, 0.35f}};
    const float hw = 480, h = 760, slope = 600.0f / 2850.0f, gap = 150, gapDrop = 250, step = 140;
    Vec3 at{250, 0, 2000};  // the line at the top of the current ramp; z is the ridge height there
    float heading = 0;
    std::vector<Vec3> line;  // the line, sampled, for placing the scenery
    int stage = 0;
    for (const Leg& leg : legs) {
        const float side = stage % 2 ? 1.0f : -1.0f;  // which side of the line the ridge is: -1 right, +1 left
        auto lineAt = [&](float s) {  // a point on this leg's line, and its heading
            float hd = heading + leg.turn * s / leg.len;
            Vec3 p = at;
            if (leg.turn == 0) {
                p.x += std::cos(heading) * s;
                p.y += std::sin(heading) * s;
            } else {
                float r = leg.len / leg.turn;
                p.x += r * (std::sin(hd) - std::sin(heading));
                p.y -= r * (std::cos(hd) - std::cos(heading));
            }
            p.z -= slope * s;
            return std::pair<Vec3, float>{p, hd};
        };
        auto ridgeAt = [&](float s) {
            auto [p, hd] = lineAt(s);
            return Vec3{p.x - std::sin(hd) * 300 * side, p.y + std::cos(hd) * 300 * side, p.z};
        };
        const int pieces = leg.turn == 0 ? 1 : static_cast<int>(std::ceil(leg.len / step));
        std::vector<Vec3> ridge;
        for (int k = 0; k <= pieces; ++k) ridge.push_back(ridgeAt(leg.len * static_cast<float>(k) / static_cast<float>(pieces)));
        b.RampPath(ridge, hw, h, ramp);
        for (size_t k = 0; k + 1 < ridge.size(); ++k) {  // a light strip along the ridge
            const Vec3 &p = ridge[k], &q = ridge[k + 1];
            Vec3 n = Normalize(Vec3{-(q.y - p.y), q.x - p.x, 0}) * 6;
            b.Hull({p - n + Vec3{0, 0, 1}, q - n + Vec3{0, 0, 1}, p + n + Vec3{0, 0, 1}, q + n + Vec3{0, 0, 1}, p + Vec3{0, 0, 7},
                    q + Vec3{0, 0, 7}},
                   stage % 2 ? magenta : finish, false);
        }
        for (float s = 300; s < leg.len - 100; s += 900) {  // concrete supports under the ridge
            Vec3 r = ridgeAt(s);
            b.Box({r.x - 48, r.y - 48, floorZ}, {r.x + 48, r.y + 48, r.z - h + 40}, concrete);
        }
        for (float s = 0; s < leg.len; s += 200) line.push_back(lineAt(s).first);
        if (stage > 0) {
            // Checkpoint: crossing the top of this ramp moves your respawn onto its face. The course only ever moves
            // toward +X, so a slab across X is crossed once.
            auto [sp, hd] = lineAt(80);
            int spawn = b.AddSpawn({sp.x, sp.y, sp.z - 300 * (h / hw) + 90}, hd / kDeg);
            b.Zone({at.x - 120, at.y - 3000, at.z - 2500}, {at.x + 40, at.y + 3000, at.z + 3000}, ZoneKind::Checkpoint, spawn);
        }
        // Off the low end: the gap, with a sign gantry over it, then the next ramp.
        auto [end, endHeading] = lineAt(leg.len);
        heading = endHeading;
        Vec3 mid = end + Vec3{std::cos(heading), std::sin(heading), 0} * (gap / 2);
        if (stage + 1 < static_cast<int>(std::size(legs))) {
            Gantry(b, mid.x, mid.y - 1000, mid.y + 1000, floorZ, end.z + 450, steel, panel, stage % 2 ? magenta : stripe);
        }
        at = end + Vec3{std::cos(heading), std::sin(heading), 0} * gap;
        at.z = end.z - gapDrop;
        ++stage;
    }

    // End: a wide landing deck, fenced, with a glowing finish pad, 800 under the last ridge.
    const float endTop = at.z + gapDrop - 800, x0 = at.x, y0 = at.y;
    b.Box({x0, y0 - 900, endTop - 180}, {x0 + 1800, y0 + 900, endTop}, deck);
    b.Box({x0, y0 - 900, floorZ}, {x0 + 1800, y0 - 860, endTop - 180}, concrete);
    b.Box({x0, y0 + 860, floorZ}, {x0 + 1800, y0 + 900, endTop - 180}, concrete);
    b.Box({x0 + 600, y0 - 300, endTop - 1}, {x0 + 1400, y0 + 300, endTop + 1}, finish, false);
    b.Box({x0 + 1800, y0 - 900, endTop}, {x0 + 1820, y0 + 900, endTop + 140}, fence, false);
    b.Box({x0, y0 - 920, endTop}, {x0 + 1800, y0 - 900, endTop + 140}, fence, false);
    b.Box({x0, y0 + 900, endTop}, {x0 + 1800, y0 + 920, endTop + 140}, fence, false);
    Column(b, {x0 + 1600, y0 + 600, endTop}, 60, 500, steel, true);
    b.Box({x0 + 1560, y0 + 540, endTop + 500}, {x0 + 1640, y0 + 660, endTop + 520}, panel, false);
    b.Zone({x0, y0 - 900, endTop - 10}, {x0 + 1800, y0 + 900, endTop + 220}, ZoneKind::End);

    // Water far below, and pines and towers in the fog either side of the line.
    b.Box({-6000, -12000, floorZ - 40}, {x0 + 9000, 12000, floorZ}, water, false);
    auto lineY = [&](float x) {
        for (size_t k = 1; k < line.size(); ++k) {
            if (line[k].x >= x) return line[k - 1].y + (line[k].y - line[k - 1].y) * Clamp((x - line[k - 1].x) / std::max(1.0f, line[k].x - line[k - 1].x), 0.0f, 1.0f);
        }
        return line.empty() ? 0.0f : line.back().y;
    };
    for (int i = 0; -800.0f + static_cast<float>(i) * 620.0f < x0 + 2500; ++i) {
        float x = -800.0f + static_cast<float>(i) * 620.0f;
        float sd = (i % 2) ? 1.0f : -1.0f;
        float y = lineY(x) + sd * (1900.0f + static_cast<float>(Hash(i, 3) % 1400));
        float hgt = 2400.0f + static_cast<float>(Hash(i, 7) % 1100);
        Pine(b, {x, y, floorZ}, hgt + 900, 300 + static_cast<float>(Hash(i, 9) % 180), pine, trunk);
    }
    Column(b, {7000, lineY(7000) - 3400, floorZ}, 420, 6200, steel, false, true);
    Column(b, {12500, lineY(12500) + 3600, floorZ}, 360, 5600, steel, false, true);
    Column(b, {18000, lineY(18000) - 3800, floorZ}, 400, 5000, steel, false, true);

    m.attractCenter = {1600, -200, 1500};
    m.attractRadius = 1100;
    return m;
}

}  // namespace

// The overpass in black and white: every colour pushed to grey and a white sky. The renderer finishes the job
// (pal.mono); only what's in your hand keeps its colour. The only map: the colour ones were cut on 2026-12-21.
Map BuildMono() {
    Map m = BuildHaze();
    // The id names the save files. It changed with the layout (seven banked ramps, 2026-12-21), so times and ghosts
    // from the old four-ramp course don't carry over.
    m.id = "surf_mono2";
    m.title = "MONO";
    m.blurb = "seven ramps, banked into bends. black and white.";
    m.pal.mono = true;
    m.pal.fog = MakeRgb(236, 236, 236);
    m.pal.skyTop = MakeRgb(252, 252, 252);
    m.pal.sun = MakeRgb(255, 255, 255);
    m.pal.ambient = 0.5f;
    m.pal.fogStart = 300;
    m.pal.fogEnd = 6800;
    // Spread the greys: light surfaces go near white, dark ones near black, so it reads like ink on paper.
    auto ink = [](Rgb c) {
        float g = static_cast<float>(Luma(c)) / 255.0f;
        g = g > 0.62f ? 0.9f + (g - 0.62f) * 0.25f : (g > 0.45f ? 0.5f : 0.12f + g * 0.4f);
        int v = static_cast<int>(Clamp(g, 0.0f, 1.0f) * 255.0f);
        return MakeRgb(v, v, v);
    };
    for (Material& mat : m.mats) {
        mat.color = ink(mat.color);
        mat.accent = mat.kind == MatKind::Grid ? MakeRgb(36, 36, 36) : ink(mat.accent);
    }
    return m;
}

const std::vector<Map>& Maps() {
    static const std::vector<Map> maps = {BuildMono()};
    return maps;
}

}  // namespace surf
