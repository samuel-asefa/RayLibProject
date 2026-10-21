#pragma once
// =============================================================================
//  Missiles.h  -  the X-wing's homing-missile launcher (from the partner's agent),
//  packaged as its own class so the STRIKER and the HYBRID can both carry one.
//
//  * Target rule: the capsule with the most capsules inside the blast radius,
//    that is in sight, not too close and roughly ahead of the nose.
//  * A missile homes in (limited turn rate), and explodes when it reaches its
//    target, passes it, runs out of fuel, or hits an enemy boat.
//  * The blast collects capsules for its owner (as many as it has room for);
//    a hit on a boat STUNS that boat.
// =============================================================================
#include "Config.h"
#include "Rng.h"
#include <vector>
#include <string>

class Simulation;
class RescueBoat;

const float MISSILE_SPEED      = 230.0f;
const float MISSILE_FUEL       = 2.6f;    // seconds of flight
const float MISSILE_HOMING     = 4.0f;    // rad/s
const float MISSILE_HIT_RADIUS = 17.0f;
const float MISSILE_CONE       = 1.4f;    // only fires at targets roughly ahead (radians)
const float STUN_TIME          = 2.0f;

struct Missile {
    Vector2 position;
    float heading;
    float speed;
    float fuel;
    float prevDistance;
    int target;                 // capsule id (-1 = none)
    float blastRadius;
    Vector2 trail[10];
    int trailCount;
};

class MissileLauncher {
public:
    MissileLauncher() : reloadTimer(2.0f), shotsFired(0), emptyShots(0) {}

    void tick(float dt) { reloadTimer = fmaxf(reloadTimer - dt, -10.0f); }
    float readyFor() const { return reloadTimer < 0.0f ? -reloadTimer : 0.0f; }   // seconds it has been ready
    float fraction(float reloadTime) const;
    int pickTarget(const Simulation& sim, const RescueBoat& owner, float blast, int& count) const;
    // Fires if loaded and a worthwhile target is ahead. Returns true if it fired.
    bool tryFire(Simulation& sim, RescueBoat& owner, float blast, float reloadTime, Rng& rng, std::string& why);
    void update(Simulation& sim, RescueBoat& owner);    // flight, impacts and explosions
    void forget(int capsuleId);

    std::vector<Missile> missiles;
    float reloadTimer;
    int shotsFired;
    int emptyShots;           // blasts that caught nothing (drives Blast Radius evolution)

private:
    void detonate(Simulation& sim, RescueBoat& owner, const Missile& m, RescueBoat* victim);
};
