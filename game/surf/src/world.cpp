// This file is part of Skaar. GPLv2 or later.
// The trace follows Quake 3's CM_TraceThroughBrush (code/qcommon/cm_trace.c, GPLv2, id Software):
// push every brush plane out by the box's support distance, then clip the segment against the planes.
#include "world.h"

#include <algorithm>
#include <cmath>

namespace surf {
namespace {

constexpr float kSurfaceClipEpsilon = 0.125f;
constexpr float kHullEpsilon = 0.01f;

bool SamePlane(const Plane& a, const Plane& b) {
    return Dot(a.n, b.n) > 0.9999f && std::fabs(a.d - b.d) < 0.05f;
}

void AddPlaneUnique(std::vector<Plane>& planes, const Plane& p) {
    for (const Plane& q : planes) {
        if (SamePlane(p, q)) return;
    }
    planes.push_back(p);
}

// Planes and faces of the convex hull of a small point set (brute force over triples: our shapes have <= 12 points).
void BuildHull(const std::vector<Vec3>& pts, Brush& b) {
    const size_t n = pts.size();
    std::vector<Plane> facePlanes;
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = i + 1; j < n; ++j) {
            for (size_t k = j + 1; k < n; ++k) {
                Vec3 nrm = Cross(pts[j] - pts[i], pts[k] - pts[i]);
                if (Length(nrm) < 1e-3f) continue;
                nrm = Normalize(nrm);
                float d = Dot(nrm, pts[i]);
                bool anyAbove = false, anyBelow = false;
                for (const Vec3& p : pts) {
                    float s = Dot(nrm, p) - d;
                    if (s > kHullEpsilon) anyAbove = true;
                    if (s < -kHullEpsilon) anyBelow = true;
                }
                if (anyAbove && anyBelow) continue;
                Plane pl = anyAbove ? Plane{-nrm, -d} : Plane{nrm, d};
                AddPlaneUnique(facePlanes, pl);
            }
        }
    }
    for (const Plane& pl : facePlanes) {
        Face f;
        f.n = pl.n;
        for (const Vec3& p : pts) {
            if (std::fabs(Dot(pl.n, p) - pl.d) > kHullEpsilon * 10) continue;
            bool dup = false;
            for (const Vec3& q : f.verts) dup = dup || Length(p - q) < 0.01f;
            if (!dup) f.verts.push_back(p);
        }
        if (f.verts.size() < 3) continue;
        Vec3 c;
        for (const Vec3& v : f.verts) c += v;
        c = c / static_cast<float>(f.verts.size());
        Vec3 t1 = Normalize(f.verts[0] - c);
        Vec3 t2 = Cross(pl.n, t1);
        std::sort(f.verts.begin(), f.verts.end(), [&](const Vec3& a, const Vec3& b2) {
            return std::atan2(Dot(a - c, t2), Dot(a - c, t1)) < std::atan2(Dot(b2 - c, t2), Dot(b2 - c, t1));
        });
        b.faces.push_back(f);
        b.planes.push_back(pl);
    }
    b.mins = b.maxs = pts[0];
    for (const Vec3& p : pts) {
        b.mins = Min(b.mins, p);
        b.maxs = Max(b.maxs, p);
    }
    // Axial bevels, then edge bevels, so a box can't catch on a phantom corner (q3map's AddBrushBevels idea).
    for (int a = 0; a < 3; ++a) {
        Vec3 nrm;
        nrm[a] = 1;
        AddPlaneUnique(b.planes, {nrm, b.maxs[a]});
        AddPlaneUnique(b.planes, {-nrm, -b.mins[a]});
    }
    for (const Face& f : b.faces) {
        for (size_t i = 0; i < f.verts.size(); ++i) {
            const Vec3& p0 = f.verts[i];
            Vec3 dir = Normalize(f.verts[(i + 1) % f.verts.size()] - p0);
            for (int a = 0; a < 3; ++a) {
                Vec3 axis;
                axis[a] = 1;
                Vec3 nrm = Cross(dir, axis);
                if (Length(nrm) < 0.1f) continue;
                nrm = Normalize(nrm);
                for (float sign : {1.0f, -1.0f}) {
                    Vec3 sn = nrm * sign;
                    float d = Dot(sn, p0);
                    bool ok = true;
                    for (const Vec3& p : pts) ok = ok && Dot(sn, p) <= d + kHullEpsilon;
                    if (ok) AddPlaneUnique(b.planes, {sn, d});
                }
            }
        }
    }
}

}  // namespace

Trace Map::TraceBox(const Vec3& start, const Vec3& end, const Vec3& mins, const Vec3& maxs) const {
    Trace tr;
    tr.end = end;
    Vec3 sweepMin = Min(start, end) + mins - Vec3{1, 1, 1};
    Vec3 sweepMax = Max(start, end) + maxs + Vec3{1, 1, 1};
    for (size_t bi = 0; bi < brushes.size(); ++bi) {
        const Brush& b = brushes[bi];
        if (!b.solid) continue;
        if (sweepMax.x < b.mins.x || sweepMin.x > b.maxs.x || sweepMax.y < b.mins.y || sweepMin.y > b.maxs.y ||
            sweepMax.z < b.mins.z || sweepMin.z > b.maxs.z) {
            continue;
        }
        float enterFrac = -1, leaveFrac = 1;
        const Plane* clip = nullptr;
        bool startOut = false, getOut = false, miss = false;
        for (const Plane& pl : b.planes) {
            Vec3 off{pl.n.x < 0 ? maxs.x : mins.x, pl.n.y < 0 ? maxs.y : mins.y, pl.n.z < 0 ? maxs.z : mins.z};
            float dist = pl.d - Dot(off, pl.n);
            float d1 = Dot(start, pl.n) - dist;
            float d2 = Dot(end, pl.n) - dist;
            if (d2 > 0) getOut = true;
            if (d1 > 0) startOut = true;
            if (d1 > 0 && (d2 >= kSurfaceClipEpsilon || d2 >= d1)) {
                miss = true;  // completely in front of this face
                break;
            }
            if (d1 <= 0 && d2 <= 0) continue;
            if (d1 > d2) {
                float f = std::max(0.0f, (d1 - kSurfaceClipEpsilon) / (d1 - d2));
                if (f > enterFrac) {
                    enterFrac = f;
                    clip = &pl;
                }
            } else {
                float f = std::min(1.0f, (d1 + kSurfaceClipEpsilon) / (d1 - d2));
                leaveFrac = std::min(leaveFrac, f);
            }
        }
        if (miss) continue;
        if (!startOut) {
            tr.startSolid = true;
            tr.brush = static_cast<int>(bi);
            if (!getOut) {
                tr.allSolid = true;
                tr.fraction = 0;
            }
            continue;
        }
        if (enterFrac < leaveFrac && enterFrac > -1 && enterFrac < tr.fraction && clip) {
            tr.fraction = std::max(0.0f, enterFrac);
            tr.plane = *clip;
            tr.brush = static_cast<int>(bi);
        }
    }
    tr.end = start + (end - start) * tr.fraction;
    return tr;
}

RampHint Map::GuideRamp(const Vec3& pos) const {
    RampHint best;
    float bestScore = 1e30f;
    for (size_t i = 0; i < ramps.size(); ++i) {
        const RampInfo& r = ramps[i];
        Vec3 along{r.b.x - r.a.x, r.b.y - r.a.y, 0};
        float len2 = Dot(along, along);
        if (len2 < 1) continue;
        Vec3 rel{pos.x - r.a.x, pos.y - r.a.y, 0};
        float t = Dot(rel, along) / len2;
        // Up to 1000 units short of a ramp (the gap before it) counts as heading for it; only just past its end does.
        // In units, not fractions of its length, so a short piece of a curved ramp looks as far ahead as a long one.
        const float len = std::sqrt(len2);
        if (t * len < -1000 || t > 1.02f) continue;
        Vec3 left = Normalize(Vec3{-along.y, along.x, 0});
        float lateral = Dot(rel, left);
        if (std::fabs(lateral) > r.halfWidth + 700) continue;
        float score = (t < 0 ? -t * len * 1.4f : 0) + std::fabs(lateral);
        if (score < bestScore) {
            bestScore = score;
            best.ramp = static_cast<int>(i);
            best.s = lateral >= 0 ? 1.0f : -1.0f;
            best.side = best.s;  // on the left of the ridge, push right (D) into it
            best.ridgeYaw = std::atan2(along.y, along.x);
            best.lateral = std::fabs(lateral);
            best.t = t;
        }
    }
    return best;
}

int MapBuilder::Mat(Material mat) {
    m_.mats.push_back(mat);
    return static_cast<int>(m_.mats.size()) - 1;
}

void MapBuilder::Hull(const std::vector<Vec3>& pts, int mat, bool solid) {
    Brush b;
    b.mat = mat;
    b.solid = solid;
    BuildHull(pts, b);
    m_.brushes.push_back(std::move(b));
}

void MapBuilder::Box(const Vec3& mn, const Vec3& mx, int mat, bool solid) {
    Hull({{mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z}, {mn.x, mx.y, mn.z},
          {mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z}},
         mat, solid);
}

void MapBuilder::Ramp(const Vec3& a, const Vec3& b, float halfWidth, float height, int mat, int sides) {
    Vec3 along = b - a;
    Vec3 side = Normalize(Vec3{-along.y, along.x, 0});  // left of the ridge direction
    Vec3 down{0, 0, -height};
    Vec3 l = side * (sides >= 0 ? halfWidth : 0);
    Vec3 r = side * (sides <= 0 ? -halfWidth : 0);
    Hull({a, b, a + l + down, b + l + down, a + r + down, b + r + down}, mat);
    m_.ramps.push_back({a, b, halfWidth, height});
}

void MapBuilder::RampPath(const std::vector<Vec3>& ridge, float halfWidth, float height, int mat) {
    const size_t n = ridge.size();
    if (n < 2) return;
    // At each point the faces go out square to the ridge there: the average direction of the pieces either side.
    std::vector<Vec3> side(n);
    for (size_t i = 0; i < n; ++i) {
        Vec3 d = ridge[std::min(i + 1, n - 1)] - ridge[i > 0 ? i - 1 : 0];
        side[i] = Normalize(Vec3{-d.y, d.x, 0}) * halfWidth;
    }
    const Vec3 down{0, 0, -height};
    for (size_t i = 0; i + 1 < n; ++i) {
        const Vec3 &a = ridge[i], &b = ridge[i + 1];
        Hull({a, b, a + side[i] + down, b + side[i + 1] + down, a - side[i] + down, b - side[i + 1] + down}, mat);
        m_.ramps.push_back({a, b, halfWidth, height});
    }
}

void MapBuilder::Zone(const Vec3& mins, const Vec3& maxs, ZoneKind kind, int stage) {
    m_.zones.push_back({mins, maxs, kind, stage});
}

int MapBuilder::AddSpawn(const Vec3& pos, float yawDeg) {
    m_.spawns.push_back({pos, yawDeg * kDeg});
    return static_cast<int>(m_.spawns.size()) - 1;
}

}  // namespace surf
