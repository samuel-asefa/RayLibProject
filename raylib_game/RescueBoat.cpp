#include "RescueBoat.h"
#include "Simulation.h"
#include <algorithm>

const char* BoatStateName(BoatState s) {
    switch (s) {
        case STATE_SEARCHING:  return "Searching";
        case STATE_SELECTING:  return "Selecting target";
        case STATE_APPROACHING:return "Approaching";
        case STATE_COLLECTING: return "Collecting";
        case STATE_RETURNING:  return "Returning";
        case STATE_DELIVERING: return "Delivering";
        case STATE_RECOVERING: return "Recovering";
        default:               return "Finished";
    }
}

// =============================================================================
//  Genes
// =============================================================================
float Gene::progress() const {
    float span = limit - start;
    if (fabsf(span) < 1e-5f) return 1.0f;
    return Clamp((value - start) / span, 0.0f, 1.0f);
}

bool Gene::isMaxed() const { return fabsf(limit - value) <= fabsf(limit - start) * 0.02f + 1e-5f; }

static Gene MakeGene(const char* name, const char* unit, float start, float limit, float shownScale) {
    Gene g = { name, unit, start, start, limit, shownScale, 0 };
    return g;
}

// =============================================================================
//  Construction
// =============================================================================
RescueBoat::RescueBoat(ControllerType type, int id, const char* name, int berth, Vector2 position, float heading, uint64_t seed)
    : type(type), id(id), name(name), berth(berth), position(position), heading(heading), rng(seed) {
    velocity = Vector2Zero();
    speed = 0.0f;
    throttle = 0.0f;
    rudder = 0.0f;
    helm = 0.0f;
    state = STATE_SEARCHING;
    target = -1;
    carrying = -1;
    pickupProgress = 0.0f;
    deliveryProgress = 0.0f;
    reason = "Leaving the berth";
    aimPoint = position;
    desiredHeading = heading;
    touching = false;
    inContactEpisode = false;
    contactClear = 0.0f;
    avoiding = false;
    stunTimer = 0.0f;
    stunImmunity = 0.0f;
    avoidSide = 1.0f;
    avoidHold = 0.0f;
    sonarWave = 0.0f;
    sonarActive = false;
    pingClock = 1e6f;          // ping on the very first step
    stuckClock = 0.0f;
    stuckAnchor = position;
    stuckHeadingAnchor = heading;
    watchGoal = -999;
    watchBest = 0.0f;
    watchClock = 0.0f;
    recoveryTimer = 0.0f;
    recoverySide = 1.0f;
    stateBeforeRecovery = STATE_SEARCHING;
    for (int i = 0; i < 5; i++) { feelers[i].from = position; feelers[i].to = position; feelers[i].fraction = 1.0f; }

    genes = StockGenes(type);
}

// Stock equipment is identical for every controller. Only the third gene
// differs: it tunes the part of the controller that is unique to it.
std::vector<Gene> RescueBoat::StockGenes(ControllerType type) {
    std::vector<Gene> g;
    //                   name             unit   stock                limit   HUD scale
    g.push_back(MakeGene("Sonar Range",   "m",   SONAR_RANGE,         560.0f, METERS_PER_UNIT));
    g.push_back(MakeGene("Ping Interval", "s",   SONAR_PING_INTERVAL, 0.5f,   1.0f));
    if (type == CONTROLLER_STRIKER) {        // the X-wing: detection range, missile reload, blast radius
        g.clear();
        g.push_back(MakeGene("Detect Range",  "m", 200.0f, 420.0f, METERS_PER_UNIT));
        g.push_back(MakeGene("Reload Time",   "s", 10.0f,  4.0f,   1.0f));
        g.push_back(MakeGene("Blast Radius",  "m", 55.0f,  110.0f, METERS_PER_UNIT));
    } else if (type == CONTROLLER_NAVIGATOR) {
        g.push_back(MakeGene("Replan Interval", "s", NAV_REPLAN_INTERVAL, 0.5f, 1.0f));
    } else {                                 // HYBRID: the boat's sonar + the X-wing's missiles
        g[GENE_PING_INTERVAL] = MakeGene("Reload Time", "s", 12.0f, 5.0f, 1.0f);
        g.push_back(MakeGene("Blast Radius", "m", 45.0f, 100.0f, METERS_PER_UNIT));
    }
    return g;
}

void RescueBoat::finish() {
    state = STATE_FINISHED;
    throttle = 0.0f;
    rudder = 0.0f;
}

Vector2 RescueBoat::hullCircle(int which) const {
    float offset = which == 0 ? HULL_CIRCLE_OFFSET : -HULL_CIRCLE_OFFSET;
    return Vector2Add(position, Vector2Scale(forward(), offset));
}

Vector2 RescueBoat::homePoint(const Simulation& sim) const { return berthDropPoint(sim); }

void RescueBoat::takeAboard(Simulation& sim, int capsuleId) {
    Capsule& c = sim.capsules[capsuleId - 1];
    c.state = CAPSULE_CARRIED;
    c.carrierId = id;
    c.stateTime = sim.time;
    carrying = capsuleId;
    target = -1;
    pickupProgress = 0.0f;
    metrics.pickups++;
    sim.addEvent(EVENT_PICKUP, id, capsuleId, c.position);
    for (size_t i = 0; i < sim.boats.size(); i++) sim.boats[i]->onCapsuleUnavailable(capsuleId);
}

Vector2 RescueBoat::berthDropPoint(const Simulation& sim) const {
    return sim.harbor.berths[berth].dropPoint;
}

bool RescueBoat::knows(int capsuleId) const {
    return std::find(known.begin(), known.end(), capsuleId) != known.end();
}

void RescueBoat::forget(int capsuleId) {
    known.erase(std::remove(known.begin(), known.end(), capsuleId), known.end());
}

void RescueBoat::onCapsuleUnavailable(int capsuleId) {
    forget(capsuleId);
    if (target == capsuleId) {           // someone else got it: reconsider right away
        target = -1;
        pickupProgress = 0.0f;
        reason = "Target was collected by another boat - choosing again";
    }
}

// =============================================================================
//  Sonar: a ping's wavefront grows outward; a capsule is detected the moment
//  the wavefront passes it. Detected capsules are remembered until collected.
// =============================================================================
void RescueBoat::sense(Simulation& sim) {
    if (state == STATE_FINISHED) return;
    for (size_t i = 0; i < known.size();) {
        if (!sim.isAvailable(known[i])) known.erase(known.begin() + i);
        else i++;
    }

    float range = genes[GENE_SONAR_RANGE].value;
    pingClock += SIM_DT;
    if (pingClock >= pingInterval()) {
        pingClock = 0.0f;
        sonarWave = 0.0f;
        sonarActive = true;
    }
    bool sweeping = sonarActive;
    float previousWave = sonarWave;
    if (sonarActive) {
        sonarWave += SONAR_WAVE_SPEED * SIM_DT;
        if (sonarWave >= range) { sonarWave = range; sonarActive = false; }
    }

    bool lagging = false;
    for (size_t i = 0; i < sim.capsules.size(); i++) {
        const Capsule& c = sim.capsules[i];
        if (c.state != CAPSULE_AVAILABLE || knows(c.id)) continue;
        float d = Vector2Distance(position, c.position);
        bool heard = (sweeping && d > previousWave && d <= sonarWave) || d <= SONAR_CLOSE_RANGE;
        if (heard) {
            known.push_back(c.id);
            sim.addEvent(EVENT_DETECTED, id, c.id, c.position);
        } else if (d <= range) {
            lagging = true;
        }
    }
    if (known.empty() && carrying < 0) metrics.searchTime += SIM_DT;
    if (lagging) metrics.detectionLag += SIM_DT;
}

// =============================================================================
//  Physics (identical for every boat)
// =============================================================================
void RescueBoat::integrate(Simulation& sim) {
    Vector2 previous = position;
    throttle = Clamp(throttle, -1.0f, 1.0f);
    rudder = Clamp(rudder, -1.0f, 1.0f);
    if (state == STATE_FINISHED) { throttle = 0.0f; rudder = 0.0f; }

    // Engine: speed moves toward the throttle setting at a limited rate
    float targetSpeed = throttle >= 0.0f ? throttle * BOAT_MAX_SPEED : throttle * BOAT_REVERSE_SPEED;
    bool speedingUp = fabsf(targetSpeed) > fabsf(speed) && targetSpeed * speed >= 0.0f;
    speed = MoveToward(speed, targetSpeed, (speedingUp ? BOAT_ACCEL : BOAT_BRAKE) * SIM_DT);

    // Rudder: a boat turns faster when it is moving (but can creep around when slow)
    float turnFactor = Clamp(BOAT_MIN_TURN + fabsf(speed) / BOAT_MAX_SPEED, 0.0f, 1.0f);
    // The rudder swings toward the controller's setting at a limited rate, so a
    // new decision becomes a smooth curve instead of an instant snap.
    helm = MoveToward(helm, rudder, RUDDER_RATE * SIM_DT);
    heading = WrapPi(heading + helm * BOAT_TURN_RATE * turnFactor * SIM_DT);

    // Ground velocity = hull velocity + the water's own movement
    velocity = Vector2Add(Vector2Scale(forward(), speed), sim.harbor.currentAt(position));
    position = Vector2Add(position, Vector2Scale(velocity, SIM_DT));

    // Push both hull circles out of anything solid
    touching = false;
    for (int pass = 0; pass < 2; pass++) {
        for (int k = 0; k < 2; k++) {
            Vector2 c = hullCircle(k);
            float d = sim.harbor.distance(c);
            if (d < HULL_CIRCLE_RADIUS) {
                position = Vector2Add(position, Vector2Scale(sim.harbor.normal(c), HULL_CIRCLE_RADIUS - d));
                touching = true;
            }
        }
    }
    if (touching) speed *= 0.6f;

    // Never let a bad number escape into the simulation
    if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(heading) || !std::isfinite(speed)) {
        position = previous;
        speed = 0.0f;
        heading = 0.0f;
    }
    position = Vector2Clamp(position, { 4.0f, 4.0f }, { WORLD_W - 4.0f, WORLD_H - 4.0f });
    metrics.distance += Vector2Distance(previous, position);
}

// A collision is counted once per contact episode: when contact starts after
// at least CONTACT_EPISODE_GAP seconds of clear water.
void RescueBoat::updateContactEpisode(Simulation& sim) {
    if (touching) {
        contactClear = 0.0f;
        if (!inContactEpisode) {
            inContactEpisode = true;
            metrics.collisions++;
            sim.addEvent(EVENT_COLLISION, id, -1, position);
        }
    } else if (inContactEpisode) {
        contactClear += SIM_DT;
        if (contactClear >= CONTACT_EPISODE_GAP) inContactEpisode = false;
    }
}

// =============================================================================
//  The shared autopilot: steer the hull so the GROUND track points at `point`.
//  It subtracts the current from the wanted ground velocity, so the bow points
//  slightly into the current (crabbing) instead of being swept sideways.
// =============================================================================
void RescueBoat::driveToward(const Simulation& sim, Vector2 point, float desiredSpeed) {
    aimPoint = point;
    Vector2 toPoint = Vector2Subtract(point, position);
    float distance = Vector2Length(toPoint);
    Vector2 wantedGround = distance > 0.5f ? Vector2Scale(toPoint, desiredSpeed / distance) : Vector2Zero();
    Vector2 throughWater = Vector2Subtract(wantedGround, sim.harbor.currentAt(position));
    float needed = Vector2Length(throughWater);

    desiredHeading = needed > 1.0f ? atan2f(throughWater.y, throughWater.x) : heading;
    float error = WrapPi(desiredHeading - heading);
    // Proportional steering with damping: the current turn rate is subtracted
    // so the bow eases onto the new heading instead of swinging past it.
    float turnFactor = Clamp(BOAT_MIN_TURN + fabsf(speed) / BOAT_MAX_SPEED, 0.0f, 1.0f);
    float yawRate = helm * BOAT_TURN_RATE * turnFactor;
    rudder = Clamp(error * STEER_GAIN - yawRate * STEER_DAMPING, -1.0f, 1.0f);
    float alignment = Clamp(1.0f - fabsf(error) / 1.4f, 0.25f, 1.0f);   // slow down to make tight turns
    throttle = Clamp(needed / BOAT_MAX_SPEED, 0.0f, 1.0f) * alignment;
}

// Reynolds "arrive": full speed far away, slowing inside slowRadius
float RescueBoat::arriveSpeed(float distance, float slowRadius) const {
    float cruise = BOAT_MAX_SPEED * CRUISE_FRACTION;
    if (distance >= slowRadius) return cruise;
    return cruise * (distance / slowRadius) * 0.9f;
}

// Five whiskers look ahead. Only obstacles between the boat and its goal
// matter (whiskers are cut at the goal distance), so a boat can still come
// alongside its berth. If a whisker hits, the boat turns toward the side with
// more room and eases off the throttle. Once a side is chosen it is kept for
// a moment, so the boat follows the shoreline instead of dithering in a bay.
void RescueBoat::avoidObstacles(const Simulation& sim, float goalDistance, float reach) {
    const float angles[5] = { 0.0f, -0.45f, 0.45f, -1.0f, 1.0f };
    const float lengthScale[5] = { 1.0f, 0.85f, 0.85f, 0.55f, 0.55f };
    float baseLength = (40.0f + fabsf(speed) * 0.9f) * reach;
    float fraction[5];
    avoiding = false;
    for (int i = 0; i < 5; i++) {
        float length = fmaxf(fminf(baseLength * lengthScale[i], goalDistance + 10.0f), 14.0f);
        float angle = heading + angles[i];
        Vector2 dir = { cosf(angle), sinf(angle) };
        Vector2 from = Vector2Add(position, Vector2Scale(forward(), 8.0f));
        float hit = sim.raycast(from, dir, length, 7.0f, this);
        fraction[i] = hit / length;
        feelers[i].from = from;
        feelers[i].to = Vector2Add(from, Vector2Scale(dir, hit));
        feelers[i].fraction = fraction[i];
    }
    // Rule of the road (same for every boat): another boat close ahead means
    // ease off and turn to starboard, so two boats meeting both turn away.
    for (size_t i = 0; i < sim.boats.size(); i++) {
        const RescueBoat* other = sim.boats[i];
        if (other == this || other->state == STATE_FINISHED || other->isAirborne()) continue;
        Vector2 toOther = Vector2Subtract(other->position, position);
        float d = Vector2Length(toOther);
        if (d > 64.0f || d < 0.01f) continue;
        float bearing = WrapPi(atan2f(toOther.y, toOther.x) - heading);
        if (fabsf(bearing) > 1.2f) continue;                  // not ahead of us
        float closeness = 1.0f - d / 64.0f;
        throttle *= Clamp(1.0f - closeness * 0.8f, 0.3f, 1.0f);
        rudder = Clamp(rudder + closeness * 0.9f, -1.0f, 1.0f);
        avoiding = true;
    }

    float front = fminf(fraction[0], fminf(fraction[1], fraction[2]) + 0.15f);
    if (avoidHold > 0.0f) avoidHold -= SIM_DT;
    if (front >= 0.999f) return;
    avoiding = true;

    if (avoidHold <= 0.0f) {
        float leftRoom = fraction[1] + fraction[3];
        float rightRoom = fraction[2] + fraction[4];
        avoidSide = rightRoom >= leftRoom ? 1.0f : -1.0f;   // +1 turns clockwise (to starboard)
    }
    avoidHold = 1.0f;                                        // keep this side while the obstacle is there
    float urgency = Clamp((1.0f - front) * 1.6f, 0.0f, 1.0f);
    rudder = Lerp(rudder, avoidSide, urgency);
    throttle *= Clamp(front * 1.2f, 0.4f, 1.0f);
}

// Stuck = trying to move, yet in the last STUCK_CHECK_INTERVAL seconds it
// neither covered STUCK_MIN_PROGRESS nor turned much (a boat pivoting on the
// spot after a pickup is turning, not stuck).
bool RescueBoat::detectStuck(bool tryingToMove) {
    stuckClock += SIM_DT;
    if (stuckClock < STUCK_CHECK_INTERVAL) return false;
    stuckClock = 0.0f;
    float moved = Vector2Distance(position, stuckAnchor);
    float turned = fabsf(WrapPi(heading - stuckHeadingAnchor));
    stuckAnchor = position;
    stuckHeadingAnchor = heading;
    if (tryingToMove && moved < STUCK_MIN_PROGRESS && turned < 35.0f * DEG2RAD) {
        metrics.stuckEvents++;
        return true;
    }
    return false;
}

// Watchdog: if the distance to the current goal has not improved by 10 units
// for PROGRESS_TIMEOUT seconds, the boat is going round in circles - treat it
// exactly like being stuck. goalKey identifies the goal so a new goal resets it.
bool RescueBoat::noProgress(float goalDistance, int goalKey) {
    if (goalKey != watchGoal) { watchGoal = goalKey; watchBest = goalDistance; watchClock = 0.0f; return false; }
    if (goalDistance < watchBest - 10.0f) { watchBest = goalDistance; watchClock = 0.0f; return false; }
    watchClock += SIM_DT;
    if (watchClock < PROGRESS_TIMEOUT) return false;
    watchClock = 0.0f;
    watchBest = goalDistance;
    metrics.stuckEvents++;
    return true;
}

void RescueBoat::beginRecovery(Simulation& sim) {
    // Reverse while swinging the bow toward whichever side has more open water
    float left = sim.raycast(position, { cosf(heading - 1.1f), sinf(heading - 1.1f) }, 90.0f, 8.0f, this);
    float right = sim.raycast(position, { cosf(heading + 1.1f), sinf(heading + 1.1f) }, 90.0f, 8.0f, this);
    recoverySide = right >= left ? 1.0f : -1.0f;
    recoveryTimer = RECOVERY_TIME;
    stateBeforeRecovery = state;
    state = STATE_RECOVERING;
    reason = "Stuck - reversing away and turning toward open water";
    sim.addEvent(EVENT_STUCK, id, target, position);
}

bool RescueBoat::runRecovery() {
    recoveryTimer -= SIM_DT;
    throttle = -0.8f;
    rudder = recoverySide;
    if (recoveryTimer > 0.0f) return true;
    state = stateBeforeRecovery;
    stuckClock = 0.0f;
    stuckAnchor = position;
    stuckHeadingAnchor = heading;
    return false;
}

void RescueBoat::setTarget(Simulation& sim, int capsuleId) {
    if (capsuleId == target) return;
    if (target >= 0 && capsuleId >= 0) metrics.targetSwitches++;
    target = capsuleId;
    pickupProgress = 0.0f;
    if (capsuleId >= 0) {
        const Capsule* c = sim.capsule(capsuleId);
        sim.addEvent(EVENT_TARGET_CHOSEN, id, capsuleId, c ? c->position : position);
    }
}

// =============================================================================
//  Evolution (Training Season only)
// =============================================================================
// Each gene gets a "need" score from what held the boat back this round; the
// neediest gene that is not already at its limit is the one that evolves.
int RescueBoat::chooseGeneToEvolve() const {
    float need[GENE_COUNT];
    need[GENE_SONAR_RANGE]   = metrics.searchTime * 0.10f;     // often knew of no capsule
    need[GENE_PING_INTERVAL] = metrics.detectionLag * 0.08f;   // capsules sat in range unheard
    need[GENE_SPECIAL]       = specialGeneNeed();
    int best = -1;
    float bestNeed = -1.0f;
    for (int i = 0; i < GENE_COUNT; i++) {
        if (genes[i].isMaxed()) continue;
        if (need[i] > bestNeed) { bestNeed = need[i]; best = i; }
    }
    return best;
}

// Close part of the gap to the gene's limit: upgrades shrink as the gene nears
// its limit, so evolution can never push a value past it.
void RescueBoat::evolveGene(int slot, float fraction) {
    Gene& g = genes[slot];
    g.value += (g.limit - g.value) * fraction;
    g.level++;
}

void RescueBoat::inheritGenes(const std::vector<Gene>& parent, float mutation, Rng& random) {
    for (size_t i = 0; i < genes.size() && i < parent.size(); i++) {
        Gene& g = genes[i];
        g.value = parent[i].value * random.range(1.0f - mutation, 1.0f + mutation);
        g.level = parent[i].level;
        g.value = Clamp(g.value, fminf(g.start, g.limit), fmaxf(g.start, g.limit));
    }
}
