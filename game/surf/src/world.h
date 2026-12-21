// This file is part of Skaar. GPLv2 or later.
// SURF world: convex brushes, a swept-box trace, trigger zones and the map palette.
#pragma once

#include <string>
#include <vector>

#include "vec.h"

namespace surf {

struct Plane {
    Vec3 n;     // outward normal
    float d = 0;  // dot(n, p) == d on the plane; inside is dot(n, p) < d
};

// How a face is drawn.
enum class MatKind : uint8_t {
    Plain,     // flat color
    Grid,      // surf dev grid: lines every `scale` units
    Concrete,  // speckled noise
    Stripe,    // emissive bands along v
    Fence,     // see-through diamond lattice
    Light,     // emissive panel, glows through fog
    Water,     // dark, glossy lines
    Tile,      // stone pavers: each tile its own tint, grout lines (accent) every `scale` units
};

struct Material {
    Rgb color = MakeRgb(200, 200, 200);
    Rgb accent = MakeRgb(120, 120, 120);
    MatKind kind = MatKind::Plain;
    float scale = 64;  // pattern size in world units
    bool glow = false; // unlit and less fogged (Light is always glowing)
};

struct Face {
    std::vector<Vec3> verts;  // convex, counter-clockwise seen from outside
    Vec3 n;
};

struct Brush {
    std::vector<Plane> planes;  // collision planes (faces + axial bevels)
    std::vector<Face> faces;    // render polygons
    Vec3 mins, maxs;
    int mat = 0;
    bool solid = true;
};

enum class ZoneKind : uint8_t { Start, End, Checkpoint, Kill };

struct Zone {
    Vec3 mins, maxs;
    ZoneKind kind = ZoneKind::Kill;
    int stage = 0;  // for checkpoints: which spawn to use
};

// A surf ramp's ridge, kept for guidance (which key to hold) and tests.
struct RampInfo {
    Vec3 a, b;  // ridge, from the top end to the low end
    float halfWidth = 0, height = 0;
};

// Which ramp you're on or heading to, which side of its ridge you're on, and the key that holds you on it.
struct RampHint {
    int ramp = -1;
    float side = 0;      // strafe input that pushes into the ramp: +1 right (D), -1 left (A)
    float ridgeYaw = 0;  // direction of the ridge, radians
    float s = 0;         // +1 if you're on the left of the ridge (seen looking down it)
    float lateral = 0;   // horizontal distance from the ridge line
    float t = 0;         // 0 at the top end of the ramp, 1 at the low end
};

struct Spawn {
    Vec3 pos;
    float yaw = 0;  // radians
};

struct Palette {
    Rgb fog = MakeRgb(160, 150, 205);
    Rgb skyTop = MakeRgb(120, 110, 175);
    Rgb sun = MakeRgb(255, 240, 230);
    Vec3 sunDir = Normalize(Vec3{0.4f, 0.6f, 0.45f});
    float fogStart = 200;
    float fogEnd = 5000;
    float ambient = 0.55f;
    bool mono = false;  // draw the world in black and white (the held item keeps its colour)
};

struct Trace {
    float fraction = 1;
    Vec3 end;
    Plane plane;
    bool startSolid = false;
    bool allSolid = false;
    int brush = -1;
};

// One stop on a bhop route: a block's top centre and half size.
struct Waypoint {
    Vec3 center;
    Vec3 half;
};

struct Map {
    std::string id;     // short name, used for save data
    std::string title;  // shown in the menu
    std::string blurb;
    Palette pal;
    std::vector<Material> mats;
    std::vector<Brush> brushes;
    std::vector<Zone> zones;
    std::vector<Spawn> spawns;  // [0] = start; checkpoints index into this
    std::vector<RampInfo> ramps;
    std::vector<Waypoint> route;  // bhop: start pad, every block and pad in order, end pad (bot and tests)
    float killZ = -4096;
    float airAccelerate = 150;
    float gravity = 800;
    bool autohop = true;
    Vec3 attractCenter;  // the menu camera orbits this point
    float attractRadius = 900;

    Trace TraceBox(const Vec3& start, const Vec3& end, const Vec3& mins, const Vec3& maxs) const;
    RampHint GuideRamp(const Vec3& pos) const;
};

// Builds maps from shapes. Every shape is a convex hull of its points.
class MapBuilder {
public:
    explicit MapBuilder(Map& m) : m_(m) {}
    int Mat(Material mat);
    void Hull(const std::vector<Vec3>& pts, int mat, bool solid = true);
    void Box(const Vec3& mins, const Vec3& maxs, int mat, bool solid = true);
    // A surf ramp: a ridge from `a` down to `b`; the faces fall `height` units over `halfWidth` to each side.
    // sides: 0 both, 1 only the left face (+y side of the ridge direction), -1 only the right face.
    void Ramp(const Vec3& a, const Vec3& b, float halfWidth, float height, int mat, int sides = 0);
    // A curved surf ramp: the ridge runs through `ridge` (top end first) and each face falls `height` over `halfWidth`,
    // square to the ridge. Neighbouring pieces share their end sections exactly, so the surface has no gap to catch on.
    // Bend it toward the face you ride: those seams are concave, and a box slides across them.
    void RampPath(const std::vector<Vec3>& ridge, float halfWidth, float height, int mat);
    void Zone(const Vec3& mins, const Vec3& maxs, ZoneKind kind, int stage = 0);
    int AddSpawn(const Vec3& pos, float yawDeg);

private:
    Map& m_;
};

}  // namespace surf
