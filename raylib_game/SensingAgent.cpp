#include "SensingAgent.h"
#include "World.h"
#include "Hud.h"

const float RADAR_MEMORY = 8.0f;    // seconds a detected food is remembered
const float PING_TIME    = 0.8f;    // length of the "ping" animation

// Four little corner brackets around a point (marks a remembered food).
static void DrawCorners(Vector2 c, float r, float len, float thick, Color color) {
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) {
            Vector2 corner = { c.x + sx * r, c.y + sy * r };
            DrawLineEx(corner, { corner.x - sx * len, corner.y }, thick, color);
            DrawLineEx(corner, { corner.x, corner.y - sy * len }, thick, color);
        }
    }
}

// =============================================================================
//  RadarScanner  (the Sensor's evolutionary feature)
// =============================================================================
RadarScanner::RadarScanner() {
    sweepAngle = RandFloat(0.0f, 2.0f * PI);
    currentTarget = -1;
    resetStats();
}

void RadarScanner::resetStats() {
    searchTime = 0.0f;
    unseenTime = 0.0f;
    lostTargets = 0;
    detections = 0;
}

bool RadarScanner::knows(int foodIndex) const {
    for (size_t i = 0; i < contacts.size(); i++) {
        if (contacts[i].foodIndex == foodIndex) return true;
    }
    return false;
}

void RadarScanner::update(const Player& owner, World& world, float range, float sweepDegreesPerSecond) {
    Vector2 me = owner.getPosition();

    // 1) Rotate the radar beam (time based: degrees per second)
    float previousAngle = sweepAngle;
    float sweptThisStep = sweepDegreesPerSecond * DEG2RAD * SIM_DT;
    sweepAngle = WrapAngle(sweepAngle + sweptThisStep);

    // 2) Age the ping animations
    for (size_t i = 0; i < pings.size();) {
        pings[i].age += SIM_DT;
        if (pings[i].age > PING_TIME) { pings[i] = pings.back(); pings.pop_back(); }
        else i++;
    }

    // 3) Forget contacts that were eaten, captured by a beam, or are too old
    for (size_t i = 0; i < contacts.size();) {
        contacts[i].age += SIM_DT;
        const Food& f = world.foods[contacts[i].foodIndex];
        if (!f.active || f.captured || contacts[i].age > RADAR_MEMORY) contacts.erase(contacts.begin() + i);
        else i++;
    }

    // 4) Detect: a food in range is found only when the beam sweeps across its
    //    angle this step (or when the food is practically touching us).
    bool missedSomething = false;
    for (size_t i = 0; i < world.foods.size(); i++) {
        const Food& f = world.foods[i];
        if (!f.active || f.captured) continue;
        float d = Vector2Distance(me, f.position);
        if (d > range || knows((int)i)) continue;

        float angleToFood = atan2f(f.position.y - me.y, f.position.x - me.x);
        float sinceBeam = WrapAngle(angleToFood - previousAngle);   // how far past the old beam angle
        if (sinceBeam <= sweptThisStep || d < AGENT_RADIUS * 2.5f) {
            Contact c = { (int)i, 0.0f };
            contacts.push_back(c);
            Ping p = { f.position, 0.0f };
            pings.push_back(p);
            detections++;
        } else {
            missedSomething = true;    // it is in range, but the beam hasn't reached it yet
        }
    }

    if (contacts.empty()) searchTime += SIM_DT;
    if (missedSomething) unseenTime += SIM_DT;
}

// Pick the best remembered food. The Sensor estimates how long it would take
// itself and every rival to reach each food (distance minus reach, divided by
// speed). If a rival would clearly win the race, that food is "contested"
// and skipped. This is the Sensor's side of the agent relationship.
int RadarScanner::chooseTarget(const Player& owner, World& world) {
    Vector2 me = owner.getPosition();

    // Did a rival take the food we were chasing?
    if (currentTarget >= 0) {
        const Food& old = world.foods[currentTarget];
        if (!old.active || old.captured) {
            lostTargets++;
            currentTarget = -1;
        }
    }

    contested.clear();
    int best = -1;
    float bestScore = 1e9f;
    float mySpeed = fmaxf(owner.getMaxSpeed(), 0.1f);

    for (size_t c = 0; c < contacts.size(); c++) {
        int index = contacts[c].foodIndex;
        const Food& f = world.foods[index];
        float myTime = fmaxf(0.0f, Vector2Distance(me, f.position) - owner.grabReach()) / mySpeed;

        float rivalTime = 1e9f;
        for (size_t a = 0; a < world.agents.size(); a++) {
            const Player* other = world.agents[a];
            if (other == &owner || other->isEliminated()) continue;
            float reachDist = fmaxf(0.0f, Vector2Distance(other->getPosition(), f.position) - other->grabReach());
            // A blind Wanderer (no radar) isn't heading for the food on purpose,
            // so it is only a threat if the food is already inside its beam.
            if (other->radarRange() <= 0.0f && reachDist > 0.0f) continue;
            float t = reachDist / fmaxf(other->getMaxSpeed(), 0.1f);
            if (t < rivalTime) rivalTime = t;
        }

        if (rivalTime < myTime * 0.6f) {   // a rival will clearly get there first
            contested.push_back(index);
            continue;
        }
        float score = myTime;
        if (index == currentTarget) score *= 0.8f;   // commitment: don't flip-flop between targets
        if (score < bestScore) { bestScore = score; best = index; }
    }

    // Claim the target. This is the "ping" that nearby Wanderers can overhear.
    if (currentTarget >= 0 && currentTarget != best && world.foods[currentTarget].claimedBy == owner.getId()) {
        world.foods[currentTarget].claimedBy = -1;
    }
    if (best >= 0) {
        world.foods[best].claimedBy = owner.getId();
        if (best != currentTarget) world.onTargetLocked(owner);
    }
    currentTarget = best;
    return best;
}

void RadarScanner::clear(World& world) {
    if (currentTarget >= 0 && currentTarget < (int)world.foods.size() &&
        world.foods[currentTarget].claimedBy >= 0) {
        world.foods[currentTarget].claimedBy = -1;
    }
    contacts.clear();
    contested.clear();
    pings.clear();
    currentTarget = -1;
}

void RadarScanner::draw(const Player& owner, const World& world, float range, Color color, float time) const {
    Vector2 p = owner.getPosition();

    // Radar disc with range rings
    DrawCircleV(p, range, Fade(color, 0.035f));
    DrawRing(p, range - 1.2f, range + 0.8f, 0.0f, 360.0f, 72, Fade(color, 0.32f));
    DrawRing(p, range * 0.5f - 0.6f, range * 0.5f + 0.6f, 0.0f, 360.0f, 48, Fade(color, 0.12f));

    // The sweep: a glowing wedge that fades out behind the beam
    float sweepDeg = sweepAngle * RAD2DEG;
    BeginBlendMode(BLEND_ADDITIVE);
    const int SLICES = 12;
    const float SLICE_DEG = 4.5f;
    for (int i = 0; i < SLICES; i++) {
        float a1 = sweepDeg - i * SLICE_DEG;
        DrawCircleSector(p, range, a1 - SLICE_DEG, a1, 3, Fade(color, 0.2f * (1.0f - (float)i / SLICES)));
    }
    Vector2 tip = { p.x + cosf(sweepAngle) * range, p.y + sinf(sweepAngle) * range };
    DrawLineEx(p, tip, 2.0f, Fade(color, 0.9f));

    // Pings: a ring bursts out of each food the moment the beam finds it
    for (size_t i = 0; i < pings.size(); i++) {
        float t = pings[i].age / PING_TIME;
        float r = 4.0f + t * 24.0f;
        DrawRing(pings[i].position, r, r + 2.5f, 0.0f, 360.0f, 24, Fade(color, 1.0f - t));
    }
    EndBlendMode();

    // Remembered food = corner brackets (they fade as the memory gets older)
    for (size_t i = 0; i < contacts.size(); i++) {
        if (contacts[i].foodIndex == currentTarget) continue;
        float memory = 1.0f - contacts[i].age / RADAR_MEMORY;
        DrawCorners(world.foods[contacts[i].foodIndex].position, 9.0f, 4.0f, 1.5f, Fade(color, 0.25f + 0.5f * memory));
    }

    // Contested food (a rival will win the race) = small red X
    for (size_t i = 0; i < contested.size(); i++) {
        Vector2 f = world.foods[contested[i]].position;
        DrawLineEx({ f.x - 6, f.y - 6 }, { f.x + 6, f.y + 6 }, 2.0f, Fade(COLOR_DANGER, 0.8f));
        DrawLineEx({ f.x - 6, f.y + 6 }, { f.x + 6, f.y - 6 }, 2.0f, Fade(COLOR_DANGER, 0.8f));
    }

    // Locked target = spinning reticle + dashed line
    if (currentTarget >= 0) {
        Vector2 t = world.foods[currentTarget].position;
        ui::dashedLine(p, t, 10.0f, 6.0f, 1.6f, Fade(color, 0.65f), time * 40.0f);
        float spin = time * 140.0f;
        for (int i = 0; i < 4; i++) {
            float a = spin + i * 90.0f;
            DrawRing(t, 12.0f, 14.5f, a, a + 50.0f, 6, color);
        }
    }
}

// =============================================================================
//  SensingAgent
// =============================================================================
SensingAgent::SensingAgent(Vector2 position, Texture2D texture)
    : Player(SPECIES_SENSOR, position, texture) {
    //                       name           unit     start   limit   HUD scale
    genes.push_back(MakeGene("Speed",       "px/s",  2.45f,  4.40f,  60.0f));
    genes.push_back(MakeGene("Radar Range", "px",    175.0f, 380.0f));
    genes.push_back(MakeGene("Sweep Speed", "deg/s", 150.0f, 600.0f));
    genes.push_back(MakeGene("Agility",     "",      0.07f,  0.20f,  100.0f));
    maxSpeed = gene(SG_SPEED);
    maxForce = gene(SG_AGILITY);
    chaseTime = 0.0f;
    orbitTime = 0.0f;
}

void SensingAgent::beginRound() {
    Player::beginRound();
    radar.resetStats();
    chaseTime = 0.0f;
    orbitTime = 0.0f;
}

void SensingAgent::endRound(World& world) {
    radar.clear(world);
}

void SensingAgent::update(World& world) {
    maxSpeed = gene(SG_SPEED);
    maxForce = gene(SG_AGILITY);

    // 1) Evolutionary feature: sweep the radar, remember food, pick a target
    radar.update(*this, world, gene(SG_RADAR_RANGE), gene(SG_SWEEP_SPEED));
    int target = radar.chooseTarget(*this, world);

    if (target >= 0) {
        // 2a) Chase the locked food with Reynolds "arrive"
        Food& food = world.foods[target];
        arrive(food.position, 55.0f);
        chaseTime += SIM_DT;
        state = "Chasing food";

        // Circling the food (close, but not moving toward it) means it needs more agility
        Vector2 toFood = Vector2Subtract(food.position, position);
        float d = Vector2Length(toFood);
        if (d < 70.0f && d > 0.1f && Vector2Length(velocity) > 0.3f) {
            float towardFood = Vector2DotProduct(Vector2Normalize(velocity), Vector2Scale(toFood, 1.0f / d));
            if (towardFood < 0.35f) orbitTime += SIM_DT;
        }
    } else {
        // 2b) Nothing worth chasing: wander while the radar keeps scanning
        wander();
        state = radar.contactCount() > 0 ? "Skipping contested food" : "Scanning";
    }

    // 3) The Sensor has to physically touch food to eat it
    for (size_t i = 0; i < world.foods.size(); i++) {
        Food& f = world.foods[i];
        if (!f.active || f.captured) continue;
        if (Vector2Distance(position, f.position) <= AGENT_RADIUS + FOOD_RADIUS) {
            eat(world, f);
            if ((int)i == radar.target()) radar.onAteTarget();
        }
    }

    separate(world.agents, 1.0f);
    stayInsideArena();
}

// BOTTLENECK EVOLUTION: upgrade whatever held the Sensor back the most.
int SensingAgent::chooseGeneToEvolve() const {
    float need[SG_COUNT];
    need[SG_RADAR_RANGE] = radar.searchTime * 0.12f;                     // often knew of no food
    need[SG_SWEEP_SPEED] = radar.unseenTime * 0.08f;                     // food sat in range unseen
    need[SG_SPEED]       = radar.lostTargets * 0.6f + chaseTime * 0.02f; // rivals beat it to food
    need[SG_AGILITY]     = orbitTime * 1.5f;                             // circled food it couldn't turn into
    return pickNeediestGene(need, SG_COUNT);
}

void SensingAgent::drawAbility(const World& world) const {
    if (eliminated) return;
    radar.draw(*this, world, gene(SG_RADAR_RANGE), COLOR_SENSOR, animTime);
}
