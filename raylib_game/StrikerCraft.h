#pragma once
// =============================================================================
//  StrikerCraft.h  (PARTNER 1)  -  STRIKER, the X-wing missile craft.
//
//  Ported from the partner's Agent2 (X-wing with homing missiles):
//  * Flies (ignores land, boats and currents) with Reynolds steering forces.
//    Behaviours are BLENDED, not switched: wander / seek / memory weights ease
//    toward the chosen mode so the craft glides between them.
//  * Sees every capsule inside its detection range (no sonar ping needed).
//  * Seeks the nearest capsule and collects it by hovering over it, or...
//  * ...fires a HOMING MISSILE at the capsule with the most neighbours inside
//    its blast radius. The blast collects every capsule it catches (up to the
//    hold size). A missile that passes an enemy boat explodes and STUNS it.
//  * Holds up to 2 capsules and delivers them at the station helipad.
//  * Remembers where it last found a capsule and returns there when it sees none.
//  * Evolvable genes (Season): Detect Range, Reload Time, Blast Radius.
// =============================================================================
#include "RescueBoat.h"

const int   STRIKER_HOLD        = 2;       // capsules it can carry at once
const float STRIKER_MAX_SPEED   = 48.0f;   // units/s (tuned so head-to-head is roughly even)
const float STRIKER_MAX_FORCE   = 230.0f;  // units/s^2 (how sharply it can steer)

class StrikerCraft : public RescueBoat {
public:
    StrikerCraft(int id, const char* name, int berth, uint64_t seed);

    void sense(Simulation& sim) override;
    void decide(Simulation& sim) override;
    void integrate(Simulation& sim) override;
    bool isAirborne() const override { return true; }
    bool usesStandardInteractions() const override { return false; }
    void interact(Simulation& sim) override;
    void onCapsuleUnavailable(int capsuleId) override;
    float specialGeneNeed() const override;
    int chooseGeneToEvolve() const override;
    Vector2 homePoint(const Simulation& sim) const override { return Helipad(); }

    int capacityLeft() const override { return STRIKER_HOLD - (int)cargo.size(); }
    void takeAboard(Simulation& sim, int capsuleId) override;
    const MissileLauncher* getLauncher() const override { return &launcher; }
    static Vector2 Helipad() { return { 52.0f, 482.0f }; }
    float reloadFraction() const;
    int cargoCount() const { return (int)cargo.size(); }

    MissileLauncher launcher;
    std::vector<int> cargo;
    bool hasMemory;
    Vector2 memory;

private:
    enum Mode { MODE_WANDER = 0, MODE_SEEK = 1, MODE_MEMORY = 2 };
    Vector2 seekForce(Vector2 target, float desiredSpeed) const;

    Vector2 acceleration;
    float weights[3];
    Mode mode;
    Vector2 modeTarget;
    float wanderAngle;
    float memoryTimer;
    float idleRange;            // seconds with nothing in detection range
};
