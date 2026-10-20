#pragma once
// =============================================================================
//  Food.h  (GROUP FILE)
//  The food struct (a struct, like Part 1). Every agent competes for these.
// =============================================================================
#include "raylib.h"

struct Food {
    Vector2 position;
    bool  active;       // false once eaten
    bool  captured;     // being reeled in by a tractor beam (nobody else can take it)
    int   capturedBy;   // id of the agent pulling it in (-1 = nobody)
    int   claimedBy;    // id of the Sensor that has it locked as its target (-1 = nobody)
    float age;          // seconds since it spawned (drives the pop-in animation)
    float bobPhase;     // random phase so food does not all bob in sync
};

inline Food MakeFood(Vector2 position, float bobPhase) {
    Food f;
    f.position = position;
    f.active = true;
    f.captured = false;
    f.capturedBy = -1;
    f.claimedBy = -1;
    f.age = 0.0f;
    f.bobPhase = bobPhase;
    return f;
}
