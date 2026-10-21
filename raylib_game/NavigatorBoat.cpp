#include "NavigatorBoat.h"
#include "Simulation.h"
#include "StrikerCraft.h"
#include <cstdio>

NavigatorBoat::NavigatorBoat(int id, const char* name, int berth, Vector2 position, float heading, uint64_t seed,
                             ControllerType type)
    : RescueBoat(type, id, name, berth, position, heading, seed) {
    for (int i = 0; i < SECTOR_COLS * SECTOR_ROWS; i++) sectorLastScan[i] = -60.0f;
    searchSector = -1;
    replanClock = 0.0f;
    needReplan = true;
    routeIndex = 0;
    lastKnownCount = 0;
    staleRoutes = 0;
    wanderAngle = 0.0f;
    sectorClock = 0.0f;
}

Vector2 NavigatorBoat::sectorCenter(int sector) {
    float w = WORLD_W / SECTOR_COLS, h = WORLD_H / SECTOR_ROWS;
    return { (sector % SECTOR_COLS + 0.5f) * w, (sector / SECTOR_COLS + 0.5f) * h };
}

float NavigatorBoat::replanInterval() const {
    return type == CONTROLLER_NAVIGATOR ? genes[GENE_SPECIAL].value : NAV_REPLAN_INTERVAL;
}

void NavigatorBoat::onCapsuleUnavailable(int capsuleId) {
    bool wasTarget = capsuleId == target;
    RescueBoat::onCapsuleUnavailable(capsuleId);
    if (wasTarget) { needReplan = true; staleRoutes++; }
}

// A sector counts as scanned when the boat is well inside sonar range of its center
void NavigatorBoat::markScannedSectors(const Simulation& sim) {
    for (int s = 0; s < SECTOR_COLS * SECTOR_ROWS; s++) {
        if (Vector2Distance(position, sectorCenter(s)) <= sonarRange() * 0.75f) sectorLastScan[s] = sim.time;
    }
}

// Total time = sail to the capsule + collect it + sail it home. The "time
// home" comes from a field computed backwards from this boat's berth, so the
// return trip is costed with the currents flowing the right way.
int NavigatorBoat::chooseCapsule(Simulation& sim, std::string& why) {
    const NavGrid::Field& home = sim.returnField(berth);
    int best = -1, nearestByLine = -1, options = 0, skipped = 0;
    std::string rivalName;
    float bestCost = INFINITY, bestOut = 0.0f, bestBack = 0.0f, nearestLine = 1e9f;
    for (size_t i = 0; i < known.size(); i++) {
        const Capsule* c = sim.capsule(known[i]);
        if (!c || c->state != CAPSULE_AVAILABLE) continue;
        float out = sim.grid.costAt(field, c->position);
        float back = sim.grid.costAt(home, c->position);
        if (out == INFINITY || back == INFINITY) continue;
        // RACE PREDICTION (relationship with the other agents): if a rival is
        // already heading for this capsule and will clearly get there first,
        // don't waste the trip - leave it to them.
        bool contested = false;
        for (size_t b = 0; b < sim.boats.size(); b++) {
            const RescueBoat* rival = sim.boats[b];
            if (rival == this || rival->target != c->id || rival->isStunned()) continue;
            float rivalSpeed = rival->isAirborne() ? STRIKER_MAX_SPEED : BOAT_MAX_SPEED * CRUISE_FRACTION;
            float rivalTime = Vector2Distance(rival->position, c->position) / rivalSpeed;
            if (rivalTime < out * 0.6f) { contested = true; rivalName = rival->name; }
        }
        if (contested) { skipped++; continue; }
        options++;
        float total = out + PICKUP_DWELL + back;
        if (c->id == target) total *= SWITCH_HYSTERESIS;   // only switch for a clearly better plan
        if (total < bestCost) { bestCost = total; best = c->id; bestOut = out; bestBack = back; }
        float line = Vector2Distance(position, c->position);
        if (line < nearestLine) { nearestLine = line; nearestByLine = c->id; }
    }
    if (best >= 0) {
        char text[160];
        if (nearestByLine != best)
            snprintf(text, sizeof(text), "C%d: %.1f s out + %.1f s home = %.1f s, best of %d (C%d is nearer in a straight line but slower)",
                     best, bestOut, bestBack, bestOut + PICKUP_DWELL + bestBack, options, nearestByLine);
        else
            snprintf(text, sizeof(text), "C%d: %.1f s out + %.1f s home = %.1f s, best of %d",
                     best, bestOut, bestBack, bestOut + PICKUP_DWELL + bestBack, options);
        why = text;
        if (skipped > 0) why += TextFormat(" - left %d to %s, who will get there first", skipped, rivalName.c_str());
    } else if (skipped > 0) {
        why = TextFormat("%s will reach the capsule first - not racing for it", rivalName.c_str());
    }
    return best;
}

// Start a fresh route on the first waypoint the boat can already see past,
// so a new plan never makes it turn back to the grid cell it started in.
static int FirstUsefulWaypoint(const Simulation& sim, const std::vector<Vector2>& route, Vector2 position) {
    int last = (int)route.size() - 1;
    int index = 1;
    while (index < last && sim.grid.lineOfSight(position, route[index + 1], BOAT_CLEARANCE - 6.0f)) index++;
    return index;
}

// Re-check which capsule is best. The route is only rebuilt when the target
// changed, the old route is gone, or forceRoute is set (pushed off route,
// stuck, target lost); otherwise the boat keeps sailing the line it is on.
void NavigatorBoat::replanForCapsule(Simulation& sim, bool& selectedNow, bool forceRoute) {
    replanClock = 0.0f;
    needReplan = false;
    lastKnownCount = known.size();
    sim.grid.computeFrom(sim.grid.nearestFreeCell(position), field);

    std::string why;
    int choice = chooseCapsule(sim, why);
    if (choice < 0) {
        setTarget(sim, -1);
        route.clear();
        return;                                   // decide() wanders
    }
    Vector2 goal = sim.capsule(choice)->position;
    bool sameTarget = choice == target && route.size() >= 2 &&
                      Vector2Distance(route.back(), goal) < 1.0f;
    reason = why;
    if (sameTarget && !forceRoute) return;       // same plan: keep sailing smoothly

    if (choice != target) selectedNow = true;
    setTarget(sim, choice);
    searchSector = -1;
    route = sim.grid.routeFromField(field, position, goal);
    if (route.size() < 2) { route.assign(1, position); route.push_back(goal); }
    routeIndex = FirstUsefulWaypoint(sim, route, position);
}

// Pick the part of the harbor the sonar has not covered for the longest time,
// preferring nearby sectors (age / (1 + distance / 400)). Wander drifts there.
void NavigatorBoat::chooseSearchSector(Simulation& sim) {
    sectorClock = 0.0f;
    int best = -1;
    float bestScore = -1.0f;
    for (int s = 0; s < SECTOR_COLS * SECTOR_ROWS; s++) {
        Vector2 center = sectorCenter(s);
        if (sim.harbor.insideStation(center)) continue;       // the station basin holds no capsules
        if (sim.grid.nearestFreeCell(center) < 0) continue;
        float age = sim.time - sectorLastScan[s];
        float score = age / (1.0f + Vector2Distance(position, center) / 400.0f);
        if (s == searchSector) score *= 1.4f;                 // keep going unless another sector is clearly better
        if (score > bestScore) { bestScore = score; best = s; }
    }
    searchSector = best;
}

// NATURAL WANDER (nothing on sonar). Classic Reynolds wander: a point on a
// circle in front of the bow drifts randomly, and the boat steers at it. Two
// gentle pulls keep it useful: toward the least recently scanned sector, and
// away from the edge of the map and the station. Whiskers handle the islands.
void NavigatorBoat::wander(Simulation& sim, float cruiseSpeed) {
    sectorClock += SIM_DT;
    if (searchSector < 0 || sectorClock > 6.0f ||
        Vector2Distance(position, sectorCenter(searchSector)) < sonarRange() * 0.5f)
        chooseSearchSector(sim);

    wanderAngle += rng.range(-0.12f, 0.12f);                 // random walk on the circle
    wanderAngle = Clamp(wanderAngle * 0.995f, -1.2f, 1.2f);   // stay ahead of the bow: no loops
    Vector2 fwd = forward();
    Vector2 circle = Vector2Add(position, Vector2Scale(fwd, 70.0f));
    Vector2 onCircle = Vector2Add(circle, { cosf(heading + wanderAngle) * 40.0f, sinf(heading + wanderAngle) * 40.0f });
    Vector2 wanderDir = Vector2Normalize(Vector2Subtract(onCircle, position));

    Vector2 drift = Vector2Zero();
    if (searchSector >= 0) drift = Vector2Normalize(Vector2Subtract(sectorCenter(searchSector), position));

    // Soft pushes away from the map edges and the station (the whole harbor
    // is searched, left side included; whiskers handle islands and breakwaters)
    const float margin = 90.0f;
    Vector2 push = Vector2Zero();
    if (position.x < 58.0f + margin) push.x += (58.0f + margin - position.x) / margin;
    if (position.x > WORLD_W - margin) push.x -= (position.x - (WORLD_W - margin)) / margin;
    {
        Rectangle st = sim.harbor.stationBasin;
        Vector2 nearest = { Clamp(position.x, st.x, st.x + st.width), Clamp(position.y, st.y, st.y + st.height) };
        Vector2 away = Vector2Subtract(position, nearest);
        float d = Vector2Length(away);
        if (d < 0.01f) push.x += 1.0f;
        else if (d < margin) push = Vector2Add(push, Vector2Scale(away, (margin - d) / (margin * d)));
    }
    if (position.y < margin) push.y += (margin - position.y) / margin;
    if (position.y > WORLD_H - margin) push.y -= (position.y - (WORLD_H - margin)) / margin;

    Vector2 dir = Vector2Add(Vector2Add(Vector2Scale(wanderDir, 0.65f), Vector2Scale(drift, 0.35f)), push);
    if (Vector2Length(dir) < 0.01f) dir = fwd;
    dir = Vector2Normalize(dir);
    Vector2 aim = Vector2Add(position, Vector2Scale(dir, 90.0f));

    driveToward(sim, aim, cruiseSpeed);
    avoidObstacles(sim, 160.0f, 1.0f);

    char text[160];
    if (searchSector < 0)
        snprintf(text, sizeof(text), "Nothing on sonar - wandering and listening");
    else if (sectorLastScan[searchSector] < 0.0f)
        snprintf(text, sizeof(text), "Nothing on sonar - wandering toward sector %c%d (never scanned)",
                 'A' + searchSector % SECTOR_COLS, searchSector / SECTOR_COLS + 1);
    else
        snprintf(text, sizeof(text), "Nothing on sonar - wandering toward sector %c%d (unscanned for %.0f s)",
                 'A' + searchSector % SECTOR_COLS, searchSector / SECTOR_COLS + 1, sim.time - sectorLastScan[searchSector]);
    reason = text;
}

// The point `distanceAhead` further along the route from where the boat is now
Vector2 NavigatorBoat::lookAheadPoint(float distanceAhead) const {
    Vector2 a = route[routeIndex - 1], b = route[routeIndex];
    Vector2 ab = Vector2Subtract(b, a);
    float t = Clamp(Vector2DotProduct(Vector2Subtract(position, a), ab) / fmaxf(Vector2DotProduct(ab, ab), 1.0f), 0.0f, 1.0f);
    Vector2 current = Vector2Add(a, Vector2Scale(ab, t));
    float remaining = distanceAhead;
    for (size_t i = routeIndex; i < route.size(); i++) {
        float segment = Vector2Distance(current, route[i]);
        if (segment >= remaining)
            return Vector2Add(current, Vector2Scale(Vector2Normalize(Vector2Subtract(route[i], current)), remaining));
        remaining -= segment;
        current = route[i];
    }
    return route.back();
}

// Pure pursuit: steer at a "carrot" that slides along the route ahead of the
// boat, so corners become smooth curves instead of sharp waypoint turns.
void NavigatorBoat::followRoute(Simulation& sim, float slowRadius, float cruiseSpeed) {
    if (route.size() < 2) { throttle = 0.2f; rudder = 0.0f; return; }
    int last = (int)route.size() - 1;
    routeIndex = routeIndex < 1 ? 1 : (routeIndex > last ? last : routeIndex);
    if (routeIndex < last && Vector2Distance(position, route[routeIndex]) < 28.0f) routeIndex++;
    if (routeIndex < last && sim.grid.lineOfSight(position, route[routeIndex + 1], BOAT_CLEARANCE - 6.0f)) routeIndex++;

    // Pushed far off the route (by current or traffic)? Plan again.
    Vector2 a = route[routeIndex - 1], b = route[routeIndex];
    Vector2 ab = Vector2Subtract(b, a);
    float t = Clamp(Vector2DotProduct(Vector2Subtract(position, a), ab) / fmaxf(Vector2DotProduct(ab, ab), 1.0f), 0.0f, 1.0f);
    if (Vector2Distance(position, Vector2Add(a, Vector2Scale(ab, t))) > ROUTE_DEVIATION) { needReplan = true; staleRoutes++; }

    float toEnd = Vector2Distance(position, route.back());
    float lookAhead = 55.0f + fabsf(speed) * 0.45f;
    // Never cut a corner over land: pull the carrot closer until the way to it is clear
    Vector2 carrot = route.back();
    for (int tries = 0; tries < 4; tries++, lookAhead *= 0.6f) {
        carrot = toEnd <= lookAhead ? route.back() : lookAheadPoint(lookAhead);
        if (sim.grid.lineOfSight(position, carrot, BOAT_CLEARANCE - 6.0f)) break;   // hull-width margin
    }

    float speedWanted = cruiseSpeed;
    if (slowRadius > 0.0f) speedWanted = fminf(speedWanted, arriveSpeed(toEnd, slowRadius));
    driveToward(sim, carrot, speedWanted);
    avoidObstacles(sim, toEnd < 120.0f ? toEnd : 160.0f, 1.0f);
}

void NavigatorBoat::decide(Simulation& sim) {
    markScannedSectors(sim);
    float cruise = BOAT_MAX_SPEED * CRUISE_FRACTION;

    if (state == STATE_RECOVERING) {
        if (!runRecovery()) needReplan = true;
        return;
    }
    replanClock += SIM_DT;
    bool periodic = replanClock >= replanInterval();

    // ---- Carrying: follow the planned return route --------------------------------
    if (carrying >= 0) {
        Vector2 drop = berthDropPoint(sim);
        if (needReplan || route.size() < 2 || route.back().x != drop.x || route.back().y != drop.y) {
            replanClock = 0.0f;
            needReplan = false;
            route = sim.grid.routeToGoal(sim.returnField(berth), position, drop);
            if (route.size() < 2) { route.assign(1, position); route.push_back(drop); }
            routeIndex = FirstUsefulWaypoint(sim, route, position);
            char text[128];
            snprintf(text, sizeof(text), "Carrying C%d home on the planned route: %.1f s to berth %d", carrying,
                     sim.grid.costAt(sim.returnField(berth), position), sim.harbor.berths[berth].number);
            reason = text;
        }
        float d = Vector2Distance(position, drop);
        state = d <= DELIVERY_RADIUS ? STATE_DELIVERING : STATE_RETURNING;
        followRoute(sim, 110.0f, cruise);
        bool stuck = detectStuck(state == STATE_RETURNING);
        if (noProgress(d, -100 - berth) || stuck) { beginRecovery(sim); needReplan = true; }
        return;
    }

    // ---- Choose (or re-check) a capsule ---------------------------------------
    bool selectedNow = false;
    bool targetGone = target >= 0 && !sim.isAvailable(target);
    bool newSonarContact = known.size() != lastKnownCount;
    if (needReplan || targetGone || newSonarContact || (periodic && !known.empty()))
        replanForCapsule(sim, selectedNow, needReplan || targetGone);

    if (target >= 0) {
        float d = Vector2Distance(position, sim.capsule(target)->position);
        state = selectedNow ? STATE_SELECTING : (d <= PICKUP_RADIUS ? STATE_COLLECTING : STATE_APPROACHING);
        followRoute(sim, 90.0f, cruise);
        bool stuck = detectStuck(state == STATE_APPROACHING);
        if (noProgress(d, target) || stuck) { beginRecovery(sim); needReplan = true; }
    } else {
        state = STATE_SEARCHING;
        if (periodic) replanClock = 0.0f;
        wander(sim, cruise * 0.8f);
        if (detectStuck(true)) { beginRecovery(sim); searchSector = -1; wanderAngle = 0.0f; }
    }
}

// Season: a shorter replan interval helps when routes keep going stale
float NavigatorBoat::specialGeneNeed() const {
    return staleRoutes * 0.6f + metrics.stuckEvents * 0.8f;
}

// =============================================================================
//  HybridBoat
// =============================================================================
HybridBoat::HybridBoat(int id, const char* name, int berth, Vector2 position, float heading, uint64_t seed)
    : NavigatorBoat(id, name, berth, position, heading, seed, CONTROLLER_HYBRID) {}

int HybridBoat::chooseCapsule(Simulation& sim, std::string& why) {
    // The Striker's rule: aim for the capsule with the most neighbours nearby
    int best = -1, bestCount = 0;
    float bestScore = -1e9f;
    for (size_t i = 0; i < known.size(); i++) {
        const Capsule* c = sim.capsule(known[i]);
        if (!c || c->state != CAPSULE_AVAILABLE) continue;
        if (sim.grid.costAt(plannerField(), c->position) == INFINITY) continue;
        int n = 0;
        for (size_t k = 0; k < sim.capsules.size(); k++)
            if (sim.capsules[k].state == CAPSULE_AVAILABLE && Vector2Distance(sim.capsules[k].position, c->position) < 80.0f) n++;
        float score = n * 1000.0f - Vector2Distance(position, c->position) * (c->id == target ? SWITCH_HYSTERESIS : 1.0f);
        if (score > bestScore) { bestScore = score; best = c->id; bestCount = n; }
    }
    if (best >= 0) {
        char text[128];
        snprintf(text, sizeof(text), "C%d sits in the densest cluster (%d nearby) - Striker's rule, sailed on a Navigator route", best, bestCount);
        why = text;
    }
    return best;
}

// Navigator brain first, then the X-wing half: fire at a cluster when loaded and empty-handed
void HybridBoat::decide(Simulation& sim) {
    NavigatorBoat::decide(sim);
    launcher.tick(SIM_DT);
    std::string fired;
    if (carrying < 0 && state != STATE_RECOVERING &&
        launcher.tryFire(sim, *this, genes[GENE_SPECIAL].value, genes[GENE_PING_INTERVAL].value, rng, fired))
        reason = fired + " (X-wing half)";
}

void HybridBoat::onCapsuleUnavailable(int capsuleId) {
    NavigatorBoat::onCapsuleUnavailable(capsuleId);
    launcher.forget(capsuleId);
}

float HybridBoat::specialGeneNeed() const { return launcher.emptyShots * 1.0f; }   // blasts that caught nothing

int HybridBoat::chooseGeneToEvolve() const {
    float need[GENE_COUNT];
    need[GENE_SONAR_RANGE] = metrics.searchTime * 0.10f;
    need[GENE_PING_INTERVAL] = launcher.shotsFired > 0 ? 1.2f : 0.4f;     // reload faster
    need[GENE_SPECIAL] = specialGeneNeed();
    int best = -1;
    float bestNeed = -1.0f;
    for (int i = 0; i < GENE_COUNT; i++) {
        if (genes[i].isMaxed()) continue;
        if (need[i] > bestNeed) { bestNeed = need[i]; best = i; }
    }
    return best;
}
