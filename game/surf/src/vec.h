// This file is part of Skaar. GPLv2 or later.
// SURF: small vector math. World units are Q3/Source units (1 unit ~ 1 inch), Z up.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace surf {

constexpr float kPi = 3.14159265358979f;
constexpr float kDeg = kPi / 180.0f;

struct Vec3 {
    float x = 0, y = 0, z = 0;
    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    constexpr Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    float& operator[](int i) { return i == 0 ? x : (i == 1 ? y : z); }
    float operator[](int i) const { return i == 0 ? x : (i == 1 ? y : z); }
};

inline constexpr float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline constexpr Vec3 Cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float Length(const Vec3& v) { return std::sqrt(Dot(v, v)); }
inline float Length2D(const Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y); }
inline Vec3 Normalize(const Vec3& v) {
    float l = Length(v);
    return l > 1e-12f ? v / l : Vec3{};
}
inline Vec3 Lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
inline Vec3 Min(const Vec3& a, const Vec3& b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
inline Vec3 Max(const Vec3& a, const Vec3& b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }
inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float Smoothstep(float a, float b, float x) {
    float t = Clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Row-major 3x3 rotation; columns are the basis vectors.
struct Mat3 {
    Vec3 c0{1, 0, 0}, c1{0, 1, 0}, c2{0, 0, 1};
    Vec3 operator*(const Vec3& v) const { return c0 * v.x + c1 * v.y + c2 * v.z; }
    Mat3 operator*(const Mat3& o) const { return {(*this) * o.c0, (*this) * o.c1, (*this) * o.c2}; }
    static Mat3 RotX(float a) {
        float c = std::cos(a), s = std::sin(a);
        return {{1, 0, 0}, {0, c, s}, {0, -s, c}};
    }
    static Mat3 RotY(float a) {
        float c = std::cos(a), s = std::sin(a);
        return {{c, 0, -s}, {0, 1, 0}, {s, 0, c}};
    }
    static Mat3 RotZ(float a) {
        float c = std::cos(a), s = std::sin(a);
        return {{c, s, 0}, {-s, c, 0}, {0, 0, 1}};
    }
};

// Packed 0xRRGGBB colors.
using Rgb = uint32_t;
constexpr Rgb MakeRgb(int r, int g, int b) {
    return (static_cast<Rgb>(r & 255) << 16) | (static_cast<Rgb>(g & 255) << 8) | static_cast<Rgb>(b & 255);
}
inline int R(Rgb c) { return static_cast<int>((c >> 16) & 255); }
inline int G(Rgb c) { return static_cast<int>((c >> 8) & 255); }
inline int B(Rgb c) { return static_cast<int>(c & 255); }
inline Rgb MixRgb(Rgb a, Rgb b, float t) {
    t = Clamp(t, 0.0f, 1.0f);
    auto m = [t](int x, int y) { return static_cast<int>(static_cast<float>(x) + (static_cast<float>(y - x)) * t + 0.5f); };
    return MakeRgb(m(R(a), R(b)), m(G(a), G(b)), m(B(a), B(b)));
}
inline int Luma(Rgb c) { return (R(c) * 299 + G(c) * 587 + B(c) * 114) / 1000; }
inline Rgb ScaleRgb(Rgb a, float s) {
    auto f = [s](int x) { return std::min(255, std::max(0, static_cast<int>(static_cast<float>(x) * s + 0.5f))); };
    return MakeRgb(f(R(a)), f(G(a)), f(B(a)));
}

// Small deterministic hash for procedural detail.
inline uint32_t Hash(int x, int y, int z = 0) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u +
                 static_cast<uint32_t>(z) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

}  // namespace surf
