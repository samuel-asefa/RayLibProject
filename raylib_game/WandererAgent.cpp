#include "WandererAgent.h"
#include "World.h"
#include "Hud.h"

const float BEAM_PULL_TIME = 0.32f;   // seconds to reel one food in

// =============================================================================
//  TractorBeam  (the Wanderer's evolutionary feature)
// =============================================================================
TractorBeam::TractorBeam() {
    cooldown = 0.0f;
    resetStats();
}

void TractorBeam::resetStats() {
    blockedTime = 0.0f;
    emptyTime = 0.0f;
    crowdedShots = 0;
    steals = 0;
}

float TractorBeam::charge(float recharge) const {
    if (recharge <= 0.0f) return 1.0f;
    return Clamp(1.0f - cooldown / recharge, 0.0f, 1.0f);
}

void TractorBeam::update(Player& owner, World& world, float range, float recharge, int maxTethers) {
    Vector2 me = owner.getPosition();

    // 1) Reel in food that is already on a tether. It accelerates toward us
    //    (progress squared = ease-in) and is eaten when it arrives.
    for (size_t i = 0; i < tethers.size();) {
        Tether& t = tethers[i];
        Food& food = world.foods[t.foodIndex];
        t.progress += SIM_DT / BEAM_PULL_TIME;
        float eased = fminf(t.progress * t.progress, 1.0f);
        food.position = Vector2Lerp(t.from, me, eased);
        if (t.progress >= 1.0f) {
            owner.eat(world, food);
            tethers.erase(tethers.begin() + i);
        } else {
            i++;
        }
    }

    // 2) Recharge (time based)
    if (cooldown > 0.0f) cooldown -= SIM_DT;

    // 3) The beam range is the only thing the Wanderer can sense. Find the
    //    closest foods inside it (up to maxTethers of them).
    const int MAX_SLOTS = 3;
    int closest[MAX_SLOTS] = { -1, -1, -1 };
    float closestDist[MAX_SLOTS] = { 1e9f, 1e9f, 1e9f };
    int slots = maxTethers < MAX_SLOTS ? maxTethers : MAX_SLOTS;
    int inRange = 0;

    for (size_t i = 0; i < world.foods.size(); i++) {
        const Food& f = world.foods[i];
        if (!f.active || f.captured) continue;
        float d = Vector2Distance(me, f.position);
        if (d > range) continue;
        inRange++;
        // insert into the small sorted list of the closest foods
        for (int s = 0; s < slots; s++) {
            if (d < closestDist[s]) {
                for (int k = slots - 1; k > s; k--) { closest[k] = closest[k - 1]; closestDist[k] = closestDist[k - 1]; }
                closest[s] = (int)i;
                closestDist[s] = d;
                break;
            }
        }
    }

    if (inRange == 0) { emptyTime += SIM_DT; return; }
    if (!tethers.empty()) return;                          // still reeling
    if (cooldown > 0.0f) { blockedTime += SIM_DT; return; } // food is right there, but no charge!

    // 4) FIRE: lock a tether onto each chosen food
    for (int s = 0; s < slots; s++) {
        if (closest[s] < 0) continue;
        Food& f = world.foods[closest[s]];
        f.captured = true;
        f.capturedBy = owner.getId();
        if (f.claimedBy >= 0 && f.claimedBy != owner.getId()) {
            steals++;
            world.onFoodStolen(owner, f.claimedBy, f.position);   // a Sensor had locked this one
        }
        Tether t = { closest[s], f.position, 0.0f };
        tethers.push_back(t);
    }
    if (inRange > slots) crowdedShots++;
    cooldown = recharge;
    world.onBeamFired(owner);
}

void TractorBeam::cancel(World& world) {
    for (size_t i = 0; i < tethers.size(); i++) {
        Food& f = world.foods[tethers[i].foodIndex];
        f.captured = false;
        f.capturedBy = -1;
    }
    tethers.clear();
    cooldown = 0.0f;
}

void TractorBeam::draw(const Player& owner, const World& world, float range, float recharge, Color color, float time) const {
    Vector2 p = owner.getPosition();
    float c = charge(recharge);
    bool ready = c >= 1.0f;

    // Range ring made of rotating dashes: bright and pulsing when charged, dim while recharging
    float pulse = 0.5f + 0.5f * sinf(time * 5.0f);
    float alpha = ready ? 0.45f + 0.25f * pulse : 0.16f;
    const int DASHES = 30;
    float spin = time * 18.0f;
    for (int i = 0; i < DASHES; i++) {
        float a0 = spin + i * (360.0f / DASHES);
        DrawRing(p, range - 1.5f, range + 1.0f, a0, a0 + 7.0f, 3, Fade(color, alpha));
    }
    if (ready) DrawCircleV(p, range, Fade(color, 0.045f));

    // Recharge meter: an arc around the body that fills up (red -> species color)
    if (!ready) {
        DrawRing(p, AGENT_RADIUS + 5.0f, AGENT_RADIUS + 9.0f, 0.0f, 360.0f, 36, Fade(BLACK, 0.45f));
        DrawRing(p, AGENT_RADIUS + 5.0f, AGENT_RADIUS + 9.0f, -90.0f, -90.0f + 360.0f * c, 36,
                 LerpColor(COLOR_DANGER, color, c));
    }

    // Active tethers: a wavy energy beam from the agent to the food
    BeginBlendMode(BLEND_ADDITIVE);
    for (size_t i = 0; i < tethers.size(); i++) {
        Vector2 target = world.foods[tethers[i].foodIndex].position;
        Vector2 delta = Vector2Subtract(target, p);
        float length = Vector2Length(delta);
        if (length < 1.0f) continue;
        Vector2 dir = Vector2Scale(delta, 1.0f / length);
        Vector2 normal = { -dir.y, dir.x };
        const int SEGMENTS = 18;
        Vector2 previous = p;
        for (int s = 1; s <= SEGMENTS; s++) {
            float t = (float)s / SEGMENTS;
            float wave = sinf(t * 14.0f - time * 40.0f) * 6.0f * sinf(t * PI);   // zero at both ends
            Vector2 point = Vector2Add(Vector2Add(p, Vector2Scale(delta, t)), Vector2Scale(normal, wave));
            DrawLineEx(previous, point, 7.0f, Fade(color, 0.22f));
            DrawLineEx(previous, point, 2.2f, Fade(WHITE, 0.85f));
            previous = point;
        }
        DrawCircleV(target, 11.0f, Fade(color, 0.35f));
    }
    EndBlendMode();
}

// =============================================================================
//  WandererAgent
// =============================================================================
WandererAgent::WandererAgent(Vector2 position, Texture2D texture)
    : Player(SPECIES_WANDERER, position, texture) {
    //                       name          unit    start  limit  HUD scale  whole number
    genes.push_back(MakeGene("Speed",      "px/s", 3.35f, 5.40f, 60.0f));
    genes.push_back(MakeGene("Beam Range", "px",   74.0f, 150.0f));
    genes.push_back(MakeGene("Recharge",   "s",    1.30f, 0.45f));          // lower is better
    genes.push_back(MakeGene("Tethers",    "",     1.0f,  3.0f,  1.0f, true));
    maxSpeed = gene(WG_SPEED);
    maxForce = 0.13f;      // agile turning
    listeningTo = -1;
    listenTarget = Vector2Zero();
    eavesdropTime = 0.0f;
}

void WandererAgent::beginRound() {
    Player::beginRound();
    beam.resetStats();
    eavesdropTime = 0.0f;
    listeningTo = -1;
}

void WandererAgent::endRound(World& world) {
    beam.cancel(world);
    listeningTo = -1;
}

void WandererAgent::update(World& world) {
    maxSpeed = gene(WG_SPEED);

    // 1) Evolutionary feature: fire / reel in with the tractor beam
    beam.update(*this, world, gene(WG_BEAM_RANGE), gene(WG_RECHARGE), (int)(gene(WG_TETHERS) + 0.01f));

    // 2) Movement. A Wanderer is blind, so it either follows a Sensor's radar
    //    ping (eavesdropping) or wanders naturally until food enters its beam.
    if (listenForRadarPings(world)) {
        seek(listenTarget, 0.9f);
        wander(0.35f);                       // a bit of wander keeps the path organic
        eavesdropTime += SIM_DT;
        state = "Eavesdropping";
    } else {
        wander();
        state = beam.isCharged() ? "Wandering" : "Recharging beam";
    }
    if (beam.isReeling()) state = "Reeling in food";

    separate(world.agents, 1.3f);
    stayInsideArena();
}

// RELATIONSHIP: Sensors "ping" the food they lock onto. A Wanderer standing
// inside a Sensor's radar range hears that ping and heads for the same food,
// hoping to steal it with its longer reach.
bool WandererAgent::listenForRadarPings(const World& world) {
    listeningTo = -1;
    float best = 1e9f;
    for (size_t i = 0; i < world.agents.size(); i++) {
        const Player* other = world.agents[i];
        if (other == this || other->isEliminated() || other->radarRange() <= 0.0f) continue;
        int target = other->lockedFoodIndex();
        if (target < 0) continue;
        const Food& food = world.foods[target];
        if (!food.active || food.captured) continue;
        if (Vector2Distance(position, other->getPosition()) > other->radarRange()) continue;  // can't hear it
        float d = Vector2Distance(position, food.position);

        // Don't pile on: if another Wanderer is already closer to that food, leave it to them
        bool anotherIsCloser = false;
        for (size_t k = 0; k < world.agents.size() && !anotherIsCloser; k++) {
            const Player* mate = world.agents[k];
            if (mate == this || mate->isEliminated() || mate->getSpecies() != SPECIES_WANDERER) continue;
            if (Vector2Distance(mate->getPosition(), food.position) < d) anotherIsCloser = true;
        }
        if (anotherIsCloser) continue;

        if (d < best) {
            best = d;
            listeningTo = other->getId();
            listenTarget = food.position;
        }
    }
    return listeningTo >= 0;
}

// BOTTLENECK EVOLUTION: upgrade whatever held the Wanderer back the most.
int WandererAgent::chooseGeneToEvolve() const {
    float need[WG_COUNT];
    need[WG_RECHARGE]   = beam.blockedTime * 1.0f;    // food was in reach but the beam was charging
    need[WG_BEAM_RANGE] = beam.emptyTime * 0.11f;     // long stretches with nothing in reach
    need[WG_SPEED]      = beam.emptyTime * 0.06f + eavesdropTime * 0.12f;   // slow to reach new areas / pings
    need[WG_TETHERS]    = beam.crowdedShots * 0.75f;  // more food in range than tethers
    return pickNeediestGene(need, WG_COUNT);
}

void WandererAgent::drawAbility(const World& world) const {
    if (eliminated) return;
    beam.draw(*this, world, gene(WG_BEAM_RANGE), gene(WG_RECHARGE), COLOR_WANDERER, animTime);

    // Eavesdropping cue: dashed line to the overheard target + "listening" ripples
    if (listeningTo >= 0) {
        ui::dashedLine(position, listenTarget, 8.0f, 6.0f, 1.5f, Fade(COLOR_WANDERER, 0.55f), animTime * 30.0f);
        for (int i = 0; i < 3; i++) {
            float t = fmodf(animTime * 1.6f + i / 3.0f, 1.0f);
            float r = AGENT_RADIUS + 4.0f + t * 22.0f;
            DrawRing(position, r, r + 2.0f, 0.0f, 360.0f, 32, Fade(COLOR_WANDERER, 0.6f * (1.0f - t)));
        }
    }
}
