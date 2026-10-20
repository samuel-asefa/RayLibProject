#pragma once
// =============================================================================
//  SensingAgent.h  (PARTNER 2)
//
//  AGENT TYPE 2: THE SENSOR (slow, sees far, must touch food to eat it)
//  * Evolutionary feature: a rotating RADAR. A radar beam sweeps around the
//    agent; food is only detected when the sweep passes over it (with an
//    animated "ping"). Detected food is remembered as a contact.
//  * It locks onto the best contact and uses Reynolds "arrive" steering to
//    reach it. If it knows of no food it wanders while the radar keeps scanning.
//  * Evolvable genes: Speed, Radar Range, Sweep Speed, Agility (turning force).
//  * Relationship: it predicts who will reach each food first and skips food a
//    rival will win (contested), and its locked targets can be overheard and
//    stolen by Wanderers.
// =============================================================================
#include "Player.h"

// Gene slots for the Sensor (index into the genes vector)
enum SensorGene { SG_SPEED = 0, SG_RADAR_RANGE, SG_SWEEP_SPEED, SG_AGILITY, SG_COUNT };

// The radar is its own class so the Hybrid can reuse it.
class RadarScanner {
public:
    struct Contact { int foodIndex; float age; };   // a remembered food
    struct Ping { Vector2 position; float age; };   // animation when something is detected

    RadarScanner();
    void update(const Player& owner, World& world, float range, float sweepDegreesPerSecond);
    int  chooseTarget(const Player& owner, World& world);   // returns a food index or -1
    void onAteTarget() { currentTarget = -1; }
    void clear(World& world);
    void resetStats();
    void draw(const Player& owner, const World& world, float range, Color color, float time) const;

    int target() const { return currentTarget; }
    int contactCount() const { return (int)contacts.size(); }

    // Bottleneck stats for this round (they decide which gene evolves)
    float searchTime;    // knew of no food at all
    float unseenTime;    // food was inside the range but the sweep had not reached it yet
    int   lostTargets;   // a rival took the food we were chasing
    int   detections;

private:
    bool knows(int foodIndex) const;

    float sweepAngle;                 // direction of the radar beam (radians)
    std::vector<Contact> contacts;    // memory of detected food
    std::vector<int> contested;       // contacts skipped because a rival will get there first
    std::vector<Ping> pings;
    int currentTarget;
};

class SensingAgent : public Player {
public:
    SensingAgent(Vector2 position, Texture2D texture);

    void  update(World& world) override;
    int   chooseGeneToEvolve() const override;
    void  beginRound() override;
    void  endRound(World& world) override;
    int   lockedFoodIndex() const override { return eliminated ? -1 : radar.target(); }
    float radarRange() const override { return gene(SG_RADAR_RANGE); }
    void  drawAbility(const World& world) const override;

    const RadarScanner& getRadar() const { return radar; }

private:
    RadarScanner radar;
    float chaseTime;     // seconds spent chasing a target this round
    float orbitTime;     // seconds spent circling a target because it couldn't turn tightly enough
};
