#pragma once

#include <cmath>

namespace lr {

constexpr int SCREEN_W = 320;
constexpr int SCREEN_H = 180;
constexpr int TILE = 16;
constexpr double PHYSICS_STEP = 1.0 / 120.0;
constexpr double MAX_FRAME_DT = 0.25;
constexpr double PI = 3.14159265358979323846;

template <typename T>
inline T clampVal(T v, T lo, T hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

struct Body {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    bool onGround = false;
};

inline bool overlap(const Body& a, const Body& b) {
    return a.x < b.x + b.w && a.x + a.w > b.x &&
           a.y < b.y + b.h && a.y + a.h > b.y;
}

} // namespace lr
