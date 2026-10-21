#pragma once
// =============================================================================
//  RescueBoat.h  -  the base class every rescue boat shares (the "Player").
//
//  Every boat has the SAME hull, engine, sonar and autopilot. What differs is
//  the controller: the virtual decide() function, written once by each
//  partner (StrikerCraft, NavigatorBoat). decide() only sets throttle, rudder,
//  target and state; the Simulation then moves every boat with identical
//  physics and applies identical pickup, delivery and scoring rules.
// =============================================================================
#include "Config.h"
#include "Rng.h"
#include "Missiles.h"
#include <vector>
#include <string>

class Simulation;

enum BoatState {
    STATE_SEARCHING = 0,  // no known capsule: patrolling while the sonar pings
    STATE_SELECTING,      // choosing a target this step
    STATE_APPROACHING,    // heading for its target capsule
    STATE_COLLECTING,     // holding position over the capsule (pickup dwell)
    STATE_RETURNING,      // carrying a capsule back to its berth
    STATE_DELIVERING,     // holding position at the berth (delivery dwell)
    STATE_RECOVERING,     // got stuck: reversing and turning away
    STATE_FINISHED        // round over
};
const char* BoatStateName(BoatState s);

// One evolvable trait (used by the Training Season; Trial boats keep the stock value)
struct Gene {
    const char* name;
    const char* unit;
    float value;
    float start;     // stock value
    float limit;     // best value evolution can reach (a maximum OR a minimum)
    float shownScale;
    int level;
    float progress() const;
    bool isMaxed() const;
};
enum GeneSlot { GENE_SONAR_RANGE = 0, GENE_PING_INTERVAL = 1, GENE_SPECIAL = 2, GENE_COUNT = 3 };

// The one source of truth for a boat's results (HUD, results screen and CSV all read this)
struct BoatMetrics {
    int deliveries = 0;
    int collisions = 0;
    int pickups = 0;
    int targetSwitches = 0;
    int stuckEvents = 0;
    float distance = 0.0f;           // ground distance sailed (world units)
    float cycleTimeTotal = 0.0f;     // sum of completed delivery cycles
    int completedCycles = 0;
    float cycleStart = 0.0f;         // round start or the previous delivery
    float searchTime = 0.0f;         // seconds with no known capsule
    float detectionLag = 0.0f;       // seconds a capsule was in sonar range but not yet pinged

    int score() const { return deliveries * POINTS_PER_DELIVERY - collisions * COLLISION_PENALTY; }
    bool hasAverageCycle() const { return completedCycles > 0; }
    float averageCycle() const { return completedCycles > 0 ? cycleTimeTotal / completedCycles : 0.0f; }
    float distanceMeters() const { return distance * METERS_PER_UNIT; }
};

// A whisker the autopilot casts ahead to look for obstacles (shown in debug view)
struct Feeler { Vector2 from; Vector2 to; float fraction; };

class RescueBoat {
public:
    RescueBoat(ControllerType type, int id, const char* name, int berth, Vector2 position, float heading, uint64_t seed);
    virtual ~RescueBoat() {}

    // ----- The controller (each partner's code) ---------------------------------
    virtual void decide(Simulation& sim) = 0;
    virtual void onCapsuleUnavailable(int capsuleId);   // broadcast: the capsule is gone
    virtual float specialGeneNeed() const = 0;          // Season: how much the special gene held it back
    virtual int chooseGeneToEvolve() const;

    // Hooks a very different agent (the flying STRIKER) can replace
    virtual void sense(Simulation& sim);                 // default: sonar pings and memory
    virtual void integrate(Simulation& sim);             // default: boat physics for one step
    virtual bool isAirborne() const { return false; }    // flies over land and boats
    virtual bool usesStandardInteractions() const { return true; }   // pickup/delivery rules below
    virtual void interact(Simulation& sim) {}            // its own pickup/delivery rules
    virtual Vector2 homePoint(const Simulation& sim) const;  // where it delivers
    virtual int capacityLeft() const { return carrying < 0 ? 1 : 0; }   // capsules it can still take
    virtual void takeAboard(Simulation& sim, int capsuleId);          // collect a capsule (touch or blast)
    virtual void afterMove(Simulation& sim) {}                        // after physics (missiles fly here)
    virtual float pingInterval() const { return genes[GENE_PING_INTERVAL].value; }
    virtual const MissileLauncher* getLauncher() const { return 0; }
    void applyStun(float seconds) { if (stunTimer <= 0.0f && stunImmunity <= 0.0f) stunTimer = seconds; }
    bool isStunned() const { return stunTimer > 0.0f; }
    float stunTimer;
    float stunImmunity;
    static std::vector<Gene> StockGenes(ControllerType type);   // identical stock equipment

    // ----- Shared rules, run by the Simulation for every boat ---------------------
    void updateContactEpisode(Simulation& sim);          // turns contact into collision events
    void finish();

    Vector2 hullCircle(int which) const;                 // 0 = bow circle, 1 = stern circle
    Vector2 forward() const { return { cosf(heading), sinf(heading) }; }
    float groundSpeed() const { return Vector2Length(velocity); }
    float sonarRange() const { return genes[GENE_SONAR_RANGE].value; }
    bool knows(int capsuleId) const;
    void evolveGene(int slot, float fraction);
    void inheritGenes(const std::vector<Gene>& parent, float mutation, Rng& rng);

    // ----- State (read by the Simulation and the interface) ---------------------
    ControllerType type;
    int id;
    std::string name;
    int berth;
    Vector2 position;
    Vector2 velocity;           // over the ground (includes current drift)
    float heading;              // radians
    float speed;                // through the water, along the heading
    float throttle;             // -1..1 (set by the controller)
    float rudder;               // -1..1 (set by the controller)
    float helm;                 // where the rudder actually is: it swings toward `rudder` at a limited rate
    BoatState state;
    int target;                 // capsule id it is going for (-1 = none)
    int carrying;               // capsule id on deck (-1 = none)
    float pickupProgress;       // 0..PICKUP_DWELL
    float deliveryProgress;     // 0..DELIVERY_DWELL
    std::string reason;         // short explanation of the current decision
    std::vector<int> known;     // capsules this boat's sonar has found
    std::vector<Vector2> route; // waypoints it is following (Navigator) or its straight line (Striker)
    Vector2 aimPoint;           // the point the autopilot is steering at
    float desiredHeading;
    bool touching;              // touching something this step
    bool inContactEpisode;
    float contactClear;
    std::vector<Gene> genes;
    BoatMetrics metrics;
    Feeler feelers[5];
    bool avoiding;              // whiskers are overriding the autopilot
    float avoidSide;            // +1 steer to starboard, -1 to port (kept for a moment once chosen)
    float avoidHold;            // seconds left before the side may be chosen again
    float sonarWave;            // radius of the current ping wavefront
    bool sonarActive;
    float pingClock;

protected:
    void driveToward(const Simulation& sim, Vector2 point, float desiredSpeed);
    float arriveSpeed(float distance, float slowRadius) const;
    void avoidObstacles(const Simulation& sim, float goalDistance, float reach);
    bool detectStuck(bool tryingToMove);
    bool noProgress(float goalDistance, int goalKey);   // watchdog against orbiting / dithering
    void beginRecovery(Simulation& sim);
    bool runRecovery();                                   // true while still recovering
    void setTarget(Simulation& sim, int capsuleId);
    Vector2 berthDropPoint(const Simulation& sim) const;
    void forget(int capsuleId);

    Rng rng;                    // this boat's own random numbers (wander)
    float stuckClock;
    Vector2 stuckAnchor;
    float stuckHeadingAnchor;
    int watchGoal;
    float watchBest;
    float watchClock;
    float recoveryTimer;
    float recoverySide;
    BoatState stateBeforeRecovery;
};
