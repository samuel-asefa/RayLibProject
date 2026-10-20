#include "HybridAgent.h"
#include "World.h"
#include "Hud.h"

const float HYBRID_STRENGTH = 0.75f;  // each inherited ability is 75% as strong as the parent's

HybridAgent::HybridAgent(Vector2 position, Texture2D texture)
    : Player(SPECIES_HYBRID, position, texture) {
    // Default genes (used when a Hybrid is born as the offspring of another Hybrid)
    //                       name           unit     start   limit   HUD scale
    genes.push_back(MakeGene("Speed",       "px/s",  2.90f,  5.00f,  60.0f));
    genes.push_back(MakeGene("Beam Range",  "px",    58.0f,  150.0f));
    genes.push_back(MakeGene("Recharge",    "s",     1.75f,  0.40f));
    genes.push_back(MakeGene("Radar Range", "px",    140.0f, 320.0f));
    genes.push_back(MakeGene("Sweep Speed", "deg/s", 120.0f, 520.0f));
    maxSpeed = gene(HG_SPEED);
    maxForce = 0.11f;
    chaseTime = 0.0f;
}

// Crossover: mix the parents' CURRENT (evolved) genes, plus a little mutation.
void HybridAgent::crossover(const Player& w, const Player& s) {
    genes[HG_SPEED].value       = (w.gene(WG_SPEED) + s.gene(SG_SPEED)) * 0.5f * RandFloat(0.95f, 1.08f);
    genes[HG_BEAM_RANGE].value  = w.gene(WG_BEAM_RANGE) * HYBRID_STRENGTH;
    genes[HG_RECHARGE].value    = w.gene(WG_RECHARGE) / HYBRID_STRENGTH;     // slower recharge
    genes[HG_RADAR_RANGE].value = s.gene(SG_RADAR_RANGE) * HYBRID_STRENGTH;
    genes[HG_SWEEP_SPEED].value = s.gene(SG_SWEEP_SPEED) * HYBRID_STRENGTH;

    // Keep every gene between its birth value and its limit
    for (size_t i = 0; i < genes.size(); i++) {
        Gene& g = genes[i];
        float low = fminf(g.start, g.limit), high = fmaxf(g.start, g.limit);
        g.value = Clamp(g.value, low, high);
    }
    maxSpeed = gene(HG_SPEED);
    setParents(TextFormat("%s + %s", w.getName(), s.getName()));
}

void HybridAgent::beginRound() {
    Player::beginRound();
    beam.resetStats();
    radar.resetStats();
    chaseTime = 0.0f;
}

void HybridAgent::endRound(World& world) {
    beam.cancel(world);
    radar.clear(world);
}

void HybridAgent::update(World& world) {
    maxSpeed = gene(HG_SPEED);

    // Sensor half: sweep the radar and lock onto the best food
    radar.update(*this, world, gene(HG_RADAR_RANGE), gene(HG_SWEEP_SPEED));
    int target = radar.chooseTarget(*this, world);

    // Wanderer half: the beam grabs anything inside its range when charged
    beam.update(*this, world, gene(HG_BEAM_RANGE), gene(HG_RECHARGE), 1);

    if (target >= 0) {
        arrive(world.foods[target].position, 50.0f);
        chaseTime += SIM_DT;
        state = "Chasing food";
    } else {
        wander();
        state = "Scanning";
    }
    if (beam.isReeling()) state = "Reeling in food";
    else if (target >= 0 && !beam.isCharged()) state = "Waiting for beam";

    separate(world.agents, 1.15f);
    stayInsideArena();
}

// Uses both parents' bottleneck rules.
int HybridAgent::chooseGeneToEvolve() const {
    float need[HG_COUNT];
    need[HG_SPEED]       = radar.lostTargets * 0.8f + chaseTime * 0.02f;
    need[HG_BEAM_RANGE]  = beam.emptyTime * 0.08f;
    need[HG_RECHARGE]    = beam.blockedTime * 1.0f;
    need[HG_RADAR_RANGE] = radar.searchTime * 0.12f;
    need[HG_SWEEP_SPEED] = radar.unseenTime * 0.06f;
    return pickNeediestGene(need, HG_COUNT);
}

void HybridAgent::drawAbility(const World& world) const {
    if (eliminated) return;
    radar.draw(*this, world, gene(HG_RADAR_RANGE), COLOR_HYBRID, animTime);
    beam.draw(*this, world, gene(HG_BEAM_RANGE), gene(HG_RECHARGE), COLOR_HYBRID, animTime);
}
