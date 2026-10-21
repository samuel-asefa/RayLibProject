#pragma once
// =============================================================================
//  NavigatorBoat.h  (PARTNER 2)  -  NAVIGATOR, the planning controller.
//
//  * Plans on the navigation grid (NavGrid): one Dijkstra run gives the travel
//    TIME from the boat to every cell, counting islands and currents.
//  * Target: the capsule with the smallest  time out + time back to its berth
//    (the time back comes from a second field computed from the berth).
//  * Movement: follows the planned route waypoint by waypoint with the same
//    autopilot and whiskers as Striker.
//  * Re-chooses when its target disappears, when its sonar finds something new,
//    or every Replan Interval (an evolvable gene); re-routes only when needed.
//  * Nothing known: WANDERS naturally (Reynolds wander circle) with a gentle
//    drift toward the part of the harbor its sonar has not scanned for longest.
//  * Smooth sailing: it steers at a "carrot" point that slides along the route
//    ahead of it, and a periodic replan only re-checks the target choice - the
//    route is kept unless the target changed or the boat was pushed off it.
// =============================================================================
#include "RescueBoat.h"
#include "NavGrid.h"

const int SECTOR_COLS = 8;
const int SECTOR_ROWS = 5;

class NavigatorBoat : public RescueBoat {
public:
    NavigatorBoat(int id, const char* name, int berth, Vector2 position, float heading, uint64_t seed,
                  ControllerType type = CONTROLLER_NAVIGATOR);

    void decide(Simulation& sim) override;
    void onCapsuleUnavailable(int capsuleId) override;
    float specialGeneNeed() const override;

    const NavGrid::Field& plannerField() const { return field; }
    float sectorLastScan[SECTOR_COLS * SECTOR_ROWS];
    int searchSector;
    static Vector2 sectorCenter(int sector);

protected:
    // Which capsule to go for. The Hybrid overrides this with Striker's greedy rule.
    virtual int chooseCapsule(Simulation& sim, std::string& why);

private:
    void replanForCapsule(Simulation& sim, bool& selectedNow, bool forceRoute);
    void chooseSearchSector(Simulation& sim);
    void wander(Simulation& sim, float cruiseSpeed);
    void followRoute(Simulation& sim, float slowRadius, float cruiseSpeed);
    Vector2 lookAheadPoint(float distanceAhead) const;
    void markScannedSectors(const Simulation& sim);
    float replanInterval() const;

    NavGrid::Field field;
    float replanClock;
    bool needReplan;
    int routeIndex;
    size_t lastKnownCount;
    int staleRoutes;          // replans forced by being pushed off route or losing a target
    float wanderAngle;        // Reynolds wander: where on the wander circle it is steering
    float sectorClock;        // seconds since the search sector was last chosen
};

// =============================================================================
//  HYBRID (Evolution Season): born from a STRIKER (X-wing) and a NAVIGATOR boat.
//  A boat (Navigator routes, sonar, berth delivery) that ALSO carries the
//  X-wing's homing-missile launcher, with genes crossed from both parents.
//  It plans and follows routes like its Navigator parent, but picks targets
//  greedily (nearest by straight line) like its Striker parent, and uses Striker's
//  evolvable feeler reach.
// =============================================================================
class HybridBoat : public NavigatorBoat {
public:
    HybridBoat(int id, const char* name, int berth, Vector2 position, float heading, uint64_t seed);
    void decide(Simulation& sim) override;
    void afterMove(Simulation& sim) override { launcher.update(sim, *this); }
    void onCapsuleUnavailable(int capsuleId) override;
    float pingInterval() const override { return SONAR_PING_INTERVAL; }   // gene 1 is its missile reload
    const MissileLauncher* getLauncher() const override { return &launcher; }
    float specialGeneNeed() const override;
    int chooseGeneToEvolve() const override;

    MissileLauncher launcher;   // inherited from its X-wing parent

protected:
    int chooseCapsule(Simulation& sim, std::string& why) override;
};
