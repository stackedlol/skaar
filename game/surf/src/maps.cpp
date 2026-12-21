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

// A wall of round arches along p0 -> p1: piers from zFloor up, a half-round arch in each bay, and a top edge that
// runs from zTop0 to zTop1 (so it can sit under a sloped ramp). Each arch is built from K convex slices.
void Arcade(MapBuilder& b, const Vec3& p0, const Vec3& p1, float zFloor, float zTop0, float zTop1, float bay, float pier,
            float thick, float crown, int mat, bool solid = false) {
    Vec3 d = p1 - p0;
    d.z = 0;
    const float len = Length(d);
    d = d * (1.0f / len);
    const Vec3 side{-d.y * thick * 0.5f, d.x * thick * 0.5f, 0};
    const int bays = std::max(1, static_cast<int>(std::lround(len / bay)));
    const float bw = len / static_cast<float>(bays);
    const float r = (bw - pier) * 0.5f;
    auto top = [&](float a) { return zTop0 + (zTop1 - zTop0) * a / len; };
    auto at = [&](float a, float z, float s) { return Vec3{p0.x + d.x * a + side.x * s, p0.y + d.y * a + side.y * s, z}; };
    // A slice of wall between two positions along the line: bottom from zb0 to zb1, top from zt0 to zt1.
    auto slice = [&](float a0, float a1, float zb0, float zb1, float zt0, float zt1) {
        b.Hull({at(a0, zb0, -1), at(a0, zb0, 1), at(a1, zb1, -1), at(a1, zb1, 1), at(a0, zt0, -1), at(a0, zt0, 1),
                at(a1, zt1, -1), at(a1, zt1, 1)},
               mat, solid);
    };
    for (int i = 0; i <= bays; ++i) {
        float a0 = std::max(0.0f, static_cast<float>(i) * bw - pier * 0.5f);
        float a1 = std::min(len, static_cast<float>(i) * bw + pier * 0.5f);
        slice(a0, a1, zFloor, zFloor, top(a0), top(a1));
    }
    const int K = 5;
    for (int i = 0; i < bays; ++i) {
        float c = static_cast<float>(i) * bw + bw * 0.5f;
        float zc = std::min(top(c - r), top(c + r)) - crown - r;
        for (int k = 0; k < K; ++k) {
            float t0 = kPi * (1.0f - static_cast<float>(k) / K), t1 = kPi * (1.0f - static_cast<float>(k + 1) / K);
            float a0 = c + r * std::cos(t0), a1 = c + r * std::cos(t1);
            slice(a0, a1, zc + r * std::sin(t0), zc + r * std::sin(t1), top(a0), top(a1));
        }
    }
}

// A bare concrete frame building: columns, floor slabs, a few walled bays. Decoration.
void Frame(MapBuilder& b, const Vec3& base, float w, float dep, int floors, float floorH, int mat, int wall, uint32_t seed) {
    const float colR = 22;
    const int nx = std::max(2, static_cast<int>(w / 260)), ny = std::max(2, static_cast<int>(dep / 260));
    const float topZ = base.z + floorH * static_cast<float>(floors);
    for (int i = 0; i <= nx; ++i) {
        for (int j = 0; j <= ny; ++j) {
            if (i != 0 && i != nx && j != 0 && j != ny) continue;
            float x = base.x - w / 2 + w * static_cast<float>(i) / static_cast<float>(nx);
            float y = base.y - dep / 2 + dep * static_cast<float>(j) / static_cast<float>(ny);
            b.Box({x - colR, y - colR, base.z}, {x + colR, y + colR, topZ}, mat, false);
        }
    }
    for (int f = 1; f <= floors; ++f) {
        float z = base.z + floorH * static_cast<float>(f);
        b.Box({base.x - w / 2 - 20, base.y - dep / 2 - 20, z - 26}, {base.x + w / 2 + 20, base.y + dep / 2 + 20, z}, mat, false);
        uint32_t h = Hash(static_cast<int>(seed), f, 17);
        if (h % 3 == 0) {  // a walled-in bay on this floor
            float x0 = base.x - w / 2 + w * static_cast<float>(h % 4) / 4.0f;
            b.Box({x0, base.y - dep / 2 - 6, z - floorH + 30}, {x0 + w / 4, base.y - dep / 2 + 6, z - 26}, wall, false);
        }
    }
}

// A cypress: a tall narrow spindle.
void Cypress(MapBuilder& b, const Vec3& base, float height, float radius, int leaves) {
    std::vector<Vec3> pts;
    for (int i = 0; i < 6; ++i) {
        float a = static_cast<float>(i) * kPi / 3;
        pts.push_back({base.x + std::cos(a) * radius, base.y + std::sin(a) * radius, base.z + height * 0.35f});
        pts.push_back({base.x + std::cos(a) * radius * 0.45f, base.y + std::sin(a) * radius * 0.45f, base.z + height * 0.06f});
    }
    pts.push_back({base.x, base.y, base.z + height});
    b.Hull(pts, leaves, false);
}

Map BuildHaze() {
    Map m;
    m.id = "surf_haze";
    m.title = "HAZE";
    m.blurb = "overpass at dawn. four ramps, long and wide. learn to stick.";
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
    m.killZ = -2800;
    const float floorZ = -2900;  // water level; ramps and pillars stand on it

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

    // The ramps, alternating sides, each ridge falling ~600 units.
    struct R { float x0, x1, y, z0, z1; };
    const R ramps[] = {
        {250, 3100, -300, 2000, 1400},
        {3250, 5950, 300, 1150, 550},
        {6100, 8800, -300, 300, -300},
        {8950, 11550, 300, -550, -1150},
    };
    const float hw = 480, h = 760;
    int stage = 0;
    for (const R& r : ramps) {
        b.Ramp({r.x0, r.y, r.z0}, {r.x1, r.y, r.z1}, hw, h, ramp);
        // Concrete supports under the ridge.
        for (float x = r.x0 + 300; x < r.x1 - 100; x += 900) {
            float t = (x - r.x0) / (r.x1 - r.x0);
            float top = r.z0 + (r.z1 - r.z0) * t - h + 40;
            b.Box({x - 48, r.y - 48, floorZ}, {x + 48, r.y + 48, top}, concrete);
        }
        // Light strip along the ridge.
        b.Hull({{r.x0, r.y - 6, r.z0 + 1}, {r.x1, r.y - 6, r.z1 + 1}, {r.x0, r.y + 6, r.z0 + 1},
                {r.x1, r.y + 6, r.z1 + 1}, {r.x0, r.y, r.z0 + 7}, {r.x1, r.y, r.z1 + 7}},
               stage % 2 ? magenta : finish, false);
        if (stage > 0) {
            // Checkpoint: crossing the start of this ramp moves your respawn here.
            float side = r.y > 0 ? 1.0f : -1.0f;
            int sp = b.AddSpawn({r.x0 + 80, r.y - side * 300, r.z0 - 300 * (h / hw) + 90}, 0);
            b.Zone({r.x0 - 120, -3000, -2000}, {r.x0 + 40, 3000, 5000}, ZoneKind::Checkpoint, sp);
        }
        ++stage;
    }

    // Gantries over the flight line between ramps.
    Gantry(b, 3175, -1000, 1000, floorZ, 1850, steel, panel, stripe);
    Gantry(b, 6025, -1000, 1000, floorZ, 950, steel, panel, magenta);
    Gantry(b, 8875, -1000, 1000, floorZ, 100, steel, panel, stripe);

    // End: a wide landing deck, fenced, with a glowing finish pad.
    const float endTop = -1950;
    b.Box({11700, -900, endTop - 180}, {13500, 900, endTop}, deck);
    b.Box({11700, -900, floorZ}, {13500, -860, endTop - 180}, concrete);
    b.Box({11700, 860, floorZ}, {13500, 900, endTop - 180}, concrete);
    b.Box({12300, -300, endTop - 1}, {13100, 300, endTop + 1}, finish, false);
    b.Box({13500, -900, endTop}, {13520, 900, endTop + 140}, fence, false);
    b.Box({11700, -920, endTop}, {13500, -900, endTop + 140}, fence, false);
    b.Box({11700, 900, endTop}, {13500, 920, endTop + 140}, fence, false);
    Column(b, {13300, 600, endTop}, 60, 500, steel, true);
    b.Box({13260, 540, endTop + 500}, {13340, 660, endTop + 520}, panel, false);
    b.Zone({11700, -900, endTop - 10}, {13500, 900, endTop + 220}, ZoneKind::End);

    // Water far below, and silhouettes in the fog.
    b.Box({-6000, -9000, floorZ - 40}, {22000, 9000, floorZ}, water, false);
    for (int i = 0; i < 26; ++i) {
        float x = -800.0f + static_cast<float>(i) * 620.0f;
        float side = (i % 2) ? 1.0f : -1.0f;
        float y = side * (1900.0f + static_cast<float>(Hash(i, 3) % 1400));
        float hgt = 900.0f + static_cast<float>(Hash(i, 7) % 900);
        Pine(b, {x, y, floorZ}, hgt + 900, 260 + static_cast<float>(Hash(i, 9) % 140), pine, trunk);
    }
    Column(b, {7000, -3400, floorZ}, 420, 3500, steel, false, true);
    Column(b, {11500, 3600, floorZ}, 360, 3000, steel, false, true);

    m.attractCenter = {1600, -200, 1500};
    m.attractRadius = 1100;
    return m;
}

Map BuildLot() {
    Map m;
    m.id = "bhop_lot";
    m.title = "LOT";
    m.blurb = "parking deck pillars at night. hold jump, strafe, never touch the ground.";
    m.pal.fog = MakeRgb(64, 118, 124);
    m.pal.skyTop = MakeRgb(18, 40, 58);
    m.pal.sun = MakeRgb(255, 196, 120);
    m.pal.sunDir = Normalize(Vec3{-0.6f, 0.5f, 0.18f});
    m.pal.fogStart = 150;
    m.pal.fogEnd = 3800;
    m.pal.ambient = 0.5f;
    m.airAccelerate = 150;
    m.autohop = true;
    m.killZ = -220;

    MapBuilder b(m);
    int block = b.Mat({MakeRgb(150, 160, 156), MakeRgb(118, 128, 124), MatKind::Concrete, 10});
    int pad = b.Mat({MakeRgb(132, 142, 140), MakeRgb(232, 200, 90), MatKind::Stripe, 64});
    int pillar = b.Mat({MakeRgb(80, 104, 108), MakeRgb(70, 92, 96), MatKind::Concrete, 18});
    int lamp = b.Mat({MakeRgb(255, 204, 130), MakeRgb(255, 240, 200), MatKind::Light, 64});
    int steel = b.Mat({MakeRgb(44, 66, 74), MakeRgb(44, 66, 74), MatKind::Plain, 64});
    int fence = b.Mat({MakeRgb(30, 52, 60), MakeRgb(30, 52, 60), MatKind::Fence, 20});
    int floorMat = b.Mat({MakeRgb(40, 70, 76), MakeRgb(56, 92, 98), MatKind::Grid, 256});
    int car = b.Mat({MakeRgb(120, 60, 70), MakeRgb(90, 40, 50), MatKind::Plain, 64});
    int car2 = b.Mat({MakeRgb(70, 90, 130), MakeRgb(50, 64, 100), MatKind::Plain, 64});
    int neon = b.Mat({MakeRgb(255, 90, 120), MakeRgb(255, 200, 210), MatKind::Light, 64});
    int teal = b.Mat({MakeRgb(90, 240, 220), MakeRgb(200, 255, 250), MatKind::Light, 64});

    auto Pillar = [&](float x, float y, float hx, float hy, float top, int topMat) {
        b.Box({x - hx, y - hy, top - 24}, {x + hx, y + hy, top}, topMat);
        b.Box({x - hx + 16, y - hy + 16, -900}, {x + hx - 16, y + hy - 16, top - 24}, pillar);
    };

    // Start pad.
    Pillar(0, 0, 200, 200, 0, pad);
    b.Zone({-200, -200, -10}, {200, 200, 120}, ZoneKind::Start);
    b.AddSpawn({-120, 0, 1}, 0);
    m.route.push_back({{0, 0, 0}, {200, 200, 0}});

    // Four sprints of six blocks, each ending on a big pad (checkpoints, then the finish). In a sprint
    // each block sits one hop further than the last, at the speed a steady strafer has by then:
    // 290 ups off the pad, plus 30..45 ups a hop (more per sprint). A hop lasts 0.755 s on the level,
    // longer after a drop. Blocks are 60% of the hop long, so landing early or late by ~100 ups is fine.
    auto HopTime = [](float drop) { return (301.99f + std::sqrt(301.99f * 301.99f + 1600.0f * drop)) / 800.0f; };
    float x = 0, y = 0, z = 0;
    float edge = 200;  // far edge of the pad we start each sprint from
    int lane = 0;
    for (int sprint = 0; sprint < 4; ++sprint) {
        float gain = 30.0f + 5.0f * static_cast<float>(sprint);
        float takeoff = edge - 40;  // where the run-up hop leaves the pad
        float px = takeoff, py = y, pz = z;
        for (int j = 0; j <= 6; ++j) {
            bool padStop = j == 6;
            float drop = 0;
            if (!padStop && ((sprint == 1 && j == 3) || (sprint == 2 && (j == 2 || j == 4)) || (sprint == 3 && j == 1))) drop = 48;
            float v = 290.0f + gain * static_cast<float>(j);
            float hop = v * HopTime(drop);
            float ny = padStop ? 0.0f : std::sin(static_cast<float>(lane++) * 0.7f) * 150.0f;
            float dy = ny - py;
            float dx = std::sqrt(std::max(hop * hop - dy * dy, hop * hop * 0.5f));
            float nz = pz - drop;
            if (padStop) {
                // Land 140 units into a 400 pad (the finish pad is 520).
                float hx = sprint == 3 ? 260.0f : 200.0f;
                float cx = px + dx - 140 + hx;
                Pillar(cx, 0, hx, hx, nz, pad);
                m.route.push_back({{cx, 0, nz}, {hx, hx, 0}});
                if (sprint < 3) {
                    int sp = b.AddSpawn({cx - hx + 60, 0, nz + 1}, 0);
                    b.Zone({cx - hx, -hx, nz - 10}, {cx + hx, hx, nz + 120}, ZoneKind::Checkpoint, sp);
                    // A lamp post on each checkpoint pad.
                    b.Box({cx + 120, 120, nz}, {cx + 140, 140, nz + 300}, steel);
                    b.Box({cx + 60, 110, nz + 300}, {cx + 150, 150, nz + 316}, steel);
                    b.Box({cx + 64, 114, nz + 294}, {cx + 120, 146, nz + 300}, lamp, false);
                } else {
                    b.Zone({cx - hx, -hx, nz - 10}, {cx + hx, hx, nz + 160}, ZoneKind::End);
                }
                x = cx + hx;
                y = 0;
                z = nz;
                edge = x;
                break;
            }
            float hx = Clamp(hop * 0.3f, 60.0f, 220.0f);
            float cx = px + dx;
            Pillar(cx, ny, hx, 110, nz, block);
            m.route.push_back({{cx, ny, nz}, {hx, 110, 0}});
            px = cx;
            py = ny;
            pz = nz;
        }
    }
    x -= 260;  // centre of the finish pad
    b.Box({x + 240, -240, z}, {x + 260, 240, z + 200}, neon, false);
    float endX = x;

    // The parking level below: floor, columns, parked cars, fences on the sides.
    b.Box({-2000, -3000, -940}, {endX + 3000, 3000, -900}, floorMat, false);
    for (float cx = -1000; cx < endX + 2000; cx += 900) {
        for (float cy : {-1400.0f, 1400.0f}) {
            b.Box({cx - 40, cy - 40, -900}, {cx + 40, cy + 40, 300}, pillar, false);
            b.Box({cx - 30, cy - 4, 200}, {cx + 30, cy + 4, 230}, (static_cast<int>(cx) / 900) % 2 ? neon : teal, false);
        }
        uint32_t hsh = Hash(static_cast<int>(cx), 5);
        if (hsh % 3 != 0) {
            float cy = (hsh % 2 ? 1.0f : -1.0f) * (600.0f + static_cast<float>(hsh % 500));
            int cm = (hsh % 5) < 3 ? car : car2;
            b.Box({cx - 100, cy - 45, -900}, {cx + 100, cy + 45, -860}, cm, false);
            b.Hull({{cx - 60, cy - 40, -860}, {cx + 50, cy - 40, -860}, {cx - 60, cy + 40, -860}, {cx + 50, cy + 40, -860},
                    {cx - 35, cy - 36, -830}, {cx + 25, cy - 36, -830}, {cx - 35, cy + 36, -830}, {cx + 25, cy + 36, -830}},
                   cm, false);
        }
    }
    b.Box({-1000, -1800, -900}, {endX + 1500, -1780, -500}, fence, false);
    b.Box({-1000, 1780, -900}, {endX + 1500, 1800, -500}, fence, false);

    m.attractCenter = {900, 0, 120};
    m.attractRadius = 700;
    return m;
}

Map BuildSodium() {
    Map m;
    m.id = "surf_sodium";
    m.title = "SODIUM";
    m.blurb = "a substation in orange fog. tighter ramps, a fence to slip past.";
    m.pal.fog = MakeRgb(214, 138, 82);
    m.pal.skyTop = MakeRgb(120, 62, 54);
    m.pal.sun = MakeRgb(255, 226, 170);
    m.pal.sunDir = Normalize(Vec3{0.3f, 0.8f, 0.25f});
    m.pal.fogStart = 200;
    m.pal.fogEnd = 5200;
    m.pal.ambient = 0.55f;
    m.airAccelerate = 150;
    m.gravity = 1000;  // surf runs a bit heavier than walking: faster down every ramp
    m.autohop = true;
    m.killZ = -3300;
    const float floorZ = -3400;

    MapBuilder b(m);
    int ramp = b.Mat({MakeRgb(222, 170, 130), MakeRgb(176, 116, 80), MatKind::Grid, 96});
    int concrete = b.Mat({MakeRgb(150, 96, 70), MakeRgb(120, 76, 56), MatKind::Concrete, 14});
    int deck = b.Mat({MakeRgb(110, 70, 56), MakeRgb(90, 56, 46), MatKind::Concrete, 12});
    int steel = b.Mat({MakeRgb(90, 56, 52), MakeRgb(70, 44, 40), MatKind::Plain, 64});
    int fence = b.Mat({MakeRgb(64, 38, 36), MakeRgb(64, 38, 36), MatKind::Fence, 22});
    int sodium = b.Mat({MakeRgb(255, 190, 90), MakeRgb(255, 240, 200), MatKind::Light, 64});
    int warn = b.Mat({MakeRgb(240, 200, 60), MakeRgb(40, 30, 30), MatKind::Stripe, 40});
    int ground = b.Mat({MakeRgb(96, 58, 46), MakeRgb(120, 76, 60), MatKind::Grid, 384});
    int tank = b.Mat({MakeRgb(170, 120, 96), MakeRgb(120, 80, 60), MatKind::Plain, 64});

    b.Box({-420, -240, 1700}, {180, 240, 1800}, deck);
    b.Box({-420, -240, 1800}, {-400, 240, 1880}, concrete);
    b.Box({-300, -40, floorZ}, {-100, 40, 1700}, concrete);
    b.Box({-380, -220, 2100}, {160, 220, 2130}, steel);
    b.Box({-300, -60, 2094}, {80, 60, 2100}, sodium, false);
    b.Zone({-400, -240, 1790}, {180, 240, 1960}, ZoneKind::Start);
    b.AddSpawn({-260, 0, 1801}, 0);

    struct R { float x0, x1, y, z0, z1; };
    const R ramps[] = {
        {230, 2500, -300, 1750, 1250},
        {2650, 4920, 300, 1000, 500},
        {5070, 7340, -300, 250, -250},
        {7490, 9760, 300, -500, -1000},
        {9910, 12180, -300, -1250, -1750},
    };
    const float hw = 440, h = 726;
    int stage = 0;
    for (const R& r : ramps) {
        b.Ramp({r.x0, r.y, r.z0}, {r.x1, r.y, r.z1}, hw, h, ramp);
        for (float x = r.x0 + 300; x < r.x1 - 100; x += 800) {
            float t = (x - r.x0) / (r.x1 - r.x0);
            float top = r.z0 + (r.z1 - r.z0) * t - h + 30;
            b.Box({x - 40, r.y - 40, floorZ}, {x + 40, r.y + 40, top}, concrete);
        }
        b.Hull({{r.x0, r.y - 5, r.z0 + 1}, {r.x1, r.y - 5, r.z1 + 1}, {r.x0, r.y + 5, r.z0 + 1},
                {r.x1, r.y + 5, r.z1 + 1}, {r.x0, r.y, r.z0 + 6}, {r.x1, r.y, r.z1 + 6}},
               warn, false);
        if (stage > 0) {
            float side = r.y > 0 ? 1.0f : -1.0f;
            int sp = b.AddSpawn({r.x0 + 80, r.y - side * 300, r.z0 - 300 * (h / hw) + 90}, 0);
            b.Zone({r.x0 - 120, -3000, -2000}, {r.x0 + 40, 3000, 5000}, ZoneKind::Checkpoint, sp);
        }
        ++stage;
    }
    // The fence: a solid chain-link wall across the gap after ramp 3. Slip through the opening.
    const float gy = 280, gz0 = -1300, gz1 = -420;
    b.Box({7407, -1200, floorZ}, {7423, -gy, 600}, fence);
    b.Box({7407, gy, floorZ}, {7423, 1200, 600}, fence);
    b.Box({7407, -gy, gz1}, {7423, gy, 600}, fence);
    b.Box({7407, -gy, floorZ}, {7423, gy, gz0}, fence);
    b.Box({7397, -1200, 600}, {7433, 1200, 630}, steel);
    b.Box({7397, -gy - 10, gz1}, {7433, gy + 10, gz1 + 20}, warn);
    b.Box({7397, -gy - 10, gz0 - 20}, {7433, gy + 10, gz0}, warn);

    const float endTop = -2500;
    b.Box({12330, -800, endTop - 160}, {13930, 800, endTop}, deck);
    b.Box({12830, -260, endTop - 1}, {13430, 260, endTop + 1}, sodium, false);
    b.Zone({12330, -800, endTop - 10}, {13930, 800, endTop + 200}, ZoneKind::End);
    for (int i = 0; i < 4; ++i) {
        float x = 12430.0f + 450.0f * static_cast<float>(i);
        b.Box({x - 10, 760, endTop}, {x + 10, 780, endTop + 440}, steel);
        b.Box({x - 50, 700, endTop + 440}, {x + 10, 780, endTop + 450}, steel);
        b.Box({x - 46, 704, endTop + 434}, {x + 6, 776, endTop + 440}, sodium, false);
    }

    // Substation yard below: ground, transformer tanks, fences, towers in the fog.
    b.Box({-6000, -9000, floorZ - 40}, {22000, 9000, floorZ}, ground, false);
    for (int i = 0; i < 16; ++i) {
        float x = 400.0f + static_cast<float>(i) * 900.0f;
        float y = (i % 2 ? 1.0f : -1.0f) * (1600.0f + static_cast<float>(Hash(i, 2) % 900));
        b.Box({x - 160, y - 120, (floorZ)}, {x + 160, y + 120, (floorZ + 300)}, tank, false);
        b.Box({x - 120, y - 80, (floorZ + 300)}, {x + 120, y + 80, (floorZ + 350)}, steel, false);
        Column(b, {x - 80, y, (floorZ + 350)}, 18, 220, steel, false);
        Column(b, {x + 80, y, (floorZ + 350)}, 18, 220, steel, false);
        b.Box({x - 300, y - 300, (floorZ)}, {x + 300, y - 290, (floorZ + 250)}, fence, false);
    }
    for (int i = 0; i < 6; ++i) {
        float x = 1000.0f + static_cast<float>(i) * 2600.0f;
        float y = (i % 2 ? 1.0f : -1.0f) * 3400.0f;
        b.Hull({{x - 300, y - 300, (floorZ)}, {x + 300, y - 300, (floorZ)}, {x - 300, y + 300, (floorZ)}, {x + 300, y + 300, (floorZ)},
                {x - 40, y - 40, 2200}, {x + 40, y - 40, 2200}, {x - 40, y + 40, 2200}, {x + 40, y + 40, 2200}},
               steel, false);
        b.Box({x - 500, y - 12, 1900}, {x + 500, y + 12, 1930}, steel, false);
        b.Box({x - 380, y - 12, 1300}, {x + 380, y + 12, 1330}, steel, false);
    }
    m.attractCenter = {1400, -150, 1300};
    m.attractRadius = 1000;
    return m;
}

Map BuildLoggia() {
    Map m;
    m.id = "surf_loggia";
    m.title = "LOGGIA";
    m.blurb = "noon haze, white arches. tiled ramps on viaducts. don't look down.";
    m.pal.fog = MakeRgb(240, 239, 234);
    m.pal.skyTop = MakeRgb(250, 250, 248);
    m.pal.sun = MakeRgb(255, 252, 244);
    m.pal.sunDir = Normalize(Vec3{0.35f, 0.5f, 0.8f});
    m.pal.fogStart = 120;
    m.pal.fogEnd = 5400;
    m.pal.ambient = 0.7f;
    m.airAccelerate = 150;
    m.gravity = 1000;  // surf runs a bit heavier than walking: faster down every ramp
    m.autohop = true;
    m.killZ = -2800;
    const float floorZ = -2900;

    MapBuilder b(m);
    int tile = b.Mat({MakeRgb(206, 186, 150), MakeRgb(156, 138, 110), MatKind::Tile, 32});
    int plaza = b.Mat({MakeRgb(214, 196, 162), MakeRgb(160, 142, 114), MatKind::Tile, 48});
    int marble = b.Mat({MakeRgb(240, 238, 232), MakeRgb(214, 210, 202), MatKind::Concrete, 20});
    int concrete = b.Mat({MakeRgb(214, 212, 206), MakeRgb(190, 188, 182), MatKind::Concrete, 16});
    int wall = b.Mat({MakeRgb(226, 224, 218), MakeRgb(200, 198, 192), MatKind::Plain, 64});
    int cypress = b.Mat({MakeRgb(104, 120, 104), MakeRgb(90, 104, 90), MatKind::Plain, 64});
    int coral = b.Mat({MakeRgb(236, 120, 104), MakeRgb(255, 190, 170), MatKind::Light, 64});
    int finish = b.Mat({MakeRgb(236, 120, 104), MakeRgb(255, 236, 220), MatKind::Stripe, 48, true});
    int ground = b.Mat({MakeRgb(222, 214, 196), MakeRgb(200, 192, 176), MatKind::Concrete, 300});

    // Start: a tiled terrace on a pier, a balustrade behind, a loggia of arches above it, cypresses in the corners.
    b.Box({-420, -260, 1900}, {200, 260, 2048}, plaza);
    b.Box({-420, -260, 2048}, {-400, 260, 2112}, marble);
    b.Box({-420, -280, 2048}, {200, -260, 2064}, marble);
    b.Box({-420, 260, 2048}, {200, 280, 2064}, marble);
    b.Box({-200, -60, floorZ}, {0, 60, 1900}, concrete);
    Arcade(b, {-430, -300, 0}, {-430, 300, 0}, 2112, 2560, 2560, 150, 36, 40, 40, marble);
    b.Box({-460, -320, 2560}, {-400, 320, 2600}, marble, false);
    Cypress(b, {-370, -230, 2064}, 520, 46, cypress);
    Cypress(b, {-370, 230, 2064}, 470, 42, cypress);
    b.Zone({-400, -260, 2040}, {200, 260, 2200}, ZoneKind::Start);
    b.AddSpawn({-260, 0, 2049}, 0);

    // Four tiled ramps, alternating sides, each on two arcades that run down into the haze like an aqueduct.
    struct R { float x0, x1, y, z0, z1; };
    const R ramps[] = {
        {250, 2750, -300, 2000, 1440},
        {2900, 5400, 300, 1190, 630},
        {5550, 8050, -300, 380, -180},
        {8200, 10700, 300, -430, -990},
    };
    const float hw = 460, h = 740;
    int stage = 0;
    for (const R& r : ramps) {
        b.Ramp({r.x0, r.y, r.z0}, {r.x1, r.y, r.z1}, hw, h, tile);
        for (float s : {-1.0f, 1.0f}) {
            float y = r.y + s * (hw - 40);
            Arcade(b, {r.x0 + 20, y, 0}, {r.x1 - 20, y, 0}, floorZ, r.z0 - h - 2, r.z1 - h - 2, 420, 90, 60, 70, marble);
        }
        // A coral line along the ridge.
        b.Hull({{r.x0, r.y - 5, r.z0 + 1}, {r.x1, r.y - 5, r.z1 + 1}, {r.x0, r.y + 5, r.z0 + 1},
                {r.x1, r.y + 5, r.z1 + 1}, {r.x0, r.y, r.z0 + 6}, {r.x1, r.y, r.z1 + 6}},
               coral, false);
        if (stage > 0) {
            float side = r.y > 0 ? 1.0f : -1.0f;
            int sp = b.AddSpawn({r.x0 + 80, r.y - side * 300, r.z0 - 300 * (h / hw) + 90}, 0);
            b.Zone({r.x0 - 120, -3000, -2000}, {r.x0 + 40, 3000, 5000}, ZoneKind::Checkpoint, sp);
        }
        ++stage;
    }

    // End: a wide tiled terrace with arcades on three sides and a coral finish line.
    const float endTop = -1790;
    b.Box({10850, -900, endTop - 180}, {12650, 900, endTop}, plaza);
    b.Box({10850, -900, floorZ}, {12650, -860, endTop - 180}, concrete);
    b.Box({10850, 860, floorZ}, {12650, 900, endTop - 180}, concrete);
    b.Box({11400, -300, endTop - 1}, {12200, 300, endTop + 1}, finish, false);
    b.Box({10850, -920, endTop}, {12650, -900, endTop + 90}, marble);
    b.Box({10850, 900, endTop}, {12650, 920, endTop + 90}, marble);
    b.Box({12650, -920, endTop}, {12670, 920, endTop + 90}, marble);
    Arcade(b, {11300, -930, 0}, {12650, -930, 0}, endTop + 90, endTop + 560, endTop + 560, 270, 50, 40, 50, marble);
    Arcade(b, {11300, 930, 0}, {12650, 930, 0}, endTop + 90, endTop + 560, endTop + 560, 270, 50, 40, 50, marble);
    Arcade(b, {12680, -930, 0}, {12680, 930, 0}, endTop + 90, endTop + 560, endTop + 560, 270, 50, 40, 50, marble);
    Cypress(b, {12560, -810, endTop}, 640, 54, cypress);
    Cypress(b, {12560, 810, endTop}, 600, 50, cypress);
    b.Zone({10850, -900, endTop - 10}, {12650, 900, endTop + 220}, ZoneKind::End);

    // Pale ground far below; concrete frames and cypresses standing in the haze.
    b.Box({-6000, -9000, floorZ - 40}, {22000, 9000, floorZ}, ground, false);
    const Vec3 frames[] = {{1200, -2600, floorZ}, {3600, 2900, floorZ}, {6400, -3100, floorZ},
                           {8800, 2700, floorZ},  {11800, -2900, floorZ}, {-1200, 2600, floorZ}};
    for (int i = 0; i < 6; ++i) {
        Frame(b, frames[i], 700 + static_cast<float>(Hash(i, 2) % 400), 500 + static_cast<float>(Hash(i, 4) % 300),
              9 + static_cast<int>(Hash(i, 6) % 6), 380, concrete, wall, static_cast<uint32_t>(i));
    }
    for (int i = 0; i < 18; ++i) {
        float x = -600.0f + static_cast<float>(i) * 760.0f;
        float y = ((i % 2) ? 1.0f : -1.0f) * (1700.0f + static_cast<float>(Hash(i, 13) % 900));
        Cypress(b, {x, y, floorZ}, 1600 + static_cast<float>(Hash(i, 15) % 900), 150, cypress);
    }

    m.attractCenter = {1500, -200, 1500};
    m.attractRadius = 1000;
    return m;
}

}  // namespace

// HAZE in black and white: the same overpass, every colour pushed to grey and a white sky. The renderer finishes the
// job (pal.mono); only what's in your hand keeps its colour.
Map BuildMono() {
    Map m = BuildHaze();
    m.id = "surf_mono";
    m.title = "MONO";
    m.blurb = "haze, black and white.";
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
    static const std::vector<Map> maps = {BuildHaze(), BuildLot(), BuildSodium(), BuildLoggia(), BuildMono()};
    return maps;
}

}  // namespace surf
