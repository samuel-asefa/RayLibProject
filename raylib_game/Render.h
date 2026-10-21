#pragma once
// =============================================================================
//  Render.h  -  draws the harbor, capsules and boats (world coordinates).
//  Nothing here changes the simulation. Visual-only effects (wakes, ripples,
//  floating score text) live in the Visuals class and are driven by the
//  simulation's events.
// =============================================================================
#include "Simulation.h"
#include <vector>

struct WorldView {
    bool debug = false;
    int selectedBoat = -1;
    bool editMode = false;
    bool ghostVisible = false;
    bool ghostValid = false;
    Vector2 ghost = { 0, 0 };
    const char* ghostReason = 0;
    bool attract = false;          // title screen background (no labels)
};

class Visuals {
public:
    void reset();
    void onEvent(const Simulation& sim, const SimEvent& e);
    void update(const Simulation& sim, float simSeconds);   // simSeconds = 0 while paused
    void drawUnder() const;      // wakes and ripples (below the boats)
    void drawOver() const;       // floating text (above the boats)

private:
    struct Puff { Vector2 position; Vector2 drift; float age; float life; float size; };
    struct Ripple { Vector2 position; Color color; float age; float life; float radius; };
    struct FloatText { Vector2 position; char text[32]; Color color; float age; float life; float size; };
    struct Spark { Vector2 position; Vector2 velocity; Color color; float age; float life; float size; float drag; };
    struct Fireball { Vector2 position; float radius; float age; float life; };
    void burst(Vector2 at, Color color, int count, float speed, float size, float life, float drag = 2.5f, Vector2 bias = { 0, 0 });
    float random(float a, float b);
    std::vector<Spark> sparks;
    std::vector<Fireball> fireballs;
    unsigned int noise = 2463534242u;
    std::vector<Puff> puffs;
    std::vector<Ripple> ripples;
    std::vector<FloatText> texts;
    float emitClock[16];
};

void SetStrikerTexture(Texture2D texture);
void DrawWorld(const Simulation& sim, const Visuals& fx, const WorldView& view, float animTime);
void DrawBoatShape(Vector2 position, float heading, ControllerType type, float scale, float alpha, bool carrying);
void DrawCapsuleShape(Vector2 position, float angle, float scale, float alpha, float beacon);
