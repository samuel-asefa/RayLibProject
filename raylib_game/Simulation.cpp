#include "Simulation.h"
#include "StrikerCraft.h"
#include "NavigatorBoat.h"

Simulation::Simulation() {
    preset = PRESET_OPEN_WATER;
    seed = 1;
    roundSeconds = TRIAL_SECONDS;
    time = 0.0f;
    stepCount = 0;
    finished = false;
    custom = false;
    nextBoatId = 0;
    for (int i = 0; i < BERTH_COUNT; i++) returnFieldReady[i] = false;
}

Simulation::~Simulation() { clearBoats(); }

void Simulation::clearBoats() {
    for (size_t i = 0; i < boats.size(); i++) delete boats[i];
    boats.clear();
    nextBoatId = 0;
}

void Simulation::setup(Preset newPreset, uint32_t newSeed, float seconds, int atStart, float spawnInterval, int scheduleSize) {
    clearBoats();
    preset = newPreset;
    seed = newSeed;
    roundSeconds = seconds;
    time = 0.0f;
    stepCount = 0;
    finished = false;
    custom = false;
    events.clear();
    harbor.build(preset);
    grid.build(harbor);
    for (int i = 0; i < BERTH_COUNT; i++) returnFieldReady[i] = false;
    generateSchedule(atStart, spawnInterval, scheduleSize);
}

// The capsule schedule depends ONLY on the preset and seed (its own random
// stream), never on what the boats do. So every controller faces exactly the
// same capsules at exactly the same times.
//
// EVEN SPREAD: the open water is split into an 8 x 5 grid. Each cell's fair
// share of capsules is proportional to how much usable water it holds. Every
// new capsule goes to a cell chosen at random, weighted by how far that cell
// is BELOW its fair share, so no part of the harbor (left or right) is
// neglected, and the opening capsules and the later ones are both spread out.
void Simulation::generateSchedule(int atStart, float spawnInterval, int scheduleSize) {
    capsules.clear();
    Rng rng(((uint64_t)seed << 8) ^ (uint64_t)(preset + 1) * 7919u);
    const NavGrid::Field& reachable = returnField(0);

    const int COLS = 8, ROWS = 5, CELLS = COLS * ROWS;
    const float STEP = 8.0f;                          // spacing of the water samples
    std::vector<Vector2> water[CELLS];
    for (float y = STEP * 0.5f; y < WORLD_H; y += STEP) {
        for (float x = STEP * 0.5f; x < WORLD_W; x += STEP) {
            Vector2 v = { x, y };
            if (!harbor.isValidCapsuleSpot(v, 0)) continue;
            if (grid.costAt(reachable, v) == INFINITY) continue;     // must be reachable by boat
            int cx = (int)(x / (WORLD_W / COLS)), cy = (int)(y / (WORLD_H / ROWS));
            water[cy * COLS + cx].push_back(v);
        }
    }
    float totalWater = 0.0f;
    for (int i = 0; i < CELLS; i++) totalWater += (float)water[i].size();
    int placed[CELLS] = { 0 };

    for (int n = 0; n < scheduleSize; n++) {
        Vector2 spot = { WORLD_W * 0.5f, WORLD_H * 0.5f };
        bool found = false;
        bool tried[CELLS] = { false };
        for (int cellTry = 0; cellTry < CELLS && !found && totalWater > 0.0f; cellTry++) {
            // weight = how many capsules this cell is short of its fair share
            float weights[CELLS], sum = 0.0f;
            for (int i = 0; i < CELLS; i++) {
                float fair = (float)water[i].size() / totalWater * (float)(n + 1);
                weights[i] = (tried[i] || water[i].empty()) ? 0.0f : fmaxf(fair - (float)placed[i], 0.0f) + 0.001f;
                sum += weights[i];
            }
            if (sum <= 0.0f) break;
            float pick = rng.range(0.0f, sum);
            int cell = 0;
            while (cell < CELLS - 1 && (weights[cell] <= 0.0f || pick > weights[cell])) { pick -= weights[cell]; cell++; }
            tried[cell] = true;

            for (int attempt = 0; attempt < 30; attempt++) {
                const std::vector<Vector2>& pool = water[cell];
                Vector2 candidate = pool[(size_t)(rng.uniform() * pool.size()) % pool.size()];
                candidate.x += rng.range(-STEP * 0.5f, STEP * 0.5f);
                candidate.y += rng.range(-STEP * 0.5f, STEP * 0.5f);
                if (!harbor.isValidCapsuleSpot(candidate, 0)) continue;
                bool crowded = false;
                for (size_t k = 0; k < capsules.size() && !crowded; k++)
                    if (Vector2Distance(candidate, capsules[k].position) < CAPSULE_SPACING) crowded = true;
                if (crowded) continue;
                spot = candidate;
                placed[cell]++;
                found = true;
                break;
            }
        }
        Capsule c;
        c.id = n + 1;
        c.position = spot;
        c.spawnTime = n < atStart ? 0.0f : (n - atStart + 1) * spawnInterval;
        c.state = CAPSULE_SCHEDULED;
        c.carrierId = -1;
        c.deliveredBy = -1;
        c.stateTime = 0.0f;
        c.placedByHand = false;
        if (c.spawnTime <= 0.0f) c.state = CAPSULE_AVAILABLE;    // the opening capsules are already afloat
        capsules.push_back(c);
    }
}

RescueBoat* Simulation::addBoat(ControllerType type, int berth, const std::string& name) {
    const Berth& b = harbor.berths[berth];
    uint64_t boatSeed = ((uint64_t)seed * 2654435761u) ^ ((uint64_t)(berth + 1) << 20) ^ (uint64_t)(type + 1);
    RescueBoat* boat = 0;
    int id = nextBoatId++;
    if (type == CONTROLLER_STRIKER) boat = new StrikerCraft(id, name.c_str(), berth, boatSeed);
    else if (type == CONTROLLER_NAVIGATOR) boat = new NavigatorBoat(id, name.c_str(), berth, b.parking, 0.0f, boatSeed);
    else boat = new HybridBoat(id, name.c_str(), berth, b.parking, 0.0f, boatSeed);
    boats.push_back(boat);
    return boat;
}

const Capsule* Simulation::capsule(int id) const {
    if (id < 1 || id > (int)capsules.size()) return 0;
    return &capsules[id - 1];
}

bool Simulation::isAvailable(int id) const {
    const Capsule* c = capsule(id);
    return c && c->state == CAPSULE_AVAILABLE;
}

RescueBoat* Simulation::boatById(int id) const {
    for (size_t i = 0; i < boats.size(); i++) if (boats[i]->id == id) return boats[i];
    return 0;
}

// Travel time from every cell to a berth, computed once per round and shared
const NavGrid::Field& Simulation::returnField(int berth) {
    if (!returnFieldReady[berth]) {
        grid.computeTo(grid.nearestFreeCell(harbor.berths[berth].dropPoint), returnFields[berth]);
        returnFieldReady[berth] = true;
    }
    return returnFields[berth];
}

// Distance along a ray to land or to another boat (used by the whiskers)
float Simulation::raycast(Vector2 from, Vector2 dir, float length, float radius, const RescueBoat* self) const {
    float hit = harbor.raycast(from, dir, length, radius);
    for (size_t i = 0; i < boats.size(); i++) {
        if (boats[i] == self || boats[i]->isAirborne()) continue;
        for (int k = 0; k < 2; k++) {
            Vector2 center = boats[i]->hullCircle(k);
            float r = HULL_CIRCLE_RADIUS + radius;
            Vector2 toCenter = Vector2Subtract(center, from);
            float along = Vector2DotProduct(toCenter, dir);
            if (along < 0.0f) continue;
            float sideSq = Vector2DotProduct(toCenter, toCenter) - along * along;
            if (sideSq > r * r) continue;
            float entry = along - sqrtf(r * r - sideSq);
            if (entry >= 0.0f && entry < hit) hit = entry;
        }
    }
    return hit;
}

void Simulation::addEvent(SimEventType type, int boatId, int capsuleId, Vector2 position, float value) {
    SimEvent e = { type, boatId, capsuleId, position, time, value };
    events.push_back(e);
    if (events.size() > 400) events.erase(events.begin(), events.begin() + 200);   // nobody is reading
}

void Simulation::broadcastUnavailable(int capsuleId) {
    for (size_t i = 0; i < boats.size(); i++) boats[i]->onCapsuleUnavailable(capsuleId);
}

// =============================================================================
//  One fixed step
// =============================================================================
void Simulation::step() {
    if (finished) return;

    // 1. Capsules surface on the seeded, time-based schedule
    for (size_t i = 0; i < capsules.size(); i++) {
        Capsule& c = capsules[i];
        if (c.state == CAPSULE_SCHEDULED && c.spawnTime <= time) {
            c.state = CAPSULE_AVAILABLE;
            c.stateTime = time;
            addEvent(EVENT_CAPSULE_SURFACED, -1, c.id, c.position);
        }
    }

    // 2. Sense and decide, in priority order
    for (size_t i = 0; i < boats.size(); i++) {
        RescueBoat* b = boats[i];
        if (b->stunImmunity > 0.0f) b->stunImmunity -= SIM_DT;
        if (b->isStunned()) {                 // hit by a missile: engines cut out for a moment
            b->stunTimer -= SIM_DT;
            if (b->stunTimer <= 0.0f) b->stunImmunity = 2.0f;
            b->throttle = 0.0f;
            b->rudder = 0.0f;
            b->reason = "Stunned by a missile hit - drifting";
            continue;
        }
        b->sense(*this);
        b->decide(*this);
    }

    // 3. Move everyone with the same physics, then separate overlapping boats
    for (size_t i = 0; i < boats.size(); i++) boats[i]->integrate(*this);
    resolveBoatContacts();
    for (size_t i = 0; i < boats.size(); i++) boats[i]->afterMove(*this);

    // 4. Contact episodes -> collision penalties
    for (size_t i = 0; i < boats.size(); i++) boats[i]->updateContactEpisode(*this);

    // 5. Pickups and deliveries
    resolveInteractions();

    time += SIM_DT;
    stepCount++;
    if (time >= roundSeconds) {
        finished = true;
        for (size_t i = 0; i < boats.size(); i++) boats[i]->finish();
        addEvent(EVENT_ROUND_OVER, -1, -1, Vector2Zero());
    }
}

void Simulation::resolveBoatContacts() {
    for (size_t i = 0; i < boats.size(); i++) {
        for (size_t j = i + 1; j < boats.size(); j++) {
            RescueBoat* a = boats[i];
            RescueBoat* b = boats[j];
            if (a->isAirborne() || b->isAirborne()) continue;   // aircraft fly over boats
            if (Vector2Distance(a->position, b->position) > HULL_LENGTH + 4.0f) continue;
            for (int ka = 0; ka < 2; ka++) {
                for (int kb = 0; kb < 2; kb++) {
                    Vector2 ca = a->hullCircle(ka), cb = b->hullCircle(kb);
                    Vector2 delta = Vector2Subtract(ca, cb);
                    float d = Vector2Length(delta);
                    float overlap = HULL_CIRCLE_RADIUS * 2.0f - d;
                    if (overlap <= 0.0f) continue;
                    Vector2 n = d > 1e-4f ? Vector2Scale(delta, 1.0f / d) : Vector2{ 1.0f, 0.0f };
                    a->position = Vector2Add(a->position, Vector2Scale(n, overlap * 0.5f));
                    b->position = Vector2Subtract(b->position, Vector2Scale(n, overlap * 0.5f));
                    a->touching = true;
                    b->touching = true;
                    a->speed *= 0.8f;
                    b->speed *= 0.8f;
                }
            }
        }
    }
}

// Pickup: be within PICKUP_RADIUS of your target, slower than PICKUP_MAX_SPEED,
// for PICKUP_DWELL seconds. Delivery works the same way at your berth.
// Boats are checked in priority order, so a capsule can never be awarded twice.
void Simulation::resolveInteractions() {
    for (size_t i = 0; i < boats.size(); i++) {
        RescueBoat* b = boats[i];
        if (!b->usesStandardInteractions()) { b->interact(*this); continue; }
        bool slow = b->groundSpeed() < PICKUP_MAX_SPEED;

        if (b->carrying < 0) {
            const Capsule* target = capsule(b->target);
            if (!target || target->state != CAPSULE_AVAILABLE ||
                Vector2Distance(b->position, target->position) > PICKUP_RADIUS || !slow) {
                b->pickupProgress = 0.0f;
                continue;
            }
            b->pickupProgress += SIM_DT;
            if (b->pickupProgress < PICKUP_DWELL) continue;
            b->takeAboard(*this, target->id);   // everyone else drops it immediately
        } else {
            Vector2 drop = harbor.berths[b->berth].dropPoint;
            if (Vector2Distance(b->position, drop) > DELIVERY_RADIUS || b->groundSpeed() >= DELIVERY_MAX_SPEED) {
                b->deliveryProgress = 0.0f;
                continue;
            }
            b->deliveryProgress += SIM_DT;
            if (b->deliveryProgress < DELIVERY_DWELL) continue;
            Capsule& c = capsules[b->carrying - 1];
            c.state = CAPSULE_DELIVERED;
            c.deliveredBy = b->id;
            c.carrierId = -1;
            c.stateTime = time;
            b->carrying = -1;
            b->deliveryProgress = 0.0f;
            b->metrics.deliveries++;
            b->metrics.cycleTimeTotal += time - b->metrics.cycleStart;
            b->metrics.completedCycles++;
            b->metrics.cycleStart = time;
            addEvent(EVENT_DELIVERY, b->id, c.id, drop);
        }
    }
}

// =============================================================================
//  Edit mode
// =============================================================================
bool Simulation::canPlaceCapsule(Vector2 p, const char** reason) const {
    if (!harbor.isValidCapsuleSpot(p, reason)) return false;
    for (size_t i = 0; i < capsules.size(); i++) {
        const Capsule& c = capsules[i];
        if ((c.state == CAPSULE_AVAILABLE || c.state == CAPSULE_SCHEDULED) && Vector2Distance(p, c.position) < CAPSULE_SPACING * 0.7f) {
            if (reason) *reason = "too close to another capsule";
            return false;
        }
    }
    int cell = grid.nearestFreeCell(p);
    if (cell < 0 || !returnFieldReady[0] || returnFields[0].cost[cell] == INFINITY) {
        if (reason) *reason = "no boat can reach it";
        return false;
    }
    for (size_t i = 0; i < boats.size(); i++) {
        if (Vector2Distance(p, boats[i]->position) < 30.0f) {
            if (reason) *reason = "too close to a boat";
            return false;
        }
    }
    return true;
}

bool Simulation::placeCapsule(Vector2 p) {
    if (!canPlaceCapsule(p, 0)) return false;
    Capsule c;
    c.id = (int)capsules.size() + 1;
    c.position = p;
    c.spawnTime = time;
    c.state = CAPSULE_AVAILABLE;
    c.carrierId = -1;
    c.deliveredBy = -1;
    c.stateTime = time;
    c.placedByHand = true;
    capsules.push_back(c);
    custom = true;
    return true;
}

bool Simulation::removeCapsuleNear(Vector2 p) {
    int best = -1;
    float bestDistance = 26.0f;
    for (size_t i = 0; i < capsules.size(); i++) {
        if (capsules[i].state != CAPSULE_AVAILABLE) continue;
        float d = Vector2Distance(p, capsules[i].position);
        if (d < bestDistance) { bestDistance = d; best = (int)i; }
    }
    if (best < 0) return false;
    capsules[best].state = CAPSULE_REMOVED;
    capsules[best].stateTime = time;
    custom = true;
    broadcastUnavailable(capsules[best].id);
    return true;
}
