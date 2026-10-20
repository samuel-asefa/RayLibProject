#pragma once
// =============================================================================
//  Config.h  (GROUP FILE)
//  Every tunable rule and number of the simulation lives in this one file, so
//  the world can be read, explained and balanced in one place.
// =============================================================================
#include "raylib.h"
#include "raymath.h"
#include <cstdlib>
#include <cmath>

// ---- Names shown on screen (put your names here) ----------------------------
const char* const PARTNER1_NAME = "Partner 1";   // owns the Wanderer agent
const char* const PARTNER2_NAME = "Partner 2";   // owns the Sensor agent

// ---- Screen layout ----------------------------------------------------------
const int SCREEN_WIDTH  = 1600;   // virtual canvas, scaled to fit any window size
const int SCREEN_HEIGHT = 900;

// The arena is where the agents live. The HUD sidebar sits to its right.
const float ARENA_X = 16.0f;
const float ARENA_Y = 16.0f;
const float ARENA_W = 1228.0f;
const float ARENA_H = 868.0f;

// ---- Time -------------------------------------------------------------------
const float SIM_DT          = 1.0f / 60.0f;  // one physics step = 1/60 of a second
const float ROUND_DURATION  = 25.0f;         // seconds of foraging per generation
const float REPORT_DURATION = 10.0f;         // seconds for the end-of-round report

// The end-of-round report is a timeline. Each step happens at these seconds.
const float REPORT_T_HYBRIDS   = 1.0f;   // show which pairs roll for hybridization
const float REPORT_T_BIRTH     = 2.2f;   // successful hybrids are born
const float REPORT_T_RANKING   = 3.2f;   // reveal the ranking
const float REPORT_T_ELIMINATE = 4.4f;   // remove one or two agents
const float REPORT_T_EVOLVE    = 6.0f;   // top 3 evolve, best survivors may reproduce
const float REPORT_T_NEXT      = 8.4f;   // countdown to the next generation

// ---- Population -------------------------------------------------------------
const int START_WANDERERS = 5;
const int START_SENSORS   = 5;
const int MIN_POPULATION  = 8;    // if fewer agents survive, the best survivors reproduce
const int MIN_SPECIES_SIZE = 2;   // an "endangered" Wanderer/Sensor species gets a child from its best member
const int MAX_POPULATION  = 14;
const int MAX_HYBRIDS     = 3;

// ---- Food -------------------------------------------------------------------
const int   START_FOOD          = 36;
const int   MAX_FOOD_ON_MAP     = 60;
const float FOOD_SPAWN_INTERVAL = 0.40f;  // time-based counter: new food every 0.4 s
const float FOOD_PATCH_CHANCE   = 0.45f;  // chance new food grows inside a "food patch"
const int   FOOD_PATCHES        = 3;      // patches move to new spots every round
const float FOOD_RADIUS         = 6.0f;

// ---- Natural selection ------------------------------------------------------
const int   MAX_ELIMINATIONS = 2;    // "one or two agents are removed each round"
const int   STARVATION_FOOD  = 3;    // ate fewer than this = starving
// The top 3 each evolve ONE gene. The fraction is how much of the remaining gap
// to that gene's limit they close, so upgrades shrink as a gene gets close to
// its limit and stats can never explode.
const float EVOLVE_GOLD   = 0.40f;
const float EVOLVE_SILVER = 0.28f;
const float EVOLVE_BRONZE = 0.18f;
const float OFFSPRING_MUTATION = 0.06f;   // children copy a parent's genes +/- 6%

// ---- Hybridization ----------------------------------------------------------
const float HYBRID_RANGE  = 150.0f;   // a Wanderer and a Sensor this close when time is up...
const float HYBRID_CHANCE = 0.50f;    // ...have a 50% chance to produce a Hybrid

// ---- Agent body -------------------------------------------------------------
const float AGENT_RADIUS = 18.0f;     // ground ring radius (also used for touching food)
const float SPRITE_SIZE  = 62.0f;     // sprite height in pixels at level 0

// ---- Species ----------------------------------------------------------------
enum Species { SPECIES_WANDERER = 0, SPECIES_SENSOR = 1, SPECIES_HYBRID = 2, SPECIES_COUNT = 3 };

// ---- Colors (each species keeps ONE color everywhere: rings, HUD, graph) ---
const Color COLOR_WANDERER = { 64, 214, 255, 255 };   // cyan
const Color COLOR_SENSOR   = { 255, 158, 48, 255 };   // orange
const Color COLOR_HYBRID   = { 198, 104, 255, 255 };  // violet
const Color COLOR_FOOD     = { 150, 255, 120, 255 };  // green energy
const Color COLOR_GOLD     = { 255, 208, 72, 255 };
const Color COLOR_SILVER   = { 196, 208, 226, 255 };
const Color COLOR_BRONZE   = { 222, 142, 92, 255 };
const Color COLOR_DANGER   = { 255, 72, 92, 255 };
const Color COLOR_EVOLVE   = { 92, 255, 168, 255 };
const Color COLOR_BG       = { 7, 9, 17, 255 };
const Color COLOR_ARENA    = { 12, 16, 29, 255 };
const Color COLOR_PANEL    = { 15, 20, 36, 236 };
const Color COLOR_TEXT     = { 226, 233, 246, 255 };
const Color COLOR_MUTED    = { 128, 140, 168, 255 };

// ---- Small helpers ----------------------------------------------------------
inline float RandFloat(float min, float max) {
    return min + (max - min) * ((float)rand() / (float)RAND_MAX);
}

inline bool Chance(float probability) { return RandFloat(0.0f, 1.0f) < probability; }

inline Rectangle ArenaRect() {
    Rectangle r = { ARENA_X, ARENA_Y, ARENA_W, ARENA_H };
    return r;
}

// Same as Nature of Code's limit(): shorten a vector if it is longer than max.
inline Vector2 Limit(Vector2 v, float max) {
    float length = Vector2Length(v);
    if (length > max && length > 0.0f) return Vector2Scale(v, max / length);
    return v;
}

inline float WrapAngle(float a) {          // any angle -> 0..2PI
    a = fmodf(a, 2.0f * PI);
    if (a < 0.0f) a += 2.0f * PI;
    return a;
}

inline float WrapPi(float a) {             // any angle -> -PI..PI
    return WrapAngle(a + PI) - PI;
}

inline float EaseOutCubic(float t) { t = 1.0f - t; return 1.0f - t * t * t; }

inline float EaseOutBack(float t) {        // overshoots a little, then settles (a "pop")
    const float c1 = 1.70158f, c3 = c1 + 1.0f;
    float u = t - 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}

inline Color LerpColor(Color a, Color b, float t) {
    Color c = {
        (unsigned char)(a.r + (b.r - a.r) * t),
        (unsigned char)(a.g + (b.g - a.g) * t),
        (unsigned char)(a.b + (b.b - a.b) * t),
        (unsigned char)(a.a + (b.a - a.a) * t)
    };
    return c;
}

inline Color SpeciesColor(Species s) {
    if (s == SPECIES_WANDERER) return COLOR_WANDERER;
    if (s == SPECIES_SENSOR) return COLOR_SENSOR;
    return COLOR_HYBRID;
}

inline const char* SpeciesName(Species s) {
    if (s == SPECIES_WANDERER) return "Wanderer";
    if (s == SPECIES_SENSOR) return "Sensor";
    return "Hybrid";
}

inline const char* SpeciesPlural(Species s) {
    if (s == SPECIES_WANDERER) return "WANDERERS";
    if (s == SPECIES_SENSOR) return "SENSORS";
    return "HYBRIDS";
}

inline char SpeciesLetter(Species s) {
    if (s == SPECIES_WANDERER) return 'W';
    if (s == SPECIES_SENSOR) return 'S';
    return 'H';
}
