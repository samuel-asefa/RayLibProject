#include "World.h"
#include "WandererAgent.h"
#include "SensingAgent.h"
#include "HybridAgent.h"
#include "Sfx.h"
#include <algorithm>
#include <cstdio>

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
static bool Crossed(float before, float after, float mark) {
    return before < mark && after >= mark;
}

// Ranking rule: most food this round first. Ties go to the agent with more
// food over its whole life, then to the older agent.
static bool RanksAbove(const Player* a, const Player* b) {
    if (a->getFoodThisRound() != b->getFoodThisRound()) return a->getFoodThisRound() > b->getFoodThisRound();
    if (a->getFoodTotal() != b->getFoodTotal()) return a->getFoodTotal() > b->getFoodTotal();
    return a->getId() < b->getId();
}

static bool DrawsBehind(const Player* a, const Player* b) {
    return a->getPosition().y < b->getPosition().y;
}

static void ClearReport(RoundReport& r) {
    r.ranking.clear();
    r.hybrids.clear();
    r.eliminated.clear();
    r.eliminationReasons.clear();
    r.evolutions.clear();
    r.offspring.clear();
    for (int s = 0; s < SPECIES_COUNT; s++) { r.avgFood[s] = 0.0f; r.population[s] = 0; }
    r.winner = -1;
}

// Pseudo random number from an integer seed (used for the background dust)
static float Hash01(float n) {
    float x = sinf(n * 12.9898f) * 43758.5453f;
    return x - floorf(x);
}

// ===========================================================================
//  Setup
// ===========================================================================
World::World() {
    phase = PHASE_FORAGING;
    generation = 1;
    roundTime = 0.0f;
    reportTime = 0.0f;
    time = 0.0f;
    foodTimer = 0.0f;
    nextId = 0;
    lockSoundTimer = 0.0f;
    for (int s = 0; s < SPECIES_COUNT; s++) {
        serial[s] = 0;
        speciesWins[s] = 0;
        steals[s] = 0;
        textures[s] = Texture2D();
        textures[s].id = 0;
    }
    for (int p = 0; p < FOOD_PATCHES; p++) patches[p] = Vector2Zero();
    ClearReport(report);
}

World::~World() {
    for (size_t i = 0; i < agents.size(); i++) delete agents[i];
    agents.clear();
}

void World::init(Texture2D wandererTexture, Texture2D sensorTexture, Texture2D hybridTexture) {
    textures[SPECIES_WANDERER] = wandererTexture;
    textures[SPECIES_SENSOR] = sensorTexture;
    textures[SPECIES_HYBRID] = hybridTexture;
    restart();
}

void World::restart() {
    for (size_t i = 0; i < agents.size(); i++) delete agents[i];
    agents.clear();
    foods.clear();
    events.clear();
    history.clear();
    fx.clear();
    ClearReport(report);
    generation = 1;
    time = 0.0f;
    nextId = 0;
    for (int s = 0; s < SPECIES_COUNT; s++) { serial[s] = 0; speciesWins[s] = 0; steals[s] = 0; }

    // Generate the starting population: two clearly different species
    for (int i = 0; i < START_WANDERERS; i++) createAgent(SPECIES_WANDERER, randomOpenSpot(90.0f));
    for (int i = 0; i < START_SENSORS; i++) createAgent(SPECIES_SENSOR, randomOpenSpot(90.0f));

    startRound();
    log(TextFormat("Generation 1: %d Wanderers vs %d Sensors", START_WANDERERS, START_SENSORS), COLOR_TEXT);
}

Player* World::createAgent(Species species, Vector2 position) {
    Player* agent = 0;
    if (species == SPECIES_WANDERER) agent = new WandererAgent(position, textures[SPECIES_WANDERER]);
    else if (species == SPECIES_SENSOR) agent = new SensingAgent(position, textures[SPECIES_SENSOR]);
    else agent = new HybridAgent(position, textures[SPECIES_HYBRID]);

    serial[species]++;
    char name[8];
    snprintf(name, sizeof(name), "%c%d", SpeciesLetter(species), serial[species]);
    agent->setIdentity(nextId++, name, generation);
    agent->beginRound();
    agent->startSpawnEffect();
    agents.push_back(agent);
    return agent;
}

// A random point in the arena that is not on top of another agent.
Vector2 World::randomOpenSpot(float margin) const {
    Rectangle a = ArenaRect();
    Vector2 spot = { a.x + a.width / 2.0f, a.y + a.height / 2.0f };
    for (int attempt = 0; attempt < 40; attempt++) {
        spot.x = RandFloat(a.x + margin, a.x + a.width - margin);
        spot.y = RandFloat(a.y + margin, a.y + a.height - margin);
        bool open = true;
        for (size_t i = 0; i < agents.size() && open; i++) {
            if (Vector2Distance(spot, agents[i]->getPosition()) < 110.0f) open = false;
        }
        if (open) break;
    }
    return spot;
}

// Food appears either anywhere, or clustered inside one of the food patches.
// Patches reward agents that can find them (radar) or grab several at once (tethers).
void World::spawnFood() {
    Rectangle a = ArenaRect();
    const float MARGIN = 36.0f;
    Vector2 p = { 0.0f, 0.0f };
    for (int attempt = 0; attempt < 12; attempt++) {
        if (Chance(FOOD_PATCH_CHANCE)) {
            Vector2 center = patches[rand() % FOOD_PATCHES];
            float angle = RandFloat(0.0f, 2.0f * PI);
            float radius = RandFloat(0.0f, 1.0f) * RandFloat(0.0f, 1.0f) * 120.0f;   // denser in the middle
            p = { center.x + cosf(angle) * radius, center.y + sinf(angle) * radius };
        } else {
            p = { RandFloat(a.x + MARGIN, a.x + a.width - MARGIN), RandFloat(a.y + MARGIN + 30.0f, a.y + a.height - MARGIN) };
        }
        p.x = Clamp(p.x, a.x + MARGIN, a.x + a.width - MARGIN);
        p.y = Clamp(p.y, a.y + MARGIN + 30.0f, a.y + a.height - MARGIN);

        bool clear = true;   // don't spawn food directly under an agent
        for (size_t i = 0; i < agents.size() && clear; i++) {
            if (Vector2Distance(p, agents[i]->getPosition()) < AGENT_RADIUS * 2.5f) clear = false;
        }
        if (clear) break;
    }
    foods.push_back(MakeFood(p, RandFloat(0.0f, 2.0f * PI)));
}

// THE WORLD RESET: new food, new food patches, agents warp to new spots and
// every agent's round score is cleared.
void World::startRound() {
    phase = PHASE_FORAGING;
    roundTime = 0.0f;
    reportTime = 0.0f;
    foodTimer = 0.0f;
    ClearReport(report);

    foods.clear();
    Rectangle a = ArenaRect();
    for (int p = 0; p < FOOD_PATCHES; p++) {
        patches[p] = { RandFloat(a.x + 170.0f, a.x + a.width - 170.0f), RandFloat(a.y + 170.0f, a.y + a.height - 170.0f) };
    }
    for (int i = 0; i < START_FOOD; i++) spawnFood();

    for (size_t i = 0; i < agents.size(); i++) agents[i]->setPosition(Vector2{ -1000.0f, -1000.0f });
    for (size_t i = 0; i < agents.size(); i++) {
        Player* agent = agents[i];
        agent->setPosition(randomOpenSpot(90.0f));
        agent->beginRound();
        agent->startSpawnEffect();
        fx.ring(agent->getPosition(), SpeciesColor(agent->getSpecies()), 60.0f, 0.7f, 4.0f);
    }
}

// ===========================================================================
//  Simulation
// ===========================================================================
void World::step() {
    time += SIM_DT;
    fx.update(SIM_DT);
    if (lockSoundTimer > 0.0f) lockSoundTimer -= SIM_DT;
    for (size_t i = 0; i < agents.size(); i++) agents[i]->tickVisuals(SIM_DT);
    for (size_t i = 0; i < events.size(); i++) events[i].age += SIM_DT;

    if (phase == PHASE_FORAGING) stepForaging();
    else stepReport();
}

void World::stepForaging() {
    roundTime += SIM_DT;

    // Time-based food counter (like Part 1): a new food every FOOD_SPAWN_INTERVAL seconds
    foodTimer += SIM_DT;
    if (foodTimer >= FOOD_SPAWN_INTERVAL) {
        foodTimer -= FOOD_SPAWN_INTERVAL;
        if (activeFoodCount() < MAX_FOOD_ON_MAP) spawnFood();
    }
    for (size_t i = 0; i < foods.size(); i++) foods[i].age += SIM_DT;

    // Every agent decides (think) first, then everyone moves. This is fair:
    // no agent gets to move before the others have made their decision.
    for (size_t i = 0; i < agents.size(); i++) {
        if (agents[i]->isEliminated()) continue;
        agents[i]->clearDebug();
        agents[i]->update(*this);
    }
    for (size_t i = 0; i < agents.size(); i++) {
        if (!agents[i]->isEliminated()) agents[i]->move();
    }

    if (roundTime >= ROUND_DURATION) beginReport();
}

void World::endRoundNow() {
    if (phase == PHASE_FORAGING) roundTime = ROUND_DURATION - SIM_DT * 0.5f;
}

// ===========================================================================
//  End of round: ranking, hybrids, natural selection, evolution
// ===========================================================================
void World::beginReport() {
    phase = PHASE_REPORT;
    reportTime = 0.0f;
    ClearReport(report);
    for (size_t i = 0; i < agents.size(); i++) {
        if (!agents[i]->isEliminated()) agents[i]->endRound(*this);   // let go of beams / radar locks
    }

    // 1) Ranking snapshot (taken the instant time runs out)
    for (size_t i = 0; i < agents.size(); i++) {
        if (!agents[i]->isEliminated()) report.ranking.push_back(agents[i]);
    }
    std::stable_sort(report.ranking.begin(), report.ranking.end(), RanksAbove);

    // 2) Species battle: food PER AGENT is a fair comparison even when one
    //    species has more members than the other.
    int food[SPECIES_COUNT] = { 0, 0, 0 };
    for (size_t i = 0; i < report.ranking.size(); i++) {
        Species s = report.ranking[i]->getSpecies();
        food[s] += report.ranking[i]->getFoodThisRound();
        report.population[s]++;
    }
    float bestAverage = -1.0f;
    for (int s = 0; s < SPECIES_COUNT; s++) {
        report.avgFood[s] = report.population[s] > 0 ? (float)food[s] / report.population[s] : 0.0f;
        if (report.population[s] > 0 && report.avgFood[s] > bestAverage) {
            bestAverage = report.avgFood[s];
            report.winner = s;
        }
    }
    if (report.winner >= 0) speciesWins[report.winner]++;

    GenerationStats stats;
    for (int s = 0; s < SPECIES_COUNT; s++) {
        stats.avgFood[s] = report.avgFood[s];
        stats.population[s] = report.population[s];
    }
    stats.winner = report.winner;
    history.push_back(stats);

    // 3) Decide (but don't show yet) who hybridizes and who is removed
    planHybrids();
    planEliminations();

    if (report.winner >= 0) {
        Species w = (Species)report.winner;
        log(TextFormat("Round %d: %s win with %.1f food per agent", generation, SpeciesPlural(w), report.avgFood[w]),
            SpeciesColor(w));
    }
    fx.flash(WHITE, 0.45f);
    Sfx::play(SFX_ROUND_END);
}

// HYBRIDIZATION RULE: every Wanderer + Sensor pair standing within
// HYBRID_RANGE of each other when the timer hits zero rolls a random number.
// If the roll is below HYBRID_CHANCE a Hybrid is born. Closest pairs roll
// first and each agent can only be in one pair.
void World::planHybrids() {
    struct Pair { Player* wanderer; Player* sensor; float distance; };
    std::vector<Pair> pairs;
    for (size_t i = 0; i < report.ranking.size(); i++) {
        Player* w = report.ranking[i];
        if (w->getSpecies() != SPECIES_WANDERER) continue;
        for (size_t j = 0; j < report.ranking.size(); j++) {
            Player* s = report.ranking[j];
            if (s->getSpecies() != SPECIES_SENSOR) continue;
            float d = Vector2Distance(w->getPosition(), s->getPosition());
            if (d <= HYBRID_RANGE) { Pair p = { w, s, d }; pairs.push_back(p); }
        }
    }
    std::sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.distance < b.distance; });

    std::vector<int> used;
    int births = 0;
    int hybridsAlive = countAlive(SPECIES_HYBRID);
    int population = countAlive();
    for (size_t i = 0; i < pairs.size() && report.hybrids.size() < 3; i++) {
        Player* w = pairs[i].wanderer;
        Player* s = pairs[i].sensor;
        if (std::find(used.begin(), used.end(), w->getId()) != used.end()) continue;
        if (std::find(used.begin(), used.end(), s->getId()) != used.end()) continue;
        used.push_back(w->getId());
        used.push_back(s->getId());

        HybridAttempt attempt;
        attempt.wanderer = w;
        attempt.sensor = s;
        attempt.roll = RandFloat(0.0f, 1.0f);
        bool room = hybridsAlive + births < MAX_HYBRIDS && population + births < MAX_POPULATION;
        attempt.success = room && attempt.roll < HYBRID_CHANCE;
        attempt.child = 0;
        if (attempt.success) births++;
        report.hybrids.push_back(attempt);
    }
}

void World::birthHybrids() {
    for (size_t i = 0; i < report.hybrids.size(); i++) {
        HybridAttempt& h = report.hybrids[i];
        Vector2 middle = Vector2Lerp(h.wanderer->getPosition(), h.sensor->getPosition(), 0.5f);
        if (!h.success) {
            fx.text({ middle.x, middle.y - 30.0f }, "no mutation", COLOR_MUTED, 18.0f, 1.8f);
            continue;
        }
        HybridAgent* child = static_cast<HybridAgent*>(createAgent(SPECIES_HYBRID, middle));
        child->crossover(*h.wanderer, *h.sensor);
        h.child = child;

        child->setAura(COLOR_HYBRID, 4.0f);
        h.wanderer->setAura(COLOR_HYBRID, 2.5f);
        h.sensor->setAura(COLOR_HYBRID, 2.5f);
        fx.burst(middle, COLOR_HYBRID, 70, 280.0f, 5.0f, 1.1f);
        fx.ring(middle, COLOR_HYBRID, 150.0f, 1.0f, 6.0f);
        fx.text({ middle.x, middle.y - 92.0f }, "HYBRID BORN!", COLOR_HYBRID, 28.0f, 2.6f);
        fx.flash(COLOR_HYBRID, 0.6f);
        log(TextFormat("%s born: hybrid of %s + %s", child->getName(), h.wanderer->getName(), h.sensor->getName()),
            COLOR_HYBRID);
        Sfx::play(SFX_HYBRID);
    }
}

// NATURAL SELECTION RULES
//  1. Last place is always eliminated.
//  2. A second agent is eliminated if it also starved (ate < STARVATION_FOOD).
//  3. Protection: the last surviving member of a species is never eliminated.
void World::planEliminations() {
    for (int i = (int)report.ranking.size() - 1; i >= 0; i--) {
        if ((int)report.eliminated.size() >= MAX_ELIMINATIONS) break;
        Player* agent = report.ranking[i];

        int sameSpecies = countAlive(agent->getSpecies());
        for (size_t e = 0; e < report.eliminated.size(); e++) {
            if (report.eliminated[e]->getSpecies() == agent->getSpecies()) sameSpecies--;
        }
        if (sameSpecies <= 1) continue;   // protected: last of its kind

        if (report.eliminated.empty()) {
            report.eliminated.push_back(agent);
            report.eliminationReasons.push_back(TextFormat("last place, %d food", agent->getFoodThisRound()));
        } else if (agent->getFoodThisRound() < STARVATION_FOOD) {
            report.eliminated.push_back(agent);
            report.eliminationReasons.push_back(TextFormat("starved, %d food", agent->getFoodThisRound()));
        } else {
            break;   // everyone above this agent ate enough
        }
    }
}

void World::applyEliminations() {
    for (size_t i = 0; i < report.eliminated.size(); i++) {
        Player* agent = report.eliminated[i];
        agent->markEliminated();
        Vector2 p = agent->getPosition();
        fx.burst(p, COLOR_DANGER, 70, 320.0f, 5.0f, 1.2f);
        fx.ring(p, COLOR_DANGER, 110.0f, 0.9f, 6.0f);
        fx.text({ p.x, p.y - 96.0f }, "ELIMINATED", COLOR_DANGER, 26.0f, 2.8f);
        log(TextFormat("%s eliminated (%s)", agent->getName(), report.eliminationReasons[i].c_str()), COLOR_DANGER);
    }
    if (!report.eliminated.empty()) {
        fx.shake(8.0f);
        Sfx::play(SFX_ELIMINATE);
    }
}

// EVOLUTION RULES
//  * The top 3 agents each evolve ONE gene: the one that held them back most
//    this round (each agent type decides this in chooseGeneToEvolve()).
//  * Gold closes 40% of the gap to that gene's limit, silver 28%, bronze 18%.
//  * If the population fell below MIN_POPULATION, the best survivors
//    reproduce. Children copy their parent's genes with a small mutation.
void World::applyEvolution() {
    const float fractions[3] = { EVOLVE_GOLD, EVOLVE_SILVER, EVOLVE_BRONZE };
    int rank = 0;
    for (size_t i = 0; i < report.ranking.size() && rank < 3; i++) {
        Player* agent = report.ranking[i];
        if (agent->isEliminated() || agent->getFoodThisRound() == 0) continue;
        if (rank == 0) agent->addWin();

        int g = agent->chooseGeneToEvolve();
        if (g >= 0) {
            EvolutionResult result;
            result.agent = agent;
            result.rank = rank;
            result.geneIndex = g;
            result.oldValue = agent->gene(g);
            agent->evolveGene(g, fractions[rank]);
            result.newValue = agent->gene(g);
            report.evolutions.push_back(result);

            const Gene& gene = agent->getGenes()[g];
            Vector2 p = agent->getPosition();
            agent->setAura(COLOR_EVOLVE, 3.2f);
            fx.burst(p, COLOR_EVOLVE, 45, 220.0f, 4.0f, 1.0f);
            fx.ring(p, COLOR_EVOLVE, 90.0f, 0.8f, 5.0f);
            fx.text({ p.x, p.y - 100.0f }, TextFormat("+ %s", gene.name), COLOR_EVOLVE, 22.0f, 2.6f);
            std::string from = FormatGene(gene, result.oldValue);
            std::string to = FormatGene(gene, result.newValue);
            log(TextFormat("%s evolved %s: %s -> %s", agent->getName(), gene.name, from.c_str(), to.c_str()), COLOR_EVOLVE);
        }
        rank++;
    }
    if (!report.evolutions.empty()) Sfx::play(SFX_EVOLVE);

    // Reproduction keeps the competition alive:
    //  1. Endangered species: a Wanderer or Sensor species with fewer than
    //     MIN_SPECIES_SIZE members gets a child from its best member.
    //  2. Then the best survivors reproduce until the population is back to
    //     MIN_POPULATION, so the most successful genes spread.
    for (int s = SPECIES_WANDERER; s <= SPECIES_SENSOR; s++) {
        for (size_t i = 0; i < report.ranking.size() && countAlive((Species)s) < MIN_SPECIES_SIZE; i++) {
            Player* parent = report.ranking[i];
            if (!parent->isEliminated() && parent->getSpecies() == s) spawnOffspring(parent, "endangered");
        }
    }
    size_t parentIndex = 0;
    while (countAlive() < MIN_POPULATION && parentIndex < report.ranking.size()) {
        Player* parent = report.ranking[parentIndex++];
        if (!parent->isEliminated()) spawnOffspring(parent, "top survivor");
    }
}

// A child copies its parent's genes with a small random mutation.
void World::spawnOffspring(Player* parent, const char* why) {
    Rectangle a = ArenaRect();
    Vector2 spot = Vector2Add(parent->getPosition(), { RandFloat(-60.0f, 60.0f), RandFloat(-60.0f, 60.0f) });
    spot.x = Clamp(spot.x, a.x + 60.0f, a.x + a.width - 60.0f);
    spot.y = Clamp(spot.y, a.y + 90.0f, a.y + a.height - 60.0f);

    Player* child = createAgent(parent->getSpecies(), spot);
    child->inheritFrom(*parent, OFFSPRING_MUTATION);
    child->setParents(TextFormat("child of %s", parent->getName()));
    child->setAura(COLOR_GOLD, 3.0f);
    report.offspring.push_back(child);
    fx.burst(spot, COLOR_GOLD, 40, 200.0f, 4.0f, 1.0f);
    fx.text({ spot.x, spot.y - 92.0f }, "OFFSPRING", COLOR_GOLD, 22.0f, 2.4f);
    log(TextFormat("%s born: child of %s (%s)", child->getName(), parent->getName(), why), SpeciesColor(child->getSpecies()));
}

void World::deleteEliminated() {
    for (size_t i = 0; i < agents.size();) {
        if (agents[i]->isEliminated()) {
            delete agents[i];                     // free the memory (we created it with new)
            agents.erase(agents.begin() + i);
        } else {
            i++;
        }
    }
}

void World::stepReport() {
    float before = reportTime;
    reportTime += SIM_DT;

    // Everyone glides to a stop so the results are easy to see
    for (size_t i = 0; i < agents.size(); i++) {
        if (agents[i]->isEliminated()) continue;
        agents[i]->brake(0.9f);
        agents[i]->move();
    }

    if (Crossed(before, reportTime, REPORT_T_HYBRIDS) && !report.hybrids.empty()) Sfx::play(SFX_PING);
    if (Crossed(before, reportTime, REPORT_T_BIRTH)) birthHybrids();
    if (Crossed(before, reportTime, REPORT_T_RANKING)) Sfx::play(SFX_RANK);
    if (Crossed(before, reportTime, REPORT_T_ELIMINATE)) applyEliminations();
    if (Crossed(before, reportTime, REPORT_T_EVOLVE)) applyEvolution();

    // Eliminated agents disintegrate into red sparks
    if (reportTime > REPORT_T_ELIMINATE && reportTime < REPORT_T_ELIMINATE + 1.5f) {
        for (size_t i = 0; i < report.eliminated.size(); i++) {
            Vector2 p = report.eliminated[i]->getPosition();
            Vector2 spark = { p.x + RandFloat(-16.0f, 16.0f), p.y - RandFloat(0.0f, 55.0f) };
            fx.burst(spark, COLOR_DANGER, 1, 70.0f, 3.0f, 0.9f);
        }
    }

    if (reportTime >= REPORT_DURATION) {
        generation++;
        deleteEliminated();
        startRound();
        log(TextFormat("Generation %d begins: %d agents", generation, countAlive()), COLOR_TEXT);
        Sfx::play(SFX_SPAWN);
    }
}

// ===========================================================================
//  Events from agents (feedback lives here so every agent looks consistent)
// ===========================================================================
void World::onFoodEaten(Player& eater, const Food& food) {
    Color c = SpeciesColor(eater.getSpecies());
    Vector2 p = eater.getPosition();
    fx.burst(food.position, COLOR_FOOD, 14, 170.0f, 3.5f, 0.5f);
    fx.burst(p, c, 6, 110.0f, 3.0f, 0.4f);
    fx.text({ p.x + 16.0f, p.y - 66.0f }, "+1", c, 20.0f, 0.9f);
    Sfx::play(SFX_EAT);
}

void World::onFoodStolen(Player& thief, int victimId, Vector2 where) {
    steals[thief.getSpecies()]++;
    fx.text({ where.x, where.y - 24.0f }, "STOLEN!", COLOR_DANGER, 19.0f, 1.3f);
    fx.ring(where, COLOR_DANGER, 38.0f, 0.5f, 3.0f);
    Player* victim = findAgent(victimId);
    if (victim) {
        log(TextFormat("%s stole %s's target", thief.getName(), victim->getName()), SpeciesColor(thief.getSpecies()));
    }
    Sfx::play(SFX_STEAL);
}

void World::onBeamFired(const Player& agent) {
    Sfx::play(SFX_ZAP);
}

void World::onTargetLocked(const Player& agent) {
    if (lockSoundTimer > 0.0f) return;
    lockSoundTimer = 0.25f;
    Sfx::play(SFX_PING);
}

void World::log(const std::string& text, Color color) {
    LogEntry e;
    e.text = text;
    e.color = color;
    e.age = 0.0f;
    events.push_back(e);
    if (events.size() > 40) events.erase(events.begin());
}

// ===========================================================================
//  Queries
// ===========================================================================
Player* World::findAgent(int id) const {
    for (size_t i = 0; i < agents.size(); i++) {
        if (agents[i]->getId() == id) return agents[i];
    }
    return 0;
}

Player* World::agentAt(Vector2 point, bool rotateSprites) const {
    Player* best = 0;
    float bestDistance = 1e9f;
    for (size_t i = 0; i < agents.size(); i++) {
        Player* a = agents[i];
        if (a->isEliminated()) continue;
        Vector2 p = a->getPosition();
        Vector2 head = a->headPosition(rotateSprites);
        bool onRing = Vector2Distance(point, p) < AGENT_RADIUS + 10.0f;
        bool onSprite = point.x > p.x - 24.0f && point.x < p.x + 24.0f && point.y > head.y && point.y < p.y + 8.0f;
        if (!onRing && !onSprite) continue;
        float d = Vector2Distance(point, p);
        if (d < bestDistance) { bestDistance = d; best = a; }
    }
    return best;
}

int World::countAlive(Species s) const {
    int count = 0;
    for (size_t i = 0; i < agents.size(); i++) {
        if (!agents[i]->isEliminated() && agents[i]->getSpecies() == s) count++;
    }
    return count;
}

int World::countAlive() const {
    int count = 0;
    for (size_t i = 0; i < agents.size(); i++) {
        if (!agents[i]->isEliminated()) count++;
    }
    return count;
}

int World::activeFoodCount() const {
    int count = 0;
    for (size_t i = 0; i < foods.size(); i++) {
        if (foods[i].active) count++;
    }
    return count;
}

int World::foodThisRound(Species s) const {
    int total = 0;
    for (size_t i = 0; i < agents.size(); i++) {
        if (!agents[i]->isEliminated() && agents[i]->getSpecies() == s) total += agents[i]->getFoodThisRound();
    }
    return total;
}

const char* World::reportStepTitle() const {
    if (reportTime < REPORT_T_HYBRIDS) return "TIME'S UP!";
    if (reportTime < REPORT_T_RANKING) return "HYBRIDIZATION CHECK";
    if (reportTime < REPORT_T_ELIMINATE) return "RANKING";
    if (reportTime < REPORT_T_EVOLVE) return "NATURAL SELECTION";
    if (reportTime < REPORT_T_NEXT) return "EVOLUTION";
    return "NEXT GENERATION";
}

const char* World::reportStepRule() const {
    if (reportTime < REPORT_T_HYBRIDS)
        return "Every agent stops. Where they are right now decides who can hybridize.";
    if (reportTime < REPORT_T_RANKING)
        return TextFormat("A Wanderer and a Sensor within %d px of each other get a %d%% chance to fuse into a Hybrid.",
                          (int)HYBRID_RANGE, (int)(HYBRID_CHANCE * 100.0f));
    if (reportTime < REPORT_T_ELIMINATE)
        return "Agents are ranked by how much food they ate this round.";
    if (reportTime < REPORT_T_EVOLVE)
        return TextFormat("Last place is removed. A 2nd agent is removed if it starved (< %d food). The last of a species is protected.",
                          STARVATION_FOOD);
    if (reportTime < REPORT_T_NEXT)
        return TextFormat("The top 3 upgrade the gene that held them back most (+%d%% / +%d%% / +%d%% of the gap to its limit).",
                          (int)(EVOLVE_GOLD * 100.0f), (int)(EVOLVE_SILVER * 100.0f), (int)(EVOLVE_BRONZE * 100.0f));
    return TextFormat("World reset: new food, agents warp to new spots. Generation %d starts in %.1fs",
                      generation + 1, REPORT_DURATION - reportTime);
}

// ===========================================================================
//  Drawing
// ===========================================================================
void World::draw(const ViewSettings& view) const {
    drawArena();

    // Ability layers (beam ranges, radar sweeps) sit underneath everything else
    for (size_t i = 0; i < agents.size(); i++) agents[i]->drawAbility(*this);
    drawFood();
    for (size_t i = 0; i < agents.size(); i++) agents[i]->drawTrail();

    // Draw bodies from top to bottom so agents lower on screen appear in front
    std::vector<Player*> order(agents);
    std::sort(order.begin(), order.end(), DrawsBehind);
    for (size_t i = 0; i < order.size(); i++) order[i]->drawBody(view.rotateSprites);
    if (view.showVectors) {
        for (size_t i = 0; i < order.size(); i++) order[i]->drawDebug();
    }
    for (size_t i = 0; i < order.size(); i++) order[i]->drawLabel(view.rotateSprites, order[i]->getId() == view.selectedId);

    if (phase == PHASE_REPORT) drawReportOverlays(view.rotateSprites);
    fx.draw();
}

void World::drawArena() const {
    Rectangle a = ArenaRect();
    DrawRectangleRec(a, COLOR_ARENA);

    // Soft light in the middle of the arena
    Color glow = { 40, 62, 120, 255 };
    DrawCircleGradient((int)(a.x + a.width / 2), (int)(a.y + a.height / 2), a.width * 0.62f, Fade(glow, 0.33f), Fade(glow, 0.0f));

    // Grid: faint lines every 40 px, brighter every 160 px
    Color line = { 96, 128, 200, 255 };
    for (int i = 0; i * 40.0f <= a.width; i++) {
        float x = a.x + i * 40.0f;
        DrawLineV({ x, a.y }, { x, a.y + a.height }, Fade(line, i % 4 == 0 ? 0.10f : 0.04f));
    }
    for (int i = 0; i * 40.0f <= a.height; i++) {
        float y = a.y + i * 40.0f;
        DrawLineV({ a.x, y }, { a.x + a.width, y }, Fade(line, i % 4 == 0 ? 0.10f : 0.04f));
    }

    // Food patches: faint fertile zones where food tends to grow
    if (phase == PHASE_FORAGING) {
        for (int p = 0; p < FOOD_PATCHES; p++) {
            DrawCircleGradient((int)patches[p].x, (int)patches[p].y, 135.0f, Fade(COLOR_FOOD, 0.05f), Fade(COLOR_FOOD, 0.0f));
        }
    }

    // Drifting dust motes
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < 70; i++) {
        float x = a.x + fmodf(Hash01((float)i) * a.width + time * (6.0f + Hash01(i + 100.0f) * 14.0f), a.width);
        float y = a.y + fmodf(Hash01(i + 200.0f) * a.height + time * (3.0f + Hash01(i + 300.0f) * 6.0f), a.height);
        float twinkle = 0.5f + 0.5f * sinf(time * (1.0f + Hash01(i + 400.0f) * 2.0f) + i);
        DrawCircleV({ x, y }, 1.0f + Hash01(i + 500.0f) * 1.4f, Fade(Color{ 150, 180, 255, 255 }, 0.12f + 0.22f * twinkle));
    }
    EndBlendMode();

    // Vignette: darker edges give the arena depth
    Color edge = { 0, 0, 0, 150 };
    Color clear = { 0, 0, 0, 0 };
    DrawRectangleGradientV((int)a.x, (int)a.y, (int)a.width, 110, edge, clear);
    DrawRectangleGradientV((int)a.x, (int)(a.y + a.height - 110), (int)a.width, 110, clear, edge);
    DrawRectangleGradientH((int)a.x, (int)a.y, 110, (int)a.height, edge, clear);
    DrawRectangleGradientH((int)(a.x + a.width - 110), (int)a.y, 110, (int)a.height, clear, edge);

    // Glowing border with corner brackets
    for (int i = 1; i <= 3; i++) {
        Rectangle r = { a.x - i * 2.0f, a.y - i * 2.0f, a.width + i * 4.0f, a.height + i * 4.0f };
        DrawRectangleLinesEx(r, 2.0f, Fade(Color{ 70, 120, 230, 255 }, 0.18f / i));
    }
    DrawRectangleLinesEx(a, 1.5f, Fade(Color{ 110, 150, 240, 255 }, 0.55f));
    const float L = 30.0f;
    Color corner = Fade(COLOR_TEXT, 0.75f);
    Vector2 corners[4] = { { a.x, a.y }, { a.x + a.width, a.y }, { a.x, a.y + a.height }, { a.x + a.width, a.y + a.height } };
    for (int i = 0; i < 4; i++) {
        float sx = (i % 2 == 0) ? 1.0f : -1.0f;
        float sy = (i < 2) ? 1.0f : -1.0f;
        DrawLineEx(corners[i], { corners[i].x + sx * L, corners[i].y }, 3.0f, corner);
        DrawLineEx(corners[i], { corners[i].x, corners[i].y + sy * L }, 3.0f, corner);
    }
}

void World::drawFood() const {
    BeginBlendMode(BLEND_ADDITIVE);
    for (size_t i = 0; i < foods.size(); i++) {
        const Food& f = foods[i];
        if (!f.active) continue;
        float pop = EaseOutBack(Clamp(f.age / 0.4f, 0.0f, 1.0f));
        float bob = f.captured ? 0.0f : sinf(time * 3.2f + f.bobPhase) * 2.5f;
        Vector2 p = { f.position.x, f.position.y + bob };
        float r = FOOD_RADIUS * pop * (f.captured ? 1.3f : 1.0f);
        if (r <= 0.1f) continue;
        float pulse = 0.75f + 0.25f * sinf(time * 4.0f + f.bobPhase);
        DrawCircleGradient((int)p.x, (int)p.y, r * 3.4f, Fade(COLOR_FOOD, 0.30f * pulse), Fade(COLOR_FOOD, 0.0f));
        DrawCircleV(p, r, Fade(COLOR_FOOD, 0.85f));
    }
    EndBlendMode();
    for (size_t i = 0; i < foods.size(); i++) {
        const Food& f = foods[i];
        if (!f.active) continue;
        float pop = EaseOutBack(Clamp(f.age / 0.4f, 0.0f, 1.0f));
        float bob = f.captured ? 0.0f : sinf(time * 3.2f + f.bobPhase) * 2.5f;
        float r = FOOD_RADIUS * pop;
        if (r <= 0.1f) continue;
        DrawCircleV({ f.position.x - r * 0.25f, f.position.y + bob - r * 0.25f }, r * 0.38f, Fade(WHITE, 0.85f));
    }
}

void World::drawReportOverlays(bool rotateSprites) const {
    // 1) Hybridization: a twisting DNA strand links each pair that rolls
    if (reportTime >= REPORT_T_HYBRIDS) {
        bool resolved = reportTime >= REPORT_T_BIRTH;
        for (size_t i = 0; i < report.hybrids.size(); i++) {
            const HybridAttempt& h = report.hybrids[i];
            Vector2 a = h.wanderer->getPosition();
            Vector2 b = h.sensor->getPosition();
            Color c = (!resolved || h.success) ? COLOR_HYBRID : COLOR_MUTED;
            float appear = Clamp((reportTime - REPORT_T_HYBRIDS) / 0.6f, 0.0f, 1.0f);
            float fade = resolved && !h.success ? Clamp(1.0f - (reportTime - REPORT_T_BIRTH) / 1.5f, 0.25f, 1.0f) : 1.0f;
            fade *= Clamp(1.0f - (reportTime - REPORT_T_RANKING - 0.3f) / 0.6f, 0.0f, 1.0f);   // hand over to the ranking
            if (fade <= 0.0f) continue;

            Vector2 delta = Vector2Subtract(b, a);
            float length = Vector2Length(delta);
            if (length < 1.0f) continue;
            Vector2 normal = { -delta.y / length, delta.x / length };
            const int N = 28;
            Vector2 prev1 = a, prev2 = a;
            for (int k = 1; k <= N; k++) {
                float t = (float)k / N * appear;
                float twist = t * 4.0f * PI + time * 5.0f;
                float amp = 8.0f * sinf(t / fmaxf(appear, 0.01f) * PI);
                Vector2 base = Vector2Add(a, Vector2Scale(delta, t));
                Vector2 p1 = Vector2Add(base, Vector2Scale(normal, sinf(twist) * amp));
                Vector2 p2 = Vector2Add(base, Vector2Scale(normal, -sinf(twist) * amp));
                DrawLineEx(prev1, p1, 2.5f, Fade(c, 0.9f * fade));
                DrawLineEx(prev2, p2, 2.5f, Fade(c, 0.5f * fade));
                if (k % 3 == 0) DrawLineEx(p1, p2, 1.5f, Fade(c, 0.4f * fade));
                prev1 = p1;
                prev2 = p2;
            }

            Vector2 mid = Vector2Lerp(a, b, 0.5f);
            const char* label;
            if (!resolved) label = TextFormat("%d%% CHANCE...", (int)(HYBRID_CHANCE * 100.0f));
            else if (h.success) label = TextFormat("ROLL %.2f < %.2f  HYBRID!", h.roll, HYBRID_CHANCE);
            else if (h.roll < HYBRID_CHANCE) label = "POPULATION FULL";
            else label = TextFormat("ROLL %.2f  NO MATCH", h.roll);
            float w = ui::measure(label, 15.0f) + 18.0f;
            Rectangle pill = { mid.x - w / 2.0f, mid.y + 14.0f, w, 22.0f };
            ui::roundRect(pill, 11.0f, Fade(Color{ 10, 8, 20, 255 }, 0.88f * fade));
            ui::roundRectLines(pill, 11.0f, 1.5f, Fade(c, fade));
            ui::text(label, pill.x + 9.0f, pill.y + 3.5f, 15.0f, Fade(c, fade));
        }
    }

    // 2) Ranking medals pop in one after another (#1 gets a crown)
    if (reportTime >= REPORT_T_RANKING) {
        const Color medals[3] = { COLOR_GOLD, COLOR_SILVER, COLOR_BRONZE };
        for (size_t i = 0; i < report.ranking.size(); i++) {
            const Player* agent = report.ranking[i];
            bool last = (i == report.ranking.size() - 1) && i >= 3;
            if (i >= 3 && !last) continue;
            float t = Clamp((reportTime - REPORT_T_RANKING - i * 0.12f) / 0.35f, 0.0f, 1.0f);
            if (t <= 0.0f || agent->isEliminated()) continue;
            float s = EaseOutBack(t);
            Vector2 head = agent->headPosition(rotateSprites);
            Vector2 c = { head.x, head.y - 48.0f };

            if (last) {
                float w = ui::measure("LAST", 13.0f) + 14.0f;
                Rectangle r = { c.x - w / 2.0f * s, c.y - 9.0f * s, w * s, 18.0f * s };
                ui::roundRect(r, 9.0f * s, Fade(COLOR_DANGER, 0.9f));
                if (s > 0.6f) ui::textCentered("LAST", c.x, c.y - 6.5f, 13.0f, WHITE);
                continue;
            }
            DrawCircleV(c, 14.0f * s, medals[i]);
            DrawRing(c, 14.0f * s, 16.5f * s, 0.0f, 360.0f, 32, Fade(WHITE, 0.8f));
            if (s > 0.6f) ui::textCentered(TextFormat("%d", (int)i + 1), c.x, c.y - 9.0f, 18.0f, Color{ 20, 16, 10, 255 });
            if (i == 0) {   // crown
                float y = c.y - 17.0f * s;
                for (int k = -1; k <= 1; k++) {
                    Vector2 tip = { c.x + k * 8.0f * s, y - (k == 0 ? 12.0f : 9.0f) * s };
                    ui::triangle(tip, { c.x + (k * 8.0f - 5.0f) * s, y }, { c.x + (k * 8.0f + 5.0f) * s, y }, COLOR_GOLD);
                }
            }
        }
    }
}
