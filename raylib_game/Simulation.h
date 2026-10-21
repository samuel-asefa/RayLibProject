#pragma once
// =============================================================================
//  Simulation.h  -  the shared testing world (no drawing in here).
//
//  One step, always 1/60 s:
//    1. capsules surface on their seeded schedule (time based)
//    2. every boat senses (sonar) and decides (its controller), in priority order
//    3. every boat moves with the same physics; collisions are resolved
//    4. contact episodes become collision penalties (once per episode)
//    5. pickups and deliveries are checked in priority order, so if two boats
//       finish collecting the same capsule on the same step the earlier boat
//       in the order gets it - deterministically, never twice
//
//  The interface only READS this class and never changes the rules, so
//  playing at 1x, 2x or 4x runs exactly the same steps.
// =============================================================================
#include "Config.h"
#include "Rng.h"
#include "Harbor.h"
#include "NavGrid.h"
#include "Capsule.h"
#include "RescueBoat.h"
#include <vector>
#include <string>

enum SimEventType {
    EVENT_CAPSULE_SURFACED = 0,
    EVENT_DETECTED,
    EVENT_TARGET_CHOSEN,
    EVENT_PICKUP,
    EVENT_DELIVERY,
    EVENT_COLLISION,
    EVENT_STUCK,
    EVENT_MISSILE_FIRED,
    EVENT_DETONATION,      // value = blast radius
    EVENT_STUN,
    EVENT_ROUND_OVER
};

struct SimEvent {
    SimEventType type;
    int boatId;
    int capsuleId;
    Vector2 position;
    float time;
    float value;
};

class Simulation {
public:
    Simulation();
    ~Simulation();

    // Build the harbor and the seeded capsule schedule. Removes all boats.
    void setup(Preset preset, uint32_t seed, float roundSeconds, int atStart = CAPSULES_AT_START,
               float spawnInterval = CAPSULE_SPAWN_INTERVAL, int scheduleSize = CAPSULE_SCHEDULE_SIZE);
    RescueBoat* addBoat(ControllerType type, int berth, const std::string& name);
    void clearBoats();
    void step();
    bool isFinished() const { return finished; }
    float timeLeft() const { return fmaxf(0.0f, roundSeconds - time); }

    // Queries used by the controllers (both get exactly the same ones)
    const Capsule* capsule(int id) const;
    bool isAvailable(int id) const;
    RescueBoat* boatById(int id) const;
    const NavGrid::Field& returnField(int berth);
    float raycast(Vector2 from, Vector2 dir, float length, float radius, const RescueBoat* self) const;
    void addEvent(SimEventType type, int boatId, int capsuleId, Vector2 position, float value = 0.0f);

    // Edit mode (only while paused). Changing capsules marks the round Custom.
    bool canPlaceCapsule(Vector2 p, const char** reason) const;
    bool placeCapsule(Vector2 p);
    bool removeCapsuleNear(Vector2 p);

    // The world
    Harbor harbor;
    NavGrid grid;
    std::vector<Capsule> capsules;
    std::vector<RescueBoat*> boats;    // the order is the tie-break priority
    std::vector<SimEvent> events;      // drained by the interface each frame
    Preset preset;
    uint32_t seed;
    float roundSeconds;
    float time;
    long stepCount;
    bool finished;
    bool custom;                        // capsules were edited by hand

private:
    void generateSchedule(int atStart, float spawnInterval, int scheduleSize);
    void resolveBoatContacts();
    void resolveInteractions();
    void broadcastUnavailable(int capsuleId);

    NavGrid::Field returnFields[BERTH_COUNT];
    bool returnFieldReady[BERTH_COUNT];
    int nextBoatId;
};
