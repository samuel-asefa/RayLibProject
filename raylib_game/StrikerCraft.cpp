#include "StrikerCraft.h"
#include "Simulation.h"
#include <algorithm>
#include <cstdio>

StrikerCraft::StrikerCraft(int id, const char* name, int berth, uint64_t seed)
    : RescueBoat(CONTROLLER_STRIKER, id, name, berth, Helipad(), -PI / 2.0f, seed) {
    acceleration = Vector2Zero();
    weights[0] = 1.0f; weights[1] = 0.0f; weights[2] = 0.0f;
    mode = MODE_WANDER;
    modeTarget = position;
    wanderAngle = rng.range(0.0f, 2.0f * PI);
    launcher.reloadTimer = rng.range(1.0f, 3.0f);   // staggered first shot
    hasMemory = false;
    memory = position;
    memoryTimer = 0.0f;
    idleRange = 0.0f;
    reason = "Lifting off from the helipad";
}

float StrikerCraft::reloadFraction() const { return launcher.fraction(genes[GENE_PING_INTERVAL].value); }

void StrikerCraft::onCapsuleUnavailable(int capsuleId) {
    RescueBoat::onCapsuleUnavailable(capsuleId);
    launcher.forget(capsuleId);
}

// No sonar: everything inside the detection radius is seen at once.
void StrikerCraft::sense(Simulation& sim) {
    if (state == STATE_FINISHED) return;
    known.clear();
    float range = genes[GENE_SONAR_RANGE].value;
    for (size_t i = 0; i < sim.capsules.size(); i++) {
        const Capsule& c = sim.capsules[i];
        if (c.state == CAPSULE_AVAILABLE && Vector2Distance(position, c.position) <= range) known.push_back(c.id);
    }
    if (known.empty() && cargo.empty()) { metrics.searchTime += SIM_DT; idleRange += SIM_DT; }
}

// Reynolds seek: steering = desired velocity - velocity, limited by max force
Vector2 StrikerCraft::seekForce(Vector2 target, float desiredSpeed) const {
    Vector2 toTarget = Vector2Subtract(target, position);
    if (Vector2Length(toTarget) < 0.01f) return Vector2Zero();
    Vector2 desired = Vector2Scale(Vector2Normalize(toTarget), desiredSpeed);
    return Vector2ClampValue(Vector2Subtract(desired, velocity), 0.0f, STRIKER_MAX_FORCE);
}

void StrikerCraft::decide(Simulation& sim) {
    float dt = SIM_DT;
    launcher.tick(dt);
    if (hasMemory) {
        memoryTimer -= dt;
        if (memoryTimer <= 0.0f || Vector2Distance(position, memory) < 35.0f) hasMemory = false;
    }

    // ---- choose a mode ----------------------------------------------------------
    int nearest = -1;
    float nearestDistance = 1e9f;
    for (size_t i = 0; i < known.size(); i++) {
        float d = Vector2Distance(position, sim.capsule(known[i])->position);
        if (d < nearestDistance) { nearestDistance = d; nearest = known[i]; }
    }
    bool holdFull = (int)cargo.size() >= STRIKER_HOLD;
    bool goHome = holdFull || (!cargo.empty() && (nearest < 0 || sim.timeLeft() < 12.0f));
    Vector2 home = Helipad();
    float desiredSpeed = STRIKER_MAX_SPEED;
    char text[160];

    if (goHome) {
        setTarget(sim, -1);
        mode = MODE_SEEK;
        modeTarget = home;
        float d = Vector2Distance(position, home);
        desiredSpeed = STRIKER_MAX_SPEED * Clamp(d / 110.0f, 0.15f, 1.0f);    // arrive at the pad
        state = d <= DELIVERY_RADIUS ? STATE_DELIVERING : STATE_RETURNING;
        snprintf(text, sizeof(text), "%s - flying %d capsule%s to the helipad", holdFull ? "Hold full" : "Nothing left in range",
                 (int)cargo.size(), cargo.size() == 1 ? "" : "s");
    } else if (nearest >= 0) {
        if (nearest != target) setTarget(sim, nearest);
        mode = MODE_SEEK;
        modeTarget = sim.capsule(nearest)->position;
        desiredSpeed = STRIKER_MAX_SPEED * Clamp(nearestDistance / 90.0f, 0.2f, 1.0f);
        state = nearestDistance <= PICKUP_RADIUS ? STATE_COLLECTING : STATE_APPROACHING;
        snprintf(text, sizeof(text), "Seeking C%d, the nearest capsule in range (%.0f m). Hold %d/%d",
                 nearest, nearestDistance * METERS_PER_UNIT, (int)cargo.size(), STRIKER_HOLD);
    } else if (hasMemory) {
        setTarget(sim, -1);
        mode = MODE_MEMORY;
        modeTarget = memory;
        state = STATE_SEARCHING;
        snprintf(text, sizeof(text), "Nothing in range - heading back to where it last found a capsule");
    } else {
        setTarget(sim, -1);
        mode = MODE_WANDER;
        state = STATE_SEARCHING;
        snprintf(text, sizeof(text), "Nothing in range - wandering (detection %.0f m)", genes[GENE_SONAR_RANGE].value * METERS_PER_UNIT);
    }
    reason = text;

    // ---- blended steering: weights ease toward the chosen mode ----------------
    float k = 1.0f - expf(-5.0f * dt);
    for (int i = 0; i < 3; i++) weights[i] += ((i == (int)mode ? 1.0f : 0.0f) - weights[i]) * k;
    Vector2 total = Vector2Zero();
    float sum = 0.0f;
    if (weights[MODE_WANDER] > 0.01f) {
        wanderAngle += rng.range(-1.0f, 1.0f) * 9.0f * dt;
        Vector2 dir = Vector2Length(velocity) > 1.0f ? Vector2Normalize(velocity) : forward();
        float base = atan2f(dir.y, dir.x);
        Vector2 center = Vector2Add(position, Vector2Scale(dir, 50.0f));
        Vector2 wanderPoint = { center.x + cosf(base + wanderAngle) * 25.0f, center.y + sinf(base + wanderAngle) * 25.0f };
        // Roam the whole harbor: only when it strays over the coast or near the
        // map edge is the wander point nudged back toward the middle of the water
        Vector2 middle = { (58.0f + WORLD_W) * 0.5f, WORLD_H * 0.5f };
        bool straying = position.x < 130.0f || position.x > WORLD_W - 90.0f || position.y < 80.0f || position.y > WORLD_H - 80.0f;
        if (straying) wanderPoint = Vector2Lerp(wanderPoint, middle, 0.15f);
        total = Vector2Add(total, Vector2Scale(seekForce(wanderPoint, STRIKER_MAX_SPEED * 0.8f), weights[MODE_WANDER]));
        sum += weights[MODE_WANDER];
    }
    if (weights[MODE_SEEK] > 0.01f) { total = Vector2Add(total, Vector2Scale(seekForce(modeTarget, desiredSpeed), weights[MODE_SEEK])); sum += weights[MODE_SEEK]; }
    if (weights[MODE_MEMORY] > 0.01f) { total = Vector2Add(total, Vector2Scale(seekForce(memory, STRIKER_MAX_SPEED), weights[MODE_MEMORY])); sum += weights[MODE_MEMORY]; }
    acceleration = sum > 0.01f ? Vector2Scale(total, 1.0f / sum) : Vector2Zero();

    // Curve away from the edge of the world (stronger the closer it gets)
    const float margin = 40.0f;
    Vector2 desired = velocity;
    bool nearEdge = false;
    if (position.x < margin) { desired.x = STRIKER_MAX_SPEED; nearEdge = true; }
    if (position.x > WORLD_W - margin) { desired.x = -STRIKER_MAX_SPEED; nearEdge = true; }
    if (position.y < margin) { desired.y = STRIKER_MAX_SPEED; nearEdge = true; }
    if (position.y > WORLD_H - margin) { desired.y = -STRIKER_MAX_SPEED; nearEdge = true; }
    if (nearEdge && !goHome) {
        Vector2 steer = Vector2Subtract(Vector2Scale(Vector2Normalize(desired), STRIKER_MAX_SPEED), velocity);
        acceleration = Vector2Add(acceleration, Vector2ClampValue(steer, 0.0f, STRIKER_MAX_FORCE * 1.5f));
    }

    route.assign(1, position);
    route.push_back(modeTarget);
    aimPoint = modeTarget;

    // ---- fire a missile at the best cluster ------------------------------------
    std::string fired;
    if (!goHome && launcher.tryFire(sim, *this, genes[GENE_SPECIAL].value, genes[GENE_PING_INTERVAL].value, rng, fired)) {
        velocity = Vector2Subtract(velocity, Vector2Scale(forward(), 25.0f));   // launch recoil
        reason = fired;
    }
}

// Flight physics from the partner's agent: force -> velocity (capped) -> position,
// heading eases toward the direction of travel. Currents don't affect it.
void StrikerCraft::integrate(Simulation& sim) {
    Vector2 previous = position;
    if (state == STATE_FINISHED || isStunned()) acceleration = Vector2Zero();
    acceleration = Vector2ClampValue(acceleration, 0.0f, STRIKER_MAX_FORCE * 1.5f);
    velocity = Vector2Add(velocity, Vector2Scale(acceleration, SIM_DT));
    velocity = Vector2ClampValue(velocity, 0.0f, STRIKER_MAX_SPEED);
    if (state == STATE_FINISHED || isStunned()) velocity = Vector2Scale(velocity, expf(-3.0f * SIM_DT));
    position = Vector2Add(position, Vector2Scale(velocity, SIM_DT));
    position = Vector2Clamp(position, { 6.0f, 6.0f }, { WORLD_W - 6.0f, WORLD_H - 6.0f });
    acceleration = Vector2Zero();
    speed = Vector2Length(velocity);
    if (speed > 10.0f) {
        float target = atan2f(velocity.y, velocity.x);
        heading = WrapPi(heading + WrapPi(target - heading) * (1.0f - expf(-10.0f * SIM_DT)));
    }
    if (!std::isfinite(position.x) || !std::isfinite(position.y)) { position = previous; velocity = Vector2Zero(); }
    touching = false;   // it flies: it never collides
    metrics.distance += Vector2Distance(previous, position);
    carrying = cargo.empty() ? -1 : cargo[0];
}

void StrikerCraft::takeAboard(Simulation& sim, int capsuleId) {
    Capsule& c = sim.capsules[capsuleId - 1];
    c.state = CAPSULE_CARRIED;
    c.carrierId = id;
    c.stateTime = sim.time;
    cargo.push_back(capsuleId);
    carrying = cargo[0];
    if (target == capsuleId) target = -1;
    metrics.pickups++;
    hasMemory = true;                        // remember where capsules were found
    memory = c.position;
    memoryTimer = 8.0f;
    sim.addEvent(EVENT_PICKUP, id, capsuleId, c.position);
    for (size_t i = 0; i < sim.boats.size(); i++) sim.boats[i]->onCapsuleUnavailable(capsuleId);
}

void StrikerCraft::interact(Simulation& sim) {
    launcher.update(sim, *this);                       // missiles in flight

    if (state == STATE_FINISHED) return;
    bool slow = groundSpeed() < PICKUP_MAX_SPEED;

    // ---- hover pickup (same radius / speed / dwell rule as the boats) ----------------
    const Capsule* t = sim.capsule(target);
    if (t && t->state == CAPSULE_AVAILABLE && (int)cargo.size() < STRIKER_HOLD &&
        Vector2Distance(position, t->position) <= PICKUP_RADIUS && slow) {
        pickupProgress += SIM_DT;
        if (pickupProgress >= PICKUP_DWELL) { pickupProgress = 0.0f; int id2 = target; target = -1; takeAboard(sim, id2); }
    } else {
        pickupProgress = 0.0f;
    }

    // ---- delivery at the helipad: everything in the hold lands at once ---------------
    if (!cargo.empty() && Vector2Distance(position, Helipad()) <= DELIVERY_RADIUS && groundSpeed() < DELIVERY_MAX_SPEED) {
        deliveryProgress += SIM_DT;
        if (deliveryProgress >= DELIVERY_DWELL) {
            float cycle = sim.time - metrics.cycleStart;
            for (size_t i = 0; i < cargo.size(); i++) {
                Capsule& c = sim.capsules[cargo[i] - 1];
                c.state = CAPSULE_DELIVERED;
                c.deliveredBy = id;
                c.carrierId = -1;
                c.stateTime = sim.time;
                metrics.deliveries++;
                sim.addEvent(EVENT_DELIVERY, id, c.id, Helipad());
            }
            // the trip's time is shared by the capsules it brought home
            metrics.cycleTimeTotal += cycle;
            metrics.completedCycles += (int)cargo.size();
            metrics.cycleStart = sim.time;
            cargo.clear();
            carrying = -1;
            deliveryProgress = 0.0f;
        }
    } else {
        deliveryProgress = 0.0f;
    }
}

// Season: which gene held it back the most
float StrikerCraft::specialGeneNeed() const { return launcher.emptyShots * 1.0f; }      // blasts that caught nothing

int StrikerCraft::chooseGeneToEvolve() const {
    float need[GENE_COUNT];
    need[GENE_SONAR_RANGE]   = idleRange * 0.10f;               // often saw nothing -> detect further
    need[GENE_PING_INTERVAL] = launcher.shotsFired > 0 ? 1.5f : 0.5f;     // reload faster
    need[GENE_SPECIAL]       = specialGeneNeed();               // bigger blast
    int best = -1;
    float bestNeed = -1.0f;
    for (int i = 0; i < GENE_COUNT; i++) {
        if (genes[i].isMaxed()) continue;
        if (need[i] > bestNeed) { bestNeed = need[i]; best = i; }
    }
    return best;
}
