#pragma once

#include "../engine/math.hpp"

#include <cstdint>

namespace lr {

struct Player {
    Body body;
    float prevX = 0.0f;
    float prevY = 0.0f;
    float coyote = 0.0f;
    float buffer = 0.0f;
    float animTime = 0.0f;
    float invulnTimer = 0.0f;
    int facing = 1; // 1 = right, -1 = left
    bool wasOnGround = false;

    void reset(float x, float y) {
        body.x = x;
        body.y = y;
        body.w = 12.0f;
        body.h = 15.0f;
        body.vx = 0.0f;
        body.vy = 0.0f;
        body.onGround = false;
        prevX = x;
        prevY = y;
        coyote = 0.0f;
        buffer = 0.0f;
        animTime = 0.0f;
        invulnTimer = 0.0f;
        facing = 1;
        wasOnGround = false;
    }
};

struct Coin {
    Body body;
    float phase = 0.0f;
    bool dead = false;
};

struct Enemy {
    Body body;
    float dir = -1.0f;
    float speed = 34.0f;
    float animTime = 0.0f;
    bool dead = false;
};

struct Spike {
    Body body; // forgiving inner hitbox
    float drawX = 0.0f;
    float drawY = 0.0f;
};

struct Checkpoint {
    Body body;
    float spawnX = 0.0f;
    float spawnY = 0.0f;
    bool active = false;
};

struct Finish {
    Body body;
};

struct Particle {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float life = 0.0f;
    float maxLife = 0.3f;
    int size = 2;
    uint32_t color = 0x00FFFFFFu;
    bool gravity = false;
};

struct Camera {
    float x = 0.0f;
    float y = 0.0f;
    float shakeTimer = 0.0f;
    float shakeMag = 0.0f;

    void reset() {
        x = 0.0f;
        y = 0.0f;
        shakeTimer = 0.0f;
        shakeMag = 0.0f;
    }

    void addShake(float mag, float duration) {
        if (mag > shakeMag || shakeTimer <= 0.0f) {
            shakeMag = mag;
        }
        if (duration > shakeTimer) {
            shakeTimer = duration;
        }
    }
};

} // namespace lr
