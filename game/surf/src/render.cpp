// This file is part of Skaar. GPLv2 or later.
#include "render.h"

#include <cctype>
#include <algorithm>
#include <atomic>
#include <thread>
#include <cmath>

namespace surf {
namespace {

// ---------------------------------------------------------------- font (5x7, drawn for SURF)

struct Glyph {
    char c;
    const char* rows[7];
};

// clang-format off
const Glyph kGlyphs[] = {
    {'A', {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'B', {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."}},
    {'C', {".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."}},
    {'D', {"####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."}},
    {'E', {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}},
    {'F', {"#####", "#....", "#....", "####.", "#....", "#....", "#...."}},
    {'G', {".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".###."}},
    {'H', {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'I', {".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'J', {"..###", "...#.", "...#.", "...#.", "#..#.", "#..#.", ".##.."}},
    {'K', {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"}},
    {'L', {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
    {'M', {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"}},
    {'N', {"#...#", "#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#"}},
    {'O', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'P', {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}},
    {'Q', {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"}},
    {'R', {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"}},
    {'S', {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
    {'T', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
    {'U', {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'V', {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."}},
    {'W', {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "#.#.#", ".#.#."}},
    {'X', {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"}},
    {'Y', {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."}},
    {'Z', {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"}},
    {'0', {".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."}},
    {'1', {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'2', {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
    {'3', {"####.", "....#", "....#", ".###.", "....#", "....#", "####."}},
    {'4', {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
    {'5', {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
    {'6', {".###.", "#....", "#....", "####.", "#...#", "#...#", ".###."}},
    {'7', {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."}},
    {'8', {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
    {'9', {".###.", "#...#", "#...#", ".####", "....#", "....#", ".###."}},
    {':', {".....", "..#..", "..#..", ".....", "..#..", "..#..", "....."}},
    {'.', {".....", ".....", ".....", ".....", ".....", ".##..", ".##.."}},
    {',', {".....", ".....", ".....", ".....", ".##..", "..#..", ".#..."}},
    {'-', {".....", ".....", ".....", ".###.", ".....", ".....", "....."}},
    {'+', {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."}},
    {'/', {"....#", "....#", "...#.", "..#..", ".#...", "#....", "#...."}},
    {'%', {"##..#", "##..#", "...#.", "..#..", ".#...", "#..##", "#..##"}},
    {'!', {"..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#.."}},
    {'?', {".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."}},
    {'(', {"...#.", "..#..", ".#...", ".#...", ".#...", "..#..", "...#."}},
    {')', {".#...", "..#..", "...#.", "...#.", "...#.", "..#..", ".#..."}},
    {'[', {".###.", ".#...", ".#...", ".#...", ".#...", ".#...", ".###."}},
    {']', {".###.", "...#.", "...#.", "...#.", "...#.", "...#.", ".###."}},
    {'<', {"...#.", "..#..", ".#...", "#....", ".#...", "..#..", "...#."}},
    {'>', {".#...", "..#..", "...#.", "....#", "...#.", "..#..", ".#..."}},
    {'=', {".....", ".....", "#####", ".....", "#####", ".....", "....."}},
    {'_', {".....", ".....", ".....", ".....", ".....", ".....", "#####"}},
    {'\'', {"..#..", "..#..", ".#...", ".....", ".....", ".....", "....."}},
    {'|', {"..#..", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
    {'*', {".....", "#.#.#", ".###.", "#####", ".###.", "#.#.#", "....."}},
    {'#', {".#.#.", ".#.#.", "#####", ".#.#.", "#####", ".#.#.", ".#.#."}},
    {'"', {".#.#.", ".#.#.", ".....", ".....", ".....", ".....", "....."}},
};
// clang-format on

const Glyph* FindGlyph(char c) {
    char u = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (const Glyph& g : kGlyphs) {
        if (g.c == u) return &g;
    }
    return nullptr;
}

// ---------------------------------------------------------------- rasterizer

struct SVert {
    float x, y, iz, uz, vz;
};

template <class F>
void RasterTri(int W, int y0, int y1, const SVert& a, const SVert& b, const SVert& c, F&& shade) {
    float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::fabs(area) < 1e-8f) return;
    float inv = 1.0f / area;
    int minX = std::max(0, static_cast<int>(std::floor(std::min({a.x, b.x, c.x}))));
    int maxX = std::min(W - 1, static_cast<int>(std::ceil(std::max({a.x, b.x, c.x}))));
    int minY = std::max(y0, static_cast<int>(std::floor(std::min({a.y, b.y, c.y}))));
    int maxY = std::min(y1 - 1, static_cast<int>(std::ceil(std::max({a.y, b.y, c.y}))));
    if (minX > maxX || minY > maxY) return;
    // Edge functions stepped per pixel: w = A*x + B*y + C.
    float A0 = (c.y - b.y) * -inv, B0 = (c.x - b.x) * inv, C0 = ((b.y - c.y) * b.x - (b.x - c.x) * b.y) * -inv;
    float A1 = (a.y - c.y) * -inv, B1 = (a.x - c.x) * inv, C1 = ((c.y - a.y) * c.x - (c.x - a.x) * c.y) * -inv;
    // w0, w1 are the barycentric weights of a and b: edge(b,c,p)/area and edge(c,a,p)/area.
    constexpr float kEps = -1e-4f;
    for (int y = minY; y <= maxY; ++y) {
        float py = static_cast<float>(y) + 0.5f;
        float px = static_cast<float>(minX) + 0.5f;
        float w0 = A0 * px + B0 * py + C0;
        float w1 = A1 * px + B1 * py + C1;
        for (int x = minX; x <= maxX; ++x, w0 += A0, w1 += A1) {
            float w2 = 1.0f - w0 - w1;
            if (w0 < kEps || w1 < kEps || w2 < kEps) continue;
            float iz = w0 * a.iz + w1 * b.iz + w2 * c.iz;
            if (iz <= 0) continue;
            float z = 1.0f / iz;
            float u = (w0 * a.uz + w1 * b.uz + w2 * c.uz) * z;
            float v = (w0 * a.vz + w1 * b.vz + w2 * c.vz) * z;
            shade(x, y, iz, u, v);
        }
    }
}

struct ViewBasis {
    Vec3 eye, fwd, right, up;
    float f = 1, cx = 0, cy = 0, tanH = 1, tanV = 1;
    int W = 0, H = 0;
    int y0 = 0, y1 = 0;  // the rows this pass draws (bands drawn in parallel)
};

ViewBasis MakeBasis(const Camera& c, int W, int H) {
    ViewBasis vb;
    vb.eye = c.pos;
    float cp = std::cos(c.pitch), sp = std::sin(c.pitch), cy = std::cos(c.yaw), sy = std::sin(c.yaw);
    vb.fwd = {cp * cy, cp * sy, sp};
    Vec3 r0{sy, -cy, 0};
    Vec3 u0 = Cross(r0, vb.fwd);
    float cr = std::cos(c.roll), sr = std::sin(c.roll);
    vb.right = r0 * cr + u0 * sr;
    vb.up = u0 * cr - r0 * sr;
    vb.W = W;
    vb.H = H;
    vb.y0 = 0;
    vb.y1 = H;
    vb.tanV = std::tan(c.vfov * 0.5f);
    vb.f = (static_cast<float>(H) * 0.5f) / vb.tanV;
    vb.cx = static_cast<float>(W) * 0.5f;
    vb.cy = static_cast<float>(H) * 0.5f;
    vb.tanH = vb.cx / vb.f;
    return vb;
}

struct CVert {
    Vec3 v;  // view space: x right, y up, z forward
    float u, w;
};

constexpr int kMaxPoly = 24;

// Clip a polygon against the near plane and the four sides of the view (Sutherland-Hodgman).
int ClipPoly(CVert* poly, int n, float nearZ, float tanH, float tanV) {
    CVert tmp[kMaxPoly];
    auto clip = [&](auto dist) {
        if (n == 0) return;
        int m = 0;
        for (int i = 0; i < n; ++i) {
            const CVert& a = poly[i];
            const CVert& b = poly[(i + 1) % n];
            float da = dist(a.v), db = dist(b.v);
            if (da >= 0 && m < kMaxPoly) tmp[m++] = a;
            if ((da >= 0) != (db >= 0) && m < kMaxPoly) {
                float t = da / (da - db);
                tmp[m++] = {Lerp(a.v, b.v, t), a.u + (b.u - a.u) * t, a.w + (b.w - a.w) * t};
            }
        }
        for (int i = 0; i < m; ++i) poly[i] = tmp[i];
        n = m;
    };
    float th = tanH * 1.02f, tv = tanV * 1.02f;
    clip([&](const Vec3& v) { return v.z - nearZ; });
    clip([&](const Vec3& v) { return v.x + v.z * th; });
    clip([&](const Vec3& v) { return -v.x + v.z * th; });
    clip([&](const Vec3& v) { return v.y + v.z * tv; });
    clip([&](const Vec3& v) { return -v.y + v.z * tv; });
    return n;
}

template <class F>
void DrawPoly(const ViewBasis& vb, CVert* poly, int n, float nearZ, F&& shade) {
    n = ClipPoly(poly, n, nearZ, vb.tanH, vb.tanV);
    if (n < 3) return;
    SVert s[kMaxPoly];
    for (int i = 0; i < n; ++i) {
        float iz = 1.0f / poly[i].v.z;
        s[i] = {vb.cx + poly[i].v.x * iz * vb.f, vb.cy - poly[i].v.y * iz * vb.f, iz, poly[i].u * iz, poly[i].w * iz};
    }
    for (int i = 1; i + 1 < n; ++i) RasterTri(vb.W, vb.y0, vb.y1, s[0], s[i], s[i + 1], shade);
}

Vec3 ToView(const ViewBasis& vb, const Vec3& p) {
    Vec3 d = p - vb.eye;
    return {Dot(d, vb.right), Dot(d, vb.up), Dot(d, vb.fwd)};
}

float Fract(float x) { return x - std::floor(x); }

// ---------------------------------------------------------------- sky and world

void DrawSky(const Map& map, const ViewBasis& vb, Framebuffer& fb) {
    const Palette& p = map.pal;
    for (int y = vb.y0; y < vb.y1; ++y) {
        for (int x = 0; x < fb.w; ++x) {
            Vec3 d = vb.fwd + vb.right * ((static_cast<float>(x) + 0.5f - vb.cx) / vb.f) +
                     vb.up * (-(static_cast<float>(y) + 0.5f - vb.cy) / vb.f);
            d = Normalize(d);
            Rgb c = MixRgb(p.fog, p.skyTop, Smoothstep(0.02f, 0.7f, d.z));
            float s = Dot(d, p.sunDir);
            if (s > 0) {
                float glow = std::pow(s, 18.0f) * 0.45f + std::pow(s, 300.0f) * 0.5f;
                if (s > 0.9992f) glow = 0.92f;
                c = MixRgb(c, p.sun, glow);
            }
            fb.color[static_cast<size_t>(y * fb.w + x)] = c;
        }
    }
}

Rgb Lit(Rgb c, float k) { return ScaleRgb(c, k); }

void DrawWorld(const Map& map, const ViewBasis& vb, Framebuffer& fb) {
    const Palette& pal = map.pal;
    const float fogRange = std::max(1.0f, pal.fogEnd - pal.fogStart);
    const float invF = 1.0f / vb.f;
    for (const Brush& br : map.brushes) {
        // Cull whole brushes beyond the fog or outside the view.
        Vec3 nearest = Max(br.mins, Min(vb.eye, br.maxs));
        if (Length(nearest - vb.eye) > pal.fogEnd + 200) continue;
        bool outside[4] = {true, true, true, true};
        bool behind = true;
        for (int i = 0; i < 8; ++i) {
            Vec3 c{(i & 1) ? br.maxs.x : br.mins.x, (i & 2) ? br.maxs.y : br.mins.y, (i & 4) ? br.maxs.z : br.mins.z};
            Vec3 v = ToView(vb, c);
            if (v.z > 1) behind = false;
            if (v.x + v.z * vb.tanH * 1.05f >= 0) outside[0] = false;
            if (-v.x + v.z * vb.tanH * 1.05f >= 0) outside[1] = false;
            if (v.y + v.z * vb.tanV * 1.05f >= 0) outside[2] = false;
            if (-v.y + v.z * vb.tanV * 1.05f >= 0) outside[3] = false;
        }
        if (behind || outside[0] || outside[1] || outside[2] || outside[3]) continue;

        const Material& m = map.mats[static_cast<size_t>(br.mat)];
        const bool glow = m.glow || m.kind == MatKind::Light;
        for (const Face& f : br.faces) {
            if (m.kind != MatKind::Fence && Dot(f.n, vb.eye - f.verts[0]) <= 0) continue;
            float shadeK = 1.0f;
            if (!glow) {
                float diff = std::max(0.0f, Dot(f.n, pal.sunDir));
                float hemi = 0.5f + 0.5f * f.n.z;
                shadeK = pal.ambient + (1.0f - pal.ambient) * (0.7f * diff + 0.45f * hemi);
            }
            const Rgb base = Lit(m.color, shadeK);
            const Rgb accent = Lit(m.accent, glow ? 1.0f : shadeK);
            Vec3 axis = std::fabs(f.n.z) < 0.9f ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
            Vec3 t1 = Normalize(Cross(f.n, axis));
            Vec3 t2 = Cross(f.n, t1);
            CVert poly[kMaxPoly];
            int n = 0;
            for (const Vec3& p : f.verts) {
                if (n >= 8) break;
                poly[n++] = {ToView(vb, p), Dot(p, t1), Dot(p, t2)};
            }
            const MatKind kind = m.kind;
            const float s = m.scale;
            const float stripeSplit = glow ? 0.5f : 0.16f;
            DrawPoly(vb, poly, n, 2.0f, [&](int x, int y, float iz, float u, float v) {
                size_t idx = static_cast<size_t>(y * fb.w + x);
                if (iz <= fb.depth[idx]) return;
                float z = 1.0f / iz;
                float foot = z * invF;  // world units per pixel
                Rgb c = base;
                switch (kind) {
                    case MatKind::Plain:
                    case MatKind::Light:
                        break;
                    case MatKind::Grid: {
                        // Footprint grows at grazing angles; widen lines so they stay ~1 px instead of vanishing.
                        Vec3 d = vb.fwd + vb.right * ((static_cast<float>(x) + 0.5f - vb.cx) * invF) +
                                 vb.up * (-(static_cast<float>(y) + 0.5f - vb.cy) * invF);
                        float graze = std::max(0.12f, std::fabs(Dot(d, f.n)) / Length(d));
                        float gfoot = foot / graze;
                        float fade = Clamp(1.0f - gfoot * 2.5f / s, 0.0f, 1.0f);
                        if (fade > 0) {
                            float lw = std::max(1.5f, gfoot * 0.6f);
                            float du = Fract(u / s) * s, dv = Fract(v / s) * s;
                            du = std::min(du, s - du);
                            dv = std::min(dv, s - dv);
                            if (du < lw || dv < lw) c = MixRgb(base, accent, fade);
                            float big = s * 4;
                            float mu = Fract(u / big) * big, mv = Fract(v / big) * big;
                            mu = std::min(mu, big - mu);
                            mv = std::min(mv, big - mv);
                            if (mu < lw * 1.6f || mv < lw * 1.6f) c = MixRgb(base, ScaleRgb(accent, 0.8f), fade);
                        }
                        break;
                    }
                    case MatKind::Concrete: {
                        float fade = Clamp(1.0f - foot * 1.5f / s, 0.0f, 1.0f);
                        uint32_t h = Hash(static_cast<int>(std::floor(u / s)), static_cast<int>(std::floor(v / s)));
                        uint32_t h2 = Hash(static_cast<int>(std::floor(u / (s * 9))), static_cast<int>(std::floor(v / (s * 9))), 7);
                        float k = 1.0f + fade * (static_cast<float>(h & 255) / 255.0f - 0.5f) * 0.12f +
                                  (static_cast<float>(h2 & 255) / 255.0f - 0.5f) * 0.08f;
                        c = ScaleRgb(base, k);
                        break;
                    }
                    case MatKind::Stripe:
                        if (Fract(v / s) < stripeSplit) c = accent;
                        break;
                    case MatKind::Fence: {
                        float a = Fract((u + v) / s), b2 = Fract((u - v) / s);
                        float wire = std::max(0.09f, foot * 0.6f / s);
                        bool hit = std::min(a, 1 - a) < wire || std::min(b2, 1 - b2) < wire;
                        if (foot * 3.0f > s) hit = ((x + y) & 1) == 0;
                        if (!hit) return;
                        break;
                    }
                    case MatKind::Tile: {
                        // Stone pavers: a tint per tile, now and then a weathered one, grout that fades with distance.
                        float tu = std::floor(u / s), tv = std::floor(v / s);
                        uint32_t h = Hash(static_cast<int>(tu), static_cast<int>(tv), 11);
                        // Far away a pixel covers many tiles: blend the per-tile tint out so it doesn't shimmer.
                        float tint = Clamp(1.0f - foot * 2.0f / s, 0.0f, 1.0f);
                        float k = 1.0f + tint * (static_cast<float>(h & 255) / 255.0f - 0.5f) * 0.14f;
                        c = ScaleRgb(base, k);
                        if ((h >> 8) % 9 == 0) c = MixRgb(c, accent, 0.25f * tint);
                        Vec3 d = vb.fwd + vb.right * ((static_cast<float>(x) + 0.5f - vb.cx) * invF) +
                                 vb.up * (-(static_cast<float>(y) + 0.5f - vb.cy) * invF);
                        float graze = std::max(0.15f, std::fabs(Dot(d, f.n)) / Length(d));
                        float gfoot = foot / graze;
                        // Grout: box-filtered against the pixel footprint so thin lines don't alias into moire bands,
                        // faded out once a tile is under ~6 pixels.
                        float fade = Clamp(1.0f - gfoot * 6.0f / s, 0.0f, 1.0f);
                        if (fade > 0) {
                            const float half = 1.0f;
                            float du = Fract(u / s) * s, dv = Fract(v / s) * s;
                            du = std::min(du, s - du);
                            dv = std::min(dv, s - dv);
                            float cu = Clamp((half + gfoot * 0.5f - du) / gfoot, 0.0f, 1.0f);
                            float cv = Clamp((half + gfoot * 0.5f - dv) / gfoot, 0.0f, 1.0f);
                            c = MixRgb(c, accent, std::max(cu, cv) * fade * 0.6f);
                        }
                        break;
                    }
                    case MatKind::Water: {
                        float wv = Fract(v / s + 0.15f * std::sin(u / 380.0f));
                        if (wv < 0.04f + foot * 0.5f / s) c = accent;
                        break;
                    }
                }
                float fog = Clamp((z - pal.fogStart) / fogRange, 0.0f, 1.0f);
                fog = 1.0f - (1.0f - fog) * (1.0f - fog);
                if (glow) fog *= 0.55f;
                fb.color[idx] = MixRgb(c, pal.fog, fog);
                fb.depth[idx] = iz;
            });
        }
    }
}

void DrawGhost(const Map& map, const ViewBasis& vb, const Vec3& origin, Framebuffer& fb) {
    static const Brush kBody = [] {
        Map tmp;
        MapBuilder b(tmp);
        b.Box({-14, -14, 0}, {14, 14, 56}, 0);
        b.Box({-9, -9, 56}, {9, 9, 72}, 0);
        Brush both = tmp.brushes[0];
        for (const Face& f : tmp.brushes[1].faces) both.faces.push_back(f);
        return both;
    }();
    const Palette& pal = map.pal;
    const float fogRange = std::max(1.0f, pal.fogEnd - pal.fogStart);
    const Rgb ghost = MakeRgb(235, 250, 255);
    for (const Face& f : kBody.faces) {
        Vec3 wv0 = f.verts[0] + origin;
        if (Dot(f.n, vb.eye - wv0) <= 0) continue;
        float k = 0.75f + 0.25f * std::fabs(f.n.x) + 0.1f * f.n.z;
        Rgb base = ScaleRgb(ghost, k);
        CVert poly[kMaxPoly];
        int n = 0;
        for (const Vec3& p : f.verts) poly[n++] = {ToView(vb, p + origin), 0, 0};
        DrawPoly(vb, poly, n, 2.0f, [&](int x, int y, float iz, float, float) {
            if (((x ^ y) & 1) != 0) return;
            size_t idx = static_cast<size_t>(y * fb.w + x);
            if (iz <= fb.depth[idx]) return;
            float fog = Clamp((1.0f / iz - pal.fogStart) / fogRange, 0.0f, 1.0f);
            fb.color[idx] = MixRgb(base, pal.fog, fog * 0.8f);
        });
    }
}

// ---------------------------------------------------------------- viewmodel

// Glass and smoke are see-through: only the nearest sheet of each is blended, so they stay flat and cel-like.
enum class Layer : uint8_t { Solid, Glass, Smoke };

struct Tri {
    Vec3 a, b, c;
    Rgb col;
    bool glow;
    bool shiny;    // polished metal: a hard highlight that slides as the item moves
    float mirror;  // 0..1: how much it reflects the map's sky and ground (chrome is near 1)
    Layer layer;
    float alpha;   // glass and smoke: how solid it looks face on
};

// A colour on a blade, and whether it glows (lava cracks, gem sparkles).
struct Tone {
    Rgb c;
    bool glow = false;
};

struct Vec2 {
    float y, r;  // a ring of a turned shape: height and radius
};

class MeshB {
public:
    std::vector<Tri> tris;
    bool shiny = false;     // tag what's added from here on as polished metal
    float mirror = 0;       // and how much it reflects
    Layer layer = Layer::Solid;  // tag what's added from here on as glass or smoke
    float alpha = 1;
    float anim = 0;         // time, for finishes that move (oil slick, sparkles, lava)
    float sheen = -10;      // where the light streak crosses a blade (0 spine .. 1 edge at mid blade); -10 = none
    bool hasGlint = false;  // where the light catches: a blade tip, in view space
    Vec3 glint;

    void Push(const Mat3& r, const Vec3& t) {
        stack_.push_back({r_, t_});
        t_ = r_ * t + t_;
        r_ = r_ * r;
    }
    void Pop() {
        r_ = stack_.back().first;
        t_ = stack_.back().second;
        stack_.pop_back();
    }
    Vec3 X(const Vec3& p) const { return r_ * p + t_; }
    void Quad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, Rgb col, bool glow = false) {
        tris.push_back({X(a), X(b), X(c), col, glow, shiny, mirror, layer, alpha});
        tris.push_back({X(a), X(c), X(d), col, glow, shiny, mirror, layer, alpha});
    }
    void Box(const Vec3& c, const Vec3& h, Rgb col, bool glow = false) {
        Vec3 p[8];
        for (int i = 0; i < 8; ++i) {
            p[i] = c + Vec3{(i & 1) ? h.x : -h.x, (i & 2) ? h.y : -h.y, (i & 4) ? h.z : -h.z};
        }
        Quad(p[0], p[1], p[3], p[2], col, glow);
        Quad(p[4], p[6], p[7], p[5], col, glow);
        Quad(p[0], p[4], p[5], p[1], col, glow);
        Quad(p[2], p[3], p[7], p[6], col, glow);
        Quad(p[0], p[2], p[6], p[4], col, glow);
        Quad(p[1], p[5], p[7], p[3], col, glow);
    }
    void Tri3(const Vec3& a, const Vec3& b, const Vec3& c, Rgb col, bool glow = false) {
        tris.push_back({X(a), X(b), X(c), col, glow, shiny, mirror, layer, alpha});
    }
    // A low-poly ellipsoid (organic parts: palm, knuckles, pads).
    void Ellipsoid(const Vec3& c, const Vec3& r, Rgb col, int segs = 8, int rings = 5) {
        auto P = [&](int ring, int seg) {
            float phi = kPi * static_cast<float>(ring) / static_cast<float>(rings);
            float th = 2 * kPi * static_cast<float>(seg) / static_cast<float>(segs);
            return c + Vec3{std::cos(th) * std::sin(phi) * r.x, std::cos(phi) * r.y, std::sin(th) * std::sin(phi) * r.z};
        };
        for (int i = 0; i < rings; ++i) {
            for (int j = 0; j < segs; ++j) {
                if (i == 0) {
                    Tri3(P(0, 0), P(1, j + 1), P(1, j), col);
                } else if (i == rings - 1) {
                    Tri3(P(i, j), P(i, j + 1), P(rings, 0), col);
                } else {
                    Quad(P(i, j), P(i, j + 1), P(i + 1, j + 1), P(i + 1, j), col);
                }
            }
        }
    }
    // A limb from a to b: a tapered n-gon tube with blunt rounded ends (fingers, thumb, wrist, sleeve).
    void Limb(const Vec3& a, const Vec3& b, float ra, float rb, Rgb col, int segs = 7, bool capA = true, bool capB = true) {
        Vec3 d = Normalize(b - a);
        Vec3 up = std::fabs(d.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
        Vec3 u = Normalize(Cross(d, up)), v = Cross(d, u);
        auto ring = [&](const Vec3& o, float r, int i) {
            float th = 2 * kPi * static_cast<float>(i) / static_cast<float>(segs);
            return o + (u * std::cos(th) + v * std::sin(th)) * r;
        };
        for (int i = 0; i < segs; ++i) Quad(ring(a, ra, i), ring(a, ra, i + 1), ring(b, rb, i + 1), ring(b, rb, i), col);
        if (capA) {
            Vec3 m = a - d * (ra * 0.45f), tip = a - d * (ra * 0.8f);
            for (int i = 0; i < segs; ++i) {
                Quad(ring(a, ra, i), ring(a, ra, i + 1), ring(m, ra * 0.72f, i + 1), ring(m, ra * 0.72f, i), col);
                Tri3(ring(m, ra * 0.72f, i), ring(m, ra * 0.72f, i + 1), tip, col);
            }
        }
        if (capB) {
            Vec3 m = b + d * (rb * 0.45f), tip = b + d * (rb * 0.8f);
            for (int i = 0; i < segs; ++i) {
                Quad(ring(b, rb, i), ring(b, rb, i + 1), ring(m, rb * 0.72f, i + 1), ring(m, rb * 0.72f, i), col);
                Tri3(ring(m, rb * 0.72f, i), ring(m, rb * 0.72f, i + 1), tip, col);
            }
        }
    }
    // A flat blade in the local XY plane between a spine curve and an edge curve, thick at the spine and thin at the
    // edge, split along and across so a finish can vary over it. color(t, w) gives the Tone at a position along the
    // blade (0 tang .. 1 tip) and across it (0 spine .. 1 edge).
    template <class C>
    void BladeGrid(const std::vector<Vec3>& spine, const std::vector<Vec3>& edge, float tSpine, float tEdge, int bands, C&& color) {
        const size_t n = spine.size() - 1;
        auto P = [&](size_t i, int j, float side) {
            float w = static_cast<float>(j) / static_cast<float>(bands);
            Vec3 p = Lerp(spine[i], edge[i], w);
            p.z += side * (tSpine + (tEdge - tSpine) * w);
            return p;
        };
        for (size_t i = 0; i < n; ++i) {
            float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
            for (int j = 0; j < bands; ++j) {
                Tone c = color(t, (static_cast<float>(j) + 0.5f) / static_cast<float>(bands));
                Quad(P(i, j, -1), P(i + 1, j, -1), P(i + 1, j + 1, -1), P(i, j + 1, -1), c.c, c.glow);
                Quad(P(i, j, 1), P(i, j + 1, 1), P(i + 1, j + 1, 1), P(i + 1, j, 1), c.c, c.glow);
            }
            Rgb sc = ScaleRgb(color(t, 0.0f).c, 0.8f);
            Quad(P(i, 0, -1), P(i, 0, 1), P(i + 1, 0, 1), P(i + 1, 0, -1), sc);
            Quad(P(i, bands, -1), P(i + 1, bands, -1), P(i + 1, bands, 1), P(i, bands, 1),
                 MixRgb(color(t, 1.0f).c, MakeRgb(255, 255, 255), 0.5f));
        }
    }
    // A turned shape around local Y, from (height, radius) rings bottom to top. color(p, t, u) gives the Tone at a
    // point: t is 0 bottom .. 1 top, u goes 0 .. 1 around.
    template <class C>
    void Lathe(const std::vector<Vec2>& prof, int segs, C&& color) {
        const float y0 = prof.front().y, y1 = prof.back().y, span = std::fabs(y1 - y0) > 1e-6f ? y1 - y0 : 1.0f;
        auto P = [&](size_t i, int j) {
            float th = 2 * kPi * static_cast<float>(j) / static_cast<float>(segs);
            return Vec3{std::cos(th) * prof[i].r, prof[i].y, std::sin(th) * prof[i].r};
        };
        for (size_t i = 0; i + 1 < prof.size(); ++i) {
            for (int j = 0; j < segs; ++j) {
                Vec3 a = P(i, j), b = P(i, j + 1), c = P(i + 1, j + 1), d = P(i + 1, j);
                Vec3 mid = (a + b + c + d) / 4.0f;
                Tone tone = color(mid, (mid.y - y0) / span, (static_cast<float>(j) + 0.5f) / static_cast<float>(segs));
                if (prof[i].r < 1e-6f) Tri3(a, c, d, tone.c, tone.glow);
                else if (prof[i + 1].r < 1e-6f) Tri3(a, b, c, tone.c, tone.glow);
                else Quad(a, b, c, d, tone.c, tone.glow);
            }
        }
    }
    void Lathe(const std::vector<Vec2>& prof, int segs, Rgb col, bool glow = false) {
        Lathe(prof, segs, [&](const Vec3&, float, float) { return Tone{col, glow}; });
    }
    // A box standing on Y with rounded upright corners and a small bevel at both ends. color(t, w): t is 0 bottom
    // .. 1 top, w is 0 right .. 1 left.
    template <class C>
    void RoundedBox(float y0, float y1, float hx, float hz, float r, int rows, C&& color) {
        std::vector<Vec3> o;
        auto corner = [&](float cx, float cz, float from) {
            for (int i = 0; i <= 3; ++i) {
                float a = (from + 30.0f * static_cast<float>(i)) * kDeg;
                o.push_back({cx + std::cos(a) * r, 0, cz + std::sin(a) * r});
            }
        };
        auto face = [&](float xa, float xb, float z) {
            for (int i = 1; i < 6; ++i) o.push_back({xa + (xb - xa) * static_cast<float>(i) / 6.0f, 0, z});
        };
        const float ix = hx - r, iz = hz - r;
        corner(ix, iz, 0);
        face(ix, -ix, hz);
        corner(-ix, iz, 90);
        corner(-ix, -iz, 180);
        face(-ix, ix, -hz);
        corner(ix, -iz, 270);
        const float bevel = std::min(0.0014f, hz * 0.3f);
        std::vector<std::pair<float, float>> rings = {{y0, bevel}};  // height, inset
        for (int i = 0; i <= rows; ++i) {
            rings.push_back({y0 + bevel + (y1 - y0 - 2 * bevel) * static_cast<float>(i) / static_cast<float>(rows), 0.0f});
        }
        rings.push_back({y1, bevel});
        auto P = [&](size_t i, size_t j) {
            const Vec3& q = o[j % o.size()];
            return Vec3{q.x * (1 - rings[i].second / hx), rings[i].first, q.z * (1 - rings[i].second / hz)};
        };
        for (size_t j = 0; j < o.size(); ++j) {
            float w = 0.5f - (o[j].x + o[(j + 1) % o.size()].x) * 0.25f / hx;
            for (size_t i = 0; i + 1 < rings.size(); ++i) {
                float t = ((rings[i].first + rings[i + 1].first) * 0.5f - y0) / (y1 - y0);
                Tone c = color(t, w);
                Quad(P(i, j), P(i, j + 1), P(i + 1, j + 1), P(i + 1, j), c.c, c.glow);
            }
            Tone lo = color(0.0f, w), hi = color(1.0f, w);
            Tri3({0, y0, 0}, P(0, j), P(0, j + 1), lo.c, lo.glow);
            Tri3({0, y1, 0}, P(rings.size() - 1, j + 1), P(rings.size() - 1, j), hi.c, hi.glow);
        }
    }

private:
    Mat3 r_;
    Vec3 t_;
    std::vector<std::pair<Mat3, Vec3>> stack_;
};

float Ease(float t) { return t * t * (3 - 2 * t); }

const Rgb kGlove = MakeRgb(234, 234, 238);
const Rgb kCuff = MakeRgb(46, 46, 56);

// A plain glove, minimal on purpose: one colour, round fingers that wrap a grip of radius rg along local Y
// (Z points away from the camera), a thumb across the near side, a dark cuff, no arm. Fingers curl round the far
// side; the back of the hand sits on the right.
void BuildHand(MeshB& m, float rg, float gripHalf) {
    const float fr = std::clamp(gripHalf * 0.26f, 0.0062f, 0.0088f);  // finger radius
    const float R = rg + fr * 0.85f;
    auto around = [&](float deg, float y, float extra = 0) {
        float a = deg * kDeg;
        return Vec3{std::cos(a) * (R + extra), y, std::sin(a) * (R + extra)};
    };
    const float reach[4] = {198, 208, 200, 184};
    const float thick[4] = {1.0f, 1.04f, 0.98f, 0.88f};
    for (int i = 0; i < 4; ++i) {
        float y = gripHalf - fr * (1.0f + 2.05f * static_cast<float>(i));
        float r = fr * thick[i];
        Vec3 k = around(-10, y, r * 0.5f), j = around(96, y), tip = around(reach[i], y, -r * 0.1f);
        m.Limb(k, j, r, r * 0.96f, kGlove, 6, false, false);
        m.Ellipsoid(j, {r * 0.96f, r * 0.96f, r * 0.96f}, kGlove, 6, 3);
        m.Limb(j, tip, r * 0.96f, r * 0.86f, kGlove, 6, false, true);
    }
    m.Push(Mat3::RotY(0.35f), around(-30, -fr * 0.5f, fr * 1.8f));
    m.Ellipsoid({0, 0, 0}, {fr * 1.55f, gripHalf + fr * 0.8f, fr * 2.9f}, kGlove, 8, 5);
    m.Pop();
    Vec3 t0 = around(-58, -gripHalf * 0.15f, fr * 1.4f);
    Vec3 t1 = around(-104, gripHalf * 0.45f, fr * 0.5f);
    Vec3 t2 = around(-152, gripHalf * 0.7f, fr * 0.2f);
    m.Ellipsoid(t0, {fr * 1.5f, fr * 1.9f, fr * 1.5f}, kGlove, 7, 4);
    m.Limb(t0, t1, fr * 1.2f, fr * 1.08f, kGlove, 6, false, false);
    m.Limb(t1, t2, fr * 1.08f, fr * 0.95f, kGlove, 6, false, true);
    // Wrist into a flared dark cuff that ends there: a floating glove.
    Vec3 w0 = around(-20, -gripHalf - fr * 0.4f, fr * 1.9f);
    Vec3 w1 = w0 + Vec3{0.008f, -0.032f, -0.008f};
    m.Limb(w0, w1, fr * 2.3f, fr * 2.35f, kGlove, 8, true, false);
    Vec3 c1 = w1 + Vec3{0.006f, -0.026f, -0.006f};
    m.Limb(w1, c1, fr * 2.7f, fr * 3.1f, kCuff, 8, false, true);
}

Rgb Gradient(const Rgb* stops, int n, float t) {
    t = Clamp(t, 0.0f, 1.0f) * static_cast<float>(n - 1);
    int k = std::min(n - 2, static_cast<int>(t));
    return MixRgb(stops[k], stops[k + 1], t - static_cast<float>(k));
}

// A bright rainbow colour, h in 0..1 (wraps).
Rgb Hue(float h) {
    h = Fract(h) * 6;
    float x = 1 - std::fabs(std::fmod(h, 2.0f) - 1);
    float r = 0, g = 0, b = 0;
    switch (static_cast<int>(h)) {
        case 0: r = 1; g = x; break;
        case 1: r = x; g = 1; break;
        case 2: g = 1; b = x; break;
        case 3: g = x; b = 1; break;
        case 4: r = x; b = 1; break;
        default: r = 1; b = x; break;
    }
    auto ch = [](float v) { return static_cast<int>(40 + 215 * v); };
    return MakeRgb(ch(r), ch(g), ch(b));
}

// How much a finish mirrors what's around it: 0 painted, 1 chrome.
float FinishMirror(Finish f) {
    switch (f) {
        case Finish::Chrome: return 0.88f;
        case Finish::Gold: return 0.78f;
        case Finish::OilSlick: return 0.35f;
        case Finish::Sapphire:
        case Finish::Emerald:
        case Finish::Ruby:
        case Finish::Damascus:
        case Finish::CaseHardened: return 0.3f;
        case Finish::Fade: return 0.22f;
        case Finish::Lava:
        case Finish::Carbon:
        case Finish::Arctic: return 0.05f;
        default: return 0.15f;
    }
}

// The colour of a finish at t along the blade (0 tang .. 1 tip) and w across it (0 spine .. 1 edge). anim is time,
// for the ones that move.
Tone FinishTone(Finish f, float t, float w, float anim) {
    switch (f) {
        case Finish::Fade: {
            static const Rgb s[4] = {MakeRgb(255, 210, 90), MakeRgb(255, 120, 190), MakeRgb(170, 100, 255), MakeRgb(110, 140, 255)};
            return {Gradient(s, 4, t * 0.85f + w * 0.15f)};
        }
        case Finish::Nebula: {
            Rgb c = MixRgb(MakeRgb(70, 40, 150), MakeRgb(226, 92, 220), t);
            if (Hash(static_cast<int>(t * 40), static_cast<int>(w * 6), 5) % 4 == 0) c = MixRgb(c, MakeRgb(255, 220, 255), 0.35f);
            return {c};
        }
        case Finish::Damascus: {
            float v = std::sin(t * 38 + std::sin(t * 11 + w * 4) * 1.6f + w * 6);
            return {v > 0 ? MakeRgb(196, 200, 210) : MakeRgb(62, 66, 80)};
        }
        case Finish::CaseHardened: {
            uint32_t h = Hash(static_cast<int>(t * 9), static_cast<int>(w * 3), 9) % 5;
            if (h == 0) return {MakeRgb(36, 74, 196)};
            if (h == 1) return {MakeRgb(222, 170, 52)};
            if (h == 2) return {MakeRgb(112, 64, 160)};
            return {MakeRgb(138, 144, 158)};
        }
        case Finish::Spiderweb: {
            bool line = Fract(t * 7) < 0.14f || Fract(w * 1.3f + t * 3) < 0.12f;
            return {line ? MakeRgb(30, 16, 20) : MakeRgb(184, 32, 40)};
        }
        case Finish::TigerStripe: {
            bool dark = Fract(t * 6 + w * 1.3f + 0.2f * std::sin(t * 20)) < 0.34f;
            return {dark ? MakeRgb(60, 32, 14) : MakeRgb(236, 156, 52)};
        }
        case Finish::Blackout:
            return {w > 0.66f ? MakeRgb(78, 78, 90) : MakeRgb(42, 42, 50)};
        case Finish::Sapphire:
            return {MixRgb(MakeRgb(22, 40, 150), MakeRgb(70, 160, 255), 0.5f + 0.5f * std::sin(t * 9 + w * 5))};
        case Finish::Marble: {
            float v = std::sin(t * 12 + std::sin(w * 7 + t * 5) * 2);
            if (v > 0.3f) return {MakeRgb(214, 44, 44)};
            if (v < -0.3f) return {MakeRgb(64, 92, 224)};
            return {MakeRgb(244, 204, 72)};
        }
        case Finish::Chrome:
            return {MakeRgb(232, 236, 244)};
        case Finish::Gold:
            return {MixRgb(MakeRgb(255, 206, 96), MakeRgb(255, 236, 160), 0.3f * w)};
        case Finish::OilSlick: {
            // Dark steel with a rainbow film that slides as it moves.
            Rgb film = Hue(t * 1.3f + w * 0.7f + anim * 0.12f);
            return {MixRgb(MakeRgb(26, 26, 36), film, 0.62f)};
        }
        case Finish::Emerald:
        case Finish::Ruby: {
            bool green = f == Finish::Emerald;
            float v = 0.5f + 0.5f * std::sin(t * 14 + std::sin(w * 9 + t * 4) * 1.5f);
            Rgb c = green ? MixRgb(MakeRgb(6, 70, 40), MakeRgb(60, 230, 140), v) : MixRgb(MakeRgb(90, 6, 24), MakeRgb(255, 60, 96), v);
            // Sparkles that come and go.
            if (Hash(static_cast<int>(t * 30), static_cast<int>(w * 6), static_cast<int>(anim * 5)) % 23 == 0) {
                return {green ? MakeRgb(220, 255, 236) : MakeRgb(255, 222, 230), true};
            }
            return {c};
        }
        case Finish::Lava: {
            // Black rock with glowing cracks that breathe.
            float v = std::fabs(std::sin(t * 17 + std::sin(w * 6 + t * 9) * 2.2f));
            if (v < 0.17f) {
                float pulse = 0.5f + 0.5f * std::sin(anim * 3 + t * 6);
                return {MixRgb(MakeRgb(255, 96, 20), MakeRgb(255, 220, 110), pulse * (1 - v / 0.17f)), true};
            }
            return {v < 0.3f ? MakeRgb(90, 30, 20) : MakeRgb(34, 28, 30)};
        }
        case Finish::Carbon: {
            bool odd = (static_cast<int>(t * 40) + static_cast<int>(w * 8)) % 2 != 0;
            return {odd ? MakeRgb(36, 36, 42) : MakeRgb(70, 70, 80)};
        }
        case Finish::Arctic: {
            uint32_t h = Hash(static_cast<int>(t * 7 + std::sin(w * 5) * 0.6f), static_cast<int>(w * 2.5f), 31) % 4;
            if (h == 0) return {MakeRgb(150, 158, 172)};
            if (h == 1) return {MakeRgb(86, 92, 106)};
            return {MakeRgb(232, 236, 242)};
        }
        case Finish::Count:
            break;
    }
    return {MakeRgb(160, 160, 170)};
}

// The finish plus the grind: a bright bevel along the edge, an optional dark fuller groove near the spine, and a
// diagonal streak of light that slides across the blade as it moves (sheen).
Tone BladeTone(Finish f, float t, float w, float fuller, float sheen, float anim) {
    Tone tone = FinishTone(f, t, w, anim);
    if (tone.glow) return tone;
    Rgb& c = tone.c;
    if (w > 0.8f) c = MixRgb(c, MakeRgb(255, 255, 255), 0.22f);
    if (fuller > 0 && t > 0.06f && t < fuller && w > 0.2f && w < 0.45f) c = ScaleRgb(c, 0.68f);
    float d = std::fabs(w - (sheen + (t - 0.5f) * 0.9f));
    if (d < 0.08f) {
        c = MixRgb(c, MakeRgb(255, 255, 255), 0.72f);
    } else if (d < 0.17f) {
        c = MixRgb(c, MakeRgb(255, 255, 255), 0.28f);
    }
    return tone;
}

// Add a finished blade between spine and edge (already placed), and mark its tip for the glint.
void FinishedBlade(MeshB& m, const std::vector<Vec3>& spine, const std::vector<Vec3>& edge, float tSpine, float tEdge,
                   Finish f, float fuller) {
    m.shiny = true;
    m.mirror = FinishMirror(f);
    m.BladeGrid(spine, edge, tSpine, tEdge, 6, [&](float t, float w) { return BladeTone(f, t, w, fuller, m.sheen, m.anim); });
    m.shiny = false;
    m.mirror = 0;
    const size_t tip = spine.size() - 2;
    m.glint = m.X(Lerp(spine[tip], edge[tip], 0.5f));
    m.hasGlint = true;
}

// A blade along +Y from y0, from spine/edge profiles x(t). It's turned a little so its flat faces you.
template <class S, class E>
void KnifeBlade(MeshB& m, float y0, float len, int n, S&& spineX, E&& edgeX, Finish f, float tSpine = 0.0017f,
                float tEdge = 0.0004f, float turn = 0.35f, float fuller = 0) {
    std::vector<Vec3> spine, edge;
    for (int i = 0; i <= n; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(n);
        spine.push_back({spineX(t, i), t * len, 0});
        edge.push_back({edgeX(t), t * len, 0});
    }
    m.Push(Mat3::RotY(turn), {0, y0, 0});
    FinishedBlade(m, spine, edge, tSpine, tEdge, f, fuller);
    m.Pop();
}

// A handle wrapped in bands of two colours (cord, tsuka-ito, paracord), along Y.
void WrappedGrip(MeshB& m, float y0, float y1, float r, Rgb a, Rgb b, float band) {
    int n = std::max(1, static_cast<int>((y1 - y0) / band));
    for (int i = 0; i < n; ++i) {
        float ya = y0 + (y1 - y0) * static_cast<float>(i) / static_cast<float>(n);
        float yb = y0 + (y1 - y0) * static_cast<float>(i + 1) / static_cast<float>(n);
        float bulge = (i % 2) ? 1.0f : 1.06f;
        m.Limb({0, ya, 0}, {0, yb, 0}, r * bulge, r * bulge, (i % 2) ? b : a, 8, i == 0, i == n - 1);
    }
}

void BuildBalisong(MeshB& m, float insp, Finish f) {
    const Rgb handle = MakeRgb(46, 46, 54), inlay = MakeRgb(86, 86, 100), pin = MakeRgb(200, 200, 210);
    float spin = insp >= 0 ? Ease(insp) * 2 * kPi : 0;
    float swing = insp >= 0 ? std::sin(insp * kPi) * kPi * 0.95f : 0;
    m.Push(Mat3::RotY(spin), {0, 0, 0});
    m.Box({-0.0072f, 0, 0}, {0.0058f, 0.062f, 0.0085f}, handle);
    m.Box({-0.0072f, 0, -0.0088f}, {0.0040f, 0.055f, 0.0008f}, inlay);
    m.Push(Mat3::RotX(swing), {0.0072f, 0.062f, 0});  // the bite handle swings around the pivot
    m.Box({0, -0.062f, 0}, {0.0058f, 0.062f, 0.0085f}, handle);
    m.Box({0, -0.062f, -0.0088f}, {0.0040f, 0.055f, 0.0008f}, inlay);
    m.Pop();
    m.Box({0, 0.062f, 0}, {0.014f, 0.004f, 0.004f}, pin);
    KnifeBlade(
        m, 0.066f, 0.1f, 10,
        [](float t, int) { return t < 0.62f ? 0.0058f : 0.0058f - 0.0079f * (t - 0.62f) / 0.38f; },
        [](float t) { return -0.0058f + 0.0037f * t * t; }, f);
    m.Pop();
}

// Karambit, and its bigger cousin the talon: a finger ring, a short handle, a claw blade hooking forward.
// Inspect spins it around the ring.
void BuildClaw(MeshB& m, float insp, Finish f, bool talon) {
    const Rgb handle = talon ? MakeRgb(26, 26, 30) : MakeRgb(44, 40, 60);
    const Rgb ring = MakeRgb(196, 196, 208), pin = MakeRgb(150, 150, 164);
    const float rr = talon ? 0.019f : 0.016f;
    float spin = insp >= 0 ? Ease(insp) * 2 * kPi * 2 : 0;
    m.Push(Mat3::RotZ(spin), {0, -0.052f, 0});
    for (int i = 0; i < 12; ++i) {
        float a0 = 2 * kPi * static_cast<float>(i) / 12.0f, a1 = 2 * kPi * static_cast<float>(i + 1) / 12.0f;
        m.Limb({std::cos(a0) * rr, std::sin(a0) * rr, 0}, {std::cos(a1) * rr, std::sin(a1) * rr, 0}, 0.0033f, 0.0033f, ring, 5,
               false, false);
    }
    const float top = talon ? 0.082f : 0.074f;
    m.Limb({0, rr + 0.002f, 0}, {-0.004f, top, 0}, 0.0078f, 0.0084f, handle, 8, false, false);
    if (talon) {  // finger grooves
        for (float y : {0.036f, 0.05f, 0.064f}) m.Ellipsoid({-0.0072f, y, 0}, {0.003f, 0.0045f, 0.0072f}, handle, 6, 3);
    }
    m.Ellipsoid({-0.0015f, 0.034f, -0.0082f}, {0.0022f, 0.0022f, 0.0012f}, pin, 5, 3);
    m.Ellipsoid({-0.003f, 0.058f, -0.0086f}, {0.0022f, 0.0022f, 0.0012f}, pin, 5, 3);
    // The blade: a claw hooking forward over the knuckles, the edge on the inside of the curve.
    m.Push(Mat3::RotY(kPi / 2), {-0.004f, top + 0.002f, 0});
    const float R = talon ? 0.066f : 0.05f, ry = talon ? 0.072f : 0.056f, sweep = talon ? 1.6f : 1.95f;
    const float width = talon ? 0.0165f : 0.0125f;
    std::vector<Vec3> spine, edge;
    const int n = 12;
    for (int i = 0; i <= n; ++i) {
        float t = static_cast<float>(i) / n;
        float a = t * sweep;
        Vec3 c{-R + std::cos(a) * R, std::sin(a) * ry, 0};
        Vec3 tan = Normalize(Vec3{-std::sin(a) * R, std::cos(a) * ry, 0});
        Vec3 out{tan.y, -tan.x, 0};  // away from the centre of the curve
        float w = width * std::pow(1.0f - t, 0.75f) + 0.0006f;
        spine.push_back(c + out * (w * 0.5f));
        edge.push_back(c - out * (w * 0.5f));
    }
    FinishedBlade(m, spine, edge, 0.0017f, 0.0004f, f, 0);
    m.Pop();
    m.Pop();
}

// The rest: a handle along Y through the grip, a guard, a blade above. Folding knives open as they come up (open
// 0 shut .. 1 open).
void BuildKnife(MeshB& m, ItemKind k, Finish f, float open) {
    const Rgb steel = MakeRgb(176, 180, 190), black = MakeRgb(34, 34, 42), rubber = MakeRgb(52, 54, 60);
    const Rgb wood = MakeRgb(122, 78, 44), brass = MakeRgb(206, 168, 84);
    auto guard = [&](float y, float hx, float hz, Rgb c) {
        m.Push(Mat3::RotY(0.35f), {0, y, 0});
        m.Box({0, 0, 0}, {hx, 0.0032f, hz}, c);
        m.Pop();
    };
    // A folding blade swings shut around its pivot, edge into the handle.
    auto fold = [&](float pivotY) { m.Push(Mat3::RotZ((1.0f - open) * kPi * 0.97f), {0, pivotY, 0}); };
    switch (k) {
        case ItemKind::Bayonet:  // round rubber grip, steel guard, saw-back drop point
            m.Limb({0, -0.05f, 0}, {0, 0.04f, 0}, 0.0088f, 0.0082f, rubber, 8, true, false);
            m.Ellipsoid({0, -0.054f, 0}, {0.0098f, 0.005f, 0.0098f}, steel, 8, 3);
            guard(0.043f, 0.017f, 0.0045f, steel);
            KnifeBlade(
                m, 0.046f, 0.11f, 12,
                [](float t, int i) {
                    float x = t < 0.7f ? 0.0085f : 0.0085f - 0.0095f * (t - 0.7f) / 0.3f;
                    if (t > 0.12f && t < 0.52f && i % 2) x += 0.0017f;  // saw teeth
                    return x;
                },
                [](float t) { return -0.0085f + 0.0075f * t * t * t; }, f, 0.0017f, 0.0004f, 0.35f, 0.62f);
            break;
        case ItemKind::Flip:  // flat folding handle, broad drop point
            m.Box({0, -0.004f, 0}, {0.0058f, 0.047f, 0.0088f}, black);
            m.Box({0, -0.004f, -0.009f}, {0.0042f, 0.042f, 0.0008f}, steel);
            m.Limb({0, 0.04f, -0.0095f}, {0, 0.04f, 0.0095f}, 0.0035f, 0.0035f, steel, 6);
            fold(0.04f);
            KnifeBlade(
                m, 0.002f, 0.086f, 10,
                [](float t, int) { return t < 0.5f ? 0.0095f : 0.0095f * (1.0f - std::pow((t - 0.5f) / 0.5f, 1.6f)) - 0.0008f; },
                [](float t) { return -0.0095f + 0.0087f * std::pow(t, 2.5f); }, f);
            m.Pop();
            break;
        case ItemKind::Gut:  // short blade with a hook cut into the spine
            m.Limb({0, -0.048f, 0}, {0, 0.04f, 0}, 0.0086f, 0.008f, black, 8, true, false);
            guard(0.042f, 0.012f, 0.004f, steel);
            KnifeBlade(
                m, 0.045f, 0.084f, 14,
                [](float t, int) {
                    if (t < 0.52f) return 0.009f;
                    if (t < 0.68f) return 0.009f - 0.0075f * (t - 0.52f) / 0.16f;  // the hook's throat
                    if (t < 0.78f) return 0.0015f + 0.0065f * (t - 0.68f) / 0.1f;  // the hook's point
                    return 0.008f - 0.0088f * (t - 0.78f) / 0.22f;
                },
                [](float t) { return -0.009f + 0.0082f * t * t; }, f);
            break;
        case ItemKind::Bowie:  // big clip point, brass guard, wooden grip
            m.Limb({0, -0.052f, 0}, {0, 0.039f, 0}, 0.0098f, 0.0088f, wood, 8, true, false);
            guard(0.043f, 0.021f, 0.0055f, brass);
            KnifeBlade(
                m, 0.046f, 0.13f, 14,
                [](float t, int) { return t < 0.58f ? 0.012f : 0.012f - 0.0126f * std::pow((t - 0.58f) / 0.42f, 0.7f); },
                [](float t) { return -0.012f + 0.0114f * t * t * t; }, f, 0.002f, 0.0004f, 0.35f, 0.5f);
            break;
        case ItemKind::Falchion: {  // widening blade with a forward sweep
            m.Limb({0, -0.05f, 0}, {0, 0.04f, 0}, 0.0086f, 0.0082f, black, 8, true, false);
            guard(0.043f, 0.013f, 0.0045f, steel);
            auto sweep = [](float t) { return 0.008f * t * t; };
            KnifeBlade(
                m, 0.046f, 0.1f, 12,
                [&](float t, int) {
                    float hw = 0.0068f + 0.0045f * std::min(t, 0.8f);
                    if (t > 0.8f) hw -= 0.019f * (t - 0.8f) / 0.2f;
                    return sweep(t) + hw;
                },
                [&](float t) { return sweep(t) - 0.0068f - 0.0045f * std::min(t, 0.8f) + (t > 0.8f ? 0.008f * (t - 0.8f) / 0.2f : 0.0f); },
                f);
            break;
        }
        case ItemKind::Stiletto:  // slim double-edged spike, bolsters
            m.Limb({0, -0.05f, 0}, {0, 0.038f, 0}, 0.0072f, 0.0068f, black, 8, true, false);
            m.Ellipsoid({0, 0.041f, 0}, {0.0085f, 0.004f, 0.0085f}, steel, 8, 3);
            guard(0.045f, 0.011f, 0.0035f, steel);
            KnifeBlade(
                m, 0.048f, 0.12f, 12, [](float t, int) { return 0.0052f * (1.0f - std::pow(t, 1.3f)); },
                [](float t) { return -0.0052f * (1.0f - std::pow(t, 1.3f)); }, f, 0.0013f, 0.0013f);
            break;
        case ItemKind::Skeleton: {  // open steel frame with a paracord wrap, wide drop point
            const Rgb cordA = MakeRgb(232, 96, 40), cordB = MakeRgb(30, 30, 34);
            m.Push(Mat3::RotY(0.35f), {0, 0, 0});
            m.Box({0.0066f, -0.006f, 0}, {0.0016f, 0.046f, 0.006f}, steel);
            m.Box({-0.0066f, -0.006f, 0}, {0.0016f, 0.046f, 0.006f}, steel);
            m.Box({0, -0.0525f, 0}, {0.0082f, 0.0018f, 0.006f}, steel);
            m.Pop();
            WrappedGrip(m, -0.034f, 0.026f, 0.0078f, cordA, cordB, 0.0055f);
            m.Ellipsoid({0, -0.058f, 0}, {0.003f, 0.004f, 0.003f}, cordA, 6, 3);  // lanyard knot
            KnifeBlade(
                m, 0.04f, 0.094f, 12,
                [](float t, int) { return t < 0.55f ? 0.0095f : 0.0095f - 0.0102f * std::pow((t - 0.55f) / 0.45f, 1.3f); },
                [](float t) { return -0.0095f + 0.009f * std::pow(t, 2.2f); }, f, 0.0019f, 0.0004f, 0.35f, 0);
            break;
        }
        case ItemKind::Navaja: {  // banana-curved handle with brass bolsters, a long slim clip point that flicks open
            const Rgb horn = MakeRgb(64, 40, 30);
            const int segs = 6;
            for (int i = 0; i < segs; ++i) {
                auto P = [](float u) {
                    float y = 0.038f - 0.094f * u;
                    return Vec3{-0.008f * u * u, y, 0};
                };
                float u0 = static_cast<float>(i) / segs, u1 = static_cast<float>(i + 1) / segs;
                m.Limb(P(u0), P(u1), 0.0074f, 0.0074f + 0.0008f * u1, horn, 8, i == segs - 1, false);
            }
            m.Ellipsoid({0, 0.04f, 0}, {0.0082f, 0.005f, 0.0082f}, brass, 8, 3);
            m.Ellipsoid({-0.008f, -0.057f, 0}, {0.0088f, 0.005f, 0.0088f}, brass, 8, 3);
            fold(0.042f);
            KnifeBlade(
                m, 0.002f, 0.122f, 14,
                [](float t, int) {
                    float lift = 0.004f * t * t;
                    return lift + (t < 0.6f ? 0.0066f : 0.0066f - 0.0088f * std::pow((t - 0.6f) / 0.4f, 0.8f));
                },
                [](float t) { return 0.004f * t * t - 0.0066f + 0.0058f * t * t; }, f, 0.0015f);
            m.Pop();
            break;
        }
        case ItemKind::Kukri: {  // wooden grip flaring at the butt, a heavy blade bent forward
            m.Limb({0, -0.05f, 0}, {0, 0.038f, 0}, 0.0086f, 0.0078f, wood, 8, false, false);
            m.Ellipsoid({0, -0.054f, 0}, {0.012f, 0.006f, 0.0105f}, wood, 8, 4);
            m.Ellipsoid({0, 0.041f, 0}, {0.0092f, 0.0042f, 0.0088f}, brass, 8, 3);
            // The spine runs straight, then breaks forward; the belly swells under it and sweeps up to a sharp
            // point on the spine line.
            auto bend = [](float t) { return -0.02f * Smoothstep(0.3f, 0.75f, t) - 0.008f * Smoothstep(0.75f, 1.0f, t); };
            auto depth = [](float t) {
                if (t < 0.66f) return 0.011f + 0.012f * std::sin(t / 0.66f * kPi * 0.5f);
                return 0.023f * std::pow(1.0f - (t - 0.66f) / 0.34f, 1.25f);
            };
            KnifeBlade(
                m, 0.044f, 0.12f, 16, [&](float t, int) { return bend(t) + 0.0055f; },
                [&](float t) {
                    float notch = (t > 0.03f && t < 0.08f) ? 0.003f : 0.0f;  // the little notch by the handle
                    return bend(t) + 0.0055f - depth(t) + notch;
                },
                f, 0.0024f, 0.0004f, 0.35f, 0.55f);
            break;
        }
        case ItemKind::Tanto: {  // cord-wrapped grip, round guard, straight blade with an angled chisel tip
            WrappedGrip(m, -0.052f, 0.038f, 0.0082f, MakeRgb(24, 24, 28), MakeRgb(150, 26, 34), 0.0075f);
            m.Push(Mat3::RotY(0.35f), {0, 0.041f, 0});
            m.Ellipsoid({0, 0, 0}, {0.015f, 0.0026f, 0.012f}, MakeRgb(40, 38, 44), 10, 3);
            m.Pop();
            m.Box({0, 0.046f, 0}, {0.0084f, 0.0028f, 0.0026f}, brass);  // collar
            KnifeBlade(
                m, 0.048f, 0.116f, 14, [](float t, int) { return 0.0076f - 0.0012f * t; },
                [](float t) { return t < 0.8f ? -0.0076f : -0.0076f + 0.014f * (t - 0.8f) / 0.2f; }, f, 0.0019f, 0.0004f, 0.35f,
                0);
            break;
        }
        case ItemKind::PushDagger: {  // a T grip in the fist, a short leaf blade punching forward between the fingers
            m.Limb({0, -0.03f, 0}, {0, 0.03f, 0}, 0.0084f, 0.0084f, black, 8, true, true);
            m.Push(Mat3::RotX(kPi / 2 - 0.25f) * Mat3::RotZ(0.2f), {0, 0.002f, 0.012f});
            m.Limb({0, 0, 0}, {0, 0.012f, 0}, 0.0042f, 0.0048f, steel, 8, false, false);  // shank
            KnifeBlade(
                m, 0.012f, 0.084f, 10, [](float t, int) { return 0.0125f * std::sin(std::pow(1.0f - t, 0.9f) * kPi * 0.62f); },
                [](float t) { return -0.0125f * std::sin(std::pow(1.0f - t, 0.9f) * kPi * 0.62f); }, f, 0.0024f, 0.0006f,
                1.25f, 0);
            m.Pop();
            break;
        }
        default:
            break;
    }
}

// ---- The smoke shop: not knives, but they go in the same hand and take the same finishes.

// A finish on a body instead of a blade: no ground edge, but the light streak still crosses it.
Tone Skin(const MeshB& m, Finish f, float t, float w) { return BladeTone(f, t, Clamp(w, 0.0f, 1.0f) * 0.78f, 0, m.sheen, m.anim); }

// The same around a turned shape: out and back, so there's no seam.
float Wrap(float u) { return 1.0f - std::fabs(Fract(u + 0.25f) * 2 - 1); }

void Polish(MeshB& m, Finish f) {
    m.shiny = true;
    m.mirror = FinishMirror(f);
}
void Matte(MeshB& m) {
    m.shiny = false;
    m.mirror = 0;
    m.layer = Layer::Solid;
    m.alpha = 1;
}
void Glass(MeshB& m, float alpha) {
    m.layer = Layer::Glass;
    m.alpha = alpha;
}
void Shine(MeshB& m, const Vec3& p) {
    m.glint = m.X(p);
    m.hasGlint = true;
}

// Glass picks up the finish as a tint.
Rgb GlassTint(const MeshB& m, Finish f, float t, float u) {
    return MixRgb(FinishTone(f, t, Wrap(u), m.anim).c, MakeRgb(214, 240, 248), 0.42f);
}

const Rgb kSteel = MakeRgb(176, 180, 190), kBlackPlastic = MakeRgb(34, 34, 42), kHerb = MakeRgb(96, 140, 60);

// How far through a hit the inspect is: the item comes up to your face, stays a moment, and goes back down.
float HitUp(float insp) { return insp < 0 ? 0.0f : Smoothstep(0.02f, 0.2f, insp) * (1.0f - Smoothstep(0.46f, 0.66f, insp)); }
float HitDraw(float insp) { return insp < 0 ? 0.0f : Smoothstep(0.18f, 0.26f, insp) * (1.0f - Smoothstep(0.42f, 0.5f, insp)); }

bool Smokes(ItemKind k) {
    return k == ItemKind::BoxMod || k == ItemKind::PodVape || k == ItemKind::ERig || k == ItemKind::Bong || k == ItemKind::GlassPipe;
}

// What you breathe out after a hit: a few flat puffs that swell, drift up and thin out (view space).
void Exhale(MeshB& m, float insp, float size) {
    if (insp < 0.46f) return;
    m.layer = Layer::Smoke;
    for (int i = 0; i < 11; ++i) {
        uint32_t h = Hash(i, 7, 41);
        float born = 0.46f + 0.022f * static_cast<float>(i);
        float age = (insp - born) / (1.0f - born);
        if (age <= 0 || age >= 1) continue;
        float side = static_cast<float>(h & 255) / 255.0f - 0.5f, lift = static_cast<float>((h >> 8) & 255) / 255.0f;
        float out = 1.0f - (1.0f - age) * (1.0f - age);
        m.alpha = 0.62f * (1.0f - age) * Smoothstep(0.0f, 0.08f, age);
        float r = (0.008f + 0.034f * out) * size;
        m.Ellipsoid({side * 0.17f * out * size, -0.085f + (0.03f + 0.07f * lift) * out * size, 0.2f + 0.16f * out},
                    {r * 1.15f, r, r}, MakeRgb(238, 238, 246), 10, 6);
    }
    Matte(m);
}

// A round tin of pouches, lid to you. Inspect swings the lid up and shows what's inside.
void BuildPouchTin(MeshB& m, Finish f, float insp) {
    const float r = 0.034f;
    const Rgb shell = MakeRgb(238, 240, 244), label = MakeRgb(250, 250, 252), ink = MakeRgb(52, 56, 72);
    const float open = insp >= 0 ? Smoothstep(0.16f, 0.34f, insp) * (1.0f - Smoothstep(0.74f, 0.88f, insp)) : 0.0f;
    m.Push(Mat3::RotZ(-0.2f) * Mat3::RotX(-kPi / 2), {-0.031f, 0.026f, 0});  // local +Y is out of the lid, toward you
    m.Lathe({{-0.0105f, 0}, {-0.0105f, r * 0.93f}, {-0.009f, r}, {0.002f, r}, {0.002f, r * 0.9f}}, 24, shell);
    m.Lathe({{0.002f, r * 0.9f}, {-0.004f, r * 0.88f}, {-0.004f, 0}}, 24, MakeRgb(104, 112, 138));  // the tray
    if (open > 0.01f) {
        for (int i = 0; i < 15; ++i) {  // pouches in two rings and one in the middle
            const bool outer = i < 9, mid = i == 14;
            float a = 2 * kPi * (outer ? static_cast<float>(i) / 9.0f : (static_cast<float>(i) - 9) / 5.0f + 0.1f);
            float d = mid ? 0.0f : (outer ? 0.0225f : 0.0105f);
            m.Push(Mat3::RotY(-a), {std::cos(a) * d, -0.0005f, std::sin(a) * d});
            m.Ellipsoid({0, 0, 0}, {0.0066f, 0.0034f, 0.0044f}, (i % 3) ? MakeRgb(250, 250, 246) : MakeRgb(228, 230, 232), 8, 4);
            m.Pop();
        }
    }
    m.Push(Mat3::RotX(open * 2.15f), {0, 0.002f, r});  // the lid, hinged at the top edge
    m.Push(Mat3{}, {0, 0, -r});
    Polish(m, f);
    auto skin = [&](const Vec3& p, float, float) { return Skin(m, f, (p.x / r + 1) / 2, (p.z / r + 1) / 2); };
    m.Lathe({{0, r * 1.015f}, {0.0068f, r * 1.015f}, {0.0085f, r * 0.95f}, {0.0085f, r * 0.82f}, {0.0085f, r * 0.68f}}, 28, skin);
    Matte(m);
    m.Lathe({{0.0085f, r * 0.68f}, {0.0089f, r * 0.64f}, {0.0089f, 0}}, 24, label);
    m.Lathe({{0.0002f, 0}, {0.0002f, r * 0.97f}}, 24, shell);  // the lid's inside
    // The label: a stripe and the strength, three dots of five.
    m.Box({0, 0.0091f, 0.006f}, {0.0135f, 0.0003f, 0.0026f}, ink);
    m.Box({0, 0.0091f, 0.0006f}, {0.0088f, 0.0003f, 0.0011f}, MakeRgb(150, 154, 168));
    for (int i = 0; i < 5; ++i) {
        m.Ellipsoid({(static_cast<float>(i) - 2) * 0.0056f, 0.0091f, -0.0082f}, {0.0018f, 0.0005f, 0.0018f},
                    i < 3 ? ink : MakeRgb(204, 206, 214), 8, 3);
    }
    if (open < 0.1f) Shine(m, {-r * 0.68f, 0.009f, r * 0.66f});
    m.Pop();
    m.Pop();
    m.Pop();
}

// A chunky box mod: a finished body, a lit screen, a fire button, and a tank of juice on top.
void BuildBoxMod(MeshB& m, Finish f, float insp) {
    const float draw = HitDraw(insp);
    Polish(m, f);
    m.RoundedBox(-0.046f, 0.062f, 0.0225f, 0.0128f, 0.0052f, 12, [&](float t, float w) { return Skin(m, f, t, w); });
    Matte(m);
    const float z = -0.0132f;
    m.Box({-0.002f, 0.0435f, z}, {0.0148f, 0.0125f, 0.0006f}, MakeRgb(16, 18, 26));
    // The screen: a battery bar, the wattage as two seven segment digits, and a line that climbs while it fires.
    const Rgb lit = draw > 0.1f ? MakeRgb(255, 176, 64) : MakeRgb(110, 236, 244);
    auto seg = [&](float x, float y, float hx, float hy) { m.Box({x, y, z - 0.0008f}, {hx, hy, 0.0002f}, lit, true); };
    auto digit = [&](float x, int bits) {
        const float w = 0.0026f, h = 0.0036f, k = 0.0007f, y = 0.0455f;
        if (bits & 1) seg(x, y + 2 * h - k, w, k);
        if (bits & 2) seg(x + w, y + h, k, h);
        if (bits & 4) seg(x + w, y - h, k, h);
        if (bits & 8) seg(x, y - 2 * h + k, w, k);
        if (bits & 16) seg(x - w, y - h, k, h);
        if (bits & 32) seg(x - w, y + h, k, h);
        if (bits & 64) seg(x, y, w, k);
    };
    digit(-0.0105f, 125);  // 6
    digit(-0.0025f, 111);  // 9
    seg(0.0075f, 0.0515f, 0.0032f, 0.0012f);
    seg(0.0052f + 0.0023f * draw, 0.0405f, 0.0009f + 0.0023f * draw, 0.0012f);
    m.Push(Mat3::RotX(-kPi / 2), {0.0165f, 0.0475f, -0.0126f});  // fire button
    m.Lathe({{0, 0.0034f}, {0.0012f, 0.0034f}, {0.0016f, 0}}, 10, draw > 0.1f ? lit : kSteel, draw > 0.1f);
    m.Pop();
    // The tank: steel base, glass, juice, coil, cap and a drip tip.
    m.Lathe({{0.0615f, 0.0128f}, {0.0665f, 0.0128f}, {0.0665f, 0}}, 16, kSteel);
    m.Lathe({{0.0665f, 0.0042f}, {0.093f, 0.0042f}}, 10, draw > 0.1f ? MakeRgb(255, 150, 60) : MakeRgb(140, 144, 156), draw > 0.1f);
    m.Lathe({{0.0668f, 0.0112f}, {0.0815f, 0.0112f}, {0.0815f, 0}}, 16, MakeRgb(226, 146, 52));
    Glass(m, 0.26f);
    m.Lathe({{0.0665f, 0.0124f}, {0.079f, 0.0134f}, {0.0925f, 0.0124f}}, 16, MakeRgb(222, 240, 246));
    Matte(m);
    m.Lathe({{0.0925f, 0}, {0.0925f, 0.0128f}, {0.0985f, 0.0128f}, {0.1f, 0.0105f}, {0.1f, 0}}, 16, kSteel);
    m.Lathe({{0.1f, 0.0058f}, {0.106f, 0.005f}, {0.114f, 0.0066f}, {0.114f, 0}}, 12, kBlackPlastic);
    Shine(m, {-0.019f, 0.059f, -0.0128f});
}

// A slim pod stick: a finished body, a window onto the juice, a dark mouthpiece and one small light.
void BuildPodVape(MeshB& m, Finish f, float insp) {
    const float draw = HitDraw(insp);
    Polish(m, f);
    m.RoundedBox(-0.05f, 0.066f, 0.0092f, 0.0052f, 0.0024f, 14, [&](float t, float w) { return Skin(m, f, t, w); });
    Matte(m);
    m.RoundedBox(0.066f, 0.0745f, 0.0085f, 0.0046f, 0.0022f, 1, [](float, float) { return Tone{MakeRgb(214, 132, 48)}; });
    m.RoundedBox(0.0745f, 0.09f, 0.0088f, 0.0049f, 0.0024f, 2, [](float, float) { return Tone{kBlackPlastic}; });
    m.Box({0, 0.09f, 0}, {0.0034f, 0.0004f, 0.0014f}, MakeRgb(10, 10, 14));
    const Rgb led = draw > 0.1f ? Hue(m.anim * 0.9f) : MakeRgb(120, 240, 150);
    m.Push(Mat3::RotZ(kPi / 4), {0, 0.047f, -0.0054f});
    m.Box({0, 0, 0}, {0.0017f + 0.0008f * draw, 0.0017f + 0.0008f * draw, 0.0004f}, led, true);
    m.Pop();
    Shine(m, {-0.0075f, 0.064f, -0.005f});
}

// An electric rig: a heavy finished cone with a ring of light, a heated cup in front, a glass bubbler on top.
void BuildERig(MeshB& m, Finish f, float insp) {
    const float draw = HitDraw(insp);
    Polish(m, f);
    m.Lathe({{-0.054f, 0}, {-0.054f, 0.0285f}, {-0.05f, 0.0295f}, {-0.036f, 0.0268f}, {-0.02f, 0.024f}, {-0.004f, 0.0214f},
             {0.012f, 0.0192f}, {0.026f, 0.018f}, {0.034f, 0.0175f}}, 20, [&](const Vec3&, float t, float u) { return Skin(m, f, t, Wrap(u)); });
    Matte(m);
    m.Lathe({{0.034f, 0.0178f}, {0.0385f, 0.0178f}}, 20,
            [&](const Vec3&, float, float u) { return Tone{Hue(u + m.anim * (0.25f + 0.9f * draw)), true}; });
    m.Lathe({{0.0385f, 0.0175f}, {0.041f, 0.0165f}, {0.041f, 0}}, 20, kBlackPlastic);
    // The cup, front left, with its cap; it goes red hot on a hit.
    m.Push(Mat3::RotZ(0.2f), {-0.0155f, 0.038f, -0.0115f});
    m.Lathe({{0, 0.0075f}, {0.004f, 0.0084f}, {0.0135f, 0.0084f}}, 12, MakeRgb(54, 54, 64));
    m.Lathe({{0.0135f, 0.0088f}, {0.0165f, 0.0088f}}, 12, draw > 0.05f ? MixRgb(MakeRgb(120, 30, 20), MakeRgb(255, 120, 40), draw) : kSteel, draw > 0.05f);
    m.Lathe({{0.0165f, 0.0086f}, {0.021f, 0.006f}, {0.023f, 0.0026f}, {0.0265f, 0.0034f}, {0.0285f, 0}}, 12, kBlackPlastic);
    m.Pop();
    // Water, then the glass over it: a round chamber and a neck that leans back to you.
    m.Lathe({{0.0415f, 0.0125f}, {0.05f, 0.0182f}, {0.062f, 0.0196f}, {0.0655f, 0.019f}, {0.0655f, 0}}, 16, MakeRgb(120, 196, 232));
    Glass(m, 0.4f);
    auto tint = [&](const Vec3&, float t, float u) { return Tone{GlassTint(m, f, t, u)}; };
    m.Lathe({{0.041f, 0.0135f}, {0.05f, 0.0198f}, {0.063f, 0.0215f}, {0.076f, 0.0188f}, {0.087f, 0.0125f}, {0.094f, 0.0094f}}, 18, tint);
    m.Push(Mat3::RotZ(0.3f) * Mat3::RotX(-0.2f), {0, 0.093f, 0});
    m.alpha = 0.5f;
    m.Lathe({{0, 0.0094f}, {0.02f, 0.0082f}, {0.044f, 0.0078f}, {0.05f, 0.0092f}, {0.053f, 0.0112f}}, 14, tint);
    m.Pop();
    Matte(m);
    Shine(m, {-0.016f, 0.074f, -0.012f});
}

// A glass bong: a wide foot, a straight grip, a round water chamber with a bowl on the side, a tall neck.
void BuildBong(MeshB& m, Finish f, float insp) {
    const float draw = HitDraw(insp);
    const Rgb water = MakeRgb(104, 186, 226);
    m.Lathe({{-0.056f, 0.0118f}, {0.034f, 0.0118f}, {0.042f, 0.0185f}, {0.053f, 0.0248f}, {0.064f, 0.0258f}, {0.067f, 0.0252f}, {0.067f, 0}}, 18, water);
    for (int i = 0; i < 9 && draw > 0.05f; ++i) {  // bubbles climbing the glass while you pull
        float a = -kPi * (0.15f + 0.7f * static_cast<float>(Hash(i, 1, 3) & 255) / 255.0f);
        float up = Fract(m.anim * 1.7f + static_cast<float>(i) * 0.37f);
        m.Ellipsoid({std::cos(a) * 0.025f, 0.047f + 0.022f * up, std::sin(a) * 0.025f}, Vec3{1, 1, 1} * (0.0022f + 0.0014f * up),
                    MakeRgb(236, 250, 255), 6, 4);
    }
    // The downstem and the bowl, out to the left.
    m.Push(Mat3::RotZ(0.82f) * Mat3::RotX(-0.25f), {-0.02f, 0.052f, -0.008f});
    m.Lathe({{0.0345f, 0.0052f}, {0.0415f, 0.0105f}, {0.0445f, 0.0112f}}, 12, MixRgb(GlassTint(m, f, 0.2f, 0.2f), kBlackPlastic, 0.35f));
    m.Ellipsoid({0, 0.044f, 0}, {0.0094f, 0.0042f, 0.0094f}, kHerb, 8, 4);
    if (draw > 0.02f) {
        m.Lathe({{0.0468f, 0.0078f * draw}, {0.0492f, 0}}, 8, MixRgb(MakeRgb(255, 90, 24), MakeRgb(255, 214, 110), 0.5f + 0.5f * std::sin(m.anim * 14)), true);
    }
    Glass(m, 0.55f);
    m.Lathe({{0, 0.0046f}, {0.035f, 0.0046f}}, 10, [&](const Vec3&, float t, float u) { return Tone{GlassTint(m, f, t, u)}; });
    Matte(m);
    m.Pop();
    Glass(m, 0.36f);
    m.Lathe({{-0.063f, 0}, {-0.063f, 0.026f}, {-0.0595f, 0.0265f}, {-0.056f, 0.0148f}, {-0.02f, 0.0138f}, {0.016f, 0.0138f}, {0.033f, 0.0142f},
             {0.041f, 0.02f}, {0.053f, 0.0268f}, {0.065f, 0.0278f}, {0.077f, 0.0235f}, {0.087f, 0.0156f}, {0.093f, 0.0136f},
             {0.108f, 0.0134f}, {0.124f, 0.0134f}, {0.14f, 0.0134f}, {0.154f, 0.0138f}}, 18,
            [&](const Vec3&, float t, float u) { return Tone{GlassTint(m, f, t, u)}; });
    // Solid coloured glass at the collar and the mouth.
    m.alpha = 0.92f;
    const Rgb band = ScaleRgb(GlassTint(m, f, 0.6f, 0.1f), 0.8f);
    m.Lathe({{0.091f, 0.0142f}, {0.0935f, 0.0162f}, {0.096f, 0.0142f}}, 18, band);
    m.Lathe({{0.153f, 0.014f}, {0.157f, 0.0172f}, {0.161f, 0.0172f}, {0.1625f, 0.015f}}, 18, band);
    Matte(m);
    Shine(m, {-0.019f, 0.073f, -0.016f});
}

// A flip-top lighter. The lid flicks open and it lights once it's in hand; inspecting snaps it shut and back open.
void BuildFlipLighter(MeshB& m, Finish f, float insp, float drawn) {
    float open = Smoothstep(0.3f, 0.46f, drawn);
    if (insp >= 0) open *= 1.0f - Smoothstep(0.06f, 0.14f, insp) * (1.0f - Smoothstep(0.72f, 0.8f, insp));
    const float hx = 0.0195f, hz = 0.0078f, top = 0.052f;
    auto skin = [&](float t0, float t1) { return [&m, f, t0, t1](float t, float w) { return Skin(m, f, t0 + (t1 - t0) * t, w); }; };
    Polish(m, f);
    m.RoundedBox(-0.03f, top, hx, hz, 0.0024f, 10, skin(0, 0.76f));
    m.Push(Mat3::RotZ(-open * 2.15f), {hx, top, 0});
    m.Push(Mat3{}, {-hx, 0, 0});
    m.RoundedBox(0.0004f, 0.024f, hx, hz, 0.0024f, 4, skin(0.78f, 1));
    Matte(m);
    m.Pop();
    m.Pop();
    m.Ellipsoid({hx, top, 0}, {0.0018f, 0.0032f, hz * 0.8f}, kSteel, 6, 3);
    if (open > 0.05f) {
        const Rgb hole = MakeRgb(26, 24, 30);
        m.RoundedBox(top, top + 0.0155f, 0.0098f, 0.0052f, 0.002f, 1, [](float, float) { return Tone{kSteel}; });
        for (int i = 0; i < 6; ++i) {
            m.Ellipsoid({(static_cast<float>(i % 3) - 1) * 0.0052f, top + (i < 3 ? 0.0048f : 0.0104f), -0.0052f}, {0.0014f, 0.0014f, 0.0006f}, hole, 6, 3);
        }
        m.Limb({0.0132f, top + 0.0095f, -0.003f}, {0.0132f, top + 0.0095f, 0.003f}, 0.0042f, 0.0042f, MakeRgb(120, 122, 130), 8, false, false);
    }
    const float lit = Smoothstep(0.92f, 1.0f, open);
    if (lit > 0.01f) {
        // A flame in two flat tones that licks and leans as you move.
        float t = m.anim, h = (0.03f + 0.003f * std::sin(t * 17) + 0.002f * std::sin(t * 29)) * lit;
        auto flame = [&](float k, float wide, Rgb c) {
            std::vector<Vec2> prof = {{0, 0}, {0.1f * h * k, wide * 0.62f}, {0.28f * h * k, wide}, {0.5f * h * k, wide * 0.78f}, {0.75f * h * k, wide * 0.36f}, {h * k, 0}};
            m.Push(Mat3::RotZ(0.1f * std::sin(t * 9)), {0, top + 0.0135f, 0});
            m.Lathe(prof, 10, c, true);
            m.Pop();
        };
        flame(0.6f, 0.0042f, MakeRgb(255, 244, 190));
        m.layer = Layer::Smoke;
        m.alpha = 0.72f;
        flame(1.0f, 0.0076f, MakeRgb(255, 150, 40));
        Matte(m);
    }
    Shine(m, {-0.017f, top - 0.004f, -hz});
}

// A glass spoon pipe: a short stem and a round bowl, packed, facing you.
void BuildGlassPipe(MeshB& m, Finish f, float insp) {
    const float draw = HitDraw(insp);
    auto swirl = [&](const Vec3&, float t, float u) { return Tone{MixRgb(Skin(m, f, Fract(t * 0.9f + u * 0.5f), Wrap(u + t)).c, MakeRgb(230, 244, 250), 0.14f)}; };
    m.shiny = true;
    m.mirror = 0.12f;
    m.Lathe({{-0.066f, 0}, {-0.066f, 0.0062f}, {-0.062f, 0.0078f}, {-0.05f, 0.0066f}, {-0.025f, 0.0068f}, {0.005f, 0.0074f}, {0.028f, 0.0086f},
             {0.039f, 0.013f}, {0.05f, 0.0192f}, {0.062f, 0.0216f}, {0.074f, 0.0192f}, {0.0825f, 0.0118f}, {0.086f, 0}}, 18, swirl);
    Matte(m);
    m.Push(Mat3::RotX(-kPi / 2 + 0.35f), {-0.001f, 0.0655f, -0.0165f});  // the bowl's mouth
    m.Lathe({{-0.002f, 0.0148f}, {0.0036f, 0.0146f}, {0.0046f, 0.0128f}, {0.0036f, 0.011f}}, 14, ScaleRgb(swirl({}, 0.5f, 0.3f).c, 0.8f));
    m.Lathe({{0.0026f, 0.0112f}, {0.0026f, 0}}, 12, MakeRgb(30, 26, 24));
    m.Ellipsoid({0, 0.0022f, 0}, {0.0096f, 0.003f, 0.0096f}, kHerb, 9, 4);
    m.Ellipsoid({0.003f, 0.0042f, 0.002f}, {0.0036f, 0.002f, 0.003f}, MakeRgb(132, 172, 78), 6, 3);
    if (draw > 0.02f) {
        m.Lathe({{0.0052f, 0.0082f * draw}, {0.0064f, 0}}, 9, MixRgb(MakeRgb(255, 84, 24), MakeRgb(255, 208, 100), 0.5f + 0.5f * std::sin(m.anim * 13)), true);
    }
    m.Pop();
    m.Ellipsoid({-0.0185f, 0.052f, -0.006f}, {0.003f, 0.003f, 0.003f}, MakeRgb(24, 22, 28), 6, 3);  // carb
    Shine(m, {-0.014f, 0.077f, -0.01f});
}

void BuildViewmodel(const ViewmodelPose& vp, float aspect, MeshB& m) {
    // Keep the hand at the same place on screen for any window shape (it was laid out at 16:9).
    float x = 0.15f * std::min(1.0f, aspect / (16.0f / 9.0f));
    Vec3 base{x, -0.122f - (1.0f - vp.raise) * 0.3f, 0.32f};
    float insp = vp.inspect;
    m.Push(Mat3::RotY(-0.32f + vp.swayYaw) * Mat3::RotX(-0.14f + vp.swayPitch) * Mat3::RotZ(0.2f + vp.roll), base + vp.offset);
    // The butterfly and the claws have their own inspect tricks; the rest are laid over and flipped.
    const bool tricks = vp.item == ItemKind::Balisong || vp.item == ItemKind::Karambit || vp.item == ItemKind::Talon;
    const bool smokes = Smokes(vp.item);
    // Knives come up with a twirl around the handle.
    const float flourish = -std::pow(1.0f - vp.raise, 1.5f) * 2 * kPi;
    if (smokes) {  // up to your face, mouthpiece first, then back down
        const float up = HitUp(insp);
        float tilt = -0.5f, lift = 0.05f;  // short ones have to come up further
        if (vp.item == ItemKind::Bong) tilt = -0.62f, lift = 0.0f;
        if (vp.item == ItemKind::ERig) tilt = -0.36f, lift = 0.02f;
        if (vp.item == ItemKind::PodVape) lift = 0.062f;
        if (vp.item == ItemKind::GlassPipe) tilt = 0.75f, lift = 0.07f;  // the stem end is the mouthpiece
        m.Push(Mat3::RotZ(up * 0.1f) * Mat3::RotX(tilt * up), Vec3{-0.1f, lift, -0.07f} * up);
    } else if (vp.item == ItemKind::PouchTin) {  // held up flat to you while the lid is open
        float a = insp >= 0 ? Smoothstep(0.0f, 0.2f, insp) * (1.0f - Smoothstep(0.8f, 1.0f, insp)) : 0.0f;
        m.Push(Mat3::RotY(a * 0.25f) * Mat3::RotX(a * 0.12f), Vec3{-0.035f, 0.03f, -0.05f} * a);
    } else if (!tricks) {
        float a = insp >= 0 ? std::sin(insp * kPi) : 0.0f;
        float flip = insp >= 0 ? kPi * Smoothstep(0.2f, 0.45f, insp) * (1.0f - Smoothstep(0.62f, 0.9f, insp)) : 0.0f;
        m.Push(Mat3::RotZ(a * 0.55f) * Mat3::RotY(flip) * Mat3::RotX(-a * 0.25f), {-a * 0.03f, a * 0.015f, -a * 0.03f});
    }
    // The light streak drifts as you move; draw and inspect sweep it the whole way across.
    m.anim = vp.time;
    m.sheen = 0.5f + 0.7f * std::sin(vp.time * 0.5f + vp.swayYaw * 10 + vp.swayPitch * 8 + vp.roll * 4);
    if (vp.raise < 1) m.sheen = -0.8f + 2.6f * vp.raise;
    if (insp >= 0) m.sheen = -0.8f + 2.6f * Smoothstep(0.1f, 0.9f, insp);
    const float open = Smoothstep(0.3f, 0.52f, vp.drawn);
    switch (vp.item) {
        case ItemKind::Balisong:
            m.Push(Mat3::RotX(-0.25f) * Mat3::RotY(flourish), {0, -0.02f, 0});
            BuildBalisong(m, insp, vp.finish);
            m.Pop();
            BuildHand(m, 0.012f, 0.034f);
            break;
        case ItemKind::Karambit:
        case ItemKind::Talon:
            m.Push(Mat3::RotX(-0.2f) * Mat3::RotY(flourish), {0, 0.0f, 0});
            BuildClaw(m, insp, vp.finish, vp.item == ItemKind::Talon);
            m.Pop();
            BuildHand(m, 0.011f, 0.03f);
            break;
        case ItemKind::PushDagger:
            m.Push(Mat3::RotY(flourish), {0, 0, 0});
            BuildKnife(m, vp.item, vp.finish, open);
            m.Pop();
            BuildHand(m, 0.0084f, 0.028f);
            break;
        case ItemKind::PouchTin:
            m.Push(Mat3::RotY(0.2f + flourish), {0, 0, 0});
            BuildPouchTin(m, vp.finish, insp);
            m.Pop();
            BuildHand(m, 0.0135f, 0.03f);
            break;
        case ItemKind::BoxMod:
            m.Push(Mat3::RotX(0.12f) * Mat3::RotY(0.3f + flourish), {0, -0.006f, 0});
            BuildBoxMod(m, vp.finish, insp);
            m.Pop();
            BuildHand(m, 0.0185f, 0.032f);
            break;
        case ItemKind::PodVape:
            m.Push(Mat3::RotX(0.15f) * Mat3::RotY(0.3f + flourish), {0, 0, 0});
            BuildPodVape(m, vp.finish, insp);
            m.Pop();
            BuildHand(m, 0.0082f, 0.03f);
            break;
        case ItemKind::ERig:
            m.Push(Mat3::RotY(flourish), {0, 0, 0});
            BuildERig(m, vp.finish, insp);
            m.Pop();
            BuildHand(m, 0.0222f, 0.032f);
            break;
        case ItemKind::Bong:
            m.Push(Mat3::RotX(0.06f) * Mat3::RotY(flourish), {0, -0.004f, 0});
            BuildBong(m, vp.finish, insp);
            m.Pop();
            BuildHand(m, 0.0142f, 0.032f);
            break;
        case ItemKind::FlipLighter:
            m.Push(Mat3::RotX(0.1f) * Mat3::RotY(0.3f + flourish), {-0.002f, 0, 0});
            BuildFlipLighter(m, vp.finish, insp, vp.drawn);
            m.Pop();
            BuildHand(m, 0.0145f, 0.03f);
            break;
        case ItemKind::GlassPipe:
            m.Push(Mat3::RotX(0.2f) * Mat3::RotY(flourish), {0, 0, 0});
            BuildGlassPipe(m, vp.finish, insp);
            m.Pop();
            BuildHand(m, 0.0076f, 0.029f);
            break;
        case ItemKind::Count:
            break;
        default:
            m.Push(Mat3::RotX(0.3f) * Mat3::RotY(flourish), {0, -0.006f, 0});
            BuildKnife(m, vp.item, vp.finish, open);
            m.Pop();
            BuildHand(m, 0.0088f, 0.032f);
            break;
    }
    if (!tricks) m.Pop();
    m.Pop();
    if (smokes) Exhale(m, insp, vp.item == ItemKind::BoxMod ? 1.35f : (vp.item == ItemKind::PodVape ? 0.75f : 1.0f));
}

// What a mirror-polished blade shows, in view space (+y up): sky above a crisp horizon, dark ground below, and a
// bright soft box where the light comes from. Uses the map's own colours, so chrome looks different on every map.
Rgb Env(const Palette& p, const Vec3& r, const Vec3& light) {
    Rgb c;
    const float y = r.y + 0.3f;  // a low horizon: blades held below the eye mostly catch sky
    if (y > 0) {
        c = MixRgb(MixRgb(p.fog, MakeRgb(255, 255, 255), 0.35f), p.skyTop, Clamp(y * 1.4f, 0.0f, 1.0f));
    } else if (y > -0.1f) {
        c = ScaleRgb(p.fog, 0.38f);  // the dark band right under the horizon that makes chrome read as chrome
    } else {
        c = MixRgb(ScaleRgb(p.fog, 0.75f), ScaleRgb(p.fog, 0.55f), Clamp(-y, 0.0f, 1.0f));
    }
    if (Dot(r, light) > 0.86f) c = MixRgb(c, MakeRgb(255, 255, 255), 0.85f);
    return c;
}

// A four-point star of light, brightest in the middle.
void DrawGlint(Framebuffer& fb, float sx, float sy, float len) {
    const int cx = static_cast<int>(sx), cy = static_cast<int>(sy);
    const int L = static_cast<int>(len);
    auto add = [&](int x, int y, float a) {
        if (x < 0 || y < 0 || x >= fb.w || y >= fb.h) return;
        Rgb& c = fb.color[static_cast<size_t>(y * fb.w + x)];
        c = MixRgb(c, MakeRgb(255, 255, 255), Clamp(a, 0.0f, 1.0f));
    };
    for (int i = -L; i <= L; ++i) {
        float a = 1.0f - static_cast<float>(std::abs(i)) / static_cast<float>(L + 1);
        add(cx + i, cy, a * a);
        add(cx, cy + i, a * a);
        int d = i / 2;  // a shorter diagonal cross
        if (std::abs(i) < L / 2) {
            add(cx + d, cy + d, a * a * 0.5f);
            add(cx + d, cy - d, a * a * 0.5f);
        }
    }
    add(cx + 1, cy, 1);
    add(cx - 1, cy, 1);
    add(cx, cy + 1, 1);
    add(cx, cy - 1, 1);
}

void DrawViewmodel(const Map& map, const ViewmodelPose& vp, Framebuffer& fb) {
    MeshB mesh;
    BuildViewmodel(vp, static_cast<float>(fb.w) / static_cast<float>(std::max(1, fb.h)), mesh);
    Camera vc;
    vc.vfov = 62 * kDeg;
    ViewBasis vb = MakeBasis(vc, fb.w, fb.h);
    std::fill(fb.depth.begin(), fb.depth.end(), 0.0f);
    // Cel shading: three flat tones per colour (lit, mid, a cool shadow), like a hand-drawn sprite.
    const Vec3 light = Normalize(Vec3{-0.45f, 0.75f, -0.5f});
    const Rgb shadowTint = MakeRgb(58, 40, 96);
    int bx0 = fb.w, by0 = fb.h, bx1 = -1, by1 = -1;  // what the hand and item cover, for the passes below
    // The nearest see-through sheet at each pixel, gathered first and blended once.
    struct Sheet {
        float iz = 0;
        Rgb c = 0;
        float a = 0;
    };
    std::vector<Sheet> sheets;
    auto gather = [&](Layer layer, auto&& blend) {
        bool any = false;
        for (const Tri& t : mesh.tris) any = any || t.layer == layer;
        if (!any) return;
        sheets.assign(fb.color.size(), Sheet{});
        int sx0 = fb.w, sy0 = fb.h, sx1 = -1, sy1 = -1;
        for (const Tri& t : mesh.tris) {
            if (t.layer != layer) continue;
            Vec3 n = Cross(t.b - t.a, t.c - t.a);
            if (Length(n) < 1e-12f) continue;
            n = Normalize(n);
            Vec3 v = Normalize(-((t.a + t.b + t.c) / 3.0f));
            if (Dot(n, v) < 0) n = -n;
            Rgb c = t.col;
            float a = t.alpha;
            if (layer == Layer::Glass) {
                // Clear face on, solid at the rim, and a hard white streak where it catches the light.
                float facing = Dot(n, v);
                a = 0.85f + (t.alpha - 0.85f) * Smoothstep(0.2f, 0.75f, facing);
                if (t.alpha > 0.85f) a = t.alpha;
                c = Dot(n, light) > 0 ? MixRgb(c, MakeRgb(255, 255, 255), 0.18f) : MixRgb(ScaleRgb(c, 0.78f), shadowTint, 0.12f);
                if (Dot(n, Normalize(light + v)) > 0.965f) {
                    c = MakeRgb(255, 255, 255);
                    a = 0.8f;
                }
            } else if (!t.glow) {
                if (Dot(n, light) < 0.1f) c = ScaleRgb(c, 0.88f);
                c = MixRgb(c, map.pal.fog, 0.2f);
            }
            CVert poly[kMaxPoly] = {{t.a, 0, 0}, {t.b, 0, 0}, {t.c, 0, 0}};
            DrawPoly(vb, poly, 3, 0.02f, [&](int x, int y, float iz, float, float) {
                size_t idx = static_cast<size_t>(y * fb.w + x);
                if (iz <= fb.depth[idx] || iz <= sheets[idx].iz) return;
                sheets[idx] = {iz, c, a};
                sx0 = std::min(sx0, x);
                sx1 = std::max(sx1, x);
                sy0 = std::min(sy0, y);
                sy1 = std::max(sy1, y);
            });
        }
        for (int y = sy0; y <= sy1; ++y) {
            for (int x = sx0; x <= sx1; ++x) {
                size_t idx = static_cast<size_t>(y * fb.w + x);
                if (sheets[idx].iz > 0) blend(x, y, idx, sheets[idx]);
            }
        }
    };
    for (const Tri& t : mesh.tris) {
        if (t.layer != Layer::Solid) continue;
        Vec3 n = Cross(t.b - t.a, t.c - t.a);
        if (Length(n) < 1e-12f) continue;
        n = Normalize(n);
        Vec3 centroid = (t.a + t.b + t.c) / 3.0f;
        if (Dot(n, centroid) > 0) n = -n;
        Rgb c = t.col;
        if (t.glow) {
            // lava cracks, sparkles: unlit
        } else if (t.shiny) {
            // Polished metal, cel style: two flat tones, the map's sky and ground mirrored in it, and a hard highlight
            // where the light bounces to the eye.
            Vec3 v = Normalize(-centroid);
            Vec3 h = Normalize(light + v);
            float spec = std::fabs(Dot(n, h));
            float d = std::fabs(Dot(n, light));
            c = d > 0.35f ? t.col : MixRgb(ScaleRgb(t.col, 0.62f), shadowTint, 0.15f);
            if (t.mirror > 0) {
                Vec3 r = n * (2 * Dot(n, v)) - v;
                Rgb env = Env(map.pal, r, light);
                Rgb tinted = MakeRgb(R(env) * R(t.col) / 255, G(env) * G(t.col) / 255, B(env) * B(t.col) / 255);
                c = MixRgb(c, tinted, t.mirror);
            }
            if (spec > 0.95f) c = MixRgb(c, MakeRgb(255, 255, 255), 0.4f);
        } else {
            float d = Dot(n, light);
            if (d > 0.42f) {
                c = MixRgb(t.col, MakeRgb(255, 255, 255), 0.06f);
            } else if (d > -0.1f) {
                c = ScaleRgb(t.col, 0.8f);
            } else {
                c = MixRgb(ScaleRgb(t.col, 0.6f), shadowTint, 0.2f);
            }
            c = MixRgb(c, map.pal.fog, 0.1f);
        }
        CVert poly[kMaxPoly] = {{t.a, 0, 0}, {t.b, 0, 0}, {t.c, 0, 0}};
        DrawPoly(vb, poly, 3, 0.02f, [&](int x, int y, float iz, float, float) {
            size_t idx = static_cast<size_t>(y * fb.w + x);
            if (iz <= fb.depth[idx]) return;
            fb.depth[idx] = iz;
            fb.color[idx] = c;
            fb.mask[idx] = 1;
            bx0 = std::min(bx0, x);
            bx1 = std::max(bx1, x);
            by0 = std::min(by0, y);
            by1 = std::max(by1, y);
        });
    }
    gather(Layer::Glass, [&](int x, int y, size_t idx, const Sheet& g) {
        fb.color[idx] = MixRgb(fb.color[idx], g.c, g.a);
        fb.depth[idx] = g.iz;
        fb.mask[idx] = 1;
        bx0 = std::min(bx0, x);
        bx1 = std::max(bx1, x);
        by0 = std::min(by0, y);
        by1 = std::max(by1, y);
    });
    if (bx1 < 0) return;
    // Inner ink lines where one part passes in front of another (fingers over the grip, the thumb over the can).
    if (fb.h >= 140) {
        const Rgb ink = MixRgb(MakeRgb(14, 12, 22), map.pal.fog, 0.1f);
        std::vector<uint8_t> line(fb.mask.size(), 0);
        for (int y = by0; y <= by1 && y + 1 < fb.h; ++y) {
            for (int x = bx0; x <= bx1 && x + 1 < fb.w; ++x) {
                size_t i = static_cast<size_t>(y * fb.w + x);
                if (!fb.mask[i]) continue;
                for (size_t j : {i + 1, i + static_cast<size_t>(fb.w)}) {
                    if (!fb.mask[j]) continue;
                    float zi = 1.0f / fb.depth[i], zj = 1.0f / fb.depth[j];
                    if (zj - zi > 0.009f) line[j] = 1;
                    if (zi - zj > 0.009f) line[i] = 1;
                }
            }
        }
        for (int y = by0; y <= by1; ++y) {
            for (int x = bx0; x <= bx1; ++x) {
                size_t i = static_cast<size_t>(y * fb.w + x);
                if (line[i]) fb.color[i] = ink;
            }
        }
    }
    // Dark outline around the hand and item.
    const Rgb outline = MixRgb(MakeRgb(14, 12, 22), map.pal.fog, 0.1f);
    const int r = fb.h >= 300 ? 2 : 1;
    // Grow the coverage by r in x, then in y (a square dilation in two cheap passes), inside the bounding box.
    const int x0 = std::max(0, bx0 - r), x1 = std::min(fb.w - 1, bx1 + r);
    const int y0 = std::max(0, by0 - r), y1 = std::min(fb.h - 1, by1 + r);
    const int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
    std::vector<uint8_t> grow(static_cast<size_t>(bw * bh), 0), grow2(static_cast<size_t>(bw * bh), 0);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            bool any = false;
            for (int dx = -r; dx <= r && !any; ++dx) {
                int xx = x + dx;
                any = xx >= 0 && xx < fb.w && fb.mask[static_cast<size_t>(y * fb.w + xx)] != 0;
            }
            grow[static_cast<size_t>((y - y0) * bw + (x - x0))] = any;
        }
    }
    for (int y = 0; y < bh; ++y) {
        for (int x = 0; x < bw; ++x) {
            bool any = false;
            for (int dy = -r; dy <= r && !any; ++dy) {
                int yy = y + dy;
                any = yy >= 0 && yy < bh && grow[static_cast<size_t>(yy * bw + x)] != 0;
            }
            grow2[static_cast<size_t>(y * bw + x)] = any;
        }
    }
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            size_t i = static_cast<size_t>(y * fb.w + x);
            if (!fb.mask[i] && grow2[static_cast<size_t>((y - y0) * bw + (x - x0))]) fb.color[i] = outline;
        }
    }
    // Smoke and flame go over the ink, with no outline of their own.
    gather(Layer::Smoke, [&](int, int, size_t idx, const Sheet& g) { fb.color[idx] = MixRgb(fb.color[idx], g.c, g.a); });
    if (vp.glint > 0.02f && mesh.hasGlint && mesh.glint.z > 0.02f) {
        float sx = vb.cx + mesh.glint.x / mesh.glint.z * vb.f, sy = vb.cy - mesh.glint.y / mesh.glint.z * vb.f;
        DrawGlint(fb, sx, sy, vp.glint * static_cast<float>(fb.h) * 0.06f);
    }
}

// Black and white with a little extra contrast, for mono maps. The held item is drawn after, in colour.
void MonoRows(Framebuffer& fb, int y0, int y1) {
    for (int y = y0; y < y1; ++y) {
        for (int x = 0; x < fb.w; ++x) {
            Rgb& c = fb.color[static_cast<size_t>(y * fb.w + x)];
            float g = static_cast<float>(Luma(c)) / 255.0f;
            g = Clamp((g - 0.5f) * 1.35f + 0.5f, 0.0f, 1.0f);
            int v = static_cast<int>(g * 255.0f + 0.5f);
            c = MakeRgb(v, v, v);
        }
    }
}

// Thin streaks flying out from where you're heading, only when you're fast.
void DrawSpeedLines(const Map& map, const ViewBasis& vb, const SceneView& view, Framebuffer& fb) {
    const bool light = Luma(map.pal.fog) > 200;
    const Rgb ink = light ? MakeRgb(70, 70, 80) : MakeRgb(255, 255, 255);
    // Vanishing point of the velocity, kept on screen.
    Vec3 v = view.velocity;
    Vec3 dv{Dot(v, vb.right), Dot(v, vb.up), Dot(v, vb.fwd)};
    float px = vb.cx, py = vb.cy;
    if (dv.z > 0.2f * Length(v)) {
        px = vb.cx + dv.x / dv.z * vb.f;
        py = vb.cy - dv.y / dv.z * vb.f;
    }
    px = Clamp(px, static_cast<float>(fb.w) * 0.2f, static_cast<float>(fb.w) * 0.8f);
    py = Clamp(py, static_cast<float>(fb.h) * 0.2f, static_cast<float>(fb.h) * 0.8f);
    const float half = 0.5f * std::sqrt(static_cast<float>(fb.w * fb.w + fb.h * fb.h));
    const int n = 26;
    for (int i = 0; i < n; ++i) {
        uint32_t h = Hash(i, 3, 17);
        float ang = static_cast<float>(h & 1023) / 1024.0f * 2 * kPi;
        float phase = static_cast<float>((h >> 10) & 1023) / 1024.0f;
        float rate = 1.4f + static_cast<float>((h >> 20) & 255) / 255.0f;
        float t = Fract(view.time * rate + phase);
        float r0 = (0.42f + 0.7f * t) * half;
        float len = (0.06f + 0.22f * t) * half * view.speedFx;
        float a = view.speedFx * (light ? 0.35f : 0.28f) * std::sin(t * kPi);
        float dx = std::cos(ang), dy = std::sin(ang);
        int steps = static_cast<int>(len);
        for (int k = 0; k < steps; ++k) {
            int x = static_cast<int>(px + dx * (r0 + static_cast<float>(k)));
            int y = static_cast<int>(py + dy * (r0 + static_cast<float>(k)));
            if (x < 0 || y < 0 || x >= fb.w || y >= fb.h) break;
            Rgb& c = fb.color[static_cast<size_t>(y * fb.w + x)];
            float fade = std::sin(static_cast<float>(k) / static_cast<float>(std::max(1, steps)) * kPi);
            c = MixRgb(c, ink, a * fade);
        }
    }
}

// ---------------------------------------------------------------- HUD helpers

void Fill(Framebuffer& fb, int x0, int y0, int x1, int y1, Rgb c) {
    x0 = std::max(0, x0);
    y0 = std::max(0, y0);
    x1 = std::min(fb.w, x1);
    y1 = std::min(fb.h, y1);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) fb.color[static_cast<size_t>(y * fb.w + x)] = c;
    }
}

}  // namespace

void Framebuffer::Resize(int width, int height) {
    w = width;
    h = height;
    size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
    color.assign(n, 0);
    depth.assign(n, 0.0f);
    mask.assign(n, 0);
}

void RenderScene(const Map& map, const SceneView& view, Framebuffer& fb) {
    std::fill(fb.depth.begin(), fb.depth.end(), 0.0f);
    std::fill(fb.mask.begin(), fb.mask.end(), uint8_t{0});
    const ViewBasis vb = MakeBasis(view.cam, fb.w, fb.h);
    // The world in horizontal bands, several at once: each band only writes its own rows.
    const int pixels = fb.w * fb.h;
    const int threads = pixels < 60000 ? 1 : static_cast<int>(std::clamp(std::thread::hardware_concurrency(), 1u, 8u));
    const int bands = threads == 1 ? 1 : threads * 2;
    std::atomic<int> next{0};
    auto work = [&] {
        for (int b = next.fetch_add(1); b < bands; b = next.fetch_add(1)) {
            ViewBasis band = vb;
            band.y0 = fb.h * b / bands;
            band.y1 = fb.h * (b + 1) / bands;
            DrawSky(map, band, fb);
            DrawWorld(map, band, fb);
            if (view.ghost) DrawGhost(map, band, view.ghostOrigin, fb);
            if (map.pal.mono) MonoRows(fb, band.y0, band.y1);
        }
    };
    if (threads == 1) {
        work();
    } else {
        std::vector<std::thread> pool;
        for (int i = 1; i < threads; ++i) pool.emplace_back(work);
        work();
        for (std::thread& t : pool) t.join();
    }
    if (view.speedFx > 0.01f) DrawSpeedLines(map, vb, view, fb);
    if (view.viewmodel) DrawViewmodel(map, view.vm, fb);
}

int TextWidth(std::string_view s, int scale) {
    return s.empty() ? 0 : static_cast<int>(s.size()) * 6 * scale - scale;
}

void DrawText(Framebuffer& fb, int x, int y, std::string_view s, Rgb color, int scale, bool shadow, Rgb shadowColor) {
    const Rgb shade = shadowColor;
    for (int pass = shadow ? 0 : 1; pass < 2; ++pass) {
        int off = pass == 0 ? std::max(1, scale / 2) : 0;
        Rgb c = pass == 0 ? shade : color;
        int cx = x;
        for (char ch : s) {
            const Glyph* g = FindGlyph(ch);
            if (g) {
                for (int row = 0; row < 7; ++row) {
                    for (int col = 0; col < 5; ++col) {
                        if (g->rows[row][col] != '#') continue;
                        Fill(fb, cx + col * scale + off, y + row * scale + off, cx + (col + 1) * scale + off,
                             y + (row + 1) * scale + off, c);
                    }
                }
            }
            cx += 6 * scale;
        }
    }
}

int HudTextScale(const Framebuffer& fb, int size) {
    int base = std::max(1, (fb.h + 100) / 400);
    return size >= 3 ? base * 4 : (size == 2 ? base * 2 : base);
}

void DrawHud(const Hud& hud, Framebuffer& fb, bool textAsPixels) {
    const int W = fb.w, H = fb.h;
    if (hud.dim > 0) {
        for (Rgb& c : fb.color) c = ScaleRgb(c, 1.0f - hud.dim);
    }
    const int t = std::max(1, H / 180);
    if (hud.crosshair && hud.clean) {
        // A small dot with a soft outline.
        int cx = W / 2, cy = H / 2, r = std::max(1, H / 300);
        Rgb edge = hud.lightBg ? MakeRgb(120, 120, 126) : MakeRgb(16, 12, 24);
        Rgb dot = hud.lightBg ? MakeRgb(40, 40, 46) : MakeRgb(240, 240, 244);
        Fill(fb, cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1, edge);
        Fill(fb, cx - r, cy - r, cx + r, cy + r, dot);
    } else if (hud.crosshair) {
        int cx = W / 2, cy = H / 2;
        Fill(fb, cx - t, cy - t, cx + t + 1, cy + t + 1, MakeRgb(16, 12, 24));
        Fill(fb, cx, cy, cx + 1, cy + 1, MakeRgb(255, 255, 255));
        if (t > 1) Fill(fb, cx - t / 2, cy - t / 2, cx + t / 2 + 1, cy + t / 2 + 1, MakeRgb(255, 255, 255));
    }
    if (hud.speedFrac >= 0) {
        int bw = W / 6, bh = std::max(2, t * 2), bx = (W - bw) / 2, by = H * 84 / 100;
        Fill(fb, bx - t, by - t, bx + bw + t, by + bh + t, MakeRgb(16, 12, 24));
        Fill(fb, bx, by, bx + static_cast<int>(static_cast<float>(bw) * Clamp(hud.speedFrac, 0, 1)), by + bh, hud.accent);
    }
    for (const HudDot& d : hud.dots) {
        int r = std::max(1, H / 200);
        int cx = static_cast<int>(d.x * static_cast<float>(W)), cy = static_cast<int>(d.y * static_cast<float>(H));
        for (int y = -r; y <= r; ++y) {
            for (int x = -r; x <= r; ++x) {
                if (x * x + y * y <= r * r + r) Fill(fb, cx + x, cy + y, cx + x + 1, cy + y + 1, d.color);
            }
        }
    }
    if (hud.logo) {
        int scale = std::max(2, std::min(H / 28, W / 40));
        const char* word = "SURF";
        int w = TextWidth(word, scale);
        int x = (W - w) / 2, y = static_cast<int>(hud.logoY * static_cast<float>(H)) - scale * 7 / 2;
        DrawText(fb, x + scale, y + scale, word, hud.mono ? MakeRgb(20, 20, 20) : MakeRgb(240, 70, 190), scale, false);
        DrawText(fb, x - scale / 2, y - scale / 2, word, hud.mono ? MakeRgb(150, 150, 150) : MakeRgb(90, 225, 230), scale, false);
        DrawText(fb, x, y, word, MakeRgb(250, 248, 255), scale, false);
        // Slice lines through the logo.
        for (int yy = y; yy < y + 7 * scale; yy += std::max(2, scale)) {
            for (int xx = x - scale; xx < x + w + scale; ++xx) {
                if (xx >= 0 && xx < W && yy >= 0 && yy < H) {
                    Rgb& c = fb.color[static_cast<size_t>(yy * W + xx)];
                    c = ScaleRgb(c, 0.72f);
                }
            }
        }
    }
    if (!textAsPixels) return;
    for (const HudText& ht : hud.texts) {
        int scale = HudTextScale(fb, ht.size);
        // Centred text wider than the screen (a small window) wraps at spaces.
        std::vector<std::string> lines;
        const int maxW = W - 2 * std::max(4, W / 30);
        if (ht.align == 0 && TextWidth(ht.text, scale) > maxW) {
            std::string cur;
            size_t i = 0;
            while (i < ht.text.size()) {
                size_t j = ht.text.find(' ', i);
                if (j == std::string::npos) j = ht.text.size();
                std::string word = ht.text.substr(i, j - i);
                i = j + 1;
                if (word.empty()) continue;
                std::string next = cur.empty() ? word : cur + " " + word;
                if (!cur.empty() && TextWidth(next, scale) > maxW) {
                    lines.push_back(cur);
                    cur = word;
                } else {
                    cur = next;
                }
            }
            if (!cur.empty()) lines.push_back(cur);
        } else {
            lines.push_back(ht.text);
        }
        int y = static_cast<int>(ht.y * static_cast<float>(H)) - 7 * scale / 2;
        for (const std::string& line : lines) {
            int w = TextWidth(line, scale);
            int x = static_cast<int>(ht.x * static_cast<float>(W));
            if (ht.align == 0) x -= w / 2;
            if (ht.align > 0) x -= w;
            DrawText(fb, x, y, line, ht.color, scale, true, hud.lightBg ? MakeRgb(248, 248, 246) : MakeRgb(10, 8, 18));
            y += 9 * scale;
        }
    }
}

void PostProcess(Framebuffer& fb, bool dither) {
    if (!dither) return;
    static const int kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    for (int y = 0; y < fb.h; ++y) {
        for (int x = 0; x < fb.w; ++x) {
            Rgb& c = fb.color[static_cast<size_t>(y * fb.w + x)];
            int d = kBayer[y & 3][x & 3] - 8;  // -8..7
            auto q = [d](int v) {
                v += d;
                v = (v + 4) & ~7;
                return std::min(255, std::max(0, v));
            };
            c = MakeRgb(q(R(c)), q(G(c)), q(B(c)));
        }
    }
}

std::string ItemName(ItemKind k, Finish f) {
    static const char* const kItem[] = {"BUTTERFLY KNIFE", "KARAMBIT", "BAYONET",     "FLIP KNIFE",     "GUT KNIFE",
                                         "BOWIE KNIFE",     "FALCHION", "STILETTO",    "TALON KNIFE",    "SKELETON KNIFE",
                                         "NAVAJA",          "KUKRI",    "TANTO",       "PUSH DAGGER",
                                        "POUCH TIN",       "BOX MOD",  "POD VAPE",    "E-RIG",          "BONG",
                                        "FLIP LIGHTER",    "GLASS PIPE"};
    static const char* const kFinish[] = {"FADE",     "NEBULA",   "DAMASCUS", "CASE HARDENED", "SPIDERWEB", "TIGER STRIPE",
                                          "BLACKOUT", "SAPPHIRE", "MARBLE",   "CHROME",        "GOLD",      "OIL SLICK",
                                          "EMERALD",  "RUBY",     "LAVA",     "CARBON",        "ARCTIC"};
    static_assert(std::size(kItem) == static_cast<size_t>(ItemKind::Count));
    static_assert(std::size(kFinish) == static_cast<size_t>(Finish::Count));
    size_t ki = std::min(static_cast<size_t>(k), std::size(kItem) - 1);
    size_t fi = std::min(static_cast<size_t>(f), std::size(kFinish) - 1);
    return std::string(kItem[ki]) + " / " + kFinish[fi];
}

}  // namespace surf
