#pragma once
// 2D 向量：位置、速度、方向都用它
#include <cmath>

constexpr float PI = 3.14159265f;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}

    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2 operator/(float s) const { return {x / s, y / s}; }
    Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(Vec2 o) { x -= o.x; y -= o.y; return *this; }
    Vec2& operator*=(float s) { x *= s; y *= s; return *this; }

    float lengthSq() const { return x * x + y * y; }
    float length() const { return std::sqrt(lengthSq()); }
    // 長度為 0 時回傳 (0,0)，避免除以 0
    Vec2 normalized() const {
        float len = length();
        return len > 1e-6f ? Vec2{x / len, y / len} : Vec2{0.0f, 0.0f};
    }
};

inline float dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline float distSq(Vec2 a, Vec2 b) { return (a - b).lengthSq(); }
inline float dist(Vec2 a, Vec2 b) { return (a - b).length(); }
inline Vec2 fromAngle(float a) { return {std::cos(a), std::sin(a)}; }
inline float angleOf(Vec2 v) { return std::atan2(v.y, v.x); }
inline Vec2 rotate(Vec2 v, float a) {
    float c = std::cos(a), s = std::sin(a);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}
