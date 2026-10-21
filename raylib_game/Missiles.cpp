#include "Missiles.h"
#include "Simulation.h"
#include <cstdio>

float MissileLauncher::fraction(float reloadTime) const {
    if (reloadTimer <= 0.0f) return 1.0f;
    return Clamp(1.0f - reloadTimer / reloadTime, 0.0f, 1.0f);
}

int MissileLauncher::pickTarget(const Simulation& sim, const RescueBoat& owner, float blast, int& count) const {
    int best = -1;
    float bestScore = -1e9f;
    count = 0;
    for (size_t i = 0; i < owner.known.size(); i++) {
        const Capsule* c = sim.capsule(owner.known[i]);
        if (!c || c->state != CAPSULE_AVAILABLE) continue;
        float d = Vector2Distance(owner.position, c->position);
        if (d < 40.0f) continue;
        float angle = WrapPi(atan2f(c->position.y - owner.position.y, c->position.x - owner.position.x) - owner.heading);
        if (fabsf(angle) > MISSILE_CONE) continue;
        int n = 0;
        for (size_t k = 0; k < sim.capsules.size(); k++) {
            const Capsule& o = sim.capsules[k];
            if (o.state == CAPSULE_AVAILABLE && Vector2Distance(o.position, c->position) <= blast) n++;
        }
        float score = n * 1000.0f - d;
        if (score > bestScore) { bestScore = score; best = c->id; count = n; }
    }
    return best;
}

bool MissileLauncher::tryFire(Simulation& sim, RescueBoat& owner, float blast, float reloadTime, Rng& rng, std::string& why) {
    if (reloadTimer > 0.0f || owner.capacityLeft() <= 0 || owner.isStunned()) return false;
    int count = 0;
    int pick = pickTarget(sim, owner, blast, count);
    if (pick < 0 || !(count >= 2 || readyFor() > 1.5f)) return false;     // wait for a cluster, unless idle a while
    Missile m;
    m.position = Vector2Add(owner.position, Vector2Scale(owner.forward(), 18.0f));
    m.heading = owner.heading + rng.range(-0.24f, 0.24f);                  // slightly inaccurate launch
    m.speed = fmaxf(90.0f, Vector2DotProduct(owner.velocity, owner.forward()) + 60.0f);
    m.fuel = MISSILE_FUEL;
    m.prevDistance = 1e9f;
    m.target = pick;
    m.blastRadius = blast;
    m.trailCount = 0;
    missiles.push_back(m);
    reloadTimer = reloadTime;
    shotsFired++;
    sim.addEvent(EVENT_MISSILE_FIRED, owner.id, pick, m.position);
    char text[128];
    snprintf(text, sizeof(text), "FIRED at C%d: its blast should catch %d capsule%s", pick, count, count == 1 ? "" : "s");
    why = text;
    return true;
}

void MissileLauncher::forget(int capsuleId) {
    for (size_t i = 0; i < missiles.size(); i++) if (missiles[i].target == capsuleId) missiles[i].target = -1;
}

void MissileLauncher::detonate(Simulation& sim, RescueBoat& owner, const Missile& m, RescueBoat* victim) {
    int caught = 0;
    while (owner.capacityLeft() > 0) {                    // closest capsules inside the blast first
        int best = -1;
        float bestDistance = m.blastRadius;
        for (size_t i = 0; i < sim.capsules.size(); i++) {
            const Capsule& c = sim.capsules[i];
            if (c.state != CAPSULE_AVAILABLE) continue;
            float d = Vector2Distance(c.position, m.position);
            if (d <= bestDistance) { bestDistance = d; best = c.id; }
        }
        if (best < 0) break;
        owner.takeAboard(sim, best);
        caught++;
    }
    if (caught == 0) emptyShots++;
    if (victim) {
        victim->applyStun(STUN_TIME);
        sim.addEvent(EVENT_STUN, victim->id, -1, victim->position);
    }
    sim.addEvent(EVENT_DETONATION, owner.id, caught, m.position, m.blastRadius);
}

void MissileLauncher::update(Simulation& sim, RescueBoat& owner) {
    for (size_t i = 0; i < missiles.size();) {
        Missile& m = missiles[i];
        m.fuel -= SIM_DT;
        if (m.target >= 0 && !sim.isAvailable(m.target)) m.target = -1;
        if (m.target < 0) {                                   // re-acquire something ahead
            float best = 160.0f;
            for (size_t k = 0; k < sim.capsules.size(); k++) {
                const Capsule& c = sim.capsules[k];
                if (c.state != CAPSULE_AVAILABLE) continue;
                float d = Vector2Distance(c.position, m.position);
                float a = fabsf(WrapPi(atan2f(c.position.y - m.position.y, c.position.x - m.position.x) - m.heading));
                if (d < best && a < 1.9f) { best = d; m.target = c.id; m.prevDistance = 1e9f; }
            }
        }
        float closeness = 0.0f, d = 1e9f;
        if (m.target >= 0) {
            Vector2 tp = sim.capsule(m.target)->position;
            d = Vector2Distance(tp, m.position);
            closeness = Clamp(1.0f - d / 100.0f, 0.0f, 1.0f);
            float diff = WrapPi(atan2f(tp.y - m.position.y, tp.x - m.position.x) - m.heading);
            float maxTurn = MISSILE_HOMING * (1.0f + 0.35f * closeness);
            m.heading = WrapPi(m.heading + Clamp(diff * 2.8f, -maxTurn, maxTurn) * SIM_DT);
        }
        float speedTarget = MISSILE_SPEED * (1.0f - 0.45f * closeness);
        m.speed += (speedTarget - m.speed) * (1.0f - expf(-3.5f * SIM_DT));
        m.position = Vector2Add(m.position, Vector2Scale({ cosf(m.heading), sinf(m.heading) }, m.speed * SIM_DT));
        if (m.trailCount < 10) m.trailCount++;
        for (int t = m.trailCount - 1; t > 0; t--) m.trail[t] = m.trail[t - 1];
        m.trail[0] = m.position;

        RescueBoat* victim = 0;
        for (size_t b = 0; b < sim.boats.size() && !victim; b++) {
            RescueBoat* o = sim.boats[b];
            if (o != &owner && !o->isAirborne() && Vector2Distance(o->position, m.position) < MISSILE_HIT_RADIUS) victim = o;
        }
        bool arrived = m.target >= 0 && (d < 10.0f || (d > m.prevDistance && d < 40.0f));
        bool offWorld = m.position.x < 0 || m.position.y < 0 || m.position.x > WORLD_W || m.position.y > WORLD_H;
        bool hitLand = !owner.isAirborne() && sim.harbor.distance(m.position) < 0.0f && m.fuel < MISSILE_FUEL - 0.3f;
        m.prevDistance = d;
        if (victim || arrived || m.fuel <= 0.0f || offWorld || hitLand) {
            Missile done = m;
            missiles.erase(missiles.begin() + i);
            detonate(sim, owner, done, victim);
            continue;
        }
        i++;
    }
}
