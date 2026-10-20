#pragma once
// =============================================================================
//  Effects.h  (GROUP FILE)
//  Visual feedback: particle bursts, expanding shockwave rings, floating text,
//  screen shake and screen flashes. Agents and the World call these whenever
//  something important happens so every event has a visible cue.
// =============================================================================
#include "raylib.h"
#include <vector>

struct Particle {
    Vector2 position;
    Vector2 velocity;    // pixels per second
    Color color;
    float size;
    float life;          // seconds left
    float maxLife;
};

struct Shockwave {
    Vector2 position;
    Color color;
    float maxRadius;
    float thickness;
    float life;
    float maxLife;
};

struct FloatingText {
    Vector2 position;
    char text[64];
    Color color;
    float size;
    float life;
    float maxLife;
};

class Effects {
public:
    Effects();

    void burst(Vector2 position, Color color, int count, float speed, float size, float life);
    void ring(Vector2 position, Color color, float maxRadius, float life, float thickness = 3.0f);
    void text(Vector2 position, const char* message, Color color, float size = 20.0f, float life = 1.4f);
    void shake(float strength);
    void flash(Color color, float duration);

    void update(float dt);
    void draw() const;              // particles, rings and floating text (world space)
    void drawScreenFlash() const;   // full-screen color flash
    Vector2 shakeOffset() const;    // added to the camera for screen shake
    void clear();

private:
    std::vector<Particle> particles;
    std::vector<Shockwave> rings;
    std::vector<FloatingText> texts;
    float shakeTime;
    float shakeStrength;
    Color flashColor;
    float flashTime;
    float flashMax;
};
