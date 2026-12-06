#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>

namespace vb {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}

    constexpr Vec2 operator+(Vec2 rhs) const { return {x + rhs.x, y + rhs.y}; }
    constexpr Vec2 operator-(Vec2 rhs) const { return {x - rhs.x, y - rhs.y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
    constexpr Vec2 operator/(float s) const { return {x / s, y / s}; }

    Vec2& operator+=(Vec2 rhs) {
        x += rhs.x;
        y += rhs.y;
        return *this;
    }
    Vec2& operator-=(Vec2 rhs) {
        x -= rhs.x;
        y -= rhs.y;
        return *this;
    }
    Vec2& operator*=(float s) {
        x *= s;
        y *= s;
        return *this;
    }

    float lengthSq() const { return x * x + y * y; }
    float length() const { return std::sqrt(lengthSq()); }

    Vec2 normalized() const {
        float len = length();
        if (len <= 1e-6f) {
            return {0.0f, 0.0f};
        }
        return {x / len, y / len};
    }

    static Vec2 fromAngle(float radians) {
        return {std::cos(radians), std::sin(radians)};
    }
};

inline float dot(Vec2 a, Vec2 b) {
    return a.x * b.x + a.y * b.y;
}

inline float angleOf(Vec2 v) {
    return std::atan2(v.y, v.x);
}

inline float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(v, hi));
}

inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

inline Vec2 lerpVec(Vec2 a, Vec2 b, float t) {
    return {lerpf(a.x, b.x, t), lerpf(a.y, b.y, t)};
}

struct Color {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;

    constexpr Color withAlpha(float alpha) const {
        return {r, g, b, alpha};
    }
};

inline Color lerpColor(Color c1, Color c2, float t) {
    return {
        lerpf(c1.r, c2.r, t),
        lerpf(c1.g, c2.g, t),
        lerpf(c1.b, c2.b, t),
        lerpf(c1.a, c2.a, t),
    };
}

class Rng {
public:
    explicit Rng(uint32_t seed = 0x5EED1234u) : engine_(seed) {}

    float range(float lo, float hi) {
        std::uniform_real_distribution<float> dist(lo, hi);
        return dist(engine_);
    }

    int rangeInt(int lo, int hi) {
        std::uniform_int_distribution<int> dist(lo, hi);
        return dist(engine_);
    }

    Vec2 unitCircle() {
        return Vec2::fromAngle(range(0.0f, kTwoPi));
    }

private:
    std::mt19937 engine_;
};

} // namespace vb
