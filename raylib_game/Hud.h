#pragma once
// =============================================================================
//  Hud.h  (GROUP FILE)
//  Text/panel helpers (ui::) and the heads-up display: generation timer,
//  species battle scoreboard, leaderboard, history graph, event feed,
//  agent inspector, end-of-round report and the help legend.
// =============================================================================
#include "raylib.h"

class World;

// Display-only settings. None of these control the agents; the simulation is
// fully autonomous. They only change what is shown on screen.
struct ViewSettings {
    bool  paused;
    int   speed;            // 1x, 2x, 4x or 8x simulation speed
    bool  showVectors;      // draw steering vectors (velocity, desired, steering, wander circle)
    bool  rotateSprites;    // sprite fully rotates to its heading instead of standing upright
    bool  showHelp;         // legend that explains every visual cue
    bool  muted;
    int   selectedId;       // agent shown in the inspector (-1 = none)
    float appTime;          // seconds since the program started (intro card)

    ViewSettings() : paused(false), speed(1), showVectors(false), rotateSprites(false),
                     showHelp(false), muted(false), selectedId(-1), appTime(0.0f) {}
};

namespace ui {
    extern Font font;
    void  loadFont(const char* path);
    void  unloadFont();
    float measure(const char* text, float size);
    void  text(const char* text, float x, float y, float size, Color color);
    void  textCentered(const char* text, float centerX, float y, float size, Color color);
    void  textRight(const char* text, float rightX, float y, float size, Color color);
    void  roundRect(Rectangle r, float radius, Color color);
    void  roundRectLines(Rectangle r, float radius, float thickness, Color color);
    void  panel(Rectangle r, Color accent);
    void  bar(Rectangle r, float fraction, Color fill);
    void  triangle(Vector2 a, Vector2 b, Vector2 c, Color color);   // any vertex order
    void  diamond(Vector2 center, float radius, Color color);
    void  dashedLine(Vector2 a, Vector2 b, float dash, float gap, float thickness, Color color, float offset);
}

void DrawHud(const World& world, const ViewSettings& view);
