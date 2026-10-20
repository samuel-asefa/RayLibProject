#include "Effects.h"
#include "Config.h"
#include "Hud.h"
#include <cstdio>

const size_t MAX_PARTICLES = 2500;

Effects::Effects() {
    shakeTime = 0.0f;
    shakeStrength = 0.0f;
    flashColor = BLANK;
    flashTime = 0.0f;
    flashMax = 1.0f;
}

// A burst of particles flying out in random directions.
void Effects::burst(Vector2 position, Color color, int count, float speed, float size, float life) {
    for (int i = 0; i < count && particles.size() < MAX_PARTICLES; i++) {
        float angle = RandFloat(0.0f, 2.0f * PI);
        float s = speed * RandFloat(0.35f, 1.0f);
        Particle p;
        p.position = position;
        p.velocity = { cosf(angle) * s, sinf(angle) * s };
        p.color = color;
        p.size = size * RandFloat(0.6f, 1.2f);
        p.maxLife = life * RandFloat(0.7f, 1.2f);
        p.life = p.maxLife;
        particles.push_back(p);
    }
}

void Effects::ring(Vector2 position, Color color, float maxRadius, float life, float thickness) {
    Shockwave r;
    r.position = position;
    r.color = color;
    r.maxRadius = maxRadius;
    r.thickness = thickness;
    r.maxLife = life;
    r.life = life;
    rings.push_back(r);
}

void Effects::text(Vector2 position, const char* message, Color color, float size, float life) {
    FloatingText t;
    t.position = position;
    snprintf(t.text, sizeof(t.text), "%s", message);
    t.color = color;
    t.size = size;
    t.maxLife = life;
    t.life = life;
    texts.push_back(t);
}

void Effects::shake(float strength) {
    if (strength > shakeStrength || shakeTime <= 0.0f) shakeStrength = strength;
    shakeTime = 0.35f;
}

void Effects::flash(Color color, float duration) {
    flashColor = color;
    flashTime = duration;
    flashMax = duration;
}

void Effects::update(float dt) {
    // Particles slow down (drag) and fade out. Dead ones are swapped with the
    // last element and popped, which is faster than erasing from the middle.
    for (size_t i = 0; i < particles.size();) {
        Particle& p = particles[i];
        p.life -= dt;
        if (p.life <= 0.0f) {
            particles[i] = particles.back();
            particles.pop_back();
            continue;
        }
        p.position = Vector2Add(p.position, Vector2Scale(p.velocity, dt));
        p.velocity = Vector2Scale(p.velocity, 1.0f - 2.8f * dt);
        i++;
    }

    for (size_t i = 0; i < rings.size();) {
        rings[i].life -= dt;
        if (rings[i].life <= 0.0f) { rings[i] = rings.back(); rings.pop_back(); continue; }
        i++;
    }

    for (size_t i = 0; i < texts.size();) {
        FloatingText& t = texts[i];
        t.life -= dt;
        if (t.life <= 0.0f) { texts[i] = texts.back(); texts.pop_back(); continue; }
        float age = 1.0f - t.life / t.maxLife;
        t.position.y -= (46.0f * (1.0f - age)) * dt;   // rise, slowing down
        i++;
    }

    if (shakeTime > 0.0f) shakeTime -= dt;
    if (flashTime > 0.0f) flashTime -= dt;
}

void Effects::draw() const {
    // Additive blending makes overlapping particles glow like light.
    BeginBlendMode(BLEND_ADDITIVE);
    for (size_t i = 0; i < particles.size(); i++) {
        const Particle& p = particles[i];
        float t = p.life / p.maxLife;
        DrawCircleV(p.position, p.size * (0.4f + 0.6f * t), Fade(p.color, t));
    }
    for (size_t i = 0; i < rings.size(); i++) {
        const Shockwave& r = rings[i];
        float age = 1.0f - r.life / r.maxLife;
        float radius = r.maxRadius * EaseOutCubic(age);
        float thick = r.thickness * (1.0f - age) + 0.5f;
        DrawRing(r.position, fmaxf(0.0f, radius - thick), radius, 0.0f, 360.0f, 48, Fade(r.color, 1.0f - age));
    }
    EndBlendMode();

    for (size_t i = 0; i < texts.size(); i++) {
        const FloatingText& t = texts[i];
        float age = 1.0f - t.life / t.maxLife;
        float pop = EaseOutBack(fminf(age * 6.0f, 1.0f));        // quick "pop" when it appears
        float alpha = age < 0.6f ? 1.0f : 1.0f - (age - 0.6f) / 0.4f;
        float size = t.size * (0.6f + 0.4f * pop);
        float width = ui::measure(t.text, size);
        // keep the text inside the arena
        float x = Clamp(t.position.x - width / 2, ARENA_X + 6.0f, ARENA_X + ARENA_W - width - 6.0f);
        float y = Clamp(t.position.y, ARENA_Y + 6.0f, ARENA_Y + ARENA_H - size - 6.0f);
        ui::text(t.text, x + 1.5f, y + 1.5f, size, Fade(BLACK, 0.7f * alpha));
        ui::text(t.text, x, y, size, Fade(t.color, alpha));
    }
}

void Effects::drawScreenFlash() const {
    if (flashTime <= 0.0f) return;
    float t = flashTime / flashMax;
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(flashColor, 0.22f * t * t));
}

Vector2 Effects::shakeOffset() const {
    if (shakeTime <= 0.0f) return Vector2Zero();
    float s = shakeStrength * (shakeTime / 0.35f);
    return Vector2{ RandFloat(-s, s), RandFloat(-s, s) };
}

void Effects::clear() {
    particles.clear();
    rings.clear();
    texts.clear();
}
