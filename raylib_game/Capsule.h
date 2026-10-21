#pragma once
// =============================================================================
//  Capsule.h  -  a floating rescue-training capsule (the "food" of this world).
//  A capsule can only ever be collected once: AVAILABLE -> CARRIED -> DELIVERED.
// =============================================================================
#include "raylib.h"

enum CapsuleState {
    CAPSULE_SCHEDULED = 0,   // not surfaced yet (appears at spawnTime)
    CAPSULE_AVAILABLE,       // floating, anyone may collect it
    CAPSULE_CARRIED,         // on a boat's deck
    CAPSULE_DELIVERED,       // landed at the rescue station
    CAPSULE_REMOVED          // taken away in edit mode
};

struct Capsule {
    int id;
    Vector2 position;
    float spawnTime;      // seconds into the round when it surfaces
    CapsuleState state;
    int carrierId;        // boat carrying it (-1 = none)
    int deliveredBy;      // boat that delivered it (-1 = none)
    float stateTime;      // when it entered its current state (for animations)
    bool placedByHand;    // added in edit mode
};
