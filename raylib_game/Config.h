#pragma once
// =============================================================================
//  Config.h  -  TIDELINE: Autonomous Harbor Rescue
//  Every tuning value and rule lives here so the whole simulation can be read,
//  explained and balanced in one place. Both controllers use the SAME values.
// =============================================================================
#include "raylib.h"
#include "raymath.h"
#include <cmath>
#include <cstdint>

// ---- Names shown on screen (put your names here) ----------------------------
const char* const PARTNER1_NAME = "Partner 1";   // wrote STRIKER (X-wing with homing missiles)
const char* const PARTNER2_NAME = "Partner 2";   // wrote NAVIGATOR (planning controller)

// ---- Screen layout (a 1600x900 canvas that is scaled to fit the window) -----
const int   CANVAS_W  = 1600;
const int   CANVAS_H  = 900;
const float WORLD_W   = 1280.0f;     // harbor size in world units
const float WORLD_H   = 820.0f;
const float VIEW_X    = 12.0f;       // where the harbor sits on the canvas
const float VIEW_Y    = 68.0f;
const float SIDEBAR_X = 1304.0f;
const float SIDEBAR_W = 284.0f;

// ---- Units -------------------------------------------------------------------
const float METERS_PER_UNIT = 0.25f;                     // a 32-unit boat is 8 m long
const float KNOTS_PER_UNIT  = METERS_PER_UNIT / 0.5144f; // units per second -> knots

// ---- Time --------------------------------------------------------------------
const float SIM_DT          = 1.0f / 60.0f;   // fixed simulation step (seconds)
const float TRIAL_SECONDS   = 90.0f;          // length of a Trial round
const float SEASON_SECONDS  = 70.0f;          // length of a Training Season round
const float COUNTDOWN_SECONDS = 2.4f;         // start transition before a round

// ---- Boat (identical hull and engine for every controller) -------------------
const float BOAT_MAX_SPEED      = 80.0f;   // units/s (about 39 knots)
const float BOAT_REVERSE_SPEED  = 24.0f;
const float BOAT_ACCEL          = 46.0f;   // speeding up (units/s^2)
const float BOAT_BRAKE          = 70.0f;   // slowing down (water drag + throttle off)
const float BOAT_TURN_RATE      = 1.9f;    // radians/s at full speed
const float BOAT_MIN_TURN       = 0.5f;    // fraction of the turn rate available when nearly stopped
const float STEER_GAIN          = 2.4f;    // autopilot: rudder per radian of heading error
const float STEER_DAMPING       = 0.3f;    // autopilot: rudder taken off per rad/s already turning
const float RUDDER_RATE         = 3.2f;    // rudder travel per second (full lock to full lock in ~0.6 s)
const float HULL_LENGTH         = 32.0f;
const float HULL_WIDTH          = 13.0f;
const float HULL_CIRCLE_OFFSET  = 7.0f;    // the hull's collision shape is two circles,
const float HULL_CIRCLE_RADIUS  = 8.0f;    // one toward the bow and one toward the stern
const float BOAT_CLEARANCE      = 18.0f;   // how far planned routes stay from land
const float CRUISE_FRACTION     = 0.9f;    // planning assumes 90% of top speed

// ---- Pickup and delivery -----------------------------------------------------
const float PICKUP_RADIUS       = 20.0f;
const float PICKUP_MAX_SPEED    = 26.0f;   // must be this slow (ground speed) to collect
const float PICKUP_DWELL        = 0.6f;    // seconds of holding position to collect
const float DELIVERY_RADIUS     = 30.0f;
const float DELIVERY_MAX_SPEED  = 26.0f;
const float DELIVERY_DWELL      = 0.8f;

// ---- Scoring (the ONLY place the rules live) ---------------------------------
const int   POINTS_PER_DELIVERY = 100;
const int   COLLISION_PENALTY   = 20;
const float CONTACT_EPISODE_GAP = 0.6f;    // contact must clear this long before a new collision counts

// ---- Capsules ----------------------------------------------------------------
const int   CAPSULES_AT_START      = 10;
const float CAPSULE_SPAWN_INTERVAL = 5.0f; // a new capsule surfaces every 5 s (time based)
const int   CAPSULE_SCHEDULE_SIZE  = 28;   // capsules in the seeded schedule (10 + one every 5 s for 90 s)
const float CAPSULE_RADIUS         = 7.0f;
const float CAPSULE_CLEARANCE      = 30.0f;// minimum distance from land for a capsule
const float CAPSULE_SPACING        = 46.0f;// minimum distance between capsules

// ---- Sonar (identical stock equipment; Season can evolve it) -----------------
const float SONAR_RANGE         = 340.0f;
const float SONAR_PING_INTERVAL = 1.6f;
const float SONAR_WAVE_SPEED    = 420.0f;  // how fast a ping's wavefront expands
const float SONAR_CLOSE_RANGE   = 60.0f;   // anything this close is always noticed

// ---- Controllers -------------------------------------------------------------
const float STUCK_CHECK_INTERVAL = 1.5f;   // how often progress is measured
const float STUCK_MIN_PROGRESS   = 12.0f;  // moved less than this (and turned less than 35 deg) = stuck
const float RECOVERY_TIME        = 1.2f;   // seconds of reversing and turning
const float TARGET_BLACKLIST_TIME = 10.0f; // a target that got us stuck twice is skipped this long
const float PROGRESS_TIMEOUT     = 8.0f;   // no progress toward the goal for this long = stuck (catches orbiting)
const float NAV_REPLAN_INTERVAL  = 2.0f;
const float SWITCH_HYSTERESIS    = 0.85f;  // only switch if the new choice is 15% better
const float NAV_CELL             = 16.0f;  // navigation grid cell size
const float ROUTE_DEVIATION      = 70.0f;  // Navigator replans if pushed this far off its route

// ---- Training Season (the evolution rules from the assignment rubric) --------
const int   SEASON_CAPSULES_AT_START = 14;   // a fleet needs more capsules than a pair
const float SEASON_SPAWN_INTERVAL    = 3.0f;
const int   SEASON_SCHEDULE_SIZE     = 36;
const int   SEASON_STRIKERS        = 3;
const int   SEASON_NAVIGATORS    = 3;
const int   SEASON_MIN_FLEET     = 5;      // below this the best survivors reproduce
const int   SEASON_MAX_FLEET     = 8;      // one boat per berth
const int   SEASON_MAX_HYBRIDS   = 2;
const float SEASON_REPORT_SECONDS = 9.0f;
const float HYBRID_RANGE         = 240.0f; // a Striker and a Navigator this close at the horn...
const float HYBRID_CHANCE        = 0.6f;   // ...have a 60% chance to produce a Hybrid
const float EVOLVE_GOLD          = 0.40f;  // fraction of the gap to a gene's limit
const float EVOLVE_SILVER        = 0.28f;
const float EVOLVE_BRONZE        = 0.18f;
const float OFFSPRING_MUTATION   = 0.06f;

// ---- Enums -------------------------------------------------------------------
enum ControllerType { CONTROLLER_STRIKER = 0, CONTROLLER_NAVIGATOR = 1, CONTROLLER_HYBRID = 2, CONTROLLER_COUNT = 3 };
enum Preset { PRESET_OPEN_WATER = 0, PRESET_ISLAND_CHANNELS = 1, PRESET_CROSSCURRENT = 2, PRESET_COUNT = 3 };

// ---- Palette: nautical chart + model harbor ----------------------------------
const Color COL_BACKDROP      = { 8, 16, 28, 255 };
const Color COL_WATER_DEEP    = { 12, 42, 70, 255 };
const Color COL_WATER         = { 18, 58, 92, 255 };
const Color COL_WAVE          = { 70, 122, 160, 255 };
const Color COL_SHALLOW_DEEP  = { 26, 86, 106, 255 };
const Color COL_SHALLOW       = { 46, 118, 128, 255 };
const Color COL_SHALLOW_LIGHT = { 88, 156, 152, 255 };
const Color COL_SAND          = { 222, 202, 158, 255 };
const Color COL_SAND_DARK     = { 184, 160, 114, 255 };
const Color COL_GRASS         = { 108, 134, 94, 255 };
const Color COL_GRASS_DARK    = { 84, 108, 76, 255 };
const Color COL_ROCK          = { 132, 128, 120, 255 };
const Color COL_ROCK_DARK     = { 92, 88, 82, 255 };
const Color COL_CONCRETE      = { 204, 200, 188, 255 };
const Color COL_CONCRETE_DARK = { 150, 146, 136, 255 };
const Color COL_PAINT         = { 236, 196, 78, 255 };
const Color COL_LABEL         = { 236, 232, 220, 255 };
const Color COL_MUTED         = { 146, 162, 180, 255 };
const Color COL_PANEL         = { 12, 22, 38, 238 };
const Color COL_PANEL_EDGE    = { 46, 70, 100, 255 };
const Color COL_STRIKER         = { 238, 130, 54, 255 };
const Color COL_NAVIGATOR     = { 62, 198, 200, 255 };
const Color COL_HYBRID        = { 172, 146, 236, 255 };
const Color COL_CAPSULE       = { 244, 242, 234, 255 };
const Color COL_CAPSULE_BAND  = { 212, 60, 56, 255 };
const Color COL_BEACON        = { 255, 214, 92, 255 };
const Color COL_GOOD          = { 124, 214, 144, 255 };
const Color COL_BAD           = { 236, 98, 88, 255 };
const Color COL_CURRENT       = { 130, 188, 226, 255 };

// ---- Small helpers -----------------------------------------------------------
inline float WrapPi(float a) {                    // any angle -> -PI..PI
    a = fmodf(a + PI, 2.0f * PI);
    if (a < 0.0f) a += 2.0f * PI;
    return a - PI;
}

inline float MoveToward(float value, float target, float maxStep) {
    if (value < target) return fminf(value + maxStep, target);
    return fmaxf(value - maxStep, target);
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

inline float EaseOutCubic(float t) { t = 1.0f - t; return 1.0f - t * t * t; }
inline float EaseOutBack(float t) {
    const float c1 = 1.70158f, c3 = c1 + 1.0f;
    float u = t - 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}

inline Color ControllerColor(ControllerType t) {
    if (t == CONTROLLER_STRIKER) return COL_STRIKER;
    if (t == CONTROLLER_NAVIGATOR) return COL_NAVIGATOR;
    return COL_HYBRID;
}

inline const char* ControllerName(ControllerType t) {
    if (t == CONTROLLER_STRIKER) return "STRIKER";
    if (t == CONTROLLER_NAVIGATOR) return "NAVIGATOR";
    return "HYBRID";
}

inline const char* ControllerStyle(ControllerType t) {
    if (t == CONTROLLER_STRIKER) return "missile craft";
    if (t == CONTROLLER_NAVIGATOR) return "planner";
    return "boat + missiles";
}

inline const char* PresetName(Preset p) {
    if (p == PRESET_OPEN_WATER) return "Open Water";
    if (p == PRESET_ISLAND_CHANNELS) return "Island Channels";
    return "Crosscurrent";
}

inline const char* PresetProblem(Preset p) {
    if (p == PRESET_OPEN_WATER) return "Open sea, light drift: target choice and traffic.";
    if (p == PRESET_ISLAND_CHANNELS) return "Islands and a mole: the nearest capsule is often not the quickest.";
    return "Strong currents with a slack-water gap: routes must respect the flow.";
}
